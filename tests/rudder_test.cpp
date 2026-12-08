#include <cmath>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include "flight/aerodynamic_controls.h"
#include "flight/aerodynamic_response.h"

namespace {

namespace flight = tfx::flight;

void check_keys(bool const right) {
  flight::aerodynamic_control_state controls;
  flight::aerodynamic_powerplant power;
  flight::aerodynamic_control_context input{
    .keys{.left{!right}, .right{right}}, .metres_per_second{204.9}, .rudder_increment{.03}, .alt{true},
  };
  for(int i{0}; i < 10; ++i) flight::update_aerodynamic_controls(controls, power, input);
  double const sign{right ? 1.0 : -1.0};
  if(std::abs(controls.rudder - sign * .3) > 1e-12) throw std::runtime_error{"wrong rudder direction"};
  input.keys = {};
  flight::update_aerodynamic_controls(controls, power, input);
  if(std::abs(controls.rudder - sign * .24) > 1e-12) throw std::runtime_error{"released rudder did not ease toward centre"};

  input.metres_per_second = 205;
  input.keys = {.left{right}, .right{!right}};
  for(int i{0}; i < 40; ++i) flight::update_aerodynamic_controls(controls, power, input);
  if(controls.rudder != 0 || controls.keyboard_rudder != 0) throw std::runtime_error{"rudder stuck at the airspeed limit"};
  input.metres_per_second = 180;
  flight::update_aerodynamic_controls(controls, power, input);
  if(controls.rudder != -sign * .03) throw std::runtime_error{"rudder did not respond below the limit"};
  input.keys = {};
  for(int i{0}; i < 40; ++i) flight::update_aerodynamic_controls(controls, power, input);
  if(controls.rudder != 0) throw std::runtime_error{"rudder stayed deflected with only Alt held"};
  input.keys.right = true;
  flight::update_aerodynamic_controls(controls, power, input);
  input.source = flight::control_source::mouse;
  input.keys = {};
  flight::update_aerodynamic_controls(controls, power, input);
  if(controls.rudder != 0) throw std::runtime_error{"change of controller kept the old rudder deflection"};
}

flight::aerodynamic_response_state steer(flight::aerodynamic_basis const &basis, vec3f const &wind, double const rudder, bool const landed) {
  flight::aerodynamic_response_state state;
  double const speed{landed ? 12.0 : 160.0};
  state.motion.air_velocity_body = {speed, 0, 0};
  state.motion.velocity_ned = basis.forward * speed + vec3d{wind};
  state.motion.ground_velocity_body.x = basis.forward.dot(state.motion.velocity_ned);
  flight::update_aerodynamic_response(state, {
    .basis{basis}, .wind_ned{vec3f{wind}}, .inertia{.roll_moment{1}, .pitch_moment{1}},
    .seconds{.04}, .metres_per_second{speed}, .rudder{rudder}, .landed{landed},
  });
  return state;
}

void check_crosswind(flight::aerodynamic_basis const &basis) {
  for(float const east : {-7.f, 7.f}) {
    vec3f const wind{3, east, 0};
    for(double const rudder : {-1.0, 1.0}) {
      auto const still{steer(basis, {0, 0, 0}, rudder, false)};
      auto const windy{steer(basis, wind, rudder, false)};
      if(windy.motion.yaw_step_radians * rudder <= 0 || windy.motion.yaw_step_radians != still.motion.yaw_step_radians)
        throw std::runtime_error{"crosswind changed the commanded yaw"};
      for(unsigned int axis{0}; axis < 3; ++axis) {
        if(std::abs(windy.motion.velocity_ned[axis] - still.motion.velocity_ned[axis] - wind[axis]) > 1e-10)
          throw std::runtime_error{"rudder removed the ambient wind from airborne velocity"};
      }
    }
    auto const taxi{steer(basis, wind, 1, true)};
    if(taxi.motion.ground_velocity_body.y != 0) throw std::runtime_error{"ground steering allowed sideways wheel motion"};
  }
}

} // anonymous namespace

int main() try {
  check_keys(false);
  check_keys(true);
  check_crosswind({});
  // Eastbound with 30 degrees of bank.
  check_crosswind({.forward{0, 1, 0}, .right{-std::sqrt(.75), 0, .5}, .down{.5, 0, std::sqrt(.75)}});
  return EXIT_SUCCESS;
} catch(std::exception const &error) {
  std::cerr << error.what() << '\n';
  return EXIT_FAILURE;
}
