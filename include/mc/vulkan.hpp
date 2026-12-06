#ifndef VULKAN_HPP_
#define VULKAN_HPP_

#define VK_USE_PLATFORM_XLIB_KHR

#include "vulkan/vulkan.hpp"
#include <X11/X.h>
#include <X11/Xlib.h>
#include <string>

namespace mc {

class Vulkan {
private:
  auto CreateSurface(Display *display, ::Window window) -> void;
  auto CreateInstance() -> void;

public:
  Vulkan();
  ~Vulkan();
  auto Setup(std::string app_name, Display *display, Window window) -> void;
  auto UnregisterX11() -> void;

private:
  std::string app_name_{};

  vk::Instance instance_{};
  vk::SurfaceKHR surface_{};

  bool instance_present_{false};
};

} // namespace mc

#endif
