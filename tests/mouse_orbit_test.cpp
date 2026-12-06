#include <cmath>
#include <iostream>
#include <stdexcept>
#include "cockpit/mouse_orbit.h"

namespace {
void require(bool value, char const *message) {
  if(!value) throw std::runtime_error{message};
}
void close(vec3d const &a, vec3d const &b, char const *message) {
  require((a - b).dot(a - b) < 1e-14, message);
}
}
int main() {
  using tfx::cockpit::missile_camera_pose;
  using tfx::cockpit::mouse_look;
  using tfx::cockpit::mouse_orbit;
  using tfx::cockpit::view_camera_context;
  using tfx::cockpit::view_mode;
  view_camera_context context;
  context.position_q8 = {25600, -128000, 51200};
  context.observed_target_q8.emplace(51200, -25600, 102400);
  context.impact_target_q8.emplace(-25600, -51200, 76800);
  missile_camera_pose missile{.position_q8{76800, -76800, 128000}};
  context.missile = missile;
  for(auto mode : {view_mode::chase, view_mode::unbanked_chase, view_mode::tactical,
                   view_mode::fly_past, view_mode::missile, view_mode::target,
                   view_mode::impact_orbit, view_mode::ejection}) {
    auto const pivot{mode == view_mode::target ? *context.observed_target_q8 :
      mode == view_mode::impact_orbit ? *context.impact_target_q8 :
      mode == view_mode::missile ? missile.position_q8 : context.position_q8};
    vec3d const target{vec3d{pivot} / 256.0};
    for(double bank : {0., .7, 2.8}) {
      auto original{tfx::render::inspection_camera(target - vec3d{0, 0, 40}, 0, 0)};
      original.right = {std::cos(bank), std::sin(bank), 0};
      original.down = {-std::sin(bank), std::cos(bank), 0};
      mouse_orbit orbit;
      require(orbit.select(mode), "external camera must accept mouse orbit");
      close(orbit.apply(original, context, missile).position, original.position, "idle camera changed");
      orbit.move({80, -45});
      auto const changed{orbit.apply(original, context, missile)};
      auto const movement{changed.position - original.position};
      require(movement.dot(original.right) > 0 && movement.dot(original.down) < 0, "mouse direction does not follow screen axes");
      close(changed.transform(target), original.transform(target), "orbit moved the subject on screen");
      require(std::abs((changed.position - target).dot(changed.position - target) - 1600) < 1e-8, "orbit changed viewing distance");
      close(changed.forward.cross(changed.right), changed.down, "camera basis lost orthogonality");
      orbit.scroll(8);
      auto const nearer{orbit.apply(original, context, missile)};
      require(std::abs((nearer.position - target).dot(nearer.position - target) - 400) < 1e-8, "wheel up did not halve viewing distance");
      close(nearer.forward, changed.forward, "zoom changed orbit orientation");
      require(nearer.focal_distance == original.focal_distance, "zoom changed field of view");
      require(nearer.transform(target).z > nearer.near_distance, "zoom clipped its subject at the near plane");
      // A target off the optical axis must retain its screen position too.
      auto off_centre{original};
      off_centre.position += original.right * 7;
      auto const zoomed_off_centre{orbit.apply(off_centre, context, missile)};
      auto const screen_delta{zoomed_off_centre.project(zoomed_off_centre.transform(target)) - off_centre.project(off_centre.transform(target))};
      require(screen_delta.dot(screen_delta) < 1e-14, "zoom moved an off-centre subject on screen");
      orbit.scroll(-8);
      close(orbit.apply(original, context, missile).position, changed.position, "reverse wheel did not restore viewing distance");
      orbit.move({-80, 45});
      close(orbit.apply(original, context, missile).position, original.position, "opposite motion did not restore view");
      orbit.move({30, 50});
      orbit.scroll(5);
      orbit.reset();
      close(orbit.apply(original, context, missile).position, original.position, "reset did not restore native view");
      orbit.move({30, 50});
      orbit.scroll(-5);
      require(!orbit.select(view_mode::cockpit), "cockpit must retain flight steering");
      close(orbit.apply(original, context, missile).position, original.position, "orbit leaked into cockpit");
      orbit.select(mode);
      close(orbit.apply(original, context, missile).position, original.position, "orbit leaked between views");
    }
  }
  mouse_orbit orbit;
  for(auto mode : {view_mode::full_forward, view_mode::virtual_cockpit, view_mode::target_tracking,
                   view_mode::designator, view_mode::missile_infrared, view_mode::rear}) {
    require(!orbit.select(mode), "internal camera must not orbit");
  }
  orbit.select(view_mode::missile);
  orbit.move({100, 20});
  orbit.scroll(4);
  auto const original{tfx::render::inspection_camera(vec3d{missile.position_q8} / 256.0 - vec3d{0, 0, 40}, 0, 0)};
  auto const active{orbit.apply(original, context, missile)};
  context.missile.reset();
  close(orbit.apply(original, context, missile).position, active.position, "spent missile lost its orbit pivot");
  // A moving subject and its native follow camera translate together.
  context.missile = missile;
  context.missile->position_q8 += vec3<int32_t>{25600, 0, -51200};
  auto translated{original};
  translated.position += vec3d{100, 0, -200};
  close(orbit.apply(translated, context, missile).position, active.position + vec3d{100, 0, -200}, "orbit stopped following its subject");
  for(auto mode : {view_mode::virtual_cockpit, view_mode::look_left, view_mode::look_right,
                    view_mode::look_far_left, view_mode::look_far_right, view_mode::rear}) {
    require(mouse_look::supports(mode), "virtual view lost mouse look");
    mouse_look look;
    auto eye{tfx::render::inspection_camera({4, -10, 7}, .8, -.3)};
    close(look.apply(eye).forward, eye.forward, "idle head look changed view");
    look.move({50, 30});
    auto moved{look.apply(eye)};
    close(moved.position, eye.position, "head look moved pilot's eye");
    require(moved.forward.dot(eye.right) > 0 && moved.forward.dot(eye.down) > 0, "head look reversed mouse axes");
    close(moved.forward.cross(moved.right), moved.down, "head look lost orthogonality");
    look.move({-50, -30});
    close(look.apply(eye).forward, eye.forward, "reverse head look did not restore view");
    look.move({100, 100});
    look.reset();
    close(look.apply(eye).forward, eye.forward, "head look did not recenter");
  }
  require(!mouse_look::supports(view_mode::cockpit) && !mouse_look::supports(view_mode::designator), "head look entered another control mode");
  auto tracking{context};
  tracking.tracking_target_q8 = context.observed_target_q8;
  for(auto mode : {view_mode::virtual_cockpit, view_mode::look_left, view_mode::look_right, view_mode::look_far_left,
                   view_mode::look_far_right, view_mode::rear, view_mode::centre_head, view_mode::target_tracking}) {
    tfx::cockpit::view_control_state initial{.current{mode}, .tracking_complete{1}};
    initial.orbit.rotate(tfx::math::rotation_axis::heading, 0x6000);
    tfx::cockpit::view_control views{initial};
    views.enqueue(view_mode::look_far_left, 300);
    require(views.look_forward({.tracking_available{true}}), "head reset did not request a camera turn");
    tfx::cockpit::view_camera motion;
    for(int frame{0}; frame < 3; ++frame) {
      require(views.value().current == view_mode::virtual_cockpit, "click resumed a pending head turn or padlock");
      require(views.value().orbit.forward == tfx::math::attitude{}.forward, "click retained the old head direction");
      motion.advance(views, tracking);
      if(views.value().ready) views.consume();
    }
    require(!views.look_forward({.tracking_available{true}}), "centred free look advanced the underlying camera");
  }
  using tfx::cockpit::cockpit_artwork;
  using tfx::flight::player_aircraft;
  tfx::cockpit::view_pose pose;
  for(auto plane : {player_aircraft::eurofighter, player_aircraft::nighthawk, player_aircraft::raptor}) {
    for(uint8_t phase : std::array<uint8_t, 2>{0, 3}) {
      auto const expected{plane == player_aircraft::nighthawk && phase == 3 ? cockpit_artwork::forward : cockpit_artwork::rear};
      // The native camera changes entry at +/-45 degrees even during a
      // keyboard turn. Crossing that boundary must keep the same interior.
      for(unsigned int native : {19u, 20u}) {
        pose.player_model_entry = native + phase;
        require(pose.visible_cockpit(plane, phase) == expected, "head turn switched cockpit geometry or lost refuelling equipment");
      }
      pose.player_model_entry = 21u + phase;
      require(!pose.visible_cockpit(plane, phase), "external aircraft selected cockpit artwork");
      pose.player_model_entry.reset();
      require(!pose.visible_cockpit(plane, phase), "hidden aircraft selected cockpit artwork");
    }
  }
  mouse_orbit whole;
  mouse_orbit fractional;
  whole.select(view_mode::chase);
  fractional.select(view_mode::chase);
  whole.scroll(1);
  for(int i{0}; i < 4; ++i) fractional.scroll(.25);
  close(whole.apply(original, context, missile).position, fractional.apply(original, context, missile).position, "fractional wheel input changed zoom speed");
  vec3d const target{vec3d{context.position_q8} / 256.0};
  auto const distance{[&](tfx::render::camera const &camera){
    auto delta{camera.position - target};
    return std::sqrt(delta.dot(delta));
  }};
  whole.scroll(1e9);
  auto const nearest{whole.apply(original, context, missile)};
  require(std::isfinite(distance(nearest)) && distance(nearest) > 0 && nearest.near_distance > 0, "zoom limit crossed the subject or near plane");
  whole.scroll(-1);
  require(distance(whole.apply(original, context, missile)) > distance(nearest), "zoom-in bound swallowed reverse scrolling");
  whole.scroll(-1e9);
  auto const farthest{whole.apply(original, context, missile)};
  require(std::isfinite(distance(farthest)) && distance(farthest) > distance(original), "zoom-out bound overflowed or reversed direction");
  whole.scroll(1);
  require(distance(whole.apply(original, context, missile)) < distance(farthest), "zoom-out bound swallowed reverse scrolling");
  for(auto mode : {view_mode::cockpit, view_mode::designator, view_mode::missile_infrared}) {
    whole.select(mode);
    whole.scroll(10);
    close(whole.apply(original, context, missile).position, original.position, "external wheel zoom leaked into an internal camera");
  }
  std::cout << "External mouse orbit and zoom: screen axes, pivot, FOV, wheel directions/bounds/fractions, tracking, reset and internal-view exclusion passed\n";
}
