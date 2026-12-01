#pragma once

#include <numbers>
#include <string_view>
#include "render/continuous_pose.h"

namespace tfx::cockpit {

enum class cockpit_artwork : unsigned int {
  forward = 19,
  rear = 20
};

constexpr bool is_rear_cockpit(std::string_view const model) {
  return model == "back_efa" || model == "back_f17" || model == "back_f22"
      || model == "bf_efa" || model == "bf_f22";
}

// The shared canopy and instrument-panel vertices put the rear artwork at
// this offset and pitch in the forward cockpit's frame (400 units per world unit).
inline constexpr vec3d rear_cockpit_offset{0, 18. / 400, 5. / 400};
inline mat3d const &rear_cockpit_rotation() {
  static auto const rotation{render::continuous_rotation(vec3d{.75 * std::numbers::pi / 180, 0, 0})};
  return rotation;
}

} // namespace tfx::cockpit
