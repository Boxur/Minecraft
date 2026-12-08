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
  auto CreateInstance() -> void;
  auto CreateSurface(Display *display, ::Window window) -> void;

  auto CreateDeviceSingleQueue(
      std::tuple<vk::PhysicalDevice, std::uint32_t, std::uint32_t> device_info)
      -> void;
  auto CreateDeviceDoubleQueue(
      std::tuple<vk::PhysicalDevice, std::uint32_t, std::uint32_t> device_info)
      -> void;
  auto CreateDevice(
      std::tuple<vk::PhysicalDevice, std::uint32_t, std::uint32_t> device_info)
      -> void;

  auto CreateCommandPool() -> void;

public:
  Vulkan();
  ~Vulkan();
  auto Setup(std::string app_name, Display *display, Window window) -> void;
  auto UnregisterX11() -> void;

private:
  std::string app_name_{};

  vk::Instance instance_{};
  vk::SurfaceKHR surface_{};
  vk::Device device_{};
  vk::CommandPool command_pool_{};

  bool vulkan_internals_present_{false};
};

} // namespace mc

#endif
