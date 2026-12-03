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
Vulkan::Vulkan() : app_name_(), instance_(), surface_() {}
Vulkan::~Vulkan() { DestroyInstance(); }

void Vulkan::CreateSurface(Display *display, Window window) {
  vk::XlibSurfaceCreateInfoKHR create_info{{}, display, window};
  if (instance_.createXlibSurfaceKHR(&create_info, nullptr, &surface_) !=
      vk::Result::eSuccess) [[unlikely]] {
    std::println("Error creating surface");
    std::abort();
  }
}

inline void Vulkan::DestroySurface() { instance_.destroySurfaceKHR(surface_); }

void Vulkan::CreateInstance() {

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

  if (vk::createInstance(&instance_create_info, nullptr, &instance_) !=
      vk::Result::eSuccess) [[unlikely]] {
    std::println("Error creating instance");
    std::abort();
  }
}

inline void Vulkan::DestroyInstance() { instance_.destroy(); }

void Vulkan::Setup(std::string app_name, Display *display, Window window) {
  app_name_ = app_name;
  CreateInstance();
  CreateSurface(display, window);

  auto devices =
      std::move(PhysicalDeviceManager::GetPhysicalDevices(instance_));

  std::println("{}", devices.size());

  std::tuple<vk::PhysicalDevice, std::size_t, std::size_t> device =
      PhysicalDeviceManager::ChoosePhysicalDevice(devices, surface_)
          .or_else([](const std::string &err) {
            std::println("{}", err);
            std::abort();
            return std::expected<
                std::tuple<vk::PhysicalDevice, std::size_t, std::size_t>,
                std::byte>{};
          })
          .value();
  std::println("{} {}", std::get<1>(device), std::get<2>(device));
}

void Vulkan::UnregisterX11() { DestroySurface(); }
} // namespace mc
