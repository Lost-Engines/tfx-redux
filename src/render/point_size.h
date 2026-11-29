#pragma once

#include <algorithm>
#include <cmath>
#include "models/shape.h"
#include "render/framebuffer.h"

namespace tfx::render {

// One pixel at small resolutions, two across at 1080p, three at 2160p.
// Use the shorter framebuffer side so a very wide window does not inflate dots.
inline double object_point_diameter(vec2<int> const &size) {
  return std::max(1.0, std::min(size.x, size.y) / 720.0);
}
inline double light_diameter(unsigned int const pixels, vec2<int> const &size, double const focal_distance, double const distance) {
  // Give the two authored light sizes distinct apparent diameters even on the horizon.
  double const display_scale{std::min(size.x / double{screen_width}, size.y / double{screen_height})};
  double const far_diameter{std::max(1.0, display_scale * (pixels == 1 ? .5 : .75))};
  double const near_diameter{std::max(far_diameter, pixels * focal_distance / 384.0)};
  double constexpr glow_distance{800};                                         // World units, approximately two kilometres.
  return std::lerp(far_diameter, near_diameter, glow_distance / std::hypot(glow_distance, distance));
}
inline double point_diameter(models::primitive const &point, vec2<int> const &size,
                             double focal_distance, double distance) {
  if(point.point_role == models::point_role::object) return object_point_diameter(size);
  if(point.point_role == models::point_role::particle) return point.pixel_size * std::max(1.0, focal_distance / 512.0);
  return light_diameter(point.pixel_size, size, focal_distance, distance);
}

} // namespace tfx::render
