#include <cmath>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include "cockpit/hud_glass.h"
#include "render/view_settings.h"

int main() try {
  for(auto const &offset : {vec2<int16_t>{0, 0}, vec2<int16_t>{-4, 28}}) {
    tfx::render::framebuffer native;
    native.pixels.fill(99);
    tfx::cockpit::draw_hud_glass(native, offset);
    for(auto const &size : {vec2<int>{320, 200}, vec2<int>{997, 603}, vec2<int>{3840, 2160}}) {
      tfx::render::framebuffer image;
      image.resize(size);
      image.pixels.fill(99);
      image.track_writes();
      for(size_t i{0}; i < image.coverage.size(); i += 997) image.coverage[i] = 255;
      auto const coverage{image.coverage};
      tfx::cockpit::draw_hud_glass(image, offset);
      if(image.coverage != coverage) throw std::runtime_error{"glass filter made interface pixels opaque"};
      tfx::render::interface_layout const layout{size};
      for(int y{0}; y < size.y; ++y) {
        for(int x{0}; x < size.x; ++x) {
          int const sx{static_cast<int>(std::floor((x - layout.offset.x) / layout.scale))};
          int const sy{static_cast<int>(std::floor((y - layout.offset.y) / layout.scale))};
          uint8_t const expected{sx >= 0 && sx < 320 && sy >= 0 && sy < 200 ? native.pixels[static_cast<size_t>(sy * 320 + sx)] : uint8_t{99}};
          if(image.pixels[static_cast<size_t>(y * size.x + x)] != expected) throw std::runtime_error{"scaled glass moved relative to cockpit artwork"};
        }
      }
    }
  }
  return EXIT_SUCCESS;
} catch(std::exception const &error) {
  std::cerr << "ERROR: " << error.what() << '\n';
  return EXIT_FAILURE;
}
