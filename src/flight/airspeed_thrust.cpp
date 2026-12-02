#include "flight/aerodynamic_powerplant.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace tfx::flight {
namespace {

// NASA TP-1538, table VI(b), with the static row from NASA's F16_prop.dml.
// Rows are Mach 0..1 in steps of .2. Columns are 0..50,000 ft in steps of
// 10,000 ft. Ratios to each table's sea-level static value cancel the lbf units.
using thrust_table = std::array<std::array<double, 6>, 6>;
constexpr thrust_table dry{{
  {12680, 9150, 6200, 3950, 2450, 1400},
  {12680, 9150, 6313, 4040, 2470, 1400},
  {12610, 9312, 6610, 4290, 2600, 1560},
  {12640, 9839, 7090, 4660, 2840, 1660},
  {12390, 10176, 7750, 5320, 3250, 1930},
  {11680, 9848, 8050, 6100, 3800, 2310},
}};
constexpr thrust_table full_reheat{{
  {20000, 15000, 10800, 7000, 4000, 2500},
  {21420, 15700, 11225, 7323, 4435, 2600},
  {22700, 16860, 12250, 8154, 5000, 2835},
  {24240, 18910, 13760, 9285, 5700, 3215},
  {26070, 21075, 15975, 11115, 6860, 3950},
  {28886, 23319, 18300, 13484, 8642, 5057},
}};

} // anonymous namespace

thrust_ratings available_airspeed_thrust(aerodynamic_powerplant_parameters const &engine, double mach, double altitude_km) {
  constexpr double altitude_step_km{3.048};
  constexpr double top_km{5 * altitude_step_km};
  if(!std::isfinite(mach) || !std::isfinite(altitude_km) || altitude_km >= engine.ceiling_km) return {};
  auto const speed{std::clamp(mach, 0., 1.) * 5};
  auto const height{std::clamp(altitude_km / altitude_step_km, 0., 5.)};
  auto const row{std::min(static_cast<unsigned int>(speed), 4u)};
  auto const column{std::min(static_cast<unsigned int>(height), 4u)};
  double const ceiling_fraction{altitude_km > top_km ? (engine.ceiling_km - altitude_km) / (engine.ceiling_km - top_km) : 1.};
  auto const fraction = [&](thrust_table const &table) {
    auto const at_height = [&](auto const &samples) {
      return std::lerp(samples[column], samples[column + 1], height - column);
    };
    return std::lerp(at_height(table[row]), at_height(table[row + 1]), speed - row) / table.front().front() * ceiling_fraction;
  };
  double dry_newtons{engine.dry_thrust * fraction(dry)};
  if(engine.aircraft == player_aircraft::raptor && mach > 1.) {
    // The F-16 table ends at Mach 1. Calibrate the Raptor's dry extension
    // against the manual's Mach 1.58 level supercruise in the TFX airframe.
    constexpr double supercruise_mach{1.58}, supercruise_factor{1.72};
    double const progress{std::min((mach - 1.) / (supercruise_mach - 1.), 1.)};
    dry_newtons *= std::lerp(1., supercruise_factor, progress);
  }
  double const maximum{engine.afterburner_stages ? (engine.dry_thrust + engine.afterburner_thrust) * fraction(full_reheat) : dry_newtons};
  return {.dry{dry_newtons}, .maximum{maximum}};
}

} // namespace tfx::flight
