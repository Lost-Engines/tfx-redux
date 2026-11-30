#include "flight/fuel.h"
#include <algorithm>
#include <array>
#include <span>
#include <utility>
#include "flight/basic_parameters.h"

namespace tfx::flight {
namespace {

struct fuel_point {
  double power; // Idle = 0, maximum dry = 1, full afterburner = 2.
  double kg_per_hour;
};

constexpr double both_engines_lb_to_kg{2 * 0.45359237};
// EUROJET's mid-range dry and reheat ratings. Idle retains the TFX estimate.
constexpr fuel_point ej200[]{{0, 1260}, {1, 9504}, {2, 31104}};
// USAF F404 proxy measurements. Map measured thrust above idle to the game's
// dry range, which starts at zero simulated thrust at the idle stop.
constexpr fuel_point f404[]{
  {0, 685 * both_engines_lb_to_kg},
  {(4057.0 - 632) / (9608 - 632), 3111 * both_engines_lb_to_kg},
  {(8305.0 - 632) / (9608 - 632), 6464 * both_engines_lb_to_kg},
  {1, 7739 * both_engines_lb_to_kg},
};
// Nellis F119 static engine-test fuel-flow limits.
constexpr fuel_point f119[]{
  {0, 1377 * both_engines_lb_to_kg},
  {1, 18612 * both_engines_lb_to_kg},
  {2, 50170 * both_engines_lb_to_kg},
};
constexpr std::array<std::span<fuel_point const>, 3> curves{ej200, f404, f119};

} // anonymous namespace

double fuel_flow_kg_per_second(player_aircraft const aircraft, float const throttle, unsigned int const afterburner,
    double const engine_availability, double const altitude_km) {
  auto const curve{curves.at(std::to_underlying(aircraft) - 1)};
  constexpr double idle_throttle{0.6f};
  double power{std::clamp((throttle - idle_throttle) / (1 - idle_throttle), 0.0, 1.0)};
  auto const stages{basic_parameters(aircraft).afterburner_stages};
  if(afterburner && stages) power = 1.0 + static_cast<double>(std::min<unsigned int>(afterburner, stages)) / stages;
  auto upper{curve.begin() + 1};
  while(upper->power < power) ++upper;
  auto const &lower{*(upper - 1)};
  double const fraction{(power - lower.power) / (upper->power - lower.power)};
  double const rated{lower.kg_per_hour + fraction * (upper->kg_per_hour - lower.kg_per_hour)};
  // Keep TFX's thrust lapse for power above idle. Lit engines still consume
  // their idle flow when the game's available thrust reaches zero.
  constexpr double fuel_ceiling_km{20.3};
  double const height{std::clamp(altitude_km / fuel_ceiling_km, 0.0, 1.0)};
  double const idle{curve.front().kg_per_hour};
  return (idle + (rated - idle) * (1 - height * height)) * std::clamp(engine_availability, 0.0, 1.0) / 3600.0;
}

} // namespace tfx::flight
