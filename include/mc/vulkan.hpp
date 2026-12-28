#ifndef VULKAN_HPP_
#define VULKAN_HPP_

#define VK_USE_PLATFORM_XLIB_KHR

#include "mc/result.hpp"

#include "vulkan/vulkan.hpp"

#include <X11/X.h>
#include <X11/Xlib.h>

#include <filesystem>
#include <variant>

namespace mc {

namespace error_codes {

constexpr std::uint32_t out_of_date = 1;

}

class Vulkan {
  using XWindow = ::Window;
  using XDisplay = ::Display;

public:
  Vulkan() = default;

  /**************************************************************************
   * For now delete to prevent moving/copying I will decide what to do with *
   * those later                                                            *
   **************************************************************************/

  Vulkan(const Vulkan &) = delete;

  Vulkan(Vulkan &&) = delete;

  auto operator=(const Vulkan &) = delete;

  auto operator=(Vulkan &&) = delete;

  /**************************************************************************/

  ~Vulkan();

  auto Init(std::string_view app_name = {}, XDisplay *display = {},
            XWindow window = {}, std::filesystem::path vertex_shader_path = {},
            std::filesystem::path fragment_shader_path = {}) -> Result<void>;

  auto UnregisterX11() -> void;

private:
  /************
   * INSTANCE *
   ************/

  auto CreateInstance(std::string_view app_name) -> Result<void>;

  /***********
   * SURFACE *
   ***********/

  auto CreateSurface(XDisplay *display, XWindow window) -> Result<void>;

  /**********
   * DEVICE *
   **********/
  struct PhysicalDevice;
  struct PhysicalDeviceInfo;

  using SingleQueueIndex = std::uint32_t;

  struct DoubleQueueIndexes;

  using QueueIndex = std::variant<SingleQueueIndex, DoubleQueueIndexes>;

  auto CreateDevice() -> Result<void>;

  auto CreateDevice(SingleQueueIndex queue_index, vk::PhysicalDevice device)
      -> std::pair<vk::Device, QueueIndex>;
  auto CreateDevice(DoubleQueueIndexes queue_indexes, vk::PhysicalDevice device)
      -> std::pair<vk::Device, QueueIndex>;

  auto ChoosePhysicalDevice() const -> Result<PhysicalDevice>;

  auto CalculatePhysicalDeviceInfo(vk::PhysicalDevice device) const
      -> Result<PhysicalDeviceInfo>;

  [[nodiscard]] auto
  IsPhysicalDeviceDiscreteGPU(vk::PhysicalDevice device) const -> bool;

  [[nodiscard]] auto ChooseGraphicsQueueFamily(
      std::span<vk::QueueFamilyProperties2> queue_families) const
      -> std::optional<std::uint32_t>;

  auto ChooseSurfaceQueueFamily(vk::PhysicalDevice device,
                                std::uint32_t queue_family_count) const
      -> Result<std::optional<std::uint32_t>>;

  auto GetSurfaceCapabilities() -> Result<vk::SurfaceCapabilitiesKHR>;

  auto InvalidateSurfaceCapabilities() -> void;

  struct DoubleQueueIndexes {
    std::uint32_t graphics_queue_index;
    std::uint32_t surface_queue_index;
  };

  struct PhysicalDevice {
    vk::PhysicalDevice device;
    QueueIndex queue_index;
  };

  struct PhysicalDeviceInfo {
    std::uint8_t score;
    std::optional<std::uint32_t> graphics_queue_index;
    std::optional<std::uint32_t> surface_queue_index;
    vk::PhysicalDevice physical_device;
  };

  /*********
   * QUEUE *
   *********/

  auto CreateQueue() -> Result<void>;

  /*********
   * FENCE *
   *********/

  auto CreateFence() -> Result<void>;

  /**********
   * BUFFER *
   **********/

  auto CreateBuffer() -> Result<void>;

  /*************
   * SWAPCHAIN *
   *************/

  auto CreateSwapchain() -> Result<void>;

  /****************
   * COMMAND POOL *
   ****************/

  auto CreateCommandPool() -> Result<void>;

  /******************
   * COMMAND BUFFER *
   ******************/

  auto CreateCommandBuffer() -> Result<void>;

  /*****************
   * SHADER MODULE *
   *****************/

  auto CreateShaderModules(std::filesystem::path vertex_shader_path,
                           std::filesystem::path fragment_shader_path)
      -> Result<void>;

  auto CreateVertexShaderModule(std::filesystem::path shader_path)
      -> Result<vk::ShaderModule>;

  auto CreateFragmentShaderModule(std::filesystem::path shader_path)
      -> Result<vk::ShaderModule>;

  auto ReadShaderCode(std::filesystem::path shader_path)
      -> Result<std::vector<std::uint32_t>>;

  /*******************
   * PIPELINE LAYOUT *
   *******************/

  auto CreatePipelineLayout() -> Result<void>;

  /*********************
   * GRAPHICS PIPELINE *
   *********************/

  auto CreateGraphicsPipeline() -> Result<void>;

  auto GeneratePipelineShaderStageCreateInfo(
      std::string_view name, vk::ShaderModule module,
      vk::ShaderStageFlagBits shader_stage_flag_bits) const
      -> vk::PipelineShaderStageCreateInfo;

  auto GenerateVertexInputBindingDescription() const
      -> vk::VertexInputBindingDescription;

  auto GenerateVertexInputAttributeDescription() const
      -> vk::VertexInputAttributeDescription;

  auto GeneratePipelineVertexInputStateCreateInfo(
      std::span<vk::VertexInputBindingDescription> binding_descriptions,
      std::span<vk::VertexInputAttributeDescription> attribure_descriptions)
      const -> vk::PipelineVertexInputStateCreateInfo;

  auto GeneratePipelineInputAssemblyStateCreateInfo() const
      -> vk::PipelineInputAssemblyStateCreateInfo;

  auto
  GeneratePipelineViewportStateCreateInfo(std::span<vk::Viewport> viewports,
                                          std::span<vk::Rect2D> scissors) const
      -> vk::PipelineViewportStateCreateInfo;

  auto GeneratePipelineRasterizationStateCreateInfo() const
      -> vk::PipelineRasterizationStateCreateInfo;

  auto GeneratePipelineMultisampleStateCreateInfo() const
      -> vk::PipelineMultisampleStateCreateInfo;

  auto GeneratePipelineColorBlendStateCreateInfo(
      std::span<vk::PipelineColorBlendAttachmentState> attachments) const
      -> vk::PipelineColorBlendStateCreateInfo;

  auto GeneratePipelineDynamicStateCreateInfo(
      std::span<vk::DynamicState> dynamic_states) const
      -> vk::PipelineDynamicStateCreateInfo;

  auto GeneratePipelineRenderingCreateInfo(
      std::span<vk::Format> color_attachment_formats) const
      -> vk::PipelineRenderingCreateInfo;

  /**************
   * IMAGE VIEW *
   **************/

  auto CreateImageViews() -> Result<void>;

  /**********
   * MEMORY *
   **********/

  auto AllocateMemory() -> Result<void>;

  auto BindMemoryToBuffer() -> Result<void>;

  auto MapMemory() -> Result<void>;

  /**************
   * SEMAPHORES *
   **************/

  auto CreateSemaphores() -> Result<void>;

public:
  auto BeginDraw() -> Result<void>;

  auto BindState() -> Result<void>;

  auto Draw() -> Result<void>;

  auto EndDraw() -> Result<void>;

  auto Present() -> Result<void>;

  auto Resize() -> Result<void>;

private:
  std::optional<vk::Instance> instance_{};
  std::optional<vk::SurfaceKHR> surface_{};

  std::optional<vk::PhysicalDevice> physical_device_;
  std::optional<vk::Device> device_;
  std::optional<QueueIndex> queue_index_;

  std::optional<vk::SurfaceCapabilitiesKHR> surface_capabilities_{};

  std::optional<vk::Queue> queue_{};

  std::optional<vk::Fence> fence_{};

  std::optional<vk::Buffer> buffer_{};

  std::optional<vk::SwapchainKHR> swapchain_{};

  std::optional<vk::CommandPool> command_pool_{};

  std::optional<vk::CommandBuffer> command_buffer_{};

  std::optional<vk::ShaderModule> vertex_shader_module_{};
  std::optional<vk::ShaderModule> fragment_shader_module_{};

  std::optional<vk::PipelineLayout> pipeline_layout_{};

  std::optional<vk::Pipeline> graphics_pipeline_{};

  std::vector<vk::Image> images_{};
  std::vector<vk::ImageView> image_views_{};

  std::optional<vk::DeviceMemory> device_memory_{};

  void *memory_data_{nullptr};

  std::vector<vk::Semaphore> semaphores_{};
  std::optional<vk::Semaphore> acquire_semaphore_{};

  std::optional<std::uint32_t> image_index_{};
};

} // namespace mc

#endif
