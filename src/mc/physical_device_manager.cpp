#include "mc/physical_device_manager.hpp"
#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <print>
#include <tuple>
#include <vector>
#include <vulkan/vulkan.hpp>
#include <vulkan/vulkan_enums.hpp>
#include <vulkan/vulkan_handles.hpp>
#include <vulkan/vulkan_structs.hpp>

namespace mc {

auto PhysicalDeviceManager::GetPhysicalDevices(const vk::Instance &instance)
    -> std::vector<vk::PhysicalDevice> {
  return instance.enumeratePhysicalDevices();
}

auto PhysicalDeviceManager::IsPhysicalDeviceDiscreteGPU(
    const vk::PhysicalDevice &device) -> bool {
  vk::PhysicalDeviceProperties2 physical_device_properties_buffer =
      device.getProperties2();
  const vk::PhysicalDeviceProperties &properties =
      physical_device_properties_buffer.properties;
  if (properties.deviceType == vk::PhysicalDeviceType::eDiscreteGpu) {
    return true;
  }
  return false;
}

auto PhysicalDeviceManager::GetPhysicalDeviceQueueFamilyProperties(
    const vk::PhysicalDevice &device)
    -> std::vector<vk::QueueFamilyProperties2> {
  return device.getQueueFamilyProperties2();
}

auto PhysicalDeviceManager::ChooseGraphicsQueueFamily(
    const std::vector<vk::QueueFamilyProperties2> &queue_families)
    -> std::optional<std::size_t> {

  for (std::size_t i = 0; i < queue_families.size(); ++i) {
    const auto &queue_family_properties =
        queue_families[i].queueFamilyProperties;
    if (queue_family_properties.queueFlags | vk::QueueFlagBits::eGraphics)
      return i;
  }

  return {};
}

auto PhysicalDeviceManager::ChooseSurfaceQueueFamily(
    const vk::PhysicalDevice &device, std::size_t queue_family_count,
    vk::SurfaceKHR surface) -> std::optional<std::size_t> {

  for (std::size_t i{}; i < queue_family_count; ++i) {
    vk::Bool32 supported{device.getSurfaceSupportKHR(i, surface)};
    if (supported == vk::True)
      return i;
  }
  return {};
}

auto PhysicalDeviceManager::CalculatePhysicalDeviceInfo(
    const vk::PhysicalDevice &device, vk::SurfaceKHR surface)
    -> std::tuple<std::uint8_t, std::size_t, std::size_t> {
  std::uint8_t score{};
  std::size_t graphics_queue_family{};
  std::size_t surface_queue_family{};

  if (IsPhysicalDeviceDiscreteGPU(device))
    score |= 0b0001;

  auto queue_families{GetPhysicalDeviceQueueFamilyProperties(device)};

  if (auto queue_family = ChooseGraphicsQueueFamily(queue_families)) {
    score |= 0b0010;
    graphics_queue_family = queue_family.value();
  }

  if (auto queue_family =
          ChooseSurfaceQueueFamily(device, queue_families.size(), surface)) {
    score |= 0b0100;
    surface_queue_family = queue_family.value();
  }

  return {score, graphics_queue_family, surface_queue_family};
}

auto PhysicalDeviceManager::ChoosePhysicalDevice(
    const std::vector<vk::PhysicalDevice> &devices, vk::SurfaceKHR surface)
    -> std::expected<std::tuple<vk::PhysicalDevice, std::size_t, std::size_t>,
                     std::string> {

  std::pair<std::uint8_t,
            std::tuple<vk::PhysicalDevice, std::size_t, std::size_t>>
      best{};

  for (const auto &device : devices) {
    const auto info{CalculatePhysicalDeviceInfo(device, surface)};
    const std::uint8_t score = std::get<0>(info);
    if (score > best.first)
      best = {score, {device, std::get<1>(info), std::get<2>(info)}};
  }
  if (best.first < 6)
    return std::unexpected{"No suitable GPU"};
  return best.second;
}

}; // namespace mc
