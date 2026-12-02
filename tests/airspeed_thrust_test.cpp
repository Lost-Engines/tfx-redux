#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <numeric>
#include <stdexcept>
#include "flight/aerodynamic_step.h"

namespace {
using namespace tfx::flight;

void near(double actual, double expected, char const *message) {
  if(!(std::abs(actual - expected) < 1.e-7)) throw std::runtime_error{message};
}

void check_aircraft(aerodynamic_powerplant_parameters const &p) {
  auto const static_ratings{available_airspeed_thrust(p, 0, 0)};
  near(static_ratings.dry, p.dry_thrust, "static dry rating changed");
  near(static_ratings.maximum, p.dry_thrust + p.afterburner_thrust, "static maximum rating changed");

  // Midpoint between four independent samples at M .4/.6 and 10,000/20,000 ft.
  auto const ratings{available_airspeed_thrust(p, .5, 4.572)};
  auto const dry{p.dry_thrust * (9312 + 6610 + 9839 + 7090) / (4 * 12680.)};
  auto const maximum{p.afterburner_stages ? static_ratings.maximum * (16860 + 12250 + 18910 + 13760) / (4 * 20000.) : dry};
  near(ratings.dry, dry, "dry interpolation");
  near(ratings.maximum, maximum, "maximum interpolation");
  aerodynamic_powerplant engine{.throttle{1}};
  aerodynamic_powerplant_context const inflight{.altitude_km{4.572}, .airspeed_ratings{ratings}};
  for(uint8_t stage{0}; stage <= p.afterburner_stages; ++stage) {
    engine.afterburner = stage;
    update_aerodynamic_thrust(engine, p, inflight);
    double const expected{p.afterburner_stages ? std::lerp(dry, maximum, double(stage) / p.afterburner_stages) : dry};
    near(engine.thrust, expected, "afterburner stage");
    near(engine.engine_force.x, expected, "forward thrust");
  }
  engine.afterburner = 0;
  engine.throttle = .8f;
  update_aerodynamic_thrust(engine, p, inflight);
  near(engine.thrust, (double(engine.throttle) - .6) * 2.5 * dry, "part throttle");
  engine.throttle = 1;
  engine.engine_factor = {0, 1};
  engine.nozzle_angles = {.2, .2};
  update_aerodynamic_thrust(engine, p, inflight);
  near(engine.thrust, dry / 2, "one engine out");
  if(p.aircraft == player_aircraft::raptor) {
    near(engine.engine_force.x, engine.thrust * std::cos(.2), "vector nozzle horizontal force");
    near(engine.engine_force.z, -engine.thrust * std::sin(.2), "vector nozzle vertical force");
  }
  engine.engine_factor = {1, 1};
  update_aerodynamic_thrust(engine, p, {.altitude_km{4.572}});
  near(engine.thrust, p.dry_thrust * (1. - std::pow(4.572 / p.ceiling_km, 2)), "original altitude law");

  auto const top{available_airspeed_thrust(p, 1., 15.24)};
  near(top.dry, p.dry_thrust * 2310 / 12680., "last dry data point");
  near(available_airspeed_thrust(p, 2.4, 15.24).maximum, top.maximum, "supersonic boundary");
  near(available_airspeed_thrust(p, 1., (15.24 + p.ceiling_km) / 2).dry, top.dry / 2, "ceiling taper");
  near(available_airspeed_thrust(p, .5, p.ceiling_km).maximum, 0, "ceiling");
  if(p.aircraft == player_aircraft::raptor) {
    auto const sonic{available_airspeed_thrust(p, 1., 10.)};
    auto const cruise{available_airspeed_thrust(p, 1.58, 10.)};
    // The clean September 1994 airframe with half internal fuel needs
    // 136.85 kN to balance drag at Mach 1.58 and 10 km with neutral nozzles.
    if(cruise.dry < 136850 || cruise.dry > 140000 || cruise.dry >= cruise.maximum)
      throw std::runtime_error{"Raptor lost its dry supercruise or reheat margin"};
    near(available_airspeed_thrust(p, 1.29, 10.).dry, std::midpoint(sonic.dry, cruise.dry), "supersonic interpolation");
    near(available_airspeed_thrust(p, 2.3, 10.).dry, cruise.dry, "bounded supersonic thrust");
    near(cruise.maximum, sonic.maximum, "full-reheat table endpoint");
    near(available_airspeed_thrust(p, 1.58, p.ceiling_km).dry, 0, "supersonic ceiling");
  } else {
    near(available_airspeed_thrust(p, 1.58, 15.24).dry, top.dry, "Raptor thrust applied to another aircraft");
  }
  near(available_airspeed_thrust(p, 0, -.3).dry, p.dry_thrust, "below sea level");
  near(available_airspeed_thrust(p, std::numeric_limits<double>::quiet_NaN(), 0).dry, 0, "invalid Mach");
}

void check_nighthawk_drag() {
  aerodynamic_airframe frame;
  frame.surfaces.maximum_lift = 1;
  frame.coefficient_base.wave_drag_increment = .042;
  frame.coefficient_base.wing_area = 105.9;
  for(auto const craft : {player_aircraft::nighthawk, player_aircraft::raptor, player_aircraft::eurofighter}) {
    frame.stores_and_mounts.stores.aircraft = craft;
    auto const parameters{frame.initial_coefficients()};
    auto const drag_at{[&](double mach){return update_aerodynamic_coefficients(craft, mach, parameters).wave_drag;}};
    near(drag_at(.77), 0, "wave drag at cruise");
    if(craft == player_aircraft::nighthawk) {
      if(drag_at(.85) < .014 || drag_at(.85) > .017) throw std::runtime_error{"Nighthawk transonic drag rise"};
      near(drag_at(.95), frame.coefficient_base.wave_drag_increment, "full Nighthawk wave drag");
    } else near(drag_at(.95), 0, "Nighthawk wave drag applied to another aircraft");
  }
}
} // anonymous namespace

int main() try {
  if(!tfx::flight::aerodynamic_tick_context{}.airspeed_thrust) throw std::runtime_error{"airspeed thrust must be enabled by default"};
  check_aircraft({.aircraft{player_aircraft::eurofighter}, .dry_thrust{120000}, .afterburner_thrust{60000}, .afterburner_stages{4}});
  check_aircraft({.aircraft{player_aircraft::nighthawk}, .dry_thrust{96000}});
  check_aircraft({.aircraft{player_aircraft::raptor}, .dry_thrust{187200}, .afterburner_thrust{124800}, .afterburner_stages{4}});
  check_nighthawk_drag();
} catch(std::exception const &error) {
  std::cerr << error.what() << '\n';
  return EXIT_FAILURE;
}
