#include "mc/vulkan.hpp"
#include "mc/result.hpp"

#include <X11/X.h>
#include <X11/Xlib.h>

#include <algorithm>
#include <array>
#include <cstdint>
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

auto Vulkan::Init(std::string_view app_name, Display *display, Window window)
    -> Result<void> {

  if (auto result = CreateInstance(app_name); !result.has_value()) [[unlikely]]
    return Error{std::format("Error while creating instance: {}",
                             result.error().error_message)};

  if (auto result = CreateSurface(display, window); !result.has_value())
      [[unlikely]]
    return Error{std::format("Error while creating surface: {}",
                             result.error().error_message)};

  if (auto result = CreateDevice(); !result.has_value()) [[unlikely]]
    return Error{std::format("Error while creating device: {}",
                             result.error().error_message)};

  if (auto result = CreateSwapchain(); !result.has_value()) [[unlikely]]
    return Error{std::format("Error while creating swapchain: {}",
                             result.error().error_message)};

  if (auto result = CreateCommandPools(); !result.has_value()) [[unlikely]]
    return Error{std::format("Error while creating command pools: {}",
                             result.error().error_message)};

  if (auto result = CreateCommandBuffers(); !result.has_value()) [[unlikely]]
    return Error{std::format("Error while creating command buffers: {}",
                             result.error().error_message)};

  return {};
}

auto Vulkan::UnregisterX11() -> void {
  if (surface_command_buffer_.has_value()) {
    device_->freeCommandBuffers(*surface_command_pool_, 1,
                                &*surface_command_buffer_);
    surface_command_buffer_ = {};
  }

  if (graphics_command_buffer_.has_value()) {
    device_->freeCommandBuffers(*graphics_command_pool_, 1,
                                &*graphics_command_buffer_);
    graphics_command_buffer_ = {};
  }

  if (surface_command_pool_.has_value()) {
    device_->destroyCommandPool(*surface_command_pool_);
    surface_command_pool_ = {};
  }

  if (graphics_command_pool_.has_value()) {
    device_->destroyCommandPool(*graphics_command_pool_);
    graphics_command_pool_ = {};
  }

  if (swapchain_.has_value()) {
    device_->destroySwapchainKHR(*swapchain_);
    swapchain_ = {};
  }

  if (queue_index_.has_value())
    queue_index_ = {};

  if (device_.has_value()) {
    device_->destroy();
    device_ = {};
  }

  if (physical_device_.has_value())
    physical_device_ = {};

  if (surface_.has_value()) {
    instance_->destroySurfaceKHR(*surface_);
    surface_ = {};
  }

  if (instance_.has_value()) {
    instance_->destroy();
    instance_ = {};
  }
}

/************
 * INSTANCE *
 ************/

auto Vulkan::CreateInstance(std::string_view app_name) -> Result<void> {

  std::array<const char *, 3> extentions{
      vk::KHRSurfaceExtensionName, vk::KHRXlibSurfaceExtensionName,
      vk::KHRGetSurfaceCapabilities2ExtensionName};
  std::array<const char *, 1> layers{"VK_LAYER_KHRONOS_validation"};

  vk::ApplicationInfo application_info{
      std::string(app_name).c_str(), vk::makeApiVersion(0, 1, 0, 0),
      "No Engine", vk::makeApiVersion(0, 1, 0, 0), vk::ApiVersion14};

  const vk::InstanceCreateInfo instance_create_info{{},
                                                    &application_info,
                                                    layers.size(),
                                                    layers.data(),
                                                    extentions.size(),
                                                    extentions.data()};

  vk::Instance instance{};

  if (auto result =
          vk::createInstance(&instance_create_info, nullptr, &instance);
      result != vk::Result::eSuccess) [[unlikely]]

    return Error{
        std::format("Error creating instance: {}", static_cast<int>(result))};

  instance_ = instance;

  return {};
}

/***********
 * SURFACE *
 ***********/

auto Vulkan::CreateSurface(Display *display, Window window) -> Result<void> {

  if (!instance_.has_value()) [[unlikely]]
    return Error{"Instance not initialized"};

  vk::XlibSurfaceCreateInfoKHR create_info{{}, display, window};

  vk::SurfaceKHR surface{};

  if (auto result =
          instance_->createXlibSurfaceKHR(&create_info, nullptr, &surface);
      result != vk::Result::eSuccess) [[unlikely]]

    return Error{
        std::format("Error creating surface: {}", static_cast<int>(result))};

  surface_ = surface;

  return {};
}

/**********
 * DEVICE *
 **********/

auto Vulkan::CreateDevice() -> Result<void> {
  const auto device_result = ChoosePhysicalDevice();
  if (!device_result.has_value()) [[unlikely]]
    return Error{std::format("Error while choosing physical device: {}",
                             device_result.error().error_message)};

  auto device = device_result.value();

  if (std::holds_alternative<SingleQueueIndex>(device.queue_index))
    std::println("single queue family: {}",
                 std::get<SingleQueueIndex>(device.queue_index));
  else
    std::println(
        "double queue family: {}",
        std::get<DoubleQueueIndexes>(device.queue_index).graphics_queue_index,
        std::get<DoubleQueueIndexes>(device.queue_index).surface_queue_index);

  physical_device_ = device.device;
  std::tie(device_, queue_index_) = std::visit(device, device.queue_index);

  return {};
}

auto Vulkan::ChoosePhysicalDevice() const -> Result<PhysicalDevice> {
  using ReturnType = decltype(ChoosePhysicalDevice());

  if (!instance_.has_value()) [[unlikely]]
    return Error{"Instance not initialized"};

  auto transformed = instance_->enumeratePhysicalDevices() |
                     std::views::transform([this](auto physical_device) {
                       return CalculatePhysicalDeviceInfo(physical_device);
                     });

  PhysicalDeviceInfo best{};

  for (const auto &pd : transformed) {
    if (!pd.has_value()) [[unlikely]]
      return Error{
          std::format("Error when calculating physical device info: {}",
                      pd.error().error_message)};
    if (pd->score > best.score)
      best = *pd;
  }

  if (!best.graphics_queue_index.has_value() ||
      !best.surface_queue_index.has_value()) [[unlikely]]
    return Error{"No suitable GPU"};

  if (best.graphics_queue_index.value() == best.surface_queue_index.value())
    return ReturnType({best.physical_device,
                       SingleQueueIndex{best.graphics_queue_index.value()}});
  return ReturnType({best.physical_device,
                     DoubleQueueIndexes{best.graphics_queue_index.value(),
                                        best.surface_queue_index.value()}});
}

auto Vulkan::CalculatePhysicalDeviceInfo(vk::PhysicalDevice device) const
    -> Result<PhysicalDeviceInfo> {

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

  if (const auto queue_family_result =
          ChooseSurfaceQueueFamily(device, queue_families.size());
      queue_family_result.has_value()) {
    if (const auto queue_family = *queue_family_result) {
      score |= 0b0100;
      surface_queue_family = queue_family;
    }
  } else
    return Error{
        std::format("Error while calculating surface queue family index: {}",
                    queue_family_result.error().error_message)};

  return PhysicalDeviceInfo{score, graphics_queue_family, surface_queue_family,
                            device};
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
    -> Result<std::optional<std::uint32_t>> {
  if (!surface_.has_value()) [[unlikely]]
    return Error{"Surface not initialized"};
  for (std::uint32_t i{}; i < queue_family_count; ++i) {

    vk::Bool32 supported{device.getSurfaceSupportKHR(i, *surface_)};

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

  std::array<const char *, 1> device_extensions{vk::KHRSwapchainExtensionName};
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

  vk::PhysicalDeviceVulkan13Features physical_device_vulkan_1_3_features{
      vk::False, vk::False, vk::False, vk::False, vk::False,
      vk::False, vk::False, vk::False, vk::False, vk::True,
      vk::False, vk::False, vk::True,  vk::False};

  vk::DeviceCreateInfo device_create_info{{},
                                          queue_create_infos.size(),
                                          queue_create_infos.data(),
                                          0,
                                          nullptr,
                                          device_extensions.size(),
                                          device_extensions.data(),
                                          nullptr,
                                          &physical_device_vulkan_1_3_features};

  return {device.createDevice(device_create_info), queue_indexes};
}

/*************
 * SWAPCHAIN *
 *************/

auto Vulkan::CreateSwapchain() -> Result<void> {

  if (!surface_.has_value())
    return Error{"Surface not yet initialized"};

  if (!physical_device_.has_value())
    return Error{"Physical device not yet initialized"};

  if (!device_.has_value())
    return Error{"Device not yet initialized"};

  if (!queue_index_.has_value())
    return Error{"Queue index not yet initialized"};

  vk::SwapchainKHR swapchain{};

  auto physical_device_properties =
      physical_device_->getSurfaceCapabilities2KHR(*surface_);
  auto min_image_count =
      physical_device_properties.surfaceCapabilities.minImageCount;
  auto extent = physical_device_properties.surfaceCapabilities.currentExtent;

  std::vector<uint32_t> queue_family_indeces;
  queue_family_indeces.reserve(2);
  if (std::holds_alternative<DoubleQueueIndexes>(*queue_index_)) {
    queue_family_indeces.emplace_back(
        std::get<DoubleQueueIndexes>(*queue_index_).graphics_queue_index);
    queue_family_indeces.emplace_back(
        std::get<DoubleQueueIndexes>(*queue_index_).surface_queue_index);
  }

  auto swapchain_create_info = vk::SwapchainCreateInfoKHR{
      {},
      *surface_,
      std::max(min_image_count, uint32_t{2}),
      vk::Format::eB8G8R8A8Srgb,
      vk::ColorSpaceKHR::eSrgbNonlinear,
      extent,
      1,
      vk::ImageUsageFlags::BitsType::eColorAttachment,

      std::holds_alternative<SingleQueueIndex>(*queue_index_)
          ? vk::SharingMode::eExclusive
          : vk::SharingMode::eConcurrent,

      std::holds_alternative<SingleQueueIndex>(*queue_index_) ? uint32_t{}
                                                              : uint32_t{2},

      (queue_family_indeces.size() == 0) ? nullptr
                                         : queue_family_indeces.data(),

      vk::SurfaceTransformFlagBitsKHR::eIdentity,
      vk::CompositeAlphaFlagBitsKHR::eOpaque,
      vk::PresentModeKHR::eFifo,
      vk::True,
      {}

  };

  if (const auto result = device_->createSwapchainKHR(&swapchain_create_info,
                                                      nullptr, &swapchain);
      result != vk::Result::eSuccess)
    return Error{"Failed to create swapchain"};

  swapchain_ = swapchain;

  return {};
}

/****************
 * COMMAND POOL *
 ****************/

auto Vulkan::CreateCommandPools() -> Result<void> {

  if (const auto graphics_command_pool = CreateGraphicsCommandPool();
      graphics_command_pool.has_value())
    graphics_command_pool_ = *graphics_command_pool;
  else [[unlikely]]
    return Error(std::format("Error while creating graphics command pool: {}",
                             graphics_command_pool.error().error_message));

  if (const auto surface_command_pool = CreateSurfaceCommandPool();
      surface_command_pool.has_value())
    surface_command_pool_ = *surface_command_pool;
  else [[unlikely]]
    return Error{std::format("Error while creating surface command pool: {}",
                             surface_command_pool.error().error_message)};

  return {};
}

auto Vulkan::CreateGraphicsCommandPool() -> Result<vk::CommandPool> {

  if (!device_.has_value()) [[unlikely]]
    return Error{"Device not initialized yet"};

  if (!queue_index_.has_value()) [[unlikely]]
    return Error{"Queue indexes not found yet"};

  auto queue_index =
      std::holds_alternative<SingleQueueIndex>(*queue_index_)
          ? std::get<SingleQueueIndex>(*queue_index_)
          : std::get<DoubleQueueIndexes>(*queue_index_).graphics_queue_index;

  auto command_pool_create_info = vk::CommandPoolCreateInfo{{}, queue_index};

  return device_->createCommandPool(command_pool_create_info);
}

auto Vulkan::CreateSurfaceCommandPool() -> Result<vk::CommandPool> {

  if (!device_.has_value()) [[unlikely]]
    return Error{"Device not initialized yet"};

  if (!queue_index_.has_value()) [[unlikely]]
    return Error{"Queue indexes not found yet"};

  auto queue_index =
      std::holds_alternative<SingleQueueIndex>(*queue_index_)
          ? std::get<SingleQueueIndex>(*queue_index_)
          : std::get<DoubleQueueIndexes>(*queue_index_).surface_queue_index;

  auto command_pool_create_info = vk::CommandPoolCreateInfo{{}, queue_index};

  return device_->createCommandPool(command_pool_create_info);
}

/******************
 * COMMAND BUFFER *
 ******************/

auto Vulkan::CreateCommandBuffers() -> Result<void> {
  if (const auto result = CreateGraphicsCommandBuffer())
    graphics_command_buffer_ = *result;
  else
    return Error{std::format("Error while creating graphics command buffer: {}",
                             result.error().error_message)};

  if (const auto result = CreateSurfaceCommandBuffer())
    surface_command_buffer_ = *result;
  else
    return Error{std::format("Error while creating surface command buffer: {}",
                             result.error().error_message)};

  return {};
}

auto Vulkan::CreateGraphicsCommandBuffer() -> Result<vk::CommandBuffer> {

  if (!device_.has_value()) [[unlikely]]
    return Error{"Device not yet initialized"};

  if (!graphics_command_pool_.has_value()) [[unlikely]]
    return Error{"Graphics command pool not yet initialized"};

  auto command_buffer_allocate_info = vk::CommandBufferAllocateInfo{
      *graphics_command_pool_, vk::CommandBufferLevel::ePrimary, 1};

  auto devices = device_->allocateCommandBuffers(command_buffer_allocate_info);

  if (devices.empty())
    return Error{"Failed to allocate graphics command buffer"};

  return devices.front();
}

auto Vulkan::CreateSurfaceCommandBuffer() -> Result<vk::CommandBuffer> {

  if (!device_.has_value()) [[unlikely]]
    return Error{"Device not initialized yet"};

  if (!surface_command_pool_.has_value()) [[unlikely]]
    return Error{"Surface command pool not initialized yet"};

  auto command_buffer_allocate_info = vk::CommandBufferAllocateInfo{
      *surface_command_pool_, vk::CommandBufferLevel::ePrimary, 1};

  auto devices = device_->allocateCommandBuffers(command_buffer_allocate_info);

  if (devices.empty())
    return Error{"Failed to allocate surface command buffer"};

  return devices.front();
}

} // namespace mc
