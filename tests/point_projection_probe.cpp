#include <cstdlib>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include "render/point_projection.h"

namespace {
void check_ground_sight() {
  tfx::render::point_projection projection{
    .matrix{},
    .position_q16{-2 * 65536, -402 * 65536, -6 * 65536},
    .origin{159, 56},
    .focal_distance{201},
  };
  int constexpr unit{tfx::math::matrix_unit};
  projection.matrix.data = {0, 0, -unit, 0, unit, 0, unit, 0, 0};
  vec3<int32_t> const anchor{131070, -402, 196602};
  vec2<int> const pixel{209, 156};
  auto const hit{projection.ground_point(pixel, anchor)};
  if(!hit || *hit != vec3<int32_t>{131874, 0, 196400} || projection.integer(*hit) != vec2<int16_t>{pixel}) throw std::runtime_error{"ground mark missed the HUD cross in wrapped world coordinates"};
  projection.focal_distance = 402;
  auto const zoomed{projection.ground_point(pixel, anchor)};
  if(!zoomed || *zoomed != vec3<int32_t>{132678, 0, 196400} || projection.integer(*zoomed) != vec2<int16_t>{pixel}) throw std::runtime_error{"ground mark missed the HUD cross at a different focal distance"};
  for(int const y : {55, 56, 57}) {
    if(projection.ground_point({159, y}, anchor)) throw std::runtime_error{"HUD marked the sky or a point beyond its projection range"};
  }
}
} // anonymous namespace

int main(int const argc, char const *const argv[]) try {
  check_ground_sight();
  std::ifstream fixture;
  if(argc == 2) {
    fixture.open(argv[1]);
    if(!fixture) throw std::runtime_error{"cannot open native point-projection fixture"};
  } else if(argc != 1) throw std::runtime_error{"point projection probe accepts an optional fixture"};
  std::istream &input{argc == 2 ? fixture : std::cin};
  unsigned int mode;
  unsigned int cases{0};
  while(input >> mode) {
    tfx::render::point_projection projection;
    vec3<int32_t> point;
    for(auto &value : projection.matrix.data) input >> value;
    input >> projection.position_q16.x >> projection.position_q16.y >> projection.position_q16.z >> point.x >> point.y >> point.z >> projection.origin.x >> projection.origin.y;
    if(!input) throw std::runtime_error{"incomplete point-projection input"};
    auto const screen{mode ? projection.fixed(point) : projection.integer(point)};
    int const valid{screen.has_value()};
    int const x{screen ? screen->x : -1};
    int const y{screen ? screen->y : -1};
    if(argc == 2) {
      int expected_valid;
      int expected_x;
      int expected_y;
      input >> expected_valid >> expected_x >> expected_y;
      if(!input || valid != expected_valid || x != expected_x || y != expected_y) throw std::runtime_error{"native point-projection fixture differs"};
    } else {
      std::cout << valid << ' ' << x << ' ' << y << '\n';
    }
    ++cases;
  }
  if(argc == 2) std::cout << cases << " native point-projection fixtures passed\n";
} catch(std::exception const &error) {
  std::cerr << error.what() << '\n';
  return EXIT_FAILURE;
}
