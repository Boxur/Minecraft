#ifndef MINECRAFT_HPP_
#define MINECRAFT_HPP_

#include "mc/window.hpp"

namespace mc {
class Minecraft {
  Window window_;

public:
  Minecraft();
  ~Minecraft();

  void Run();
};
} // namespace mc

#endif
