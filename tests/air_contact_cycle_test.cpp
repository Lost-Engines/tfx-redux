#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <utility>
#include "sensors/air.h"

int main() try {
  namespace sensors = tfx::sensors;
  sensors::air_contacts radar;
  std::array<sensors::air_contact, sensors::contact_capacity> actors{};
  for(unsigned int i{0}; i < actors.size(); ++i) {
    actors[i] = {.actor{i}, .position{0, 0, 2000 * 256}, .heading{0}, .flags{0}, .enemy_pool{true}};
  }
  radar.update({0, 0, 0}, actors);
  radar.next();
  if(radar.selected != 0) throw std::runtime_error{"did not select the first contact"};

  // Leave two survivors in their original radar slots, then clear the target with X.
  for(auto &actor : actors) {
    if(actor.actor != 7 && actor.actor != 19) actor.flags = std::to_underlying(tfx::actors::air_flag::retired);
  }
  radar.update({0, 0, 0}, actors);
  radar.selected.reset();
  radar.cursor = -1;
  sensors::air_lock seeker;
  seeker.begin_mission({160, 100});
  sensors::advance_air_lock(seeker, radar, actors, {.category{1}, .range{20000}}, {
    .position{0, 0, 0}, .angles{0, 0, 0}, .elapsed{1},
    .project{[](auto const &){return vec2<int16_t>{160, 100};}},
  });
  if(radar.selected != 7 || seeker.guidance != 7) throw std::runtime_error{"could not reacquire after the first contact was lost"};
  for(auto const id : {19u, 7u}) {
    radar.next();
    if(radar.selected != id) throw std::runtime_error{"target cycle skipped a survivor"};
  }
  actors[7].flags = std::to_underlying(tfx::actors::air_flag::retired);
  radar.update({0, 0, 0}, actors);
  radar.next();
  radar.next();
  if(radar.selected != 19 || radar.cursor != 19) throw std::runtime_error{"could not keep the sole remaining contact"};
  radar.update({0, 0, 0}, {});
  radar.next();
  if(radar.selected || radar.cursor != -1) throw std::runtime_error{"kept a contact after the radar emptied"};
  return EXIT_SUCCESS;
} catch(std::exception const &error) {
  std::cerr << error.what() << '\n';
  return EXIT_FAILURE;
}
