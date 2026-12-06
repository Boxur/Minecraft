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
  [[nodiscard]] static std::vector<vk::PhysicalDevice>
  GetPhysicalDevices(const vk::Instance &instance);
  [[nodiscard]] static bool
  IsPhysicalDeviceDiscreteGPU(const vk::PhysicalDevice &device);
  [[nodiscard]] static std::vector<vk::QueueFamilyProperties2>
  GetPhysicalDeviceQueueFamilyProperties(const vk::PhysicalDevice &device);
  [[nodiscard]] static std::optional<std::size_t> ChooseGraphicsQueueFamily(
      const std::vector<vk::QueueFamilyProperties2> &queue_families);
  [[nodiscard]] static std::optional<std::size_t>
  ChooseSurfaceQueueFamily(const vk::PhysicalDevice &device,
                           std::size_t queue_family_count,
                           vk::SurfaceKHR surface);
  [[nodiscard]] static std::tuple<std::uint8_t, std::size_t, std::size_t>
  CalculatePhysicalDeviceInfo(const vk::PhysicalDevice &device,
                              vk::SurfaceKHR surface);
  [[nodiscard]] static auto
  ChoosePhysicalDevice(const std::vector<vk::PhysicalDevice> &devices,
                       vk::SurfaceKHR surface)
      -> std::expected<std::tuple<vk::PhysicalDevice, std::size_t, std::size_t>,
                       std::string>;
};
} // namespace mc

#endif
