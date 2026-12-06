#ifndef WINDOW_HPP_
#define WINDOW_HPP_
#include "mc/vulkan.hpp"
#include <X11/X.h>
#include <X11/Xlib.h>
#include <cstdint>
#include <string>

namespace mc {
class Window {
  std::uint32_t width_;
  std::uint32_t height_;
  std::string name_;
  Display *display_;
  ::Window window_;
  Atom vm_delete_window_;

  Vulkan vulkan_;

  void Setup();

public:
  Window();
  Window(std::uint32_t width, std::uint32_t height);
  Window(std::string name);
  Window(std::uint32_t width, std::uint32_t height, std::string name);
  ~Window();

  XEvent GetNextEvent();

  std::uint32_t width() const;
  std::uint32_t height() const;
  std::string name() const;
  const Display *display() const;
};
} // namespace mc

#endif
