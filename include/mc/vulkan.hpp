#ifndef VULKAN_HPP_
#define VULKAN_HPP_

#define VK_USE_PLATFORM_XLIB_KHR

#include "mc/result.hpp"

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

  auto Init(std::string_view app_name, XDisplay *display, XWindow window)
      -> Result<void>;

  auto UnregisterX11() -> void;

private:
  /************
   * INSTANCE *
   ************/

  auto CreateInstance(std::string_view app_name) -> Result<void>;

  /***********
   * SURFACE *
   ***********/

  auto CreateSurface(XDisplay *display, XWindow window) -> Result<void>;

  /**********
   * DEVICE *
   **********/
  struct PhysicalDevice;
  struct PhysicalDeviceInfo;

  auto CreateDevice() -> Result<void>;

  auto ChoosePhysicalDevice() const -> Result<PhysicalDevice>;

  auto CalculatePhysicalDeviceInfo(vk::PhysicalDevice device) const
      -> Result<PhysicalDeviceInfo>;

  [[nodiscard]] auto
  IsPhysicalDeviceDiscreteGPU(vk::PhysicalDevice device) const -> bool;

  [[nodiscard]] auto ChooseGraphicsQueueFamily(
      std::span<vk::QueueFamilyProperties2> queue_families) const
      -> std::optional<std::uint32_t>;

  auto ChooseSurfaceQueueFamily(vk::PhysicalDevice device,
                                std::uint32_t queue_family_count) const
      -> Result<std::optional<std::uint32_t>>;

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

  /*************
   * SWAPCHAIN *
   *************/

  auto CreateSwapchain() -> Result<void>;

  /****************
   * COMMAND POOL *
   ****************/

  auto CreateCommandPools() -> Result<void>;

  auto CreateGraphicsCommandPool() -> Result<vk::CommandPool>;

  auto CreateSurfaceCommandPool() -> Result<vk::CommandPool>;

  /******************
   * COMMAND BUFFER *
   ******************/

  auto CreateCommandBuffers() -> Result<void>;

  auto CreateGraphicsCommandBuffer() -> Result<vk::CommandBuffer>;

  auto CreateSurfaceCommandBuffer() -> Result<vk::CommandBuffer>;

private:
  std::optional<vk::Instance> instance_{};
  std::optional<vk::SurfaceKHR> surface_{};

  std::optional<vk::PhysicalDevice> physical_device_;
  std::optional<vk::Device> device_;
  std::optional<QueueIndex> queue_index_;

  std::optional<vk::SwapchainKHR> swapchain_{};

  std::optional<vk::CommandPool> graphics_command_pool_{};
  std::optional<vk::CommandPool> surface_command_pool_{};

  std::optional<vk::CommandBuffer> graphics_command_buffer_{};
  std::optional<vk::CommandBuffer> surface_command_buffer_{};
};

} // namespace mc

#endif
