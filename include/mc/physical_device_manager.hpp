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
  [[nodiscard]] static auto GetPhysicalDevices(vk::Instance instance)
      -> std::vector<vk::PhysicalDevice>;

  [[nodiscard]] static auto
  IsPhysicalDeviceDiscreteGPU(vk::PhysicalDevice device) -> bool;

  [[nodiscard]] static auto
  GetPhysicalDeviceQueueFamilyProperties(vk::PhysicalDevice device)
      -> std::vector<vk::QueueFamilyProperties2>;

  [[nodiscard]] static auto ChooseGraphicsQueueFamily(
      std::span<vk::QueueFamilyProperties2> queue_families)
      -> std::optional<std::uint32_t>;

  [[nodiscard]] static auto ChooseSurfaceQueueFamily(
      vk::PhysicalDevice device, std::uint32_t queue_family_count,
      vk::SurfaceKHR surface) -> std::optional<std::uint32_t>;

  [[nodiscard]] static auto
  CalculatePhysicalDeviceInfo(vk::PhysicalDevice device, vk::SurfaceKHR surface)
      -> std::tuple<std::uint8_t, std::uint32_t, std::uint32_t>;

  [[nodiscard]] static auto
  ChoosePhysicalDevice(std::span<vk::PhysicalDevice> devices,
                       vk::SurfaceKHR surface)
      -> std::expected<
          std::tuple<vk::PhysicalDevice, std::uint32_t, std::uint32_t>,
          std::string>;
};

} // namespace mc

#endif
