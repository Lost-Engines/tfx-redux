#include "hud_glass.h"
#include <algorithm>
#include "render/integer_polygon.h"
#include "render/view_settings.h"

namespace tfx::cockpit {

void draw_hud_glass(render::framebuffer &target, vec2<int16_t> const &offset,
  render::framebuffer *const coverage) {
  std::array<vec2<int16_t>, 6> vertices{{{86, 8}, {93, 0}, {228, 0}, {235, 8}, {235, 97}, {86, 97}}};
  for(auto &vertex : vertices) {
    vertex.x = math::signed_word(static_cast<uint16_t>(vertex.x + offset.x));
    vertex.y = math::signed_word(static_cast<uint16_t>(vertex.y + offset.y));
  }
  auto spans{render::integer_polygon_spans(vertices, {0, 0}, {319, 199}, render::polygon_facing::unchecked)};
  // Native 0xb9e50 steps the clipped chamfers with an integer slope.
  if(!spans.empty() && spans.front().row < 8 + offset.y) {
    auto const first{spans.front()};
    int const last_row{std::min(8 + offset.y, static_cast<int>(spans.back().row))};
    auto const &last{spans[static_cast<unsigned int>(last_row - first.row)]};
    int const height{last_row - first.row};
    int const left_step{height ? (last.left - first.left) / height : 0};
    int const right_step{height ? (last.right - first.right) / height : 0};
    for(auto &span : spans) {
      if(span.row >= 8 + offset.y) break;
      int const row{span.row - first.row};
      span.left = static_cast<int16_t>(first.left + row * left_step);
      span.right = static_cast<int16_t>(first.right + row * right_step);
    }
  }
  render::interface_raster const mapping{target.size};
  for(auto const &span : spans) {
    if(span.left > span.right) continue;
    int const first{mapping.columns[span.left]};
    int const last{mapping.columns[span.right + 1]};
    for(int y{mapping.rows[span.row]}; y < mapping.rows[span.row + 1]; ++y) {
      auto const at{static_cast<size_t>(y * target.size.x + first)};
      for(int x{0}; x < last - first; ++x) {
        auto &pixel{target.pixels[at + static_cast<size_t>(x)]};
        pixel = static_cast<uint8_t>((pixel & 15u) | 128u);
      }
      if(coverage) std::fill_n(coverage->pixels.data() + at, last - first, uint8_t{255});
    }
  }
}

} // namespace tfx::cockpit
