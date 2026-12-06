#pragma once

#include "math/native.h"

namespace tfx::actors {

struct contact_region {
  vec3<int32_t> centre;
  vec3<int32_t> extent;
  bool contains(vec3<int32_t> const &position) const;
};
contact_region nearby_surface_region(vec3<int32_t> const &previous, vec3<int32_t> const &current);

enum class aircraft_contact {
  none,
  active,
  wreck
};
aircraft_contact projectile_contact(bool enemy_pool, uint16_t flags, bool model_destroyed, int64_t horizontal_distance_q8, int32_t enemy_radius_q8);

} // namespace tfx::actors
