#include "mc/minecraft.hpp"
#include "mc/vulkan.hpp"
#include "mc/window.hpp"
#include <X11/X.h>
#include <X11/Xlib.h>
#include <chrono>
#include <print>

namespace mc {

Minecraft::Minecraft() : window_("Boxur::Minecraft") {}

Minecraft::~Minecraft() {}

auto Minecraft::Run() -> void {
  bool running{true};
  auto second = std::chrono::high_resolution_clock::now();
  double avg{};
  std::size_t counter{};
  auto last = second;
  while (running) {
    for (int i{}; i < window_.GetPendingEventsCount(); ++i) {
      auto event = window_.GetNextEvent();
      // std::println("event type number: {}", event.type);

      if (event.type == ClientMessage) {

        if (event.xclient.message_type ==
            XInternAtom(window_.display(), "WM_PROTOCOLS", 0))
          switch (event.xclient.format) {
          case 8:
            std::println("event data 8: {}", event.xclient.data.b);
            break;
          case 16:
            std::println("event data 16: {}", event.xclient.data.s);
            break;
          case 32:
            if (static_cast<Atom>(event.xclient.data.l[0]) ==
                XInternAtom(window_.display(), "WM_DELETE_WINDOW", 0))
              running = false;
            else
              std::println(
                  "event data 32: {}",
                  XGetAtomName(window_.display(),
                               static_cast<Atom>(event.xclient.data.l[0])));
            break;
          }
      }

      if (event.type == ConfigureNotify)
        if (static_cast<int>(window_.width()) != event.xconfigure.width ||
            static_cast<int>(window_.height()) != event.xconfigure.height) {
          window_.Resize();
          window_.width() = event.xconfigure.width;
          window_.height() = event.xconfigure.height;
        }
    }

    if (const auto result = window_.VulkanLoopStuff(); !result.has_value())
      std::println("Error while doing vulkan loop stuff: {}",
                   result.error().error_message);

    if (std::chrono::high_resolution_clock::now() - second >
        std::chrono::seconds(1)) {
      std::println("mspf: {}", avg / counter);
      // avg = 0;
      // counter = 0;
      second = std::chrono::high_resolution_clock::now();
    }
    avg += std::chrono::duration_cast<std::chrono::nanoseconds>(
               std::chrono::high_resolution_clock::now() - last)
               .count();
    ++counter;
    last = std::chrono::high_resolution_clock::now();
  }
}

} // namespace mc
