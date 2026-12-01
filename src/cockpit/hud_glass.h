#pragma once

#include "render/framebuffer.h"

namespace tfx::cockpit {

inline void tint_hud_pixels(std::span<uint8_t> pixels) {
  for(auto &pixel : pixels) pixel = static_cast<uint8_t>((pixel & 15u) | 128u);
}

// Native 0x825b4 filters the world through the fixed forward HUD glass before
// painting symbology and cockpit artwork, including when the HUD has failed.
void draw_hud_glass(render::framebuffer &target, vec2<int16_t> const &offset,
  render::framebuffer *coverage = nullptr);

} // namespace tfx::cockpit
