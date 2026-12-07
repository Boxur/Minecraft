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

auto Vulkan::CreateSurface(Display *display, Window window) -> void {
  vk::XlibSurfaceCreateInfoKHR create_info{{}, display, window};
  if (instance_.createXlibSurfaceKHR(&create_info, nullptr, &surface_) !=
      vk::Result::eSuccess) [[unlikely]] {
    std::println("Error creating surface");
    std::abort();
  }
}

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

auto Vulkan::Setup(std::string app_name, Display *display, Window window)
    -> void {
  app_name_ = app_name;
  CreateInstance();
  CreateSurface(display, window);
  instance_present_ = true;

  // TODO: move into this class's method
  auto devices =
      std::move(PhysicalDeviceManager::GetPhysicalDevices(instance_));

  std::println("{}", devices.size());

  // TODO: move into this class's metod
  auto device =
      PhysicalDeviceManager::ChoosePhysicalDevice(devices, surface_)
          .or_else(
              [](const std::string &err)
                  -> std::expected<
                      std::tuple<vk::PhysicalDevice, std::size_t, std::size_t>,
                      std::byte> {
                std::println("{}", err);
                std::abort();
                return {};
              })
          .value();
  std::println("{} {}", std::get<1>(device), std::get<2>(device));
}

auto Vulkan::UnregisterX11() -> void {
  if (!instance_present_)
    return;

  instance_.destroySurfaceKHR(surface_);
  instance_.destroy();
  instance_present_ = false;
}

} // namespace mc
