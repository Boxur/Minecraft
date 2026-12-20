#include "mc/vulkan.hpp"

#include <X11/X.h>
#include <X11/Xlib.h>

#include <array>
#include <cstdlib>
#include <print>
#include <ranges>
#include <tuple>
#include <variant>

#include <vulkan/vulkan.hpp>
#include <vulkan/vulkan_enums.hpp>
#include <vulkan/vulkan_funcs.hpp>
#include <vulkan/vulkan_handles.hpp>
#include <vulkan/vulkan_structs.hpp>

namespace mc {

Vulkan::~Vulkan() { UnregisterX11(); }

auto Vulkan::Init(std::string app_name, Display *display, Window window)
    -> void {
  app_name_ = app_name;
  CreateInstance();
  CreateSurface(display, window);
  CreateDevice();
  CreateCommandPools();

  initialized_ = true;
}

auto Vulkan::UnregisterX11() -> void {
  if (!initialized_)
    return;

  device_.destroyCommandPool(surface_command_pool_);
  device_.destroyCommandPool(graphics_command_pool_);

  device_.destroy();

  instance_.destroySurfaceKHR(surface_);

  instance_.destroy();

  initialized_ = false;
}

/************
 * INSTANCE *
 ************/

auto Vulkan::CreateInstance() -> void {

  std::array<const char *, 2> extentions{vk::KHRSurfaceExtensionName,
                                         vk::KHRXlibSurfaceExtensionName};
  std::array<const char *, 1> layers{"VK_LAYER_KHRONOS_validation"};

  vk::ApplicationInfo application_info{
      app_name_.c_str(), vk::makeApiVersion(0, 1, 0, 0), "No Engine",
      vk::makeApiVersion(0, 1, 0, 0), vk::ApiVersion14};

  const vk::InstanceCreateInfo instance_create_info{{},
                                                    &application_info,
                                                    layers.size(),
                                                    layers.data(),
                                                    extentions.size(),
                                                    extentions.data()};

  auto result = vk::createInstance(&instance_create_info, nullptr, &instance_);
  if (result != vk::Result::eSuccess) [[unlikely]] {
    std::println("Error creating instance {}", static_cast<int>(result));
    std::abort();
  }
}

/***********
 * SURFACE *
 ***********/

auto Vulkan::CreateSurface(Display *display, Window window) -> void {
  vk::XlibSurfaceCreateInfoKHR create_info{{}, display, window};
  if (instance_.createXlibSurfaceKHR(&create_info, nullptr, &surface_) !=
      vk::Result::eSuccess) [[unlikely]] {
    std::println("Error creating surface");
    std::abort();
  }
}

/**********
 * DEVICE *
 **********/

auto Vulkan::CreateDevice() -> void {
  auto device = ChoosePhysicalDevice()
                    .or_else([](const std::string &err)
                                 -> std::expected<PhysicalDevice, std::byte> {
                      std::println("Error: {}", err);
                      std::abort();
                      return {};
                    })
                    .value();

  if (std::holds_alternative<SingleQueueIndex>(device.queue_index))
    std::println("single queue family: {}",
                 std::get<SingleQueueIndex>(device.queue_index));
  else
    std::println(
        "double queue family: {}",
        std::get<DoubleQueueIndexes>(device.queue_index).graphics_queue_index,
        std::get<DoubleQueueIndexes>(device.queue_index).surface_queue_index);

  std::tie(device_, queue_index_) = std::visit(device, device.queue_index);
}

auto Vulkan::ChoosePhysicalDevice() const
    -> std::expected<PhysicalDevice, std::string> {

  using ReturnType = std::expected<PhysicalDevice, std::string>;

  auto transformed = instance_.enumeratePhysicalDevices() |
                     std::views::transform([this](auto physical_device) {
                       return CalculatePhysicalDeviceInfo(physical_device);
                     });

  PhysicalDeviceInfo best = *std::ranges::max_element(
      transformed, [](auto a, auto b) { return a.score < b.score; });

  if (!best.graphics_queue_index.has_value() ||
      !best.surface_queue_index.has_value()) [[unlikely]]
    return std::unexpected{"No suitable GPU"};

  if (best.graphics_queue_index.value() == best.surface_queue_index.value())
    return ReturnType({best.physical_device,
                       SingleQueueIndex{best.graphics_queue_index.value()}});
  return ReturnType({best.physical_device,
                     DoubleQueueIndexes{best.graphics_queue_index.value(),
                                        best.surface_queue_index.value()}});
}

auto Vulkan::CalculatePhysicalDeviceInfo(vk::PhysicalDevice device) const
    -> PhysicalDeviceInfo {

  std::uint8_t score{};
  std::optional<std::uint32_t> graphics_queue_family{};
  std::optional<std::uint32_t> surface_queue_family{};

  if (IsPhysicalDeviceDiscreteGPU(device))
    score |= 0b0001;

  auto queue_families{device.getQueueFamilyProperties2()};

  if (auto queue_family = ChooseGraphicsQueueFamily(queue_families)) {
    score |= 0b0010;
    graphics_queue_family = queue_family;
  }

  if (auto queue_family =
          ChooseSurfaceQueueFamily(device, queue_families.size())) {
    score |= 0b0100;
    surface_queue_family = queue_family;
  }

  return {score, graphics_queue_family, surface_queue_family, device};
}

auto Vulkan::IsPhysicalDeviceDiscreteGPU(vk::PhysicalDevice device) const
    -> bool {

  vk::PhysicalDeviceProperties2 physical_device_properties_buffer =
      device.getProperties2();

  const vk::PhysicalDeviceProperties &properties =
      physical_device_properties_buffer.properties;

  if (properties.deviceType == vk::PhysicalDeviceType::eDiscreteGpu) {
    return true;
  }

  return false;
}

auto Vulkan::ChooseGraphicsQueueFamily(
    std::span<vk::QueueFamilyProperties2> queue_families) const
    -> std::optional<std::uint32_t> {

  for (std::uint32_t i{}; i < queue_families.size(); ++i) {

    const auto &queue_family_properties =
        queue_families[i].queueFamilyProperties;

    if (queue_family_properties.queueFlags | vk::QueueFlagBits::eGraphics)
      return i;
  }

  return {};
}

auto Vulkan::ChooseSurfaceQueueFamily(vk::PhysicalDevice device,
                                      std::uint32_t queue_family_count) const
    -> std::optional<std::uint32_t> {

  for (std::uint32_t i{}; i < queue_family_count; ++i) {

    vk::Bool32 supported{device.getSurfaceSupportKHR(i, surface_)};

    if (supported == vk::True)
      return i;
  }

  return {};
}

auto Vulkan::PhysicalDevice::operator()(SingleQueueIndex queue_index)
    -> std::pair<vk::Device, QueueIndex> {
  std::array<float, 2> queues_priorities = {1.0f, 1.0f};

  std::array<vk::DeviceQueueCreateInfo, 1> queue_create_infos{
      vk::DeviceQueueCreateInfo{
          {}, queue_index, queues_priorities.size(), queues_priorities.data()}};

  std::array<const char *, 0> device_extensions{};
  vk::DeviceCreateInfo device_create_info{
      {},      queue_create_infos.size(), queue_create_infos.data(), 0,
      nullptr, device_extensions.size(),  device_extensions.data(),  nullptr};

  return {device.createDevice(device_create_info), queue_index};
}

auto Vulkan::PhysicalDevice::operator()(DoubleQueueIndexes queue_indexes)
    -> std::pair<vk::Device, QueueIndex> {
  std::array<float, 1> graphics_queues_priorities = {1.0f};
  std::array<float, 1> surface_queues_priorities = {1.0f};

  std::array<vk::DeviceQueueCreateInfo, 2> queue_create_infos{
      vk::DeviceQueueCreateInfo{{},
                                queue_indexes.graphics_queue_index,
                                graphics_queues_priorities.size(),
                                graphics_queues_priorities.data()},

      vk::DeviceQueueCreateInfo{{},
                                queue_indexes.surface_queue_index,
                                surface_queues_priorities.size(),
                                surface_queues_priorities.data()}};

  std::array<const char *, 0> device_extensions{};
  vk::DeviceCreateInfo device_create_info{
      {},      queue_create_infos.size(), queue_create_infos.data(), 0,
      nullptr, device_extensions.size(),  device_extensions.data(),  nullptr};

  return {device.createDevice(device_create_info), queue_indexes};
}

/****************
 * COMMAND POOL *
 ****************/

auto Vulkan::CreateCommandPools() -> void {

  graphics_command_pool_ = CreateGraphicsCommandPool();
  surface_command_pool_ = CreateSurfaceCommandPool();
}

auto Vulkan::CreateGraphicsCommandPool() -> vk::CommandPool {

  auto queue_index =
      std::holds_alternative<SingleQueueIndex>(queue_index_)
          ? std::get<SingleQueueIndex>(queue_index_)
          : std::get<DoubleQueueIndexes>(queue_index_).graphics_queue_index;

  auto command_pool_create_info = vk::CommandPoolCreateInfo{{}, queue_index};

  return device_.createCommandPool(command_pool_create_info);
}

auto Vulkan::CreateSurfaceCommandPool() -> vk::CommandPool {

  auto queue_index =
      std::holds_alternative<SingleQueueIndex>(queue_index_)
          ? std::get<SingleQueueIndex>(queue_index_)
          : std::get<DoubleQueueIndexes>(queue_index_).surface_queue_index;

  auto command_pool_create_info = vk::CommandPoolCreateInfo{{}, queue_index};

  return device_.createCommandPool(command_pool_create_info);
}

} // namespace mc
