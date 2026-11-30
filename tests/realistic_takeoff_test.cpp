#include <cmath>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <utility>
#include "flight/aerodynamic_realistic_ground.h"

namespace {

namespace flight = tfx::flight;
using flight::aircraft_system;
using flight::system_condition;

struct departure {
  flight::aerodynamic_realistic_ground_state state;
  flight::aerodynamic_motion motion;
  flight::aerodynamic_control_state controls;
  flight::damage_state damage;
  tfx::math::random_state random;
  flight::aerodynamic_ground_parameters parameters;
  flight::aerodynamic_realistic_ground_context context;

  departure() {
    state.ground.landed = state.ground.ground_steering = true;
    parameters.offsets[0] = {3, 0, 2};
    parameters.offsets[1] = {-1, -2, 2};
    parameters.offsets[2] = {-1, 2, 2};
    parameters.maximum_gear_speed = 160;
    parameters.contact = {.spring_stiffness{300000}, .maximum_sink_speed{4.572}, .rolling_warning_speed{110}, .rolling_failure_speed{125}};
    motion.pose.metres_ned.z = -1.9;                                           // All wheels are compressed by 0.1 m.
    context.ground.contact = {.total_mass_kg{18000}, .terrain_present{true}, .gear_damage_enabled{true}};
    context.ground.gear_fraction = 1;
    context.stall_metres_per_second = 65;
    context.realistic_model = true;
    damage.systems[std::to_underlying(aircraft_system::landing_gear)] = system_condition::active;
  }

  flight::aerodynamic_ground_events step() {
    return update_aerodynamic_realistic_ground(state, motion, controls, damage, random, parameters, context);
  }
};

void require(bool const value, char const *message) {
  if(!value) throw std::runtime_error{message};
}

} // anonymous namespace

int main() try {
  departure deck;
  require(deck.step().hold_on_catapult, "parked aircraft rolled before launch");
  deck.context.ground.throttle = 1;
  deck.context.ground.engine_factor.x = 0;
  require(deck.step().hold_on_catapult, "catapult released with one engine");
  deck.context.ground.engine_factor.x = 1;
  require(!deck.step().hold_on_catapult && deck.state.ground.contact.force.x > 0, "catapult did not launch");
  deck.motion.velocity_ned.x = 30;
  deck.context.ground.throttle = 0;
  require(!deck.step().hold_on_catapult, "reducing power stopped an aircraft already rolling");

  for(bool const carrier : {false, true}) {
    departure roll;
    roll.state.ground.ground_steering = carrier;
    roll.context.ground.throttle = 1;
    roll.context.ground.metres_per_second = roll.motion.velocity_ned.x = 75;
    roll.context.lift = 170000;
    roll.step();
    require(roll.state.ground.landed, "wheels released while still carrying weight");
    roll.context.lift = 190000;
    roll.context.ground.metres_per_second = 60;
    roll.step();
    require(roll.state.ground.landed, "wheels released below stall speed");
    roll.context.ground.metres_per_second = 75;
    roll.step();
    require(!roll.state.ground.landed && !roll.state.ground.ground_steering, "aircraft stayed attached after unloading its wheels");
    require(std::abs(roll.motion.pose.metres_ned.z + 2) < 1e-9 && roll.motion.velocity_ned.z == 0, "release added height or vertical speed beyond wheel clearance");
    require(roll.state.ground.contact.force == vec3d{0, 0, 0}, "ground force continued after liftoff");
    require(roll.damage.condition(aircraft_system::landing_gear) == system_condition::active, "gear damaged on normal takeoff");
    // Pitching up puts the main tyres back on the deck for part of the next tick.
    double constexpr pitch{.03};
    roll.context.ground.contact.basis.forward = {std::cos(pitch), 0, -std::sin(pitch)};
    roll.context.ground.contact.basis.down = {std::sin(pitch), 0, std::cos(pitch)};
    roll.step();
    require(!roll.state.ground.landed && roll.state.lifting_off, "a grazing main wheel reattached the aircraft");
    roll.motion.pose.metres_ned.z -= 1;
    roll.step();
    require(!roll.state.lifting_off && !roll.state.ground.landed, "takeoff continued after the wheels cleared");
  }

  departure indestructible;
  indestructible.context.ground.contact.gear_damage_enabled = false;
  indestructible.step();
  require(indestructible.state.ground.last_contact_kind == flight::aerodynamic_contact_kind::wheel, "disabling damage retracted the contact wheels");

  departure overspeed;
  overspeed.context.ground.metres_per_second = overspeed.motion.velocity_ned.x = 115;
  overspeed.step();
  require(overspeed.damage.condition(aircraft_system::landing_gear) == system_condition::intermittent, "loaded gear missed the rolling damage threshold");
  overspeed.context.ground.metres_per_second = overspeed.motion.velocity_ned.x = 126;
  overspeed.step();
  require(overspeed.damage.condition(aircraft_system::landing_gear) == system_condition::failed, "loaded gear survived rolling overspeed");
  departure touchdown;
  touchdown.state.ground.landed = touchdown.state.ground.ground_steering = false;
  touchdown.context.ground.metres_per_second = 75;
  touchdown.motion.velocity_ned.z = 8;
  touchdown.context.lift = 190000;
  touchdown.step();
  require(touchdown.damage.condition(aircraft_system::landing_gear) == system_condition::failed, "excessive sink rate survived touchdown");
  return EXIT_SUCCESS;
} catch(std::exception const &error) {
  std::cerr << error.what() << '\n';
  return EXIT_FAILURE;
}
