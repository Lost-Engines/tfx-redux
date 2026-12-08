#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <set>
#include <stdexcept>
#include "presentation/arming_screen.h"
#include "render/view_settings.h"

namespace {
void require(bool const value, char const *message) {
  if(!value) throw std::runtime_error{message};
}
}

int main(int const argc, char const *const argv[]) try {
  if(argc != 3) throw std::runtime_error{"usage: redux_arming_probe DATA_DIRECTORY OUTPUT_DIRECTORY"};
  std::filesystem::path const data{argv[1]};
  std::filesystem::path const output{argv[2]};
  std::filesystem::create_directories(output);
  tfx::resources::archive const game{tfx::resources::find_game_archive(data)};
  tfx::resources::executable_tables const tables{data / "TFX.DAT"};
  for(unsigned int craft{1}; craft <= 3; ++craft) {
    auto const type{static_cast<tfx::flight::player_aircraft>(craft)};
    tfx::weapons::armament inventory{type, tables.weapons, tables.arming};
    tfx::presentation::arming_preview preview{game, tables, type};
    preview.start();
    for(int frame{0}; frame != 90; ++frame) preview.advance();
    tfx::render::software_renderer renderer{tables};
    tfx::presentation::arming_controller placement{inventory, tables.arming_art(), 0};
    auto const visible_mounts{[&](tfx::math::angle turn){
      std::set<unsigned int> result;
      for(unsigned int weapon{1}; weapon != tables.weapons.size(); ++weapon) {
        placement.choose(static_cast<tfx::weapons::weapon_id>(weapon));
        if(placement.state().mode != tfx::presentation::arming_mode::placing) continue;
        auto pose{placement.state()};
        pose.angles.y += turn;
        preview.draw_models(renderer, pose, inventory, placement.previews());
        for(int y{12}; y < 180; y += 3) {
          for(int x{12}; x < 200; x += 3) {
            auto const picked{preview.pick_cursor({static_cast<int16_t>(x), static_cast<int16_t>(y)})};
            if(picked) {
              require(placement.previews()[*picked], "incompatible pylon intercepted the pointer");
              result.insert(*picked);
            }
          }
        }
      }
      placement.cancel();
      return result;
    }};
    auto const mounts{visible_mounts(0)};
    auto const rotated{visible_mounts(0x4000)};
    require(mounts.size() >= 4 && rotated.size() >= 4, "too few visible pylons could be picked before or after rotation");
    if(type == tfx::flight::player_aircraft::nighthawk) {
      for(auto const &size : {vec2<int>{320, 200}, vec2<int>{913, 617}, vec2<int>{1920, 1200}}) {
        renderer.output.resize(size);
        renderer.clipping = tfx::render::raster_clip::pixels({0, 0}, size - vec2<int>{1, 1});
        placement.choose(tfx::weapons::weapon_id::csw);
        preview.draw_models(renderer, placement.state(), inventory, placement.previews());
        // Just outside the two red CSW wireframes with the bay fully open.
        require(preview.pick_cursor({76, 114}) == 7u && preview.pick_cursor({105, 114}) == 0u,
          "both Nighthawk bays must accept clicks beside their visible outlines");
        require(!preview.pick_cursor({60, 114}), "empty wing area selected an internal pylon");
        placement.advance({76, 114}, {0, 0}, 1, preview.pick_cursor({76, 114}));
        for(auto const slot : {0u, 7u}) require(inventory.pylons[slot].weapon == std::to_underlying(tfx::weapons::weapon_id::csw), "CSW pair was not fitted");
        preview.draw_models(renderer, placement.state(), inventory, placement.previews());
        require(!preview.pick_cursor({76, 114}), "a full bay still offered placement");
        placement.advance({76, 114}, {0, 0}, 0);
        placement.advance({42, 188}, {0, 0}, 1);                              // Top-left pixel of Clear Pylon.
        require(placement.state().mode == tfx::presentation::arming_mode::clearing, "toolbar ignored a click during placement");
        preview.draw_models(renderer, placement.state(), inventory, placement.previews());
        auto const loaded{preview.pick_cursor({81, 114})};
        require(loaded.has_value(), "the fitted CSW could not be selected for removal");
        placement.advance({81, 114}, {0, 0}, 0);
        placement.advance({81, 114}, {0, 0}, 1, loaded);
        require(!inventory.pylons[0].count && !inventory.pylons[7].count, "Clear Pylon left a CSW behind");
        placement.advance({81, 114}, {0, 0}, 0);
        placement.cancel();
      }
      renderer.output.resize({320, 200});
      renderer.clipping = tfx::render::raster_clip::pixels({0, 0}, {319, 199});
    }
    {
      vec2<int> const size{913, 617};
      renderer.output.resize(size);
      renderer.clipping = tfx::render::raster_clip::pixels({0, 0}, size - vec2<int>{1, 1});
      vec2d const pointer{202.7, 191.4};
      auto const hotspot{tfx::render::interface_layout{size}.project(pointer)};
      tfx::presentation::arming_state idle;
      for(unsigned int pulse{0}; pulse < 256; pulse += 8) {
        idle.pulse = static_cast<uint8_t>(pulse);
        renderer.output.pixels.fill(251);
        preview.draw_cursor(renderer, idle, pointer);
        vec2<int> tip{0, size.y};
        for(int y{static_cast<int>(hotspot.y) - 50}; y < std::min(size.y, static_cast<int>(hotspot.y) + 51); ++y) {
          for(int x{static_cast<int>(hotspot.x) - 50}; x < std::min(size.x, static_cast<int>(hotspot.x) + 51); ++x) {
            if(x - y > tip.x - tip.y && renderer.output.pixels[static_cast<size_t>(y * size.x + x)] != 251) tip = {x, y};
          }
        }
        require((vec2d{tip} - hotspot).length() <= 2.5, "the rotating cursor nose moved away from the pointer");
      }
      renderer.output.resize({320, 200});
      renderer.clipping = tfx::render::raster_clip::pixels({0, 0}, {319, 199});
    }
    bool placed{false};
    for(unsigned int weapon{1}; weapon < tables.weapons.size() && !placed; ++weapon) {
      placement.choose(static_cast<tfx::weapons::weapon_id>(weapon));
      preview.draw_models(renderer, placement.state(), inventory, placement.previews());
      for(int y{12}; y < 180 && !placed; ++y) {
        for(int x{12}; x < 200 && !placed; ++x) {
          vec2<int16_t> const position{static_cast<int16_t>(x), static_cast<int16_t>(y)};
          auto const mount{preview.pick_cursor(position)};
          if(!mount || !inventory.can_fit(*mount, static_cast<tfx::weapons::weapon_id>(weapon))) continue;
          if(preview.pick_cursor({position.x, static_cast<int16_t>(position.y - 2)}) != mount) continue;
          placement.advance(position, {0, 0}, 1, mount);
          require(inventory.pylons[*mount].weapon == weapon && inventory.pylons[*mount].count, "clicking a visible mount did not attach the selected weapon");
          std::ofstream controls{output / ("controls-" + std::to_string(craft) + ".json")};
          controls << "{\"mount\":[" << x << ',' << y << "]";
          auto const first_store{weapon > 6 ? weapon - 5 : 1};
          auto const &row{tables.arming_art().rows[weapon - first_store]};
          controls << ",\"first_store\":" << first_store;
          controls << ",\"weapon\":[" << (row.minimum.x + row.maximum.x) / 2 << ',' << (row.minimum.y + row.maximum.y) / 2 << "]";
          for(auto const &region : tables.arming_art().regions) {
            if(region.action == tfx::presentation::arming_action::done || region.action == tfx::presentation::arming_action::defaults) controls << ",\"" << (region.action == tfx::presentation::arming_action::done ? "done" : "defaults") << "\":[" << (region.minimum.x + region.maximum.x) / 2 << ',' << (region.minimum.y + region.maximum.y) / 2 << ']';
          }
          controls << "}\n";
          placed = true;
        }
      }
    }
    require(placed, "no visible compatible pylon could be armed");
    require(placement.state().mode == tfx::presentation::arming_mode::placing, "fitting the store unexpectedly ended placement");
    placement.advance({208, 194}, {0, 0}, 0);
    placement.advance({208, 194}, {0, 0}, 1);                                // Bottom-right pixel of OK.
    require(placement.state().mode == tfx::presentation::arming_mode::complete, "OK ignored the visible button edge while a store was selected");
    tfx::presentation::arming_screen screen{game, tables, inventory, type, 0, tfx::presentation::arming_entry::preflight, {1200, 750}};
    for(unsigned int frame{0}; frame != 45; ++frame) screen.advance({100, 75}, {0, 0}, 0);
    screen.image().screenshot(output / ("arming-" + std::to_string(craft) + ".ppm"), screen.colours());
    screen.resize({913, 617});
    screen.advance({100, 75}, {0, 0}, 0);
    require(screen.image().size == vec2<int>{913, 617}, "arming view did not follow a resized window");
    screen.press(1);
    for(unsigned int frame{0}; frame != 45; ++frame) screen.advance({100, 75}, {0, 0}, 0);
    require(screen.cancelled(), "preflight Escape entered the mission");
    tfx::presentation::arming_controller rearm{inventory, tables.arming_art(), 0, tfx::presentation::arming_entry::rearming};
    rearm.press(1);
    require(rearm.state().mode == tfx::presentation::arming_mode::confirm_return, "rearming Escape skipped confirmation");
    rearm.press(0x31);
    require(rearm.state().mode == tfx::presentation::arming_mode::idle, "No did not return to rearming");
    rearm.press(1);
    rearm.press(0x15);
    require(rearm.state().mode == tfx::presentation::arming_mode::cancelled, "Yes did not leave rearming");
    std::cout << "Aircraft " << craft << ": " << mounts.size() << " pylons before rotation, " << rotated.size() << " after; Escape checks passed\n";
  }
  return EXIT_SUCCESS;
} catch(std::exception const &error) {
  std::cerr << error.what() << '\n';
  return EXIT_FAILURE;
}
