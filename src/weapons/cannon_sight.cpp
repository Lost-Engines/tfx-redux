#include "cannon_sight.h"
#include <algorithm>
#include <bit>

namespace tfx::weapons {
namespace {

int32_t subtract(int32_t const a, int32_t const b) {
  return std::bit_cast<int32_t>(static_cast<uint32_t>(a) - static_cast<uint32_t>(b));
}
int16_t word(int32_t const value) {
  return math::signed_word(static_cast<uint16_t>(value));
}
vec3<int16_t> normalise(vec3<int16_t> const &vector) {
  int const length{std::max(1, static_cast<int>(math::distance_word(vector)))};
  return {word(vector.x * 32767 / length), word(vector.y * 32767 / length), word(vector.z * 32767 / length)};
}
vec3<int16_t> normal_cross(vec3<int16_t> const &a, vec3<int16_t> const &b) {
  // Native 0xcd5f8 divides each cross component before finding its length.
  vec3<int32_t> const crossed{
    (a.y * b.z - a.z * b.y) / 32767,
    (a.z * b.x - a.x * b.z) / 32767,
    (a.x * b.y - a.y * b.x) / 32767,
  };
  int const length{std::max(1, static_cast<int>(math::distance_word(vec3<int16_t>{crossed})))};
  return {
    static_cast<int16_t>(std::clamp(crossed.x * 32767 / length, -32767, 32767)),
    static_cast<int16_t>(std::clamp(crossed.y * 32767 / length, -32767, 32767)),
    static_cast<int16_t>(std::clamp(crossed.z * 32767 / length, -32767, 32767)),
  };
}
vec3<int16_t> scale(vec3<int16_t> const &axis, int16_t const amount) {
  return {word(axis.x * amount / 32767), word(axis.y * amount / 32767), word(axis.z * amount / 32767)};
}
vec3<int16_t> project(vec3<int16_t> const &vector, vec3<int16_t> const &axis) {
  uint32_t dot{0};
  for(unsigned int i{0}; i != 3; ++i) dot += static_cast<uint32_t>(vector[i]) * static_cast<uint32_t>(axis[i]);
  return scale(axis, word(std::bit_cast<int32_t>(dot) / 32767));
}

} // anonymous namespace

std::optional<cannon_sight_solution> solve_cannon_sight(vec3<int32_t> const &player,
  vec3<int32_t> const &forward, vec3<int32_t> const &target_q8,
  vec3<math::angle> const &target_angles, int32_t const speed, vec2<int32_t> const &height_bounds) {
  vec3<int32_t> const target{target_q8.x >> 8, target_q8.y >> 8, target_q8.z >> 8};
  auto const magnitude{[](int32_t const value){return value < 0 ? subtract(0, value) : value;}};
  int32_t const horizontal{std::max(magnitude(subtract(player.x, target.x)), magnitude(subtract(player.z, target.z)))};
  if(word(magnitude(horizontal / 660)) > 12) return {};

  auto moved{vec3<int32_t>{target}};
  math::advance_position(moved, target_angles, 10000, height_bounds.x, height_bounds.y);
  auto const along{normalise(vec3<int16_t>{forward})};
  auto const motion{normalise({word(subtract(moved.x, target.x)), word(subtract(moved.y, target.y)), word(subtract(moved.z, target.z))})};
  auto const across{normal_cross(along, motion)};
  vec3<int16_t> const delta{word(subtract(target.x, player.x)), word(subtract(target.y, player.y)), word(subtract(target.z, player.z))};
  auto const outside{project(delta, across)};
  vec3<int16_t> const plane{word(delta.x - outside.x), word(delta.y - outside.y), word(delta.z - outside.z)};
  int16_t const range{math::distance_word(project(plane, along))};
  int32_t const divisor{std::bit_cast<int32_t>(static_cast<uint32_t>(speed) + 300u)};
  if(!divisor) return {};
  int16_t const time{word((static_cast<int32_t>(range) * 4096) / divisor)};
  auto const lead{scale(motion, word(-static_cast<int32_t>(time)))};
  return cannon_sight_solution{
    .range{range},
    .time{time},
    .correction{static_cast<int16_t>(lead.x >> 4), static_cast<int16_t>(lead.y >> 4), static_cast<int16_t>(lead.z >> 4)},
  };
}

} // namespace tfx::weapons
