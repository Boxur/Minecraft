#ifndef WINDOW_HPP_
#define WINDOW_HPP_
#include "mc/result.hpp"
#include "mc/vulkan.hpp"
#include <X11/X.h>
#include <X11/Xlib.h>
#include <cstdint>
#include <string>

namespace mc {

class Window {

public:
  Window();
  Window(std::uint32_t width, std::uint32_t height);
  Window(std::string name);
  Window(std::uint32_t width, std::uint32_t height, std::string name);
  ~Window();

  auto GetNextEvent() -> XEvent;

  auto GetPendingEventsCount() -> int;

  auto width() const -> std::uint32_t;
  auto height() const -> std::uint32_t;
  auto name() const -> std::string;
  auto display() const -> const Display *;

  auto VulkanLoopStuff() -> Result<void>;

private:
  std::uint32_t width_;
  std::uint32_t height_;
  std::string name_;
  Display *display_{nullptr};
  ::Window window_;
  Atom vm_delete_window_;

  Vulkan vulkan_;
};

} // namespace mc

#endif
