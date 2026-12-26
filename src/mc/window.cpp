#include "mc/window.hpp"
#include "mc/vulkan.hpp"
#include <X11/X.h>
#include <X11/Xlib.h>
#include <filesystem>
#include <print>
#include <vulkan/vulkan.hpp>

namespace mc {

Window::Window() : Window(800, 600, "Window") {}

Window::Window(std::uint32_t width, std::uint32_t height)
    : Window(width, height, "Window") {}

Window::Window(std::string name) : Window(800, 600, name) {}

Window::Window(std::uint32_t width, std::uint32_t height, std::string name)
    : width_(width), height_(height), name_(name) {
  display_ = XOpenDisplay(nullptr);
  auto screen_number = XDefaultScreen(display_);
  ::Window root_window = XRootWindow(display_, screen_number);
  window_ = XCreateSimpleWindow(display_, root_window, 0, 0, width_, height_, 1,
                                0, 0);

  vm_delete_window_ = XInternAtom(display_, "WM_DELETE_WINDOW", False);
  XSetWMProtocols(display_, window_, &vm_delete_window_, 1);

  XSelectInput(display_, window_,
               KeyPress | KeyRelease | ButtonPress | ButtonRelease |
                   MotionNotify);
  XStoreName(display_, window_, name_.c_str());
  XMapWindow(display_, window_);
  if (const auto result =
          vulkan_.Init(name_, display_, window_,
                       std::filesystem::current_path() / "assets/vert.spv",
                       std::filesystem::current_path() / "assets/frag.spv");
      !result.has_value()) {

    vulkan_.UnregisterX11();

    std::println("Error while initializing Vulkan: {}",
                 result.error().error_message);
  }
}

Window::~Window() {
  vulkan_.UnregisterX11();

  XUnmapWindow(display_, window_);
  XCloseDisplay(display_);
}

auto Window::GetNextEvent() -> XEvent {
  XEvent event{};
  XNextEvent(display_, &event);
  return event;
}

auto Window::GetPendingEventsCount() -> int { return XPending(display_); }

auto Window::width() const -> std::uint32_t { return width_; }
auto Window::height() const -> std::uint32_t { return height_; }
auto Window::name() const -> std::string { return name_; }
auto Window::display() const -> const Display * { return display_; }

auto Window::VulkanLoopStuff() -> Result<void> {
  if (const auto result = vulkan_.DoLoopStuff(); !result.has_value())
    return Error{std::format("Error whild doing vulkan loop stuff: {}",
                             result.error().error_message)};

  return {};
}

} // namespace mc
