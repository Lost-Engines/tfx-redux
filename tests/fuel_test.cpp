#include <cmath>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include "flight/fuel.h"
#include "flight/player_flight.h"

namespace {

using tfx::flight::player_aircraft;

void near(double const actual, double const expected, char const *const message) {
  if(!(std::abs(actual - expected) < 0.002)) throw std::runtime_error{message};
}

void check_burn(player_aircraft const aircraft, float const throttle, uint8_t const stage, double const kg_per_hour) {
  tfx::flight::aerodynamic_powerplant engine{
    .throttle{throttle}, .fuel{4000}, .fuel_capacity{4000}, .afterburner{stage},
  };
  tfx::flight::consume_aerodynamic_fuel(engine, {.aircraft{aircraft}}, {.seconds{1}});
  near((4000 - engine.fuel) * 3600, kg_per_hour, "physical-model fuel debit");
  tfx::flight::arcade_state basic{
    .aircraft{aircraft}, .throttle{throttle}, .afterburner{stage}, .fuel{4000}, .fuel_capacity{4000},
  };
  tfx::flight::consume_basic_fuel(basic, 50);
  near((4000 - basic.fuel) * 3600, kg_per_hour, "basic-model fuel debit");
}

void check_engines() {
  constexpr auto efa{player_aircraft::eurofighter};
  constexpr auto f117{player_aircraft::nighthawk};
  constexpr auto f22{player_aircraft::raptor};
  check_burn(efa, .6f, 0, 1260);
  check_burn(efa, 1, 0, 9504);
  check_burn(f117, .6f, 0, 621.422);
  check_burn(f117, static_cast<float>(.6 + .4 * (4057 - 632) / (9608 - 632)), 0, 2822.252);
  check_burn(f117, static_cast<float>(.6 + .4 * (8305 - 632) / (9608 - 632)), 0, 5864.042);
  check_burn(f117, 1, 0, 7020.703);
  check_burn(f117, 1, 4, 7020.703);
  check_burn(f22, .6f, 0, 1249.193);
  check_burn(f22, 1, 0, 16884.522);
  for(uint8_t stage{1}; stage <= 4; ++stage) {
    check_burn(efa, 1, stage, 9504 + stage * 5400);
    check_burn(f22, 1, stage, 16884.52238 + stage * 7157.234006);
  }
  tfx::flight::aerodynamic_powerplant engine{
    .engine_factor{1, 0}, .throttle{1}, .fuel{4000}, .fuel_capacity{4000},
  };
  tfx::flight::aerodynamic_powerplant_parameters const p{.aircraft{efa}};
  tfx::flight::consume_aerodynamic_fuel(engine, p, {.seconds{2}, .time_warp{true}});
  near(4000 - engine.fuel, 9504.0 / 3600 / 2 * 10, "one engine at five times normal time");
  engine.engine_factor = {0, 0};
  double const remaining{engine.fuel};
  tfx::flight::consume_aerodynamic_fuel(engine, p, {.seconds{5}});
  near(engine.fuel, remaining, "stopped engines used fuel");
  engine.engine_factor = {1, 1};
  engine.afterburner = 2;
  engine.fuel = .001;
  if(!tfx::flight::consume_aerodynamic_fuel(engine, p, {.seconds{1}}) ||
    engine.fuel != 0 || engine.afterburner || engine.engine_factor != vec2d{0, 0})
    throw std::runtime_error{"fuel exhaustion did not shut down both engines and reheat"};
  near(tfx::flight::fuel_flow_kg_per_second(efa, 1, 0, 1, 10.15) * 3600, 7443, "altitude lapse");
  near(tfx::flight::fuel_flow_kg_per_second(efa, 1, 0, 1, 21) * 3600, 1260, "running engine idle floor at ceiling");
}

void check_tanks() {
  tfx::flight::player_flight player;
  auto &profile{player.physical.aircraft.stores_and_mounts.stores};
  profile.aircraft = player_aircraft::eurofighter;
  profile.fuel_capacity = 4000;
  tfx::flight::loadout tanks;
  for(auto const slot : {2, 5}) {
    tanks[slot].occupied = true;
    tanks[slot].properties.fuel_tank = true;
  }
  player.basic.flight.fuel = 5600;
  player.update_stores(tanks);
  near(player.physical.stores.fuel_capacity, 5600, "capacity with the fitted pair");
  player.basic.flight.fuel = 5100;
  player.update_stores({});
  near(player.basic.flight.fuel, 4000, "jettison with fuel in the pair");
  player.basic.flight.fuel = 3200;
  player.update_stores(tanks);
  near(player.physical.powerplant.fuel, 3200, "fitting tanks in flight created fuel");
  player.update_stores({});
  near(player.physical.powerplant.fuel, 3200, "jettison discarded internal fuel");
  tfx::flight::arcade_state basic;
  tfx::flight::initialise_arcade(basic, {}, {}, 0, true);
  near(basic.fuel_capacity + basic.extra_fuel_capacity, 5600, "Eurofighter cockpit gauge full scale");
}

} // anonymous namespace

int main() try {
  check_engines();
  check_tanks();
  return EXIT_SUCCESS;
} catch(std::exception const &error) {
  std::cerr << error.what() << '\n';
  return EXIT_FAILURE;
}
