#include "mc/window.hpp"
#include "mc/vulkan.hpp"
#include <X11/X.h>
#include <X11/Xlib.h>
#include <vulkan/vulkan.hpp>

namespace mc {
void Window::Setup() {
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
  vulkan_.Setup(name_, display_, window_);
}

Window::Window()
    : width_(800), height_(600), name_("Window"), display_(nullptr) {
  Setup();
}

Window::Window(std::uint32_t width, std::uint32_t height)
    : width_(width), height_(height), name_("Window"), display_(nullptr) {
  Setup();
}

Window::Window(std::string name)
    : width_(800), height_(600), name_(name), display_(nullptr) {
  Setup();
}

Window::Window(std::uint32_t width, std::uint32_t height, std::string name)
    : width_(width), height_(height), name_(name), display_(nullptr) {
  Setup();
}

Window::~Window() {
  vulkan_.UnregisterX11();
  XUnmapWindow(display_, window_);
  XCloseDisplay(display_);
}

XEvent Window::GetNextEvent() {
  XEvent event{};
  XNextEvent(display_, &event);
  return event;
}

std::uint32_t Window::width() const { return width_; }
std::uint32_t Window::height() const { return height_; }
std::string Window::name() const { return name_; }
const Display *Window::display() const { return display_; }
} // namespace mc
