#include <cstdlib>
#include <fstream>
#include <iostream>
#include <string_view>
#include "resources/executable_tables.h"
#include "weapons/cannon_prediction.h"
#include "weapons/cannon_sight.h"

int main(int const argc, char const *const argv[]) try {
  if(argc == 3 && std::string_view{argv[1]} == "trajectory") {
    tfx::resources::executable_tables const tables{std::filesystem::path{argv[2]} / "TFX.DAT"};
    vec3<int32_t> anchor;
    vec3<tfx::math::angle> angles;
    int32_t speed;
    int16_t time;
    vec2<int32_t> bounds;
    while(std::cin >> anchor.x >> anchor.y >> anchor.z >> angles.x >> angles.y >> angles.z >> speed >> time >> bounds.x >> bounds.y) {
      auto const point{tfx::weapons::predict_cannon_at_time(tables.weapons[0], tfx::weapons::launch(tables.weapons[0], 0, anchor, angles, speed), time, bounds)};
      std::cout << point.x << ' ' << point.y << ' ' << point.z << '\n';
    }
    return EXIT_SUCCESS;
  }
  bool const fixture{argc == 3 && std::string_view{argv[1]} == "--fixture"};
  if(argc != 1 && !fixture) throw std::runtime_error{"usage: cannon_sight_probe [--fixture FILE | trajectory DATA_DIRECTORY]"};
  std::ifstream file;
  if(fixture) {
    file.open(argv[2]);
    if(!file) throw std::runtime_error{"cannot open cannon sight fixture"};
  }
  auto &input{fixture ? file : std::cin};
  vec3<int32_t> player, forward, target;
  vec3<tfx::math::angle> angles;
  int32_t speed;
  vec2<int32_t> bounds;
  unsigned int index{0};
  while(input >> player.x >> player.y >> player.z >> forward.x >> forward.y >> forward.z >> target.x >> target.y >> target.z >> angles.x >> angles.y >> angles.z >> speed >> bounds.x >> bounds.y) {
    auto const result{tfx::weapons::solve_cannon_sight(player, forward, target, angles, speed, bounds)};
    std::array<int, 6> const actual{result.has_value(), result ? result->range : 0, result ? result->time : 0,
      result ? result->correction.x : 0, result ? result->correction.y : 0, result ? result->correction.z : 0};
    if(fixture) {
      std::array<int, 6> expected;
      for(auto &value : expected) if(!(input >> value)) throw std::runtime_error{"incomplete cannon sight fixture"};
      if(actual != expected) throw std::runtime_error{"cannon sight fixture mismatch at " + std::to_string(index)};
    } else {
      for(unsigned int i{0}; i != actual.size(); ++i) std::cout << (i ? " " : "") << actual[i];
      std::cout << '\n';
    }
    ++index;
  }
  if(!input.eof()) throw std::runtime_error{"invalid cannon sight input"};
  if(fixture && !index) throw std::runtime_error{"empty cannon sight fixture"};
  return EXIT_SUCCESS;
} catch(std::exception const &error) {
  std::cerr << "ERROR: " << error.what() << '\n';
  return EXIT_FAILURE;
}
