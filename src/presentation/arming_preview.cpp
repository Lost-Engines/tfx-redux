#include "arming_preview.h"
#include <algorithm>
#include <utility>
#include "render/integer_model_polygon.h"
#include "render/model_metrics.h"
#include "render/model_transform.h"
#include "render/view_settings.h"
#include "world/model_orientation.h"
#include "world/model_placement.h"

namespace tfx::presentation {
namespace {

vec2<int16_t> constexpr viewport_minimum{10, 10}, viewport_maximum{200, 180};
vec2d constexpr projection_origin{105, 75};
vec3d constexpr aircraft_position{0, 1, 160};
int32_t constexpr aircraft_distance{1200};

bool inside_preview(vec2<int16_t> const &p) {
  return p.x >= viewport_minimum.x && p.x <= viewport_maximum.x && p.y >= viewport_minimum.y && p.y <= viewport_maximum.y;
}

template<typename Draw> void clipped(render::software_renderer &renderer, Draw const &draw) {
  auto const previous{renderer.output};
  draw();
  render::interface_layout const layout{renderer.output.size};
  auto const minimum{layout.project(vec2d{viewport_minimum})};
  auto const maximum{layout.project(vec2d{viewport_maximum} + vec2d{1, 1})};
  for(int y{0}; y != renderer.output.size.y; ++y) {
    for(int x{0}; x != renderer.output.size.x; ++x) {
      if(x >= minimum.x && x < maximum.x && y >= minimum.y && y < maximum.y) continue;
      auto const offset{static_cast<size_t>(y * renderer.output.size.x + x)};
      renderer.output.pixels[offset] = previous.pixels[offset];
    }
  }
}
render::camera aircraft_view(arming_state const &state) {
  bool const overview{state.mode == arming_mode::overview};
  auto view{render::orbit_camera({overview ? math::angle{0x2fff} : state.angles.x, overview ? math::angle{0x7fff} : state.angles.y, 0}, aircraft_distance, projection_origin)};
  view.viewport_minimum = vec2<int16_t>{viewport_minimum};
  view.viewport_maximum = vec2<int16_t>{viewport_maximum};
  return view;
}

} // anonymous namespace

arming_preview::arming_preview(resources::archive const &game, resources::executable_tables const &tables, flight::player_aircraft const selected)
  :
  resources{game},
    aircraft{resources.object(tables.arming_art().preview_names.at(std::to_underlying(selected) - 1))},
  miniature{resources.object(tables.arming_art().preview_names.at(std::to_underlying(selected) - 1))},
    assets{tables.arming_art()},
    definitions{tables.weapons},
    mount_mask{tables} {
  // The original arming startup issues event 5 after fading in. F-117/F-22 use it to open the bays.
}
void arming_preview::start() {
  aircraft.execute(5);
}
vec3<int16_t> arming_preview::pointer_point(vec2<int16_t> const &position) {
  // Native placement at 898EC/89927 maps mouse X to world X and mouse Y to world Z.
  return {static_cast<int16_t>(640 - 4 * position.x), 130, static_cast<int16_t>(400 - 4 * position.y)};
}
std::optional<unsigned int> arming_preview::pick(vec3<int16_t> const &previous, vec3<int16_t> const &current) {
  // Native 0xb76a8 subtracts the arming aircraft's query origin (0,0,160),
  // then executes the dedicated *_glob SSD's collision entry. Its zone is the mount number.
  vec3<int16_t> constexpr query_origin{0, 0, 160};
  auto const result{aircraft.execute(2, {
    .movement{
      .previous{previous - query_origin},
      .current{current - query_origin},
    },
  })};
  return result.zone >= 0 && result.zone < static_cast<int>(flight::store_slots) ? std::optional{static_cast<unsigned int>(result.zone)} : std::nullopt;
}
std::optional<unsigned int> arming_preview::pick_cursor(vec2<int16_t> const &position) const {
  if(!inside_preview(position)) return {};
  // The mask uses the 320x200 interface coordinate system at every resolution.
  int constexpr radius{6};
  int nearest{radius * radius + 1};
  std::optional<unsigned int> slot;
  for(int y{std::max<int>(viewport_minimum.y, position.y - radius)}; y <= std::min<int>(viewport_maximum.y, position.y + radius); ++y) {
    for(int x{std::max<int>(viewport_minimum.x, position.x - radius)}; x <= std::min<int>(viewport_maximum.x, position.x + radius); ++x) {
      int const dx{x - position.x}, dy{y - position.y};
      int const distance{dx * dx + dy * dy};
      if(distance >= nearest) continue;
      auto const id{mount_mask.output.pixels[static_cast<size_t>(y * render::screen_width + x)]};
      if(id) {
        nearest = distance;
        slot = id - 1u;
      }
    }
  }
  return slot;
}
void arming_preview::advance() {
  // Arming explicitly holds native AAC90 at one: these streams advance per model draw.
  aircraft.animate();
}
uint8_t arming_preview::bay_position() const {
  return aircraft.parts.front().parameters[1];
}
void arming_preview::shape(render::software_renderer &renderer, models::shape const &program, render::camera const &view,
  vec3<int32_t> const &origin, vec3<math::angle> const &angles, std::span<uint8_t const> const parameters,
  std::span<models::shape const *const> const attachments, bool const anchor_nose) {
  auto raster_view{view};
  if(renderer.output.size != vec2<int>{render::screen_width, render::screen_height}) {
    render::interface_layout const layout{renderer.output.size};
    raster_view.projection = render::projection_mode::continuous;
    raster_view.projection_origin = layout.project(view.projection_origin);
    raster_view.focal_distance = view.focal_distance * layout.scale;
  }
  auto const projection{view.projector()};
  render::model_transform const transform{projection.matrix, angles, origin};
  models::shape_context context;
  context.distance = render::measure_model(origin, program.sort_depth_bias).distance;
  if(auto const *detail{program.detail_for_distance(context.distance)}) context.entry_address = detail->offset + 2;
  std::ranges::copy(parameters, context.parameters.begin());
  context.initial_state = parameters.empty() ? 0 : parameters.front();
  // Preserve the native Q15 model products and camera translation together.
  // Scaling only the local vertices halved every preview relative to its camera.
  context.camera.emplace(models::shape_camera{
    .basis{mat3<int32_t>{transform.matrix()}},
    .origin{vec3<int32_t>{origin}},
    .projection_shift{render::projection_shift(view.opening)},
  });
  context.attachments = attachments;
  context.project = [&](vec3d const &vertex, double const scale){
    auto point{vec3d{vertex}};
    if(std::abs(point.z) < view.near_distance * scale) point.z = std::copysign(view.near_distance * scale, point.z);
    return view.project(point, scale);
  };
  context.face_visibility = [&view](std::span<models::model_vertex const> const vertices, models::facing_test const purpose){
    return render::model_facing(vertices, view, purpose);
  };
  auto const geometry{models::interpret(program, context)};
  if(anchor_nose) {
    // The arming cursor rolls around its length. Follow the leading vertex of
    // the projected silhouette so its nose stays at the pointer on every frame.
    auto tip{raster_view.projection_origin};
    for(auto const &primitive : geometry.primitives) {
      for(auto const &vertex : primitive.vertices) {
        if(vertex.position.z <= raster_view.near_distance * vertex.projection_scale) continue;
        auto const point{raster_view.project(vertex.position, vertex.projection_scale)};
        if(point.x - point.y > tip.x - tip.y) tip = point;
      }
    }
    raster_view.projection_origin += raster_view.projection_origin - tip;
  }
  auto mask_view{view};
  mask_view.projection = raster_view.projection;
  bool const picking{!attachments.empty() && std::ranges::contains(selectable, true)};
  for(auto const &primitive : geometry.primitives) {
    if(picking) {
      // Replay the same paint order with a slot ID as the ink. The fuselage
      // and ineligible stores cover hidden mounts just as they do on screen.
      auto ink{primitive};
      ink.colour = ink.attachment_slot && selectable[*ink.attachment_slot] ? *ink.attachment_slot + 1 : 0;
      ink.mode = -1;
      ink.texture.reset();
      for(auto &vertex : ink.vertices) vertex.shade = -1;
      mount_mask.primitive(ink, ink.vertices, mask_view, {});
    }
    uint8_t colour_row{render::distance_colour_row(origin.z)};
    if(primitive.palette == models::palette_source::fixed) {
      colour_row = 0;
    } else if(primitive.palette == models::palette_source::face_depth) colour_row = render::distance_colour_row(static_cast<int32_t>(primitive.palette_depth) * 65536);
    renderer.primitive(primitive, primitive.vertices, raster_view, primitive.texture ? resources.texture(*primitive.texture) : std::span<uint8_t const>{}, primitive.palette == models::palette_source::direct ? nullptr : &resources.model_colours(colour_row));
  }
}
void arming_preview::object(render::software_renderer &renderer, world::instance &actor, render::camera const &view,
  vec3d const &position, vec3<math::angle> const &angles, std::span<models::shape const *const> const attachments) {
  auto const projection{view.projector()};
  vec3<int32_t> const assembly{position * 65536};
  for(auto const &draw : actor.execute(1).draws) {
    auto const &part{draw.part};
    // The arming SSDs place their component anchors in world axes, separately
    // from body rotation. Rotating the F-117/F-22 offsets swung the cursor off
    // its intended centre as the little aircraft turned.
    auto const placement{world::place_model_part(projection, assembly, vec3<int16_t>{draw.anchor}, 0, draw.placement, actor.bounding_radius())};
    shape(renderer, resources.shape(part.name), view, render::scale_model_cache(placement.camera_origin, part.rotation_mode), world::model_orientation(angles, part), part.parameters, attachments, &actor == &miniature);
  }
}
void arming_preview::draw_models(render::software_renderer &renderer, arming_state const &state, weapons::armament const &inventory, std::span<bool const> const previews) {
  std::array<models::shape const *, flight::store_slots> attachments{};
  mount_mask.output.pixels.fill(0);
  for(unsigned int slot{0}; slot != attachments.size(); ++slot) {
    auto const &store{inventory.pylons[slot]};
    selectable[slot] = (state.mode == arming_mode::placing && previews[slot])
      || (state.mode == arming_mode::clearing && store.visible && store.weapon != weapons::empty_pylon);
    if(previews[slot]) {
      attachments[slot] = &resources.shape(assets.empty_model);
    } else if(store.visible && store.weapon != weapons::empty_pylon) attachments[slot] = &resources.shape(definitions[store.weapon].carried);
  }
  auto const view{aircraft_view(state)};
  clipped(renderer, [&]{object(renderer, aircraft, view, aircraft_position, {0, 0, 0}, attachments);});
  thumbnail_rotation = static_cast<math::angle>(thumbnail_rotation + 512);
  for(unsigned int row{0}; row != assets.rows.size(); ++row) {
    auto const &bounds{assets.rows[row]};
    auto const weapon{state.first_store + row};
    weapon_rotations[weapon] = thumbnail_rotation;
    vec2d const centre{vec2<int>{(bounds.minimum.x + bounds.maximum.x) / 2, (bounds.minimum.y + bounds.maximum.y) / 2}};
    auto const thumbnail{render::orbit_camera({0, 0x6000, 0}, 880, centre)};
    shape(renderer, resources.shape(definitions[weapon].carried), thumbnail, thumbnail.projector().camera_fixed({0, 0, 0}), {0, 0, thumbnail_rotation}, {});
  }
}
void arming_preview::draw_cursor(render::software_renderer &renderer, arming_state const &state, vec2d const &pointer, bool const over_mount) {
  bool const carrying{state.mode == arming_mode::placing || state.mode == arming_mode::clearing};
  if(carrying && inside_preview(vec2<int16_t>{pointer})) {
    auto view{aircraft_view(state)};
    auto const weapon{state.selected ? std::to_underlying(*state.selected) : 0u};
    auto const &model{state.selected ? definitions[weapon].carried : assets.empty_model};
    auto const roll{state.selected ? weapon_rotations[weapon] : math::angle{0}};
    view.projection_origin = vec2d{pointer};
    clipped(renderer, [&]{
      shape(renderer, resources.shape(model), view, {0, 0, aircraft_distance * 65536}, {0, 0, roll}, {});
      render::interface_layout const layout{renderer.output.size};
      auto const centre{layout.project(vec2d{pointer})};
      int const width{std::max(1, static_cast<int>(std::lround(layout.scale * .5)))};
      auto const cross{[&](double const arm, uint8_t const colour, int const stroke){
        renderer.line(centre - vec2d{arm, 0}, centre + vec2d{arm, 0}, colour, stroke);
        renderer.line(centre - vec2d{0, arm}, centre + vec2d{0, arm}, colour, stroke);
      }};
      cross(3 * layout.scale, 0, width + 2);
      cross(2 * layout.scale, over_mount ? 15 : 1, width);
    });
  } else if(state.mode == arming_mode::idle || carrying) {
    auto const miniature_view{render::orbit_camera({0, 0x4000, 0x2000}, 8000, vec2d{pointer})};
    object(renderer, miniature, miniature_view, {0, 0, 0}, {0, 0, static_cast<math::angle>(state.pulse << 8)});
  }
}

} // namespace tfx::presentation
