#include <cstdlib>
#include <iostream>
#include <fstream>
#include <string_view>
#include <stdexcept>
#include "cockpit/hud_glass.h"

int main(int const argc, char const *const argv[]) try {
  bool const fixture{argc == 3 && std::string_view{argv[1]} == "--fixture"};
  if(argc != 1 && !fixture) throw std::runtime_error{"usage: hud_glass_probe [--fixture FILE]"};
  std::ifstream file;
  if(fixture) {
    file.open(argv[2]);
    if(!file) throw std::runtime_error{"cannot open HUD glass fixture"};
  }
  auto &input{fixture ? file : std::cin};
  unsigned int index{0};
  vec2<int16_t> offset;
  while(input >> offset.x >> offset.y) {
    tfx::render::framebuffer image, coverage;
    for(unsigned int i{0}; i != image.pixels.size(); ++i) image.pixels[i] = static_cast<uint8_t>(i);
    tfx::cockpit::draw_hud_glass(image, offset, &coverage);
    if(fixture) {
      uint64_t expected;
      if(!(input >> expected)) throw std::runtime_error{"incomplete HUD glass fixture"};
      uint64_t actual{14695981039346656037ull};
      for(auto const *pixels : {&image.pixels, &coverage.pixels}) {
        for(auto const byte : *pixels) actual = (actual ^ byte) * 1099511628211ull;
      }
      if(actual != expected) throw std::runtime_error{"HUD glass fixture mismatch at " + std::to_string(index)};
    } else {
      std::cout.write(reinterpret_cast<char const *>(image.pixels.data()), image.pixels.size());
      std::cout.write(reinterpret_cast<char const *>(coverage.pixels.data()), coverage.pixels.size());
    }
    ++index;
  }
  if(!input.eof() || (fixture && !index)) throw std::runtime_error{"invalid HUD glass input"};
  return EXIT_SUCCESS;
} catch(std::exception const &error) {
  std::cerr << "ERROR: " << error.what() << '\n';
  return EXIT_FAILURE;
}
