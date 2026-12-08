#include "mc/physical_device_manager.hpp"

#include "mc/vulkan.hpp"

#include <X11/X.h>
#include <X11/Xlib.h>

#include <array>
#include <cstdlib>
#include <print>

#include <vulkan/vulkan.hpp>
#include <vulkan/vulkan_enums.hpp>
#include <vulkan/vulkan_funcs.hpp>
#include <vulkan/vulkan_handles.hpp>
#include <vulkan/vulkan_structs.hpp>

namespace mc {

Vulkan::Vulkan() {}

Vulkan::~Vulkan() { UnregisterX11(); }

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

auto Vulkan::CreateSurface(Display *display, Window window) -> void {
  vk::XlibSurfaceCreateInfoKHR create_info{{}, display, window};
  if (instance_.createXlibSurfaceKHR(&create_info, nullptr, &surface_) !=
      vk::Result::eSuccess) [[unlikely]] {
    std::println("Error creating surface");
    std::abort();
  }
}

auto Vulkan::CreateDeviceSingleQueue(
    std::tuple<vk::PhysicalDevice, std::uint32_t, std::uint32_t> device_info)
    -> void {
  auto [physical_device, queue_family_index, _] = device_info;

  std::array<float, 2> queues_priorities = {1.0f, 1.0f};

  std::array<vk::DeviceQueueCreateInfo, 1> queue_create_infos{
      vk::DeviceQueueCreateInfo{{},
                                queue_family_index,
                                queues_priorities.size(),
                                queues_priorities.data()}};

  std::array<const char *, 0> device_extensions{};
  vk::DeviceCreateInfo device_create_info{
      {},      queue_create_infos.size(), queue_create_infos.data(), 0,
      nullptr, device_extensions.size(),  device_extensions.data(),  nullptr};

  device_ = physical_device.createDevice(device_create_info);
}

auto Vulkan::CreateDeviceDoubleQueue(
    std::tuple<vk::PhysicalDevice, std::uint32_t, std::uint32_t> device_info)
    -> void {
  auto [physical_device, graphics_queue_family_index,
        surface_queue_family_index] = device_info;

  std::array<float, 1> graphics_queues_priorities = {1.0f};
  std::array<float, 1> surface_queues_priorities = {1.0f};

  std::array<vk::DeviceQueueCreateInfo, 2> queue_create_infos{
      vk::DeviceQueueCreateInfo{{},
                                graphics_queue_family_index,
                                graphics_queues_priorities.size(),
                                graphics_queues_priorities.data()},

      vk::DeviceQueueCreateInfo{{},
                                surface_queue_family_index,
                                surface_queues_priorities.size(),
                                surface_queues_priorities.data()}};

  std::array<const char *, 0> device_extensions{};
  vk::DeviceCreateInfo device_create_info{
      {},      queue_create_infos.size(), queue_create_infos.data(), 0,
      nullptr, device_extensions.size(),  device_extensions.data(),  nullptr};

  device_ = physical_device.createDevice(device_create_info);
}

auto Vulkan::CreateDevice(
    std::tuple<vk::PhysicalDevice, std::uint32_t, std::uint32_t> device_info)
    -> void {
  if (std::get<1>(device_info) == std::get<2>(device_info))
    CreateDeviceSingleQueue(device_info);
  else
    CreateDeviceDoubleQueue(device_info);
}

auto Vulkan::CreateCommandPool() -> void {}

auto Vulkan::Setup(std::string app_name, Display *display, Window window)
    -> void {
  app_name_ = app_name;
  CreateInstance();
  CreateSurface(display, window);
  vulkan_internals_present_ = true;

  // TODO: move into this class's method
  auto devices =
      std::move(PhysicalDeviceManager::GetPhysicalDevices(instance_));

  std::println("{}", devices.size());

  // TODO: move into this class's metod
  auto device =
      PhysicalDeviceManager::ChoosePhysicalDevice(devices, surface_)
          .or_else(
              [](const std::string &err)
                  -> std::expected<std::tuple<vk::PhysicalDevice, std::uint32_t,
                                              std::uint32_t>,
                                   std::byte> {
                std::println("{}", err);
                std::abort();
                return {};
              })
          .value();
  std::println("{} {}", std::get<1>(device), std::get<2>(device));

  CreateDevice(device);
}

auto Vulkan::UnregisterX11() -> void {
  if (!vulkan_internals_present_)
    return;

  device_.destroy();
  instance_.destroySurfaceKHR(surface_);
  instance_.destroy();
  vulkan_internals_present_ = false;
}

} // namespace mc
