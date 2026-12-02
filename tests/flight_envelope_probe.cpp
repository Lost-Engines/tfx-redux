#include <cmath>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <stdexcept>
#include "flight/aerodynamic_airframes.h"
#include "resources/binary.h"

namespace {

// Find the zero of an increasing function with a root inside the bracket.
template<typename Function>
auto balance(double low, double high, Function residual)->double {
  if(!(residual(low) <= 0 && residual(high) >= 0)) throw std::runtime_error{"unable to bracket level flight"};
  for(unsigned int pass{0}; pass != 40; ++pass) {
    double const mid{std::midpoint(low, high)};
    if(residual(mid) < 0) low = mid;
    else high = mid;
  }
  return std::midpoint(low, high);
}

// Straight, level flight on half internal fuel with clean wings and neutral nozzles.
auto excess_dry_thrust(tfx::flight::aerodynamic_airframe const &frame, double const altitude_km, double const mach)->double {
  auto const &wing{frame.surfaces};
  auto const &engine{frame.powerplant};
  auto const air{sample_atmosphere(altitude_km, -1000 * altitude_km, {}, frame.atmosphere)};
  double const speed{mach * air.sound_metres_per_second};
  auto const c{update_aerodynamic_coefficients(engine.aircraft, mach, frame.initial_coefficients())};
  tfx::flight::aerodynamic_surface_context context{
    .aircraft{engine.aircraft}, .coefficients{c}, .metres_per_second{speed},
    .density{air.density}, .dynamic_pressure{.5 * air.density * speed * speed},
  };
  tfx::flight::aerodynamic_surface_state forces;
  double const weight{9.81 * (frame.empty_mass_kg + .5 * frame.stores_and_mounts.stores.fuel_capacity)};
  double required_thrust{};
  auto const vertical_force{[&](double alpha){
    context.angle_of_attack = alpha;
    context.elevator = -(c.pitch_stability * alpha + wing.zero_pitch_moment) / (c.elevator_moment * wing.maximum_elevator_angle);
    update_aerodynamic_surfaces(forces, wing, context);
    required_thrust = forces.drag / std::cos(alpha);
    return forces.lift + required_thrust * std::sin(alpha) - weight;
  }};
  double const alpha{balance(-.15, .45, vertical_force)};
  if(std::abs(vertical_force(alpha)) > .001 || std::abs(forces.pitch_moment) > .001 || std::abs(context.elevator) > 1 || forces.stalled)
    throw std::runtime_error{"level flight requires unavailable trim"};
  return available_airspeed_thrust(engine, mach, altitude_km).dry - required_thrust;
}

} // anonymous namespace

auto main(int const argc, char **argv)->int try {
  if(argc != 2) throw std::runtime_error{"usage: flight_envelope_probe /path/to/TFX.DAT"};
  auto const frames{tfx::flight::load_aerodynamic_airframes(tfx::resources::read_file(argv[1]))};
  auto const &nighthawk{frames.at(1)};
  auto const &raptor{frames.at(2)};
  std::cout << "Altitude (km)   F-22 Mach   F-117 Mach\n" << std::fixed << std::setprecision(3);
  for(double const km : {0., 6., 10., 12.}) {
    auto const level_mach{[&](auto const &frame){
      return balance(.75, 2., [&](double mach){return -excess_dry_thrust(frame, km, mach);});
    }};
    double const f22{level_mach(raptor)}, f117{level_mach(nighthawk)};
    std::cout << std::setw(13) << km << std::setw(12) << f22 << std::setw(13) << f117 << '\n';
    if(km == 10 && (f117 < .84 || f117 > .86 || f22 < 1.58 || f22 > 1.62))
      throw std::runtime_error{"clean level speeds fall outside the handbook targets"};
  }
  for(unsigned int n{90}; n <= 158; ++n) {
    if(excess_dry_thrust(raptor, 10., n / 100.) <= 0) throw std::runtime_error{"an intermediate speed prevents dry supercruise"};
  }
  for(unsigned int n{0}; n <= 200; ++n) {
    if(excess_dry_thrust(nighthawk, n / 10., 1.) >= 0) throw std::runtime_error{"Nighthawk sustains sonic level flight"};
  }
} catch(std::exception const &error) {
  std::cerr << error.what() << '\n';
  return EXIT_FAILURE;
}
