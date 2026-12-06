#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <numbers>
#include <stdexcept>
#include <string_view>
#include "flight/ejection_sequence.h"
#include "missions/initialisation.h"
#include "render/point_size.h"
#include "render/view_settings.h"
#include "world/flak.h"
#include "world/scene.h"
#include "world/trails.h"

void require(bool const condition, char const *message) {
  if(!condition) throw std::runtime_error{message};
}

vec2<int> ink_extent(tfx::render::framebuffer const &image, vec2d const &centre, int const radius) {
  vec2<int> low{image.size}, high{-1, -1};
  int const cx{static_cast<int>(std::lround(centre.x))};
  int const cy{static_cast<int>(std::lround(centre.y))};
  for(int y{std::max(0, cy - radius)}; y <= std::min(image.size.y - 1, cy + radius); ++y) {
    for(int x{std::max(0, cx - radius)}; x <= std::min(image.size.x - 1, cx + radius); ++x) {
      if(image.pixels[y * image.size.x + x] == 255) continue;
      low = std::min(low, vec2<int>{x, y});
      high = std::max(high, vec2<int>{x, y});
    }
  }
  if(high.x < 0) return {0, 0};
  return high - low + vec2<int>{1, 1};
}

void check_disc(tfx::render::framebuffer const &image, vec2d const &centre, int const diameter, uint8_t const ink) {
  vec2<int> const pixel{static_cast<int>(std::lround(centre.x)), static_cast<int>(std::lround(centre.y))};
  int const last{diameter / 2};
  int const first{last + 1 - diameter};
  auto const at{[&](int x, int y){return image.pixels[(pixel.y + y) * image.size.x + pixel.x + x];}};
  for(int i{first}; i <= last; ++i) require(at(i, 0) == ink && at(0, i) == ink, "distant contact is smaller than its expected diameter");
  require(at(first - 1, 0) == 255 && at(last + 1, 0) == 255 && at(0, first - 1) == 255 && at(0, last + 1) == 255, "distant contact exceeds its expected diameter");
  if(diameter > 2) require(at(first, first) == 255 && at(last, last) == 255, "distant contact has square corners");
}

void check_valley_intercept(tfx::world::assets &assets, tfx::resources::executable_tables const &tables, tfx::world::environment const &environment) {
  // Shot 02's separation and altitude, moved off the map to isolate the body,
  // its separately projected ground shadow, and each smoke representation.
  vec3d const eye{500000, -500, 500000};
  vec3d const contact{eye + vec3d{0, -50, 3300}};
  for(auto const &size : {vec2<int>{1920, 1200}, vec2<int>{3840, 2160}}) {
    tfx::render::software_renderer renderer{tables};
    renderer.output.resize(size);
    renderer.clipping = tfx::render::raster_clip::pixels({0, 0}, size - vec2<int>{1, 1});
    int const smoke_diameter{size.x == 1920 ? 6 : 11};
    for(double fov : {32., 64., 100.}) {
      auto const view{tfx::render::scene_camera(tfx::render::inspection_camera(eye, 0, 0), {
        .resolution{vec2<int>{size}}, .field_of_view{fov}, .draw_distance{0},
      })};
      for(double lod : {0., .1, 1.}) {
        tfx::world::scene scene{environment, assets};
        scene.set_visual_lod_scale(lod);
        // Here even the 4K MiG's projected silhouette fits inside one pixel.
        vec3d const distant{contact.x, contact.y, eye.z + 64000};
        auto const actor{scene.create_actor("mig_29", distant, {0, 32768, 0}, true)};
        renderer.output.pixels.fill(255);
        scene.draw(renderer, view, 1);
        check_disc(renderer.output, view.project(view.transform(distant)), 5, assets.model_colours(0)[32]);
        check_disc(renderer.output, view.project(view.transform({distant.x, 0, distant.z})), 5, 0);
        if(fov == 64 && lod == .1) {
          auto custom{view};
          for(int cap : {1, 2, 3, 4, 7}) {
            custom.max_aircraft_dot_size = static_cast<unsigned int>(cap);
            renderer.output.pixels.fill(255);
            scene.draw(renderer, custom, 1);
            check_disc(renderer.output, custom.project(custom.transform(distant)), cap, assets.model_colours(0)[32]);
            check_disc(renderer.output, custom.project(custom.transform({distant.x, 0, distant.z})), cap, 0);
          }
        }

        scene.place_actor(actor, contact, {0, 32768, 0});
        renderer.output.pixels.fill(255);
        scene.draw(renderer, view, 1);
        auto const body{view.project(view.transform(contact))};
        auto const shadow{view.project(view.transform({contact.x, 0, contact.z}))};
        if((size.x == 3840 && fov == 64) || (size.x == 1920 && fov == 32)) {
          for(auto const *centre : {&body, &shadow}) {
            auto const span{ink_extent(renderer.output, *centre, 16)};
            require(span.x >= 8 && span.y <= 5, "resolved MiG or shadow became a disc");
          }
        } else if(size.x == 1920 && fov == 100) {
          check_disc(renderer.output, body, 5, assets.model_colours(0)[32]);
          check_disc(renderer.output, shadow, 5, 0);
          auto smaller{view};
          smaller.max_aircraft_dot_size = 1;
          renderer.output.pixels.fill(255);
          scene.draw(renderer, smaller, 1);
          for(auto const *centre : {&body, &shadow}) {
            auto const span{ink_extent(renderer.output, *centre, 8)};
            require(span.x > 1 && span.x < 5, "the smaller cap should retain the MiG and shadow silhouettes at this range");
          }
        }
      }
      if(size.x == 3840 && fov == 64) {
        // The Chinook switches to a single pixel inside its polygon program.
        vec3d const helicopter{contact.x, contact.y, eye.z + 6100};
        tfx::world::scene scene{environment, assets};
        scene.set_visual_lod_scale(1);
        scene.create_actor("chinook", helicopter, {0, 32768, 0}, true);
        renderer.output.pixels.fill(255);
        scene.draw(renderer, view, 1);
        require(ink_extent(renderer.output, view.project(view.transform(helicopter)), 16).x > 5, "Chinook program hid a resolvable helicopter");
      }
      if(fov == 32) continue; // The smoke checks below use the standard and wide lenses.
      for(int range : {700, 1500, 2600}) {
        tfx::world::scene scene{environment, assets};
        vec3d const puff{eye + vec3d{0, 0, static_cast<double>(range)}};
        scene.queue_model("smokecld", puff);
        renderer.output.pixels.fill(255);
        scene.draw(renderer, view, 1);
        require(scene.primitives_drawn == (range == 700 ? 4u : 1u), "missile smoke changed representation at the wrong range");
        if(range != 700) {
          // The middle band is a two-pixel block and the far band a single pixel.
          check_disc(renderer.output, view.project(view.transform(puff)), range == 1500 ? smoke_diameter * 2 : smoke_diameter, range == 1500 ? 210 : 205);
        }
      }
    }
  }
}

void check_nighthawk_canopy(tfx::world::assets &assets, tfx::resources::executable_tables const &tables, tfx::world::environment const &environment) {
  vec3d const origin{500000, -3600, 500000};
  tfx::world::scene scene{environment, assets};
  auto const aircraft{scene.create_actor("f_117a", origin, {0, 0, 0}, true)};
  scene.actor_event(aircraft, 21);
  scene.set_player_rendering(aircraft, origin, {0, 0, 0}, tfx::world::animation_policy::frozen);
  tfx::render::software_renderer renderer{tables};
  auto const skin{assets.model_colours(0)[184]}, glass{assets.model_colours(0)[192]};
  for(auto const &size : {vec2<int>{640, 400}, vec2<int>{1920, 1080}}) {
    renderer.output.resize(size);
    renderer.clipping = tfx::render::raster_clip::pixels({0, 0}, size - vec2<int>{1, 1});
    for(double side : {-1., 1.}) {
      auto eye{tfx::render::inspection_camera(origin, -side * 3 * std::numbers::pi / 4, -std::numbers::pi / 10)};
      // Centre of the glazed triangle on the near side of the canopy.
      auto const pane{origin + vec3d{side / 6, -13. / 24, 5. / 8}};
      for(double range : {3.5, 4.5, 21., 42.}) {
        eye.position = origin - eye.forward * range;
        auto const view{tfx::render::scene_camera(eye, {.resolution{vec2<int>{size}}})};
        auto const pixel{vec2<int>{view.project(view.transform(pane))}};
        for(double lod : {0., .1, 1.}) {
          scene.set_visual_lod_scale(lod);
          renderer.output.pixels.fill(255);
          scene.draw(renderer, view, 1);
          // The glass is stippled. Sample both phases of the pattern.
          auto const offset{pixel.y * size.x + pixel.x};
          auto const a{renderer.output.pixels[offset]}, b{renderer.output.pixels[offset + 1]};
          if(range < 4) require(a == skin && b == skin, "F-117 close-up lost its inner fuselage");
          else require(a == glass || b == glass, "F-117 inner fuselage obscured the canopy in an external view");
        }
      }
    }
  }
}

void check_shared_face_edges(tfx::resources::executable_tables const &tables) {
  tfx::render::software_renderer renderer{tables};
  // The Raptor's flat canopy meets a shaded fuselage at a shallow angle.
  for(auto const &size : {vec2<int>{320, 200}, vec2<int>{960, 600}}) {
    renderer.output.resize(size);
    renderer.clipping = tfx::render::raster_clip::pixels({0, 0}, size - vec2<int>{1, 1});
    for(bool rising : {false, true}) {
      std::array<tfx::render::screen_vertex, 4> corners{{
        {{12.25, 10.25}, {}, -1}, {{78.25, 10.25}, {}, -1},
        {{78.25, 25.75}, {}, -1}, {{12.25, 25.75}, {}, -1},
      }};
      if(rising) std::ranges::rotate(corners, corners.begin() + 1);
      std::array shaded{corners[0], corners[1], corners[2]};
      std::array flat{corners[0], corners[2], corners[3]};
      for(auto &vertex : shaded) vertex.shade = 60;
      renderer.output.pixels.fill(250);
      renderer.polygon(flat, 20);
      renderer.polygon(shaded, 60);
      auto const first{renderer.output.pixels};
      for(int y{10}; y < 26; ++y) {
        for(int x{12}; x < 78; ++x) require(first[y * size.x + x] != 250, "background shows through a shared face edge");
      }
      renderer.output.pixels.fill(250);
      renderer.polygon(shaded, 60);
      renderer.polygon(flat, 20);
      require(first == renderer.output.pixels, "adjacent faces overlap at their shared edge");
    }
  }
}

void check_raptor_canopy(tfx::world::assets &assets, tfx::resources::executable_tables const &tables, tfx::world::environment const &environment) {
  vec3d const origin{500000, -1000, 500000};
  tfx::world::scene scene{environment, assets};
  scene.create_actor("f_22", origin, {0, 0, 0}, true);
  tfx::render::software_renderer renderer{tables};
  vec2<int> const size{960, 600};
  renderer.output.resize(size);
  renderer.clipping = tfx::render::raster_clip::pixels({0, 0}, size - vec2<int>{1, 1});
  for(double side : {-1., 1.}) {
    // Aim at the centroid of the thin frame triangle. The original starboard
    // triangle reached across the cockpit and revealed glass (ink 112) here.
    auto const centre{origin + vec3d{side * (.15 + .4025 + .39), .25 + .2175 + .2175, 1.7125 + .9625 + .9625} / 3.0};
    for(double pitch : {-24., -42., -60.}) {
      auto eye{tfx::render::inspection_camera(centre, -side * std::numbers::pi / 2, pitch * std::numbers::pi / 180)};
      eye.position = centre - eye.forward * 5.0;
      auto const view{tfx::render::scene_camera(eye, {.resolution{vec2<int>{size}}, .field_of_view{14.}})};
      renderer.output.pixels.fill(255);
      scene.draw(renderer, view, 1);
      auto const pixel{vec2<int>{view.project(view.transform(centre))}};
      require(renderer.output.pixels[pixel.y * size.x + pixel.x] == assets.model_colours(0)[184], "gap in the Raptor canopy frame");
    }
  }
}

void check_raptor_hit(tfx::world::assets &assets, tfx::resources::executable_tables const &tables, tfx::world::environment const &environment) {
  vec3<int32_t> const origin{500000, -1000, 500000};
  tfx::world::scene scene{environment, assets};
  auto const target{scene.create_actor("f_22", vec3d{origin}, {0, 0, 0}, true)};
  auto const &weapon{tables.weapons.at(std::to_underlying(tfx::weapons::weapon_id::amraam))};
  auto const source{scene.create_actor(weapon.fired, vec3d{origin}, {0, 0, 0})};
  scene.show_actor(source, false);
  auto const a{origin - vec3<int32_t>{0, 0, 80}}, b{origin + vec3<int32_t>{0, 0, 80}};
  auto const cost{[&](uint16_t damage){scene.apply_actor_contact_damage(source, damage);}};
  auto const offset{vec3<int32_t>{150, 0, 0}};
  require(!scene.collide_actor(target, a + offset, b + offset, scene.actor_impact_damage(source), cost).first_contact, "near miss detonated on the player");
  auto const hit{scene.collide_actor(target, a, b, scene.actor_impact_damage(source), cost)};
  require(scene.actor_destroyed(source) && hit.damage_reports == std::vector<int>{40}, "AMRAAM contact changed Raptor damage");
  require(hit.first_contact && *hit.first_contact > 0 && *hit.first_contact < .5, "burst was placed beyond the approaching side of the aircraft");
  vec3d const burst{vec3d{a} + vec3d{b - a} * *hit.first_contact};
  scene.set_player_rendering(target, vec3d{origin}, {0, 0, 0}, tfx::world::animation_policy::frozen);
  auto const name{tfx::world::effect_definitions[std::to_underlying(tfx::world::effect_kind::aircraft_burst)]};
  auto const effect{scene.create_actor(std::string{name}, burst, {0, 0, 0})};
  scene.show_actor(effect, false);
  tfx::render::software_renderer renderer{tables};
  renderer.output.resize({640, 400});
  renderer.clipping = tfx::render::raster_clip::pixels({0, 0}, {639, 399});
  auto const view{tfx::render::scene_camera(tfx::render::inspection_camera(vec3d{a}, 0, 0), {.resolution{vec2<int>{640, 400}}})};
  renderer.output.pixels.fill(250);
  scene.draw(renderer, view, 1);
  auto const reference{renderer.output.pixels};
  scene.actor_event(effect, 0);
  unsigned int visible_frames{0};
  for(int frame{0}; frame < 12; ++frame) {
    scene.advance(2);
    renderer.output.pixels.fill(250);
    scene.draw(renderer, view, 1, [&]{scene.queue_actor(effect, burst, {0, 0, 0});});
    if(renderer.output.pixels != reference) ++visible_frames;
  }
  require(visible_frames >= 2, "retail missile burst never appeared against the aircraft");
}

void check_abandoned_aircraft(tfx::world::assets &assets, tfx::world::environment const &yugoslavia) {
  tfx::world::scene scene{yugoslavia, assets};
  auto const centre{[](int x, int z){return vec3<int32_t>{(2 * x + 1) * 1024, 0, (2 * z + 1) * 1024};}};
  auto const vertical{[&](vec3<int32_t> const &at, int height){
    auto const surface{at + vec3<int32_t>{0, height, 0}};
    auto const above{surface - vec3<int32_t>{0, 2000, 0}};
    require(!scene.terrain_impact(above, surface - vec3<int32_t>{0, 1, 0}), "empty aircraft hit terrain while still above it");
    auto const hit{scene.terrain_impact(above, at + vec3<int32_t>{0, 150, 0})};
    require(hit && *hit == surface, "empty aircraft crossed its terrain surface");
  }};
  auto const land{centre(100, 88)}, sea{centre(70, 70)};
  require(scene.terrain_type(land) != 1 && scene.terrain_type(sea) == 1, "wrong Yugoslav land/sea fixtures");
  vertical(land, 0);
  vertical(sea, 0);
  vertical(centre(81, 70), -350);
  vertical(centre(85, 70), -72); // Rotated mountain tile.
  auto const slope{centre(103, 70) - vec3<int32_t>{0, 25, 0}};
  auto const at{scene.terrain_impact(slope - vec3<int32_t>{1600, 0, 0}, slope + vec3<int32_t>{1600, 0, 0})};
  require(at && at->x == slope.x - 390 && at->y == slope.y, "lateral crossing skipped the hillside");

  tfx::flight::ejection_sequence escape{{
    .stage{tfx::flight::ejection_stage::pilot},
    .pilot{.phase{tfx::flight::pilot_phase::parachute}, .position{vec3f{land - vec3<int32_t>{0, 400, 0}}}, .velocity{0, 1, 0}},
    .aircraft_position_q8{(land - vec3<int32_t>{0, 8, 0}) * 256},
    .aircraft_orientation{.forward{0, 32767, 0}},
  }};
  auto const previous{escape.value().aircraft_position_q8 / 256};
  escape.advance_aircraft({}, {}, 512, 8);
  auto const hit{scene.terrain_impact(previous, escape.value().aircraft_position_q8 / 256)};
  require(escape.aircraft_airborne() && hit && *hit == land, "missed ejected airframe on descent");
  escape.impact_aircraft(*hit * 256);
  auto const pilot_height{escape.value().pilot.position.y};
  escape.advance_pilot({.elapsed{8}, .ground_height{0}, .terrain_type{-1}});
  escape.advance_aircraft({}, {}, 512, 8);
  require(!escape.aircraft_airborne() && escape.value().aircraft_position_q8 == land * 256, "empty aircraft kept flying underground");
  require(escape.value().pilot.position.y > pilot_height && !escape.value().pilot.ended, "aircraft impact stopped the parachuting pilot");
  escape.reset();
  escape.request();
  require(escape.advance_aircraft({}, {}, 512, 1) && escape.aircraft_airborne(), "new flight retained an old aircraft impact");
}

void check_night_effects(tfx::world::assets &assets, tfx::resources::executable_tables const &tables, tfx::world::environment const &night) {
  tfx::render::software_renderer renderer{tables};
  renderer.output.resize({640, 400});
  renderer.clipping = tfx::render::raster_clip::pixels({0, 0}, {639, 399});
  tfx::render::view_settings settings{.resolution{vec2<int>{renderer.output.size}}};
  // Outside the terrain grid so that every pixel we see belongs to the effect.
  vec3d const eye{500000, -32, 500000};
  auto const view{tfx::render::scene_camera(tfx::render::inspection_camera(eye, 0, 0), settings)};
  for(auto const name : tfx::world::night_flak_definitions) {
    for(auto const &offset : {vec3d{0, 32, 380}, vec3d{120, 32, 380}, vec3d{0, 32, 1400}}) {
      bool const visible{offset.x != 0 || offset.z == 1400};
      std::vector<tfx::render::pixel_buffer> reference;
      for(double lod : {1., .1, 0.}) {
        tfx::world::scene scene{night, assets};
        scene.set_visual_lod_scale(lod);
        auto const actor{scene.create_actor(std::string{name}, eye + offset, {0, 0, 0})};
        scene.show_actor(actor, false);
        scene.actor_event(actor, 0);
        bool drew{false};
        for(unsigned int frame{0}; frame != 20; ++frame) {
          scene.advance(7);
          renderer.output.pixels.fill(99);
          scene.draw(renderer, view, 1, [&]{scene.queue_actor(actor, eye + offset, {0, 0, 0});});
          drew |= std::ranges::any_of(renderer.output.pixels, [](auto c){return c != 99;});
          if(lod == 1) reference.push_back(renderer.output.pixels);
          else require(renderer.output.pixels == reference[frame], "mesh LOD changed a night flak animation frame");
        }
        require(drew == visible, "night flak ignored its physical near limit");
        require(scene.warnings.empty(), "night flak model emitted a warning");
      }
    }
  }
  // At this depth city5a's two authored lamp colours (16 and 18)
  // reach row eight of the original palette ramp at any terrain horizon.
  for(unsigned int horizon : {8u, 32u, 0u}) {
    settings.draw_distance = horizon;
    auto const down{tfx::render::scene_camera(tfx::render::inspection_camera({eye.x, -8704, eye.z}, 0, -std::numbers::pi / 2), settings)};
    tfx::world::scene scene{night, assets};
    scene.set_visual_lod_scale(.1);
    scene.queue_model("city5a", {eye.x, 0, eye.z});
    renderer.output.pixels.fill(99);
    scene.draw(renderer, down, 1);
    for(auto ink : {16, 18}) {
      require(std::ranges::count(renderer.output.pixels, assets.model_colours(8)[ink]) > 0, "missing amber city lights");
      require(std::ranges::count(renderer.output.pixels, ink) == 0, "terrain horizon stretched the lamp palette ramp");
    }
  }
}

int main(int argc, char const *const argv[]) try {
  if(argc != 2) throw std::runtime_error{"usage: redux_effects_probe DATA_DIR"};
  for(unsigned int pixels : {1u, 2u}) {
    require(tfx::render::aircraft_point_diameter({320, 200}, pixels, 9) == static_cast<int>(pixels), "a higher cap enlarged a VGA aircraft marker");
    require(tfx::render::aircraft_point_diameter({7680, 4320}, pixels, tfx::render::default_max_aircraft_dot_size) == 5, "default aircraft marker exceeds five pixels at 8K");
  }
  tfx::resources::archive const game{tfx::resources::find_game_archive(argv[1])};
  tfx::resources::executable_tables const tables{std::filesystem::path{argv[1]} / "TFX.DAT"};
  tfx::world::mission const mission{game, "miss501"};
  auto const setup{tfx::missions::initialise(mission.script)};
  tfx::world::environment const environment{game, mission.grid_name(), setup.environment};
  tfx::world::assets assets{game};
  check_shared_face_edges(tables);
  check_raptor_canopy(assets, tables, environment);
  check_raptor_hit(assets, tables, environment);
  check_abandoned_aircraft(assets, tfx::world::environment{game, "yugoslav", "yugos_d"});
  check_valley_intercept(assets, tables, environment);
  check_nighthawk_canopy(assets, tables, environment);
  check_night_effects(assets, tables, tfx::world::environment{game, "columbia", "colum_nc"});
  tfx::world::trail_pool distant_trails;
  distant_trails.spawn({128000000, -25600, 128000000});
  auto const alive{[](tfx::world::trail_slot){return false;}};
  distant_trails.clean({0, 0, 0}, alive, false);
  require(!distant_trails.active_slots().empty(), "extended-range trail was retired by a player-distance check");
  distant_trails.clean({0, 0, 0}, [](tfx::world::trail_slot){return true;}, false);
  require(distant_trails.active_slots().empty(), "extended-range trail outlived its animation");
  for(auto const &size : {vec2<int>{320, 200}, vec2<int>{1280, 800}, vec2<int>{1920, 1080}, vec2<int>{1920, 1200}, vec2<int>{3840, 2160}}) {
    tfx::render::software_renderer renderer{tables};
    renderer.output.resize(size);
    renderer.clipping = tfx::render::raster_clip::viewport({0, 0}, {size.x - 1, size.y - 1});
    tfx::render::view_settings settings{.resolution{vec2<int>{size}}};
    auto const view{tfx::render::scene_camera(tfx::render::inspection_camera({500000, -1000, 500000}, 0, 0), settings)};
    for(auto const depth : {30., 100., 700., 1500., 17000.}) {
      tfx::render::pixel_buffer reference;
      unsigned int reference_count{0};
      for(auto const lod : {1., .1, 0.}) {
        tfx::world::scene scene{environment, assets};
        scene.set_visual_lod_scale(lod);
        renderer.output.pixels.fill(99);
        scene.queue_model("smokecld", {500000, -1000, 500000 + depth});
        scene.draw(renderer, view, 1);
        require(scene.warnings.empty(), "smoke scene produced warnings");
        require(scene.primitives_drawn > 0, "smoke scene did not draw");
        if(lod == 1) {
          reference = renderer.output.pixels;
          reference_count = scene.primitives_drawn;
        } else {
          require(reference == renderer.output.pixels && reference_count == scene.primitives_drawn, "mesh LOD scale changed smoke density");
        }
      }
    }
    tfx::models::primitive pixel{
      .kind{tfx::models::primitive_kind::point},
      .vertices{},
      .colour{7},
      .pixel_size{1},
      .attachment_slot{}
    };
    std::array<tfx::models::model_vertex, 1> vertex{{{
      .position{0, 0, 100},
      .uv{0, 0}
    }}};
    tfx::models::primitive const tracer{
      .kind{tfx::models::primitive_kind::line}, .vertices{}, .colour{16}, .attachment_slot{},
    };
    std::array<tfx::models::model_vertex, 2> const segment{{
      {.position{-160, 0, 900}, .uv{0, 0}}, {.position{160, 0, 900}, .uv{0, 0}},
    }};
    for(bool luminous : {false, true}) {
      renderer.output.pixels.fill(99);
      renderer.primitive(tracer, segment, view, {}, nullptr, {}, luminous);
      int thickness{0};
      for(int y{0}; y < size.y; ++y) thickness += renderer.output.pixels[y * size.x + size.x / 2] == 16;
      if(!luminous || size.x == 320) require(thickness == 1, "ordinary or native line width changed");
      else require(thickness >= (size.y >= 2160 ? 5 : 2), "high-resolution tracer is a hairline");
    }
    renderer.output.pixels.fill(99);
    renderer.primitive(pixel, vertex, view, {});
    auto const area{std::ranges::count(renderer.output.pixels, 7)};
    if(size.x > 320) {
      int const extent{static_cast<int>(std::ceil(view.focal_distance / 256.0))};
      require(area > 0 && area <= extent * extent, "point light too large");
      if(extent >= 3) require(area < extent * extent, "light is still a square");
    } else {
      require(area == 1, "original single pixel changed");
    }
    pixel.pixel_size = 2;
    renderer.output.pixels.fill(99);
    renderer.primitive(pixel, vertex, view, {});
    auto const double_area{std::ranges::count(renderer.output.pixels, 7)};
    require(double_area > area, "two-pixel light lost its relative size");
    pixel.point_role = tfx::models::point_role::object;
    renderer.output.pixels.fill(99);
    renderer.primitive(pixel, vertex, view, {});
    auto const object_area{std::ranges::count(renderer.output.pixels, 7)};
    require(object_area >= (size.y >= 1080 ? 4 : 1) && object_area <= (size.y >= 2160 ? 9 : 4), "scenery point minimum does not follow resolution");
    pixel.point_role = tfx::models::point_role::light;
    if(size.x > 320) {
      auto distant{view};
      distant.far_distance = std::numeric_limits<double>::infinity();
      std::array<long, 2> near_area{};
      std::array<long, 2> far_area{};
      for(unsigned size_index{0}; size_index < 2; ++size_index) {
        pixel.pixel_size = size_index + 1;
        long previous{std::numeric_limits<long>::max()};
        for(double range : {100., 800., 2000., 8000., 32000., 100000.}) {
          vertex[0].position = {0, 0, range};
          renderer.output.pixels.fill(99);
          renderer.primitive(pixel, vertex, distant, {});
          long const count{std::ranges::count(renderer.output.pixels, 7)};
          require(count > 0 && count <= previous, "lights grew with distance or disappeared");
          previous = count;
          if(range == 100) near_area[size_index] = count;
          if(range == 100000) far_area[size_index] = count;
        }
        require(far_area[size_index] < near_area[size_index], "very distant light retained its near-field size");
      }
      require(far_area[0] >= (size.y >= 2160 ? 21 : 4), "remote lights collapsed to pinpricks");
      require(far_area[1] <= (size.y >= 2160 ? 52 : 21), "remote lights are too large");
      if(size.y >= 1080) require(far_area[1] > far_area[0], "remote lamps lost their authored size difference");
      vertex[0].position = {0, 0, 100};
      pixel.pixel_size = 2;
      // Distant scenery dots keep the same size through a wide-angle lens.
      pixel.point_role = tfx::models::point_role::object;
      auto wide_object{view};
      wide_object.focal_distance /= 2;
      renderer.output.pixels.fill(99);
      renderer.primitive(pixel, vertex, wide_object, {});
      require(std::ranges::count(renderer.output.pixels, 7) == object_area, "wide FOV changed the scenery visibility floor");
      pixel.point_role = tfx::models::point_role::light;
      // An object's queue position must not decide whether a light is hidden.
      tfx::models::primitive wall{
        .kind{tfx::models::primitive_kind::polygon},
        .vertices{},
        .colour{5},
        .attachment_slot{}
      };
      for(double depth : {50., 100., 200.}) {
        for(bool point_first : {false, true}) {
          std::array<tfx::models::model_vertex, 4> face{{
            {
              .position{-40, -40, depth},
              .uv{0, 0}
            }, {
              .position{40, -40, depth},
              .uv{0, 0}
            },
            {
              .position{40, 40, depth},
              .uv{0, 0}
            }, {
              .position{-40, 40, depth},
              .uv{0, 0}
            },
          }};
          renderer.output.pixels.fill(99);
          renderer.begin_points();
          if(point_first) renderer.primitive(pixel, vertex, view, {});
          renderer.primitive(wall, face, view, {});
          if(!point_first) renderer.primitive(pixel, vertex, view, {});
          renderer.finish_points();
          require((std::ranges::count(renderer.output.pixels, 7) > 0) == (depth >= 100), "point visibility followed painter order instead of actual depth");
        }
      }
      // Texture transparency follows the lighting lookup, including a
      // nonzero source texel mapped to transparent and zero mapped opaque.
      std::array<tfx::models::model_vertex, 4> const occluder{{
        {
          .position{-40, -40, 50},
          .uv{0, 0}
        }, {
          .position{40, -40, 50},
          .uv{0, 0}
        },
        {
          .position{40, 40, 50},
          .uv{0, 0}
        }, {
          .position{-40, 40, 50},
          .uv{0, 0}
        },
      }};
      tfx::render::point_visibility visibility;
      std::vector<uint8_t> texels(256 * 192, 9);
      tfx::render::colour_map remap{};
      for(bool opaque : {false, true}) {
        remap[9] = opaque ? 5 : 0;
        visibility.begin(size);
        visibility.add(occluder, view, -1, texels, &remap);
        require(visibility.visible(view.projection_origin, 100) != opaque, "texture remap transparency lost during point occlusion");
      }
      std::ranges::fill(texels, 0);
      remap[0] = 5;
      visibility.begin(size);
      visibility.add(occluder, view, -1, texels, &remap);
      require(visibility.visible(view.projection_origin, 100), "distance shading made a transparent texel occlude a point");
      visibility.begin(size);
      visibility.add(occluder, view, 0, {}, nullptr);
      for(int dx : {0, 1}) {
        vec2d const ray{view.projection_origin + vec2d{static_cast<double>(dx), 0}};
        bool const gap{((static_cast<int>(ray.x) + static_cast<int>(ray.y)) & 1) == 0};
        require(visibility.visible(ray, 100) == gap, "stipple gaps incorrectly occlude point sprites");
      }
      auto wide{view};
      wide.focal_distance /= 2;
      renderer.output.pixels.fill(99);
      renderer.primitive(pixel, vertex, wide, {});
      require(std::ranges::count(renderer.output.pixels, 7) < double_area, "wider FOV did not reduce light's apparent size");
    }

  }
  // Test the painted silhouette across the transition, including edge-on wings.
  for(auto const &name : {"efa", "f_117a", "f_22", "mig_21", "mig_29", "f_16"}) {
    for(double lod : {0., .1, 1.}) {
      tfx::render::software_renderer renderer{tables};
      renderer.output.resize({3840, 2160});
      renderer.clipping = tfx::render::raster_clip::pixels({0, 0}, {3839, 2159});
      tfx::render::view_settings settings{
        .resolution{3840, 2160},
        .draw_distance{0}
      };
      // Sample only the airframe, high above the range for ground shadows.
      vec3d const eye{500000, -2500, 500000};
      auto const view{tfx::render::scene_camera(tfx::render::inspection_camera(eye, 0, 0), settings)};
      tfx::world::scene scene{environment, assets};
      scene.set_visual_lod_scale(lod);
      auto const actor{scene.create_actor(name, eye, {0, 0, 0}, true)};
      for(double distance : {150., 500., 900., 1150., 1500., 3000., 4000., 5000., 6000., 8000., 16000., 32000.}) {
        for(auto const &angles : {vec3<tfx::math::angle>{0, 0, 0}, vec3<tfx::math::angle>{0, 16384, 0}, vec3<tfx::math::angle>{0, 32768, 0}, vec3<tfx::math::angle>{8192, 8192, 8192}}) {
          scene.place_actor(actor, eye + vec3d{0, 0, distance}, angles);
          renderer.output.pixels.fill(255);
          scene.draw(renderer, view, 1);
          auto const span{ink_extent(renderer.output, view.projection_origin, 120)};
          int const longest{std::max(span.x, span.y)};
          if(longest < 4) std::cerr << name << " LOD " << lod << " at " << distance << " heading " << angles.y << ": " << span.x << "x" << span.y << '\n';
          require(longest >= 4, "small 4K aircraft disappeared between scanlines");
          if(distance <= 1500) require(longest > 5, "nearby 4K aircraft lost its model");
          if(distance == 32000) require(span == vec2<int>{5, 5}, "distant aircraft grew beyond its marker");
          if(std::string_view{name} == "f_117a" && distance == 5000 && angles == vec3<tfx::math::angle>{0, 0, 0}) {
            require(span.x > 5 && span.y < span.x, "F-117 distance table hid a resolvable airframe");
          }
          require(scene.warnings.empty(), "aircraft sizing produced scene warnings");
        }
      }
    }
  }
  // Full SSD animation, not just the initial bare smoke shape.
  std::vector<uint64_t> reference_frames;
  for(double lod : {1., .1, 0.}) {
    tfx::world::scene scene{environment, assets};
    scene.set_visual_lod_scale(lod);
    auto const smoke{scene.create_actor("smokecld", {500000, -1000, 500700}, {0, 0, 0})};
    tfx::render::software_renderer renderer{tables};
    renderer.output.resize({1280, 800});
    renderer.clipping = tfx::render::raster_clip::pixels({0, 0}, {1279, 799});
    auto const view{tfx::render::scene_camera(tfx::render::inspection_camera({500000, -1000, 500000}, 0, 0), {})};
    for(unsigned frame{0}; frame < 20; ++frame) {
      scene.advance(8);
      renderer.output.pixels.fill(99);
      scene.draw(renderer, view, 1);
      uint64_t hash{14695981039346656037ull};
      for(auto c : renderer.output.pixels) hash = (hash ^ c) * 1099511628211ull;
      hash = (hash ^ scene.actor_destroyed(smoke)) * 1099511628211ull;
      if(lod == 1) {
        reference_frames.push_back(hash);
      } else {
        require(hash == reference_frames[frame], "LOD changed animated smoke lifetime or appearance");
      }
    }
  }
  // The same continuous path divided into fast, slow and irregular updates
  // must yield precisely the same sample positions, including fractional Q8.
  std::vector<vec3<int32_t>> reference_samples;
  for(int step : {1, 3, 8, 19, 41, 200}) {
    tfx::world::trail_sampler sampler;
    std::vector<vec3<int32_t>> samples;
    auto const at{[](int t){return vec3<int32_t>{16000000 + t * 257, -256000 + t * 19, 8000000 + t * 385};}};
    for(int t{0}; t < 200; t += step) sampler.advance(at(t), at(std::min(200, t + step)), [&](auto const &p){samples.emplace_back(p);});
    if(step == 1) {
      reference_samples = samples;
    } else {
      require(samples == reference_samples, "smoke spacing depends on frame duration");
    }
    require(samples.size() > 30, "trail sampler emitted too few puffs");
  }
  auto narrow{tfx::render::scene_camera(tfx::render::inspection_camera({0, 0, 0}, 0, 0), {})};
  auto wide{narrow};
  wide.focal_distance /= 2;
  require(!narrow.sphere_visible({90, 0, 100}, 1) && wide.sphere_visible({90, 0, 100}, 1), "smoke visibility ignores camera FOV");
  std::cout << "Smoke spacing is independent of update divisions; animated appearance and lifetime are independent of LOD; lights are smaller discs with correct depth visibility; distant aircraft and shadows respect the configured dot cap; lights shrink with distance\n";

} catch(std::exception const &error) {
  std::cerr << error.what() << '\n';
  return EXIT_FAILURE;
}
