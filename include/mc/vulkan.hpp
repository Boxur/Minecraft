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
  using XWindow = ::Window;
  using XDisplay = ::Display;

public:
  Vulkan() = default;

  /**************************************************************************
   * For now delete to prevent moving/copying I will decide what to do with *
   * those later                                                            *
   **************************************************************************/

  Vulkan(const Vulkan &) = delete;

  Vulkan(Vulkan &&) = delete;

  auto operator=(const Vulkan &) = delete;

  auto operator=(Vulkan &&) = delete;

  /**************************************************************************/

  ~Vulkan();

  auto Init(std::string app_name, XDisplay *display, XWindow window) -> void;

  auto UnregisterX11() -> void;

private:
  /************
   * INSTANCE *
   ************/

  auto CreateInstance() -> void;

  /***********
   * SURFACE *
   ***********/

  auto CreateSurface(XDisplay *display, XWindow window) -> void;

  /**********
   * DEVICE *
   **********/
  struct PhysicalDevice;
  struct PhysicalDeviceInfo;

  auto CreateDevice() -> void;

  [[nodiscard]] auto ChoosePhysicalDevice() const
      -> std::expected<PhysicalDevice, std::string>;

  [[nodiscard]] auto
  CalculatePhysicalDeviceInfo(vk::PhysicalDevice device) const
      -> PhysicalDeviceInfo;

  [[nodiscard]] auto
  IsPhysicalDeviceDiscreteGPU(vk::PhysicalDevice device) const -> bool;

  [[nodiscard]] auto ChooseGraphicsQueueFamily(
      std::span<vk::QueueFamilyProperties2> queue_families) const
      -> std::optional<std::uint32_t>;

  [[nodiscard]] auto
  ChooseSurfaceQueueFamily(vk::PhysicalDevice device,
                           std::uint32_t queue_family_count) const
      -> std::optional<std::uint32_t>;

  using SingleQueueIndex = std::uint32_t;

  struct DoubleQueueIndexes {
    std::uint32_t graphics_queue_index;
    std::uint32_t surface_queue_index;
  };

  using QueueIndex = std::variant<SingleQueueIndex, DoubleQueueIndexes>;

  struct PhysicalDevice {
    vk::PhysicalDevice device;
    QueueIndex queue_index;
    auto operator()(SingleQueueIndex queue_index)
        -> std::pair<vk::Device, QueueIndex>;
    auto operator()(DoubleQueueIndexes queue_indexes)
        -> std::pair<vk::Device, QueueIndex>;
  };

  struct PhysicalDeviceInfo {
    std::uint8_t score;
    std::optional<std::uint32_t> graphics_queue_index;
    std::optional<std::uint32_t> surface_queue_index;
    vk::PhysicalDevice physical_device;
  };

  /****************
   * COMMAND POOL *
   ****************/

  auto CreateCommandPools() -> void;

  auto CreateGraphicsCommandPool() -> vk::CommandPool;

  auto CreateSurfaceCommandPool() -> vk::CommandPool;

private:
  std::string app_name_{};

  vk::Instance instance_{};
  vk::SurfaceKHR surface_{};

  vk::Device device_;
  QueueIndex queue_index_;

  vk::CommandPool graphics_command_pool_{};
  vk::CommandPool surface_command_pool_{};

  bool initialized_{false};
};

} // namespace mc

#endif
