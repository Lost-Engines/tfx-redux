#pragma once

#include <algorithm>
#include <cmath>
#include "models/shape.h"
#include "render/camera.h"

namespace tfx::render {

inline double vga_pixel_scale(vec2<int> const &size) {
  return std::min(size.x / static_cast<double>(screen_width), size.y / static_cast<double>(screen_height));
}

// One pixel at small resolutions, two across at 1080p, three at 2160p.
// Use the shorter framebuffer side so a very wide window does not inflate dots.
inline double object_point_diameter(vec2<int> const &size) {
  return std::max(1.0, std::min(size.x, size.y) / 720.0);
}
inline int aircraft_point_diameter(vec2<int> const &size, unsigned int const pixels, unsigned int const maximum) {
  double const scale{std::max(1.0, vga_pixel_scale(size))};
  double const diameter{std::min<double>(maximum, std::max(pixels * scale, 1.5 * scale - .5))};
  return static_cast<int>(std::lround(diameter));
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
                             camera const &view, double distance) {
  if(point.point_role == models::point_role::object) return object_point_diameter(size);
  if(point.point_role == models::point_role::aircraft) return aircraft_point_diameter(size, point.pixel_size, view.max_aircraft_dot_size);
  if(point.point_role == models::point_role::particle) return point.pixel_size * std::max({1.0, vga_pixel_scale(size), view.focal_distance / 512.0});
  return light_diameter(point.pixel_size, size, view.focal_distance, distance);
}

} // namespace tfx::render
