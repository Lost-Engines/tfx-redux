#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <utility>
#include "actors/air.h"
#include "weapons/runtime.h"

namespace {
void require(bool const condition, char const *const message) {
  if(!condition) throw std::runtime_error{message};
}

void check_airborne_ejection(bool const during_launch) {
  using tfx::actors::air_flag;
  using tfx::weapons::active_projectile;
  using tfx::weapons::flight_stage;
  tfx::actors::air_actor aircraft{};
  auto &pose{aircraft.flight.pose};
  pose.position = {50000, -300000, 50000};
  pose.flags = std::to_underlying(air_flag::crashed);
  require(!aircraft.wreck_removed_in_flight(), "missile lost the falling wreck while it was still in the air");
  auto const retired{std::to_underlying(air_flag::retired)};
  if(during_launch) pose.flags |= retired;
  std::array<tfx::weapons::definition, tfx::weapons::weapon_count> definitions;
  auto &weapon{definitions[4]};
  weapon.category = 1;
  weapon.range = 20000;
  weapon.stages = {{1, flight_stage::accelerating}, {3100, flight_stage::guided}, {0, flight_stage::finished}};
  tfx::weapons::actor_identity const target{.pool{tfx::weapons::actor_pool::aircraft}, .index{1}};
  unsigned detachments{0}, impacts{0};
  tfx::weapons::runtime shots{definitions, {
    .actor_position{[&](auto){return vec3<int32_t>{pose.position};}},
    .motion_inputs{[&](active_projectile const &shot, uint16_t const ticks){
      return tfx::weapons::motion_context{
        .elapsed{ticks}, .target{pose.position.x, pose.position.y, pose.position.z},
        .aircraft_target_lost{shot.target.actor == target && aircraft.wreck_removed_in_flight()},
      };
    }},
    .target_cleared{[&](active_projectile const &shot){if(shot.target.actor == target) ++detachments;}},
    .ground_impact{[&](active_projectile const &, int16_t &){++impacts;}},
    .redux_visuals{true},
  }};
  auto const id{shots.launch({.weapon{4}, .position{0, -200000, 0}, .angles{61440, 0, 0}, .speed{256},
    .owner{.pool{tfx::weapons::actor_pool::player}}, .target{.actor{target}}})};
  auto const *shot{shots.projectiles().at(id)};
  tfx::math::random_state random;
  shots.advance(1, random);
  require(shot->state.motion == flight_stage::guided && shot->target.actor == target, "target loss interrupted the launch sequence");
  if(!during_launch) {
    shots.advance(1, random);
    require(shot->state.motion == flight_stage::guided && shot->state.angles.y != 0, "missile failed to track the falling aircraft");
    pose.flags |= retired;
  }
  auto const heading{shot->state.angles.y};
  auto const start{vec3<int32_t>{shot->state.position}};
  shots.advance(10, random);
  require(shot->state.motion == flight_stage::unguided && !shot->target.actor && detachments == 1, "missile kept its retired target");
  require(shot->state.position.y < start.y && shot->state.position.z > start.z, "target loss discarded the missile's climb or forward speed");
  pose.position = {-50000, 0, -50000};
  require(!aircraft.wreck_removed_in_flight(), "a wreck on the ground should remain a valid aim point");
  for(unsigned step{0}; step < 250 && !shot->spent; ++step) {
    shots.advance(10, random);
    require(shot->state.angles.y == heading, "unguided missile turned back toward the aircraft");
  }
  require(shot->spent && shot->state.position.y == 0 && impacts == 1, "unguided missile failed to reach the ground");
  shots.finish_frame();
  require(shots.projectiles().empty() && detachments == 1, "missile cleared the same aircraft target twice");
}
}

int main() try {
  check_airborne_ejection(false);
  check_airborne_ejection(true);
  using tfx::weapons::active_projectile;
  using tfx::weapons::actor_pool;
  using tfx::weapons::definition;
  using tfx::weapons::flight_stage;
  using tfx::weapons::motion_context;
  using tfx::weapons::projectile_id;
  using tfx::weapons::runtime;
  using tfx::weapons::weapon_count;
  std::array<definition, weapon_count> definitions;
  definitions[1].stages = {{
    .ticks{100},
    .motion{flight_stage::finished},
  }};
  std::vector<projectile_id> removed;
  bool lose_remaining{false};
  runtime projectiles{definitions, {
    .motion_inputs{[](active_projectile const &, uint16_t){return motion_context{};}},
    .target_cleared{[&](active_projectile const &shot){removed.push_back(shot.id);}},
    .contacts{[&](active_projectile &shot, uint16_t){
      if(shot.id == 1 || lose_remaining) shot.spent = true;
      if(shot.id == 2) shot.state.ticks = 0;
    }},
  }, 3};
  for(unsigned int index{0}; index != 3; ++index) {
    projectiles.launch({
      .weapon{1},
      .position{0, -1000, 0},
      .angles{0, 0, 0},
      .speed{0},
      .owner{.pool{actor_pool::player}},
      .target{},
    });
  }
  auto const *const retained{projectiles.projectiles().at(1)};
  tfx::math::random_state random;
  projectiles.advance(1, random, false);
  require(projectiles.projectiles().size() == 3, "contact losses must remain available to the final drawing pass");
  projectiles.finish_frame();
  require(projectiles.projectiles().size() == 2 && !projectiles.projectiles().contains(1), "frame tail must retire the spent record");
  require(projectiles.projectiles().contains(2), "an expired stage alone must wait for the next motion pass");
  require(removed == std::vector<projectile_id>{1}, "frame tail must notify the target owner once");
  require(retained->id == 1, "borrowed warning records must remain allocated after retirement");
  projectiles.finish_frame();
  require(removed.size() == 1, "repeated frame cleanup must not repeat owner notifications");
  projectiles.advance(1, random, false);
  require(projectiles.projectiles().size() == 1 && projectiles.projectiles().contains(3), "the next motion pass must retire the expired stage");
  require(removed == std::vector<projectile_id>{1, 2}, "retirement must retain owner notification order");
  lose_remaining = true;
  projectiles.advance(1, random, false);
  projectiles.finish_frame();
  require(projectiles.projectiles().empty(), "the final spent record must leave an empty pool");
  definitions[1].stages = {{100, flight_stage::coasting}};
  definitions[1].player_proximity = true;
  definitions[1].range = 10000;
  unsigned emissions{0};
  unsigned impacts{0};
  for(bool camera_trails : {false, true}) {
    runtime airborne{definitions, {
      .motion_inputs{[](active_projectile const &, uint16_t){return motion_context{};}},
      .player_distance{[](active_projectile const &){return 12000;}},
      .trail{[&](active_projectile const &){++emissions;}},
      .redux_visuals{camera_trails},
    }};
    airborne.launch({
      .weapon{1},
      .position{0, -25600, 0},
      .angles{0, 0, 0},
      .speed{400},
      .owner{},
      .target{}
    });
    airborne.advance(1, random, true);
    require(emissions == (camera_trails ? 1u : 0u), "camera trail policy retained the DOS distance cutoff");
  }
  // The step crosses the aircraft before it reaches the ground. Its final
  // rendered smoke sample belongs at the burst and there is only one impact.
  std::optional<vec3<int32_t>> endpoint;
  unsigned int bursts{0}, final_puffs{0};
  runtime terminal{definitions, {
    .motion_inputs{[](active_projectile const &, uint16_t){return motion_context{};}},
    .player_distance{[](active_projectile const &){return 5;}},
    .trail{[&](active_projectile const &shot){
      ++final_puffs;
      require(endpoint && shot.hit_player_aircraft && shot.state.position == *endpoint, "smoke passed the airframe");
    }},
    .ground_impact{[&](active_projectile const &, int16_t &){++impacts;}},
    .contacts{[&](active_projectile &shot, uint16_t){
      auto const travel{shot.state.position - shot.state.previous};
      require(shot.state.previous.y < 0 && shot.state.position.y == 0 && travel.z != 0, "terminal step must cross ground level");
      endpoint = shot.state.previous + travel / 2;
      if(shot.detonate_on_aircraft(definitions[1], .5)) ++bursts;
    }},
    .redux_visuals{true},
  }};
  terminal.launch({.weapon{1}, .position{0, -100, 0}, .angles{8192, 0, 0}, .speed{400}, .owner{}, .target{}});
  terminal.advance(1, random, true);
  require(bursts == 1 && final_puffs == 1 && impacts == 0 && terminal.projectiles().at(1)->spent, "duplicate or missing player missile impact");
  terminal.finish_frame();
  require(terminal.projectiles().empty(), "detonated missile survived the frame");
  runtime grounded{definitions, {
    .motion_inputs{[](active_projectile const &, uint16_t){return motion_context{};}},
    .ground_impact{[&](active_projectile const &, int16_t &){++impacts;}},
  }};
  auto const ground_shot{grounded.launch({
    .weapon{1},
    .position{0, 0, 0},
    .angles{0, 0, 0},
    .speed{400},
    .owner{},
    .target{.position{100, 0, 100}}
  })};
  grounded.advance(1, random, true);
  require(impacts == 1 && grounded.projectiles().at(ground_shot)->spent, "ground contact did not destroy missile");
  grounded.finish_frame();
  require(grounded.projectiles().empty(), "ground impact left a circling missile alive");
  return EXIT_SUCCESS;
} catch(std::exception const &error) {
  std::cerr << "ERROR: " << error.what() << '\n';
  return EXIT_FAILURE;
}
