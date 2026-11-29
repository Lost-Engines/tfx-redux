#pragma once

#include <optional>
#include "math/native.h"

namespace tfx::weapons {

struct cannon_sight_solution {
  int16_t range;
  int16_t time;
  vec3<int16_t> correction;
};

// Native 0xa6f64/0xa7130: target-motion plane, cannon flight time and the
// world-integer correction applied to the temporary cannon's endpoint.
std::optional<cannon_sight_solution> solve_cannon_sight(vec3<int32_t> const &player,
  vec3<int32_t> const &forward, vec3<int32_t> const &target_q8,
  vec3<math::angle> const &target_angles, int32_t speed, vec2<int32_t> const &height_bounds);

} // namespace tfx::weapons
