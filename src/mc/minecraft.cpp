#include "mc/minecraft.hpp"
#include "mc/window.hpp"
#include <print>

namespace mc {

Minecraft::Minecraft() : window_("Boxur::Minecraft") {}

Minecraft::~Minecraft() {}

auto Minecraft::Run() -> void {
  while (true) {
    auto event = window_.GetNextEvent();
    std::println("Event type number: {}", event.type);
    if (event.type == 33)
      break;
  }
}

} // namespace mc
