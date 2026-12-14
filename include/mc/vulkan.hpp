#ifndef VULKAN_HPP_
#define VULKAN_HPP_

#define VK_USE_PLATFORM_XLIB_KHR

#include "vulkan/vulkan.hpp"

#include <X11/X.h>
#include <X11/Xlib.h>

#include <expected>
#include <string>
#include <variant>

namespace mc {

class Vulkan {
private:
  using XWindow = ::Window;
  using XDisplay = ::Display;

  using SingleQueue = std::uint32_t;

  struct DoubleQueue {
    std::uint32_t graphics_queue_index;
    std::uint32_t surface_queue_index;
  };

  struct PhysicalDevice {
    vk::PhysicalDevice device;
    std::variant<SingleQueue, DoubleQueue> queue_index;
    auto operator()(SingleQueue queue_index) -> vk::Device;
    auto operator()(DoubleQueue queue_indexes) -> vk::Device;
  };

  struct PhysicalDeviceInfo {
    std::uint8_t score;
    std::optional<std::uint32_t> graphics_queue_index;
    std::optional<std::uint32_t> surface_queue_index;
    vk::PhysicalDevice physical_device;
  };

private:
  auto CreateInstance() -> void;
  auto CreateSurface(XDisplay *display, XWindow window) -> void;

  auto CreateDevice(PhysicalDevice device_info) -> void;

  [[nodiscard]] auto
  IsPhysicalDeviceDiscreteGPU(vk::PhysicalDevice device) const -> bool;

  [[nodiscard]] auto ChooseGraphicsQueueFamily(
      std::span<vk::QueueFamilyProperties2> queue_families) const
      -> std::optional<std::uint32_t>;

  [[nodiscard]] auto
  ChooseSurfaceQueueFamily(vk::PhysicalDevice device,
                           std::uint32_t queue_family_count) const
      -> std::optional<std::uint32_t>;

  [[nodiscard]] auto
  CalculatePhysicalDeviceInfo(vk::PhysicalDevice device) const
      -> PhysicalDeviceInfo;

  [[nodiscard]] auto
  ChoosePhysicalDevice(std::span<vk::PhysicalDevice> devices) const
      -> std::expected<PhysicalDevice, std::string>;

  auto CreateCommandPool() -> void;

public:
  Vulkan();
  ~Vulkan();
  auto Setup(std::string app_name, XDisplay *display, XWindow window) -> void;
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
