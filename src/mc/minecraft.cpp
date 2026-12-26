#include "mc/minecraft.hpp"
#include "mc/window.hpp"
#include <print>

namespace mc {

Minecraft::Minecraft() : window_("Boxur::Minecraft") {}

Minecraft::~Minecraft() {}

auto Minecraft::Run() -> void {
  bool running{true};
  while (running) {
    for (int i{}; i < window_.GetPendingEventsCount(); ++i) {
      auto event = window_.GetNextEvent();
      std::println("Event type number: {}", event.type);
      if (event.type == 33)
        running = false;
    }

    if (const auto result = window_.VulkanLoopStuff(); !result.has_value())
      std::println("Error while doing vulkan loop stuff: {}",
                   result.error().error_message);
  }
}

} // namespace mc
