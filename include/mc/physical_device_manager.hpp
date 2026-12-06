#ifndef PHYSICAL_DEVICE_MANAGER_
#define PHYSICAL_DEVICE_MANAGER_

#define VK_USE_PLATFORM_XLIB_KHR
#include "vulkan/vulkan.hpp"

#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <vector>

namespace mc {

class PhysicalDeviceManager {
public:
  [[nodiscard]] static auto GetPhysicalDevices(const vk::Instance &instance)
      -> std::vector<vk::PhysicalDevice>;

  [[nodiscard]] static auto
  IsPhysicalDeviceDiscreteGPU(const vk::PhysicalDevice &device) -> bool;

  [[nodiscard]] static auto
  GetPhysicalDeviceQueueFamilyProperties(const vk::PhysicalDevice &device)
      -> std::vector<vk::QueueFamilyProperties2>;

  [[nodiscard]] static auto ChooseGraphicsQueueFamily(
      const std::vector<vk::QueueFamilyProperties2> &queue_families)
      -> std::optional<std::size_t>;

  [[nodiscard]] static auto ChooseSurfaceQueueFamily(
      const vk::PhysicalDevice &device, std::size_t queue_family_count,
      vk::SurfaceKHR surface) -> std::optional<std::size_t>;

  [[nodiscard]] static auto
  CalculatePhysicalDeviceInfo(const vk::PhysicalDevice &device,
                              vk::SurfaceKHR surface)
      -> std::tuple<std::uint8_t, std::size_t, std::size_t>;

  [[nodiscard]] static auto
  ChoosePhysicalDevice(const std::vector<vk::PhysicalDevice> &devices,
                       vk::SurfaceKHR surface)
      -> std::expected<std::tuple<vk::PhysicalDevice, std::size_t, std::size_t>,
                       std::string>;
};

} // namespace mc

#endif
