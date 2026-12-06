#ifndef MINECRAFT_HPP_
#define MINECRAFT_HPP_

#include "mc/window.hpp"

namespace mc {

class Minecraft {
public:
  Minecraft();
  ~Minecraft();

  auto Run() -> void;

private:
  Window window_;
};

} // namespace mc

#endif
