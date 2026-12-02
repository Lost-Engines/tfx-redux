#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include "flight/aerodynamic_surfaces.h"
#include "flight/stores.h"

namespace {

void require(bool const value, char const *const message) {
  if(!value) throw std::runtime_error{message};
}

} // anonymous namespace

auto main()->int try {
  tfx::flight::loadout stores;
  stores[0] = {
    .position{1, 2, 3},
    .properties{
      .mass_kg{100},
      .drag{0.25f},
      .fuel_tank{false},
    },
    .occupied{true},
  };
  tfx::flight::airframe_load airframe{
    .aircraft{tfx::flight::player_aircraft::eurofighter},
    .moment_a{1000},
    .moment_b{2000},
    .fuel_capacity{4500},
  };
  auto effects{tfx::flight::accumulate_stores(airframe, stores)};
  require(effects.mass_kg == 100 && effects.drag == 0.25, "store mass/drag contribution differs");
  require(effects.moment_a == 500 && effects.moment_b == 1000, "mounted-store moment contributions differ");
  require(effects.total_moment_a == 1500 && effects.total_moment_b == 3000, "airframe plus store moments differ");
  require(effects.fuel_capacity == 4500 && !effects.fuel_tank, "ordinary stores changed internal fuel capacity");
  tfx::flight::aerodynamic_surface_parameters const wing{.wing_area{50}};
  tfx::flight::aerodynamic_surface_context flight{.dynamic_pressure{10000}, .store_drag{effects.drag}};
  tfx::flight::aerodynamic_surface_state forces;
  tfx::flight::update_aerodynamic_surfaces(forces, wing, flight);
  require(forces.drag == 125000, "externally carried stores must add q times wing area times their drag coefficient");
  for(auto const craft : {tfx::flight::player_aircraft::nighthawk, tfx::flight::player_aircraft::raptor}) {
    flight.aircraft = craft;
    tfx::flight::update_aerodynamic_surfaces(forces, wing, flight);
    require(forces.drag == 0, "internal stores added external drag");
  }
  for(auto const slot : {2, 5}) {
    stores[slot].occupied = true;
    stores[slot].properties.fuel_tank = true;
  }
  effects = tfx::flight::accumulate_stores(airframe, stores);
  require(effects.fuel_capacity == 6100 && effects.fuel_tank, "Eurofighter wing tank pair should add 1,600 kg");
  airframe.aircraft = tfx::flight::player_aircraft::nighthawk;
  airframe.fuel_capacity = 8546;
  effects = tfx::flight::accumulate_stores(airframe, stores);
  require(effects.fuel_capacity == 8546 && effects.fuel_tank, "Eurofighter tank capacity applied to another aircraft");
  for(auto &store : stores) store.occupied = false;
  effects = tfx::flight::accumulate_stores(airframe, stores);
  require(effects.mass_kg == 0 && effects.drag == 0 && !effects.fuel_tank && effects.total_moment_a == 1000, "unoccupied stores must not contribute");
  std::cout << "Store mass, drag, moments, fuel capacity and occupancy checks passed" << std::endl;
  return EXIT_SUCCESS;
} catch(std::exception const &error) {
  std::cerr << "ERROR: " << error.what() << std::endl;
  return EXIT_FAILURE;
}
