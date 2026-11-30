#pragma once

#include <algorithm>
#include <cmath>
#include "models/shape.h"
#include "render/framebuffer.h"

namespace tfx::render {

inline double vga_pixel_scale(vec2<int> const &size) {
  return std::min(size.x / static_cast<double>(screen_width), size.y / static_cast<double>(screen_height));
}

// One pixel at small resolutions, two across at 1080p, three at 2160p.
// Use the shorter framebuffer side so a very wide window does not inflate dots.
inline double object_point_diameter(vec2<int> const &size) {
  return std::max(1.0, std::min(size.x, size.y) / 720.0);
}
inline double aircraft_point_diameter(vec2<int> const &size, unsigned int const pixels = 1) {
  // The tail-on MiG in the valley intercept covers one or two VGA pixels.
  // Give its round contact a comparable footprint, even through a wide lens.
  double const scale{std::max(1.0, vga_pixel_scale(size))};
  return std::max(pixels * scale, 1.5 * scale - .5);
}
inline double light_diameter(unsigned int const pixels, vec2<int> const &size, double const focal_distance, double const distance) {
  // Give the two authored light sizes distinct apparent diameters even on the horizon.
  double const display_scale{vga_pixel_scale(size)};
  double const far_diameter{std::max(1.0, display_scale * (pixels == 1 ? .5 : .75))};
  double const near_diameter{std::max(far_diameter, pixels * focal_distance / 384.0)};
  double constexpr glow_distance{800};                                         // World units, approximately two kilometres.
  return std::lerp(far_diameter, near_diameter, glow_distance / std::hypot(glow_distance, distance));
}
inline double point_diameter(models::primitive const &point, vec2<int> const &size,
                             double focal_distance, double distance) {
  if(point.point_role == models::point_role::object) return object_point_diameter(size);
  if(point.point_role == models::point_role::aircraft) return aircraft_point_diameter(size, point.pixel_size);
  if(point.point_role == models::point_role::particle) return point.pixel_size * std::max({1.0, vga_pixel_scale(size), focal_distance / 512.0});
  return light_diameter(point.pixel_size, size, focal_distance, distance);
}

} // namespace tfx::render
