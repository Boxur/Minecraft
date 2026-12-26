#include "mc/vulkan.hpp"
#include "mc/result.hpp"

#include <X11/X.h>
#include <X11/Xlib.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <print>
#include <ranges>
#include <tuple>
#include <variant>

#include <vulkan/vulkan.hpp>
#include <vulkan/vulkan_enums.hpp>
#include <vulkan/vulkan_funcs.hpp>
#include <vulkan/vulkan_handles.hpp>
#include <vulkan/vulkan_structs.hpp>

#define RBF Error{"Not implemented"}

namespace mc {

Vulkan::~Vulkan() { UnregisterX11(); }

auto Vulkan::Init(std::string_view app_name, Display *display, Window window,
                  std::filesystem::path vertex_shader_path,
                  std::filesystem::path fragment_shader_path) -> Result<void> {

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

  if (auto result = CreateQueue(); !result.has_value()) [[unlikely]]
    return Error{std::format("Error while creating queue: {}",
                             result.error().error_message)};

  if (auto result = CreateFence(); !result.has_value()) [[unlikely]]
    return Error{std::format("Error while creating fence: {}",
                             result.error().error_message)};

  if (auto result = CreateBuffer(); !result.has_value()) [[unlikely]]
    return Error{std::format("Error while creating buffer: {}",
                             result.error().error_message)};

  if (auto result = CreateSwapchain(); !result.has_value()) [[unlikely]]
    return Error{std::format("Error while creating swapchain: {}",
                             result.error().error_message)};

  if (auto result = CreateCommandPool(); !result.has_value()) [[unlikely]]
    return Error{std::format("Error while creating command pool: {}",
                             result.error().error_message)};

  if (auto result = CreateCommandBuffer(); !result.has_value()) [[unlikely]]
    return Error{std::format("Error while creating command buffer: {}",
                             result.error().error_message)};

  if (auto result =
          CreateShaderModules(vertex_shader_path, fragment_shader_path);
      !result.has_value()) [[unlikely]]
    return Error{std::format("Error while creating shader module: {}",
                             result.error().error_message)};

  if (auto result = CreatePipelineLayout(); !result.has_value()) [[unlikely]]
    return Error{std::format("Error while creating pipeline layout: {}",
                             result.error().error_message)};

  if (auto result = CreateGraphicsPipeline(); !result.has_value()) [[unlikely]]
    return Error{std::format("Error while creating graphics pipeline: {}",
                             result.error().error_message)};

  if (auto result = CreateImageViews(); !result.has_value()) [[unlikely]]
    return Error{std::format("Error while creating image view: {}",
                             result.error().error_message)};

  if (auto result = AllocateMemory(); !result.has_value()) [[unlikely]]
    return Error{std::format("Error while allocating memory: {}",
                             result.error().error_message)};

  if (const auto result = BindMemoryToBuffer(); !result.has_value())
      [[unlikely]]
    return Error{std::format("Error while binding memory to buffer: {}",
                             result.error().error_message)};

  if (const auto result = MapMemory(); !result.has_value()) [[unlikely]]
    return Error{std::format("Error while mapping memory: {}",
                             result.error().error_message)};

  if (const auto result = CreateSemaphores(); !result.has_value()) [[unlikely]]
    return Error{std::format("Error while creating semaphoresc: {}",
                             result.error().error_message)};

  return {};
}

auto Vulkan::UnregisterX11() -> void {

  if (device_.has_value())
    device_->waitIdle();

  if (acquire_semaphore_.has_value()) {
    device_->destroySemaphore(*acquire_semaphore_);
    acquire_semaphore_.reset();
  }

  if (!semaphores_.empty()) {
    for (auto semaphore : semaphores_)
      device_->destroySemaphore(semaphore);
    semaphores_.clear();
  }

  if (memory_data_ != nullptr) {
    device_->unmapMemory(*device_memory_);
    memory_data_ = nullptr;
  }

  if (device_memory_.has_value()) {
    device_->freeMemory(*device_memory_);
    device_memory_.reset();
  }

  if (!image_views_.empty()) {
    for (auto view : image_views_)
      device_->destroyImageView(view);
    image_views_.clear();
  }

  if (graphics_pipeline_.has_value()) {
    device_->destroyPipeline(*graphics_pipeline_);
    graphics_pipeline_.reset();
  }

  if (pipeline_layout_.has_value()) {
    device_->destroyPipelineLayout(*pipeline_layout_);
    pipeline_layout_.reset();
  }

  if (fragment_shader_module_.has_value()) {
    device_->destroyShaderModule(*fragment_shader_module_);
    fragment_shader_module_.reset();
  }

  if (vertex_shader_module_.has_value()) {
    device_->destroyShaderModule(*vertex_shader_module_);
    vertex_shader_module_.reset();
  }

  if (command_buffer_.has_value()) {
    device_->freeCommandBuffers(*command_pool_, 1, &*command_buffer_);
    command_buffer_.reset();
  }

  if (command_pool_.has_value()) {
    device_->destroyCommandPool(*command_pool_);
    command_pool_.reset();
  }

  if (swapchain_.has_value()) {
    device_->destroySwapchainKHR(*swapchain_);
    swapchain_.reset();
  }

  if (buffer_.has_value()) {
    device_->destroyBuffer(*buffer_);
    buffer_.reset();
  }

  if (fence_.has_value()) {
    device_->destroyFence(*fence_);
    fence_.reset();
  }

  if (queue_.has_value())
    queue_.reset();

  if (queue_index_.has_value())
    queue_index_.reset();

  if (device_.has_value()) {
    device_->waitIdle();
    device_->destroy();
    device_.reset();
  }

  if (physical_device_.has_value())
    physical_device_.reset();

  if (surface_.has_value()) {
    instance_->destroySurfaceKHR(*surface_);
    surface_.reset();
  }

  if (instance_.has_value()) {
    instance_->destroy();
    instance_.reset();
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
  std::tie(device_, queue_index_) = std::visit(
      [this](auto queue_index) -> std::pair<vk::Device, QueueIndex> {
        return CreateDevice(queue_index, *physical_device_);
      },
      device.queue_index);

  return {};
}

auto Vulkan::CreateDevice(SingleQueueIndex queue_index,
                          vk::PhysicalDevice device)
    -> std::pair<vk::Device, QueueIndex> {
  std::array<float, 2> queues_priorities = {1.0f, 1.0f};

  std::array<vk::DeviceQueueCreateInfo, 1> queue_create_infos{
      vk::DeviceQueueCreateInfo{
          {}, queue_index, queues_priorities.size(), queues_priorities.data()}};

  std::array<const char *, 1> device_extensions{vk::KHRSwapchainExtensionName};

  vk::PhysicalDeviceVulkan13Features physical_device_vulkan_1_3_features{};

  physical_device_vulkan_1_3_features.setDynamicRendering(vk::True);

  physical_device_vulkan_1_3_features.setSynchronization2(vk::True);

  vk::DeviceCreateInfo device_create_info{{},
                                          queue_create_infos.size(),
                                          queue_create_infos.data(),
                                          0,
                                          nullptr,
                                          device_extensions.size(),
                                          device_extensions.data(),
                                          nullptr,
                                          &physical_device_vulkan_1_3_features};

  return {device.createDevice(device_create_info), queue_index};
}

auto Vulkan::CreateDevice(DoubleQueueIndexes queue_indexes,
                          vk::PhysicalDevice device)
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

  vk::PhysicalDeviceVulkan13Features physical_device_vulkan_1_3_features{};

  physical_device_vulkan_1_3_features.setDynamicRendering(vk::True);

  physical_device_vulkan_1_3_features.setSynchronization2(vk::True);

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
  } else [[unlikely]]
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

    if (queue_family_properties.queueFlags & vk::QueueFlagBits::eGraphics)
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

/*********
 * QUEUE *
 *********/

auto Vulkan::CreateQueue() -> Result<void> {

  if (!device_.has_value()) [[unlikely]]
    return Error{"Device not yet initialized"};

  if (!queue_index_.has_value()) [[unlikely]]
    return Error{"Queue index not yet initialized"};

  const auto surface_queue_family_index =
      std::holds_alternative<SingleQueueIndex>(*queue_index_)
          ? std::get<SingleQueueIndex>(*queue_index_)
          : std::get<DoubleQueueIndexes>(*queue_index_).surface_queue_index;

  const uint32_t surface_queue_index =
      std::holds_alternative<SingleQueueIndex>(*queue_index_) ? 0 : 1;

  auto device_queue_info =
      vk::DeviceQueueInfo2{{}, surface_queue_family_index, surface_queue_index};

  queue_ = device_->getQueue2(device_queue_info);

  return {};
}

/*********
 * FENCE *
 *********/

auto Vulkan::CreateFence() -> Result<void> {

  if (!device_.has_value()) [[unlikely]]
    return Error{"Device not yet initialized"};

  const auto fence_create_info =
      vk::FenceCreateInfo{vk::FenceCreateFlagBits::eSignaled};

  vk::Fence fence;

  if (const auto result =
          device_->createFence(&fence_create_info, nullptr, &fence);
      result != vk::Result::eSuccess) [[unlikely]]
    return Error{
        std::format("Error creating fence: {}", static_cast<int>(result))};

  fence_ = fence;

  return {};
}

/**********
 * BUFFER *
 **********/

auto Vulkan::CreateBuffer() -> Result<void> {

  if (!device_.has_value())
    return Error{"Device not yet initialized"};

  if (!queue_index_.has_value())
    return Error{"Queue index not yet initialized"};

  std::vector<uint32_t> queue_family_indeces;
  queue_family_indeces.reserve(2);
  if (std::holds_alternative<DoubleQueueIndexes>(*queue_index_)) {
    queue_family_indeces.emplace_back(
        std::get<DoubleQueueIndexes>(*queue_index_).graphics_queue_index);
    queue_family_indeces.emplace_back(
        std::get<DoubleQueueIndexes>(*queue_index_).surface_queue_index);
  }

  const auto buffer_create_info = vk::BufferCreateInfo{
      {},
      6 * sizeof(float),
      vk::BufferUsageFlagBits::eVertexBuffer,

      std::holds_alternative<SingleQueueIndex>(*queue_index_)
          ? vk::SharingMode::eExclusive
          : vk::SharingMode::eConcurrent,

      std::holds_alternative<SingleQueueIndex>(*queue_index_)
          ? std::uint32_t{}
          : std::uint32_t{2},

      std::holds_alternative<SingleQueueIndex>(*queue_index_)
          ? nullptr
          : queue_family_indeces.data()};

  vk::Buffer buffer{};

  if (const auto result =
          device_->createBuffer(&buffer_create_info, nullptr, &buffer);
      result != vk::Result::eSuccess)
    return Error{
        std::format("Failed to create buffer: {}", static_cast<int>(result))};

  buffer_ = buffer;

  return {};
}

/*************
 * SWAPCHAIN *
 *************/

auto Vulkan::CreateSwapchain() -> Result<void> {

  if (!surface_.has_value()) [[unlikely]]
    return Error{"Surface not yet initialized"};

  if (!physical_device_.has_value()) [[unlikely]]
    return Error{"Physical device not yet initialized"};

  if (!device_.has_value()) [[unlikely]]
    return Error{"Device not yet initialized"};

  if (!queue_index_.has_value()) [[unlikely]]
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

  const auto swapchain_create_info = vk::SwapchainCreateInfoKHR{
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
      result != vk::Result::eSuccess) [[unlikely]]
    return Error{"Failed to create swapchain"};

  swapchain_ = swapchain;

  return {};
}

/****************
 * COMMAND POOL *
 ****************/

auto Vulkan::CreateCommandPool() -> Result<void> {

  if (!device_.has_value()) [[unlikely]]
    return Error{"Device not initialized yet"};

  if (!queue_index_.has_value()) [[unlikely]]
    return Error{"Queue indexes not found yet"};

  auto queue_index =
      std::holds_alternative<SingleQueueIndex>(*queue_index_)
          ? std::get<SingleQueueIndex>(*queue_index_)
          : std::get<DoubleQueueIndexes>(*queue_index_).graphics_queue_index;

  auto command_pool_create_info = vk::CommandPoolCreateInfo{
      vk::CommandPoolCreateFlagBits::eResetCommandBuffer, queue_index};

  command_pool_ = device_->createCommandPool(command_pool_create_info);

  return {};
}

/******************
 * COMMAND BUFFER *
 ******************/

auto Vulkan::CreateCommandBuffer() -> Result<void> {

  if (!device_.has_value()) [[unlikely]]
    return Error{"Device not yet initialized"};

  if (!command_pool_.has_value()) [[unlikely]]
    return Error{"Graphics command pool not yet initialized"};

  auto command_buffer_allocate_info = vk::CommandBufferAllocateInfo{
      *command_pool_, vk::CommandBufferLevel::ePrimary, 1};

  auto devices = device_->allocateCommandBuffers(command_buffer_allocate_info);

  if (devices.empty()) [[unlikely]]
    return Error{"Failed to allocate graphics command buffer"};

  command_buffer_ = devices.front();

  return {};
}

/*****************
 * SHADER MODULE *
 *****************/

auto Vulkan::CreateShaderModules(std::filesystem::path vertex_shader_path,
                                 std::filesystem::path fragment_shader_path)
    -> Result<void> {

  if (const auto result = CreateVertexShaderModule(vertex_shader_path))
    vertex_shader_module_ = *result;
  else [[unlikely]]
    return Error{std::format("Error while creating vertex shader module: {}",
                             result.error().error_message)};

  if (const auto result = CreateFragmentShaderModule(fragment_shader_path))
    fragment_shader_module_ = *result;
  else [[unlikely]]
    return Error{std::format("Error while creating fragment shader module: {}",
                             result.error().error_message)};

  return {};
}

auto Vulkan::CreateVertexShaderModule(std::filesystem::path shader_path)
    -> Result<vk::ShaderModule> {

  if (!device_.has_value()) [[unlikely]]
    return Error{"Device not yet initialized"};

  const auto code{ReadShaderCode(shader_path)};
  if (!code.has_value()) [[unlikely]]
    return Error{std::format("Error while reading vertex shader file: {}",
                             code.error().error_message)};

  const auto shader_module_create_info =
      vk::ShaderModuleCreateInfo{{}, code->size() * 4, code->data()};

  vk::ShaderModule shader_module{};

  if (const auto result = device_->createShaderModule(
          &shader_module_create_info, nullptr, &shader_module);
      result != vk::Result::eSuccess) [[unlikely]]
    return Error{"Failed to create shader module"};

  return shader_module;
}

auto Vulkan::CreateFragmentShaderModule(std::filesystem::path shader_path)
    -> Result<vk::ShaderModule> {

  if (!device_.has_value()) [[unlikely]]
    return Error{"Device not yet initialized"};

  const auto code{ReadShaderCode(shader_path)};
  if (!code.has_value()) [[unlikely]]
    return Error{std::format("Error while reading vertex shader file: {}",
                             code.error().error_message)};

  const auto shader_module_create_info =
      vk::ShaderModuleCreateInfo{{}, code->size() * 4, code->data()};

  vk::ShaderModule shader_module{};

  if (const auto result = device_->createShaderModule(
          &shader_module_create_info, nullptr, &shader_module);
      result != vk::Result::eSuccess) [[unlikely]]
    return Error{"Failed to create shader module"};

  return shader_module;
}

auto Vulkan::ReadShaderCode(std::filesystem::path shader_path)
    -> Result<std::vector<std::uint32_t>> {

  std::ifstream shader_file(shader_path, std::ios::binary | std::ios::ate);
  if (!shader_file.is_open()) [[unlikely]]
    return Error{"Shader file failed to open"};

  std::size_t code_size = shader_file.tellg();

  if (code_size == 0 || code_size % 4 != 0) [[unlikely]]
    return Error{"Shader file has invalid size"};

  shader_file.seekg(0);

  std::vector<std::uint32_t> code(code_size / 4);

  shader_file.read(reinterpret_cast<char *>(code.data()), code_size);

  return std::move(code);
}

/*******************
 * PIPELINE LAYOUT *
 *******************/

auto Vulkan::CreatePipelineLayout() -> Result<void> {

  if (!device_.has_value()) [[unlikely]]
    return Error{"Device not yet initialized"};

  vk::PipelineLayout pipeline_layout{};

  const auto pipeline_layout_create_info =
      vk::PipelineLayoutCreateInfo{{}, 0, nullptr, 0, nullptr};

  if (const auto result = device_->createPipelineLayout(
          &pipeline_layout_create_info, nullptr, &pipeline_layout);
      result != vk::Result::eSuccess) [[unlikely]]
    return Error{"Failed to create pipeline layout"};

  pipeline_layout_ = pipeline_layout;

  return {};
}

/*********************
 * GRAPHICS PIPELINE *
 *********************/

auto Vulkan::CreateGraphicsPipeline() -> Result<void> {

  if (!surface_.has_value()) [[unlikely]]
    return Error{"Surface not yet initialized"};

  if (!device_.has_value()) [[unlikely]]
    return Error{"Device not yet initialized"};

  if (!physical_device_.has_value()) [[unlikely]]
    return Error{"Physical device not yet initialized"};

  if (!pipeline_layout_.has_value()) [[unlikely]]
    return Error{"Pipeline not yet inieialized"};

  if (!vertex_shader_module_.has_value())
    return Error{"Vertex shader module not yet initialized"};

  if (!fragment_shader_module_.has_value())
    return Error{"Fragment shader module not yet initialized"};

  const auto surface_formats =
      physical_device_->getSurfaceFormatsKHR(*surface_);

  std::vector<vk::Format> formats{std::ranges::to<std::vector<vk::Format>>(
      surface_formats |
      std::views::transform([](auto f) { return f.format; }))};

  std::array<vk::GraphicsPipelineCreateInfo, 1> create_infos{};
  auto &create_info = create_infos.front();

  create_info.setLayout(*pipeline_layout_);

  std::array<vk::PipelineShaderStageCreateInfo, 2> stages{

      GeneratePipelineShaderStageCreateInfo("main", *vertex_shader_module_,
                                            vk::ShaderStageFlagBits::eVertex),

      GeneratePipelineShaderStageCreateInfo("main", *fragment_shader_module_,
                                            vk::ShaderStageFlagBits::eFragment)

  };

  create_info.setStageCount(stages.size());
  create_info.setPStages(stages.data());

  std::array<vk::VertexInputBindingDescription, 1>
      vertex_input_binding_descriptions{
          GenerateVertexInputBindingDescription()};
  std::array<vk::VertexInputAttributeDescription, 1>
      vertex_input_attribute_descriptions{
          GenerateVertexInputAttributeDescription()};

  const auto pipeline_vertex_input_state_create_info =
      GeneratePipelineVertexInputStateCreateInfo(
          vertex_input_binding_descriptions,
          vertex_input_attribute_descriptions);

  create_info.setPVertexInputState(&pipeline_vertex_input_state_create_info);

  const auto pipeline_input_assembly_state_create_info =
      GeneratePipelineInputAssemblyStateCreateInfo();

  create_info.setPInputAssemblyState(
      &pipeline_input_assembly_state_create_info);

  std::array<vk::Viewport, 1> viewports{
      vk::Viewport{0.0f, 0.0f, 800.0f, 600.0f, 0.1f, 1.0f}};

  std::array<vk::Rect2D, 1> scissors{
      vk::Rect2D{vk::Offset2D{0, 0}, vk::Extent2D{800, 600}}};

  const auto pipeline_viewport_state_create_info =
      GeneratePipelineViewportStateCreateInfo(viewports, scissors);

  create_info.setPViewportState(&pipeline_viewport_state_create_info);

  const auto pipeline_rasterization_state_create_info =
      GeneratePipelineRasterizationStateCreateInfo();

  create_info.setPRasterizationState(&pipeline_rasterization_state_create_info);

  const auto pipeline_multisample_state_create_info =
      GeneratePipelineMultisampleStateCreateInfo();

  create_info.setPMultisampleState(&pipeline_multisample_state_create_info);

  std::vector<vk::PipelineColorBlendAttachmentState> attachments(1);
  attachments[0].setColorWriteMask(
      vk::ColorComponentFlagBits::eR | vk::ColorComponentFlagBits::eG |
      vk::ColorComponentFlagBits::eB | vk::ColorComponentFlagBits::eA);

  const auto pipeline_color_blend_state_create_info =
      GeneratePipelineColorBlendStateCreateInfo(attachments);

  create_info.setPColorBlendState(&pipeline_color_blend_state_create_info);

  std::array<vk::DynamicState, 2> dynamic_states{vk::DynamicState::eViewport,
                                                 vk::DynamicState::eScissor};

  const auto pipeline_dynamic_state_create_info =
      GeneratePipelineDynamicStateCreateInfo(dynamic_states);

  create_info.setPDynamicState(&pipeline_dynamic_state_create_info);

  std::array<vk::Format, 1> chosen_formats{vk::Format::eB8G8R8A8Srgb};

  const auto pipeline_rendering_create_info =
      GeneratePipelineRenderingCreateInfo(chosen_formats);

  create_info.setPNext(&pipeline_rendering_create_info);

  vk::Pipeline pipeline;

  if (const auto result = device_->createGraphicsPipelines(
          vk::PipelineCache{}, create_infos.size(), create_infos.data(),
          nullptr, &pipeline);
      result != vk::Result::eSuccess)
    return Error{std::format("Failed to create graphics pipeline: {}",
                             static_cast<int>(result))};

  graphics_pipeline_ = pipeline;

  return {};
}

auto Vulkan::GeneratePipelineShaderStageCreateInfo(
    std::string_view name, vk::ShaderModule module,
    vk::ShaderStageFlagBits shader_stage_flag_bits) const
    -> vk::PipelineShaderStageCreateInfo {

  return {
      {}, shader_stage_flag_bits, module, std::string(name).c_str(), nullptr};
}

auto Vulkan::GenerateVertexInputBindingDescription() const
    -> vk::VertexInputBindingDescription {

  // TODO: change hardcoded value
  return {0, sizeof(float) * 2, vk::VertexInputRate::eVertex};
}

auto Vulkan::GenerateVertexInputAttributeDescription() const
    -> vk::VertexInputAttributeDescription {

  // TODO: change hardcoded value
  return {0, 0, vk::Format::eR32G32Sfloat, 0};
}

auto Vulkan::GeneratePipelineVertexInputStateCreateInfo(
    std::span<vk::VertexInputBindingDescription> binding_descriptions,
    std::span<vk::VertexInputAttributeDescription> attribure_descriptions) const
    -> vk::PipelineVertexInputStateCreateInfo {

  return {{},
          static_cast<std::uint32_t>(binding_descriptions.size()),
          binding_descriptions.data(),
          static_cast<std::uint32_t>(attribure_descriptions.size()),
          attribure_descriptions.data()};
}

auto Vulkan::GeneratePipelineInputAssemblyStateCreateInfo() const
    -> vk::PipelineInputAssemblyStateCreateInfo {

  return {{}, vk::PrimitiveTopology::eTriangleList, {}};
}

auto Vulkan::GeneratePipelineViewportStateCreateInfo(
    std::span<vk::Viewport> viewports, std::span<vk::Rect2D> scissors) const
    -> vk::PipelineViewportStateCreateInfo {

  return {{},
          static_cast<std::uint32_t>(viewports.size()),
          viewports.data(),
          static_cast<std::uint32_t>(scissors.size()),
          scissors.data()};
}

auto Vulkan::GeneratePipelineRasterizationStateCreateInfo() const
    -> vk::PipelineRasterizationStateCreateInfo {

  return {{},
          vk::False,
          vk::False,
          vk::PolygonMode::eFill,
          vk::CullModeFlagBits::eBack,
          vk::FrontFace::eCounterClockwise,
          vk::False,
          0.0f,
          0.0f,
          0.0f,
          1.0f};
}

auto Vulkan::GeneratePipelineMultisampleStateCreateInfo() const
    -> vk::PipelineMultisampleStateCreateInfo {

  return {
      {},        vk::SampleCountFlagBits::e1,
      vk::False, 0.0f,
      nullptr,   vk::False,
      vk::False,
  };
}

auto Vulkan::GeneratePipelineColorBlendStateCreateInfo(
    std::span<vk::PipelineColorBlendAttachmentState> attachments) const
    -> vk::PipelineColorBlendStateCreateInfo {

  return {{},
          vk::False,
          vk::LogicOp::eNoOp,
          static_cast<std::uint32_t>(attachments.size()),
          attachments.data(),
          {0.0f, 1.0f, 0.0f, 1.0f}};
}

auto Vulkan::GeneratePipelineDynamicStateCreateInfo(
    std::span<vk::DynamicState> dynamic_states) const
    -> vk::PipelineDynamicStateCreateInfo {

  return {{},
          static_cast<std::uint32_t>(dynamic_states.size()),
          dynamic_states.data()};
}

auto Vulkan::GeneratePipelineRenderingCreateInfo(
    std::span<vk::Format> color_attachment_formats) const
    -> vk::PipelineRenderingCreateInfo {

  return {0,
          static_cast<std::uint32_t>(color_attachment_formats.size()),
          color_attachment_formats.data(),
          {},
          {}};
}

/**************
 * IMAGE VIEW *
 **************/

auto Vulkan::CreateImageViews() -> Result<void> {

  if (!device_.has_value())
    return Error{"Device not yet initialized"};

  if (!swapchain_.has_value())
    return Error{"Swapchain not yet initialized"};

  images_.clear();
  images_ = device_->getSwapchainImagesKHR(*swapchain_);

  image_views_.clear();
  image_views_.reserve(images_.size());

  for (const auto image : images_) {

    vk::ImageView image_view;

    const auto image_view_create_info = vk::ImageViewCreateInfo{
        {},
        image,
        vk::ImageViewType::e2D,
        vk::Format::eB8G8R8A8Srgb,

        vk::ComponentMapping{vk::ComponentSwizzle::eR, vk::ComponentSwizzle::eG,
                             vk::ComponentSwizzle::eB,
                             vk::ComponentSwizzle::eA},

        vk::ImageSubresourceRange{vk::ImageAspectFlagBits::eColor, 0, 1, 0, 1}

    };

    if (const auto result = device_->createImageView(&image_view_create_info,
                                                     nullptr, &image_view);
        result != vk::Result::eSuccess)
      return Error{std::format("Failed to create image view: {}",
                               static_cast<int>(result))};

    image_views_.push_back(image_view);
  }

  return {};
}

auto Vulkan::AllocateMemory() -> Result<void> {

  if (!device_.has_value())
    return Error{"Device not yet initialized"};

  if (!physical_device_.has_value())
    return Error{"Physical device not yet initialized"};

  if (!buffer_.has_value())
    return Error{"Buffer not yet initialized"};

  const auto memory_requirements =
      device_->getBufferMemoryRequirements(*buffer_);

  const auto physical_device_memory_properties =
      physical_device_->getMemoryProperties2().memoryProperties;

  auto memory_allocate_info = vk::MemoryAllocateInfo{memory_requirements.size};

  bool found_index{};

  for (auto [i, memory_type] :
       physical_device_memory_properties.memoryTypes | std::views::enumerate) {

    if ((memory_requirements.memoryTypeBits & (1 << i)) == 0)
      continue;

    if (!(memory_type.propertyFlags & vk::MemoryPropertyFlagBits::eHostVisible))
      continue;

    if (!(memory_type.propertyFlags &
          vk::MemoryPropertyFlagBits::eHostCoherent))
      continue;

    memory_allocate_info.setMemoryTypeIndex(i);
    found_index = true;
    break;
  }

  if (!found_index)
    return Error{"Could not find suitable memory type"};

  vk::DeviceMemory memory;

  if (const auto result =
          device_->allocateMemory(&memory_allocate_info, nullptr, &memory);
      result != vk::Result::eSuccess) [[unlikely]]
    return Error{
        std::format("Failed to allocate memory: {}", static_cast<int>(result))};

  device_memory_ = memory;

  return {};
}

auto Vulkan::BindMemoryToBuffer() -> Result<void> {

  if (!device_.has_value())
    return Error{"Device not yet initialized"};

  if (!buffer_.has_value())
    return Error{"Buffer not yet initialized"};

  if (!device_memory_.has_value())
    return Error{"Device memory not yet allocated"};

  std::array<vk::BindBufferMemoryInfo, 1> bind_infos{
      vk::BindBufferMemoryInfo{*buffer_, *device_memory_, 0}};

  if (const auto result =
          device_->bindBufferMemory2(bind_infos.size(), bind_infos.data());
      result != vk::Result::eSuccess)
    return Error{std::format("Failed to bind memory to buffer: {}",
                             static_cast<int>(result))};

  return {};
}

auto Vulkan::MapMemory() -> Result<void> {

  if (!device_.has_value())
    return Error{"Device not yet initialized"};

  if (!device_memory_.has_value())
    return Error{"Device memory not yet initialized"};

  const auto memory_map_info =
      vk::MemoryMapInfo{{}, *device_memory_, 0, vk::WholeSize};

  if (const auto result = device_->mapMemory2(&memory_map_info, &memory_data_);
      result != vk::Result::eSuccess)
    return Error{
        std::format("Failed to map memory: {}", static_cast<int>(result))};

  return {};
}

auto Vulkan::CreateSemaphores() -> Result<void> {

  const auto semaphore_create_info = vk::SemaphoreCreateInfo{};

  semaphores_.clear();
  semaphores_.reserve(image_views_.size());

  for (std::size_t i{}; i < image_views_.size(); ++i) {

    vk::Semaphore semaphore;
    if (const auto result = device_->createSemaphore(&semaphore_create_info,
                                                     nullptr, &semaphore);
        result == vk::Result::eSuccess)
      semaphores_.push_back(semaphore);
    else [[unlikely]]
      return Error{std::format("Failed to create semaphore: {}",
                               static_cast<int>(result))};
  }
  vk::Semaphore semaphore;
  if (const auto result =
          device_->createSemaphore(&semaphore_create_info, nullptr, &semaphore);
      result == vk::Result::eSuccess)
    acquire_semaphore_ = semaphore;
  else [[unlikely]]
    return Error{std::format("Failed to create semaphore: {}",
                             static_cast<int>(result))};

  return {};
}
auto Vulkan::DoLoopStuff() -> Result<void> {

  static std::uint32_t index{};

  if (!surface_.has_value())
    return Error{"Surface not yet initialized"};

  if (!device_.has_value())
    return Error{"Device not yet initialized"};

  if (!physical_device_.has_value())
    return Error{"Physical device not yet initialized"};

  if (!fence_.has_value())
    return Error{"Fence not yet initialized"};

  if (!swapchain_.has_value())
    return Error{"Swapchain not yet initialized"};

  if (!command_buffer_.has_value())
    return Error{"Command buffer not yet initialized"};

  if (!graphics_pipeline_.has_value())
    return Error{"Graphics pipeline not yet initialized"};

  if (images_.empty())
    return Error{"Images not yet initialized"};

  if (image_views_.empty())
    return Error{"Image views not yet initialized"};

  if (semaphores_.empty())
    return Error{"Semaphores not yet initialized"};

  if (!acquire_semaphore_.has_value())
    return Error{"Acquire semaphore not yet initialized"};

  if (const auto result =
          device_->waitForFences(1, &*fence_, vk::True, 100000000);
      result == vk::Result::eTimeout)
    return {};
  else if (result != vk::Result::eSuccess)
    return Error{std::format("Error while waiting for fence: {}",
                             static_cast<int>(result))};

  if (const auto result = device_->acquireNextImageKHR(
          *swapchain_, 100000000, *acquire_semaphore_, vk::Fence{}, &index);
      result == vk::Result::eTimeout)
    return {};
  else if (result != vk::Result::eSuccess)
    return Error{std::format("Error while acquiring image: {}",
                             static_cast<int>(result))};

  if (const auto result = device_->resetFences(1, &*fence_);
      result != vk::Result::eSuccess)
    return Error{std::format("Error while reseting fence: {}",
                             static_cast<int>(result))};

  command_buffer_->reset();

  const auto command_buffer_begin_info = vk::CommandBufferBeginInfo{
      vk::CommandBufferUsageFlagBits::eOneTimeSubmit, nullptr};

  if (const auto result = command_buffer_->begin(&command_buffer_begin_info);
      result != vk::Result::eSuccess)
    return Error{std::format("Error while begining command buffer: {}",
                             static_cast<int>(result))};

  const auto first_image_memory_barrier = vk::ImageMemoryBarrier2{
      vk::PipelineStageFlagBits2::eColorAttachmentOutput,
      vk::AccessFlagBits2::eNone,
      vk::PipelineStageFlagBits2::eColorAttachmentOutput,
      vk::AccessFlagBits2::eColorAttachmentWrite,
      vk::ImageLayout::eUndefined,
      vk::ImageLayout::eColorAttachmentOptimal,
      vk::QueueFamilyIgnored,
      vk::QueueFamilyIgnored,
      images_[index],

      vk::ImageSubresourceRange{vk::ImageAspectFlagBits::eColor, 0, 1, 0, 1}

  };

  const auto first_dependency_info = vk::DependencyInfo{
      {}, 0, nullptr, 0, nullptr, 1, &first_image_memory_barrier};

  command_buffer_->pipelineBarrier2(first_dependency_info);

  static const auto physical_device_surface_capabilities =
      physical_device_->getSurfaceCapabilitiesKHR(*surface_);

  const std::array<vk::RenderingAttachmentInfo, 1> color_attachments = {
      vk::RenderingAttachmentInfo{
          image_views_[index],
          vk::ImageLayout::eColorAttachmentOptimal,
          {},
          vk::ImageView{},
          vk::ImageLayout::eUndefined,
          vk::AttachmentLoadOp::eClear,
          vk::AttachmentStoreOp::eStore,
          vk::ClearValue{vk::ClearColorValue{1.0f, 0.0f, 0.0f, 1.0f}}}};

  const auto rendering_info = vk::RenderingInfo{
      {},
      vk::Rect2D{vk::Offset2D{0, 0},
                 physical_device_surface_capabilities.currentExtent},
      1,
      0,
      color_attachments.size(),
      color_attachments.data(),
      nullptr,
      nullptr};

  command_buffer_->beginRendering(rendering_info);

  command_buffer_->bindPipeline(vk::PipelineBindPoint::eGraphics,
                                *graphics_pipeline_);

  const auto viewport = vk::Viewport{0.0, 0.0, 800.0, 600.0, 0.1, 1.0};

  command_buffer_->setViewport(0, 1, &viewport);

  const auto scissors = vk::Rect2D{
      vk::Offset2D{0, 0}, physical_device_surface_capabilities.currentExtent};

  command_buffer_->setScissor(0, 1, &scissors);

  const auto offset = vk::DeviceSize{0};

  command_buffer_->bindVertexBuffers(0, 1, &*buffer_, &offset);

  reinterpret_cast<float *>(memory_data_)[0] = -1.0f;
  reinterpret_cast<float *>(memory_data_)[1] = 1.0f;
  reinterpret_cast<float *>(memory_data_)[2] = 1.0f;
  reinterpret_cast<float *>(memory_data_)[3] = 1.0f;
  reinterpret_cast<float *>(memory_data_)[4] = 0.0f;
  reinterpret_cast<float *>(memory_data_)[5] = -1.0f;

  command_buffer_->draw(3, 1, 0, 0);

  command_buffer_->endRendering();

  const auto second_image_memory_barrier = vk::ImageMemoryBarrier2{
      vk::PipelineStageFlagBits2::eColorAttachmentOutput,
      vk::AccessFlagBits2::eColorAttachmentWrite,
      vk::PipelineStageFlagBits2::eNone,
      vk::AccessFlagBits2::eNone,
      vk::ImageLayout::eColorAttachmentOptimal,
      vk::ImageLayout::ePresentSrcKHR,
      vk::QueueFamilyIgnored,
      vk::QueueFamilyIgnored,
      images_[index],

      vk::ImageSubresourceRange{vk::ImageAspectFlagBits::eColor, 0, 1, 0, 1}

  };

  const auto second_dependency_info = vk::DependencyInfo{
      {}, 0, nullptr, 0, nullptr, 1, &second_image_memory_barrier};

  command_buffer_->pipelineBarrier2(second_dependency_info);

  command_buffer_->end();

  const vk::PipelineStageFlags pipeline_stage_flags =
      vk::PipelineStageFlagBits::eAllCommands;

  const auto submit_info = vk::SubmitInfo{
      1, &*acquire_semaphore_, &pipeline_stage_flags, 1, &*command_buffer_,
      1, &semaphores_[index]};

  if (const auto result = queue_->submit(1, &submit_info, *fence_);
      result != vk::Result::eSuccess)
    return Error{
        std::format("Failed to submit to queue: {}", static_cast<int>(result))};

  const auto present_info =
      vk::PresentInfoKHR{1, &semaphores_[index], 1, &*swapchain_, &index};

  if (const auto result = queue_->presentKHR(&present_info);
      result == vk::Result::eSuboptimalKHR)
    return {};
  else if (result != vk::Result::eSuccess)
    return Error{
        std::format("Failed to present: {}", static_cast<int>(result))};

  return {};
}

} // namespace mc
