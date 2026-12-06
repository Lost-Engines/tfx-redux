#include <cmath>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include "flight/ground_service.h"
#include "flight/player_flight.h"
#include "missions/progress.h"

namespace {

namespace flight = tfx::flight;
namespace missions = tfx::missions;

void require(bool const value, char const *message) {
  if(!value) throw std::runtime_error{message};
}

void check_stop(flight::player_callback const callback) {
  flight::player_flight player;
  auto &view{player.basic.flight};
  auto &velocity{player.physical.response.motion.velocity_ned};

  view.fixed_speed = 13;                                                        // A parked F-22 in the carrier's crosswind.
  require(!player.stopped_on_ground(callback), "airborne aircraft was treated as parked");
  view.landed = true;
  velocity = {.01, 0, 1};                                                       // Suspension motion does not move the aircraft along the deck.
  require(player.stopped_on_ground(callback), "airspeed prevented a crosswind stop");
  view.fixed_speed = 0;                                                         // A tailwind can also hide a real rollout.
  velocity = {.4, .4, 0};
  require(!player.stopped_on_ground(callback), "rolling aircraft with zero airspeed was treated as parked");
  velocity = {0, -flight::metres_per_fixed_speed, 0};
  require(!player.stopped_on_ground(callback), "first nonzero ground-speed unit counted as a stop");
  velocity.y = std::nextafter(velocity.y, 0.);
  require(player.stopped_on_ground(callback), "sub-unit ground speed prevented a stop");
}

void check_return(int const kills) {
  missions::setup setup;
  setup.start.landed = true;
  setup.completion = {.kind{missions::completion_kind::enemy}, .value{1}};
  missions::progress progress{setup};
  flight::ground_service service;
  service.finish_frame(false);                                                 // The pilot has left the carrier.
  tfx::math::random_state random;
  for(int i{0}; i < kills; ++i) {
    progress.record_air_loss(true, 0, true, true, random);
    progress.begin_frame({});
  }
  require(progress.resolved == (kills > 0) && !progress.ended, "intercept ended the flight before landing");
  missions::progress_context stopped{};
  stopped.stopped_on_ground = true;
  progress.begin_frame(stopped);
  require(progress.ended == (kills > 0), "incorrect return after the carrier stop");
  flight::ground_service_context servicing{};
  servicing.stopped_on_ground = true;
  servicing.resolved = progress.resolved;
  require(service.begin_frame(servicing) == (kills == 0), "incorrect rearming after the carrier stop");
  require(progress.return_score == (kills ? flight::ground_service_reward : 0), "incorrect return bonus");

  constexpr std::string_view finish{
    "FINISH:\r\nsetpar score += pairscore\r\nif eplanes_down > 0 setpar score += 10000\r\n"
    "if\t eplanes_down == 1 return 1\r\nreturn 0\r\nEND:\r\n"
  };
  for(auto const name : {"miss504", "miss501"}) {
    missions::variables pilot{{"a2akills", 0}, {"a2gkills", 0}, {"num_miss", 0}, {"num_hours", 0}, {"miss_val", 0}, {"score", progress.return_score}};
    missions::finish_program{finish, name}.execute(progress.results, pilot);
    bool const passes{std::string_view{name} == "miss504" ? kills > 0 : kills == 1};
    require(pilot.at("miss_val") == passes && pilot.at("num_miss") == passes, "incorrect hop or mission count");
    require(pilot.at("a2akills") == kills && pilot.at("num_hours") == 1, "lost or duplicated sortie statistics");
    require(pilot.at("score") == 2000 * kills + (kills ? 20000 : 0), "lost or duplicated intercept or landing score");
  }
}

} // anonymous namespace

int main() try {
  using flight::player_callback;
  check_stop(player_callback::military_spec);
  check_stop(player_callback::realistic);
  flight::player_flight player;
  player.basic.flight.landed = true;
  player.physical.response.motion.velocity_ned.x = .5;                           // Scripted handover retains this velocity after a full stop.
  for(auto const callback : {player_callback::arcade, player_callback::simple, player_callback::automatic_landing}) {
    player.basic.flight.fixed_speed = 2;
    require(!player.stopped_on_ground(callback), "scripted or basic rollout ended early");
    player.basic.flight.fixed_speed = 0;
    require(player.stopped_on_ground(callback), "scripted or basic stop was missed");
  }
  for(int kills{0}; kills <= 2; ++kills) check_return(kills);
  std::cout << "Carrier ground stop and training results passed\n";
  return EXIT_SUCCESS;
} catch(std::exception const &error) {
  std::cerr << error.what() << '\n';
  return EXIT_FAILURE;
}
