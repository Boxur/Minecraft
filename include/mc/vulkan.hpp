#ifndef VULKAN_HPP_
#define VULKAN_HPP_

#define VK_USE_PLATFORM_XLIB_KHR

#include "vulkan/vulkan.hpp"
#include <X11/X.h>
#include <X11/Xlib.h>
#include <string>

namespace mc {
class Vulkan {
  std::string app_name_;

  vk::Instance instance_;

  vk::SurfaceKHR surface_;

  void CreateSurface(Display *display, ::Window window);
  inline void DestroySurface();
  void CreateInstance();
  inline void DestroyInstance();

public:
  Vulkan();
  ~Vulkan();
  void Setup(std::string app_name, Display *display, Window window);
  void UnregisterX11();
};
} // namespace mc

#endif
