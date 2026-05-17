#pragma once

#include "../Device.h"
#include "VulkanTypes.h"
#include <VkBootstrap.h>
#include <vk_mem_alloc.h>

namespace rhi {
namespace vulkan {

// Forward declarations
class VulkanBuffer;
class VulkanTexture;
class VulkanSwapchain;
class VulkanCommandBuffer;
class VulkanPipeline;
class VulkanRenderPass;
class VulkanShader;
class VulkanSampler;
class VulkanFence;
class VulkanSemaphore;

class VulkanDevice : public Device {
public:
    explicit VulkanDevice(const DeviceDesc& desc);
    ~VulkanDevice() override;

    // Device info
    const DeviceCapabilities& GetCapabilities() const override { return m_capabilities; }
    const QueueFamilyIndices& GetQueueFamilyIndices() const override { return m_queueFamilyIndices; }

    // Resource creation
    std::unique_ptr<Buffer> CreateBuffer(const BufferDesc& desc) override;
    std::unique_ptr<Texture> CreateTexture(const TextureDesc& desc) override;
    std::unique_ptr<Swapchain> CreateSwapchain(const SwapchainDesc& desc) override;
    std::unique_ptr<Sampler> CreateSampler(const SamplerDesc& desc) override;
    std::unique_ptr<Shader> CreateShader(const ShaderDesc& desc) override;
    std::unique_ptr<Pipeline> CreatePipeline(const PipelineDesc& desc) override;
    std::unique_ptr<RenderPass> CreateRenderPass(const RenderPassDesc& desc) override;
    std::unique_ptr<CommandBuffer> CreateCommandBuffer() override;

    // Synchronization primitives
    std::unique_ptr<Fence> CreateFence(bool signaled = false) override;
    std::unique_ptr<Semaphore> CreateSemaphore() override;

    // Queue operations
    void SubmitCommandBuffer(CommandBuffer* commandBuffer,
                            Fence* signalFence = nullptr,
                            const std::vector<Semaphore*>& waitSemaphores = {},
                            const std::vector<Semaphore*>& signalSemaphores = {}) override;

    // Synchronization
    void WaitIdle() override;
    void WaitForFence(Fence* fence, uint64_t timeout = UINT64_MAX) override;
    void ResetFence(Fence* fence) override;

    // Vulkan-specific getters
    VkInstance GetInstance() const { return m_instance; }
    VkPhysicalDevice GetPhysicalDevice() const { return m_physicalDevice; }
    VkDevice GetDevice() const { return m_device; }
    VmaAllocator GetAllocator() const { return m_allocator; }
    VkQueue GetGraphicsQueue() const { return m_graphicsQueue; }
    VkQueue GetPresentQueue() const { return m_presentQueue; }
    VkQueue GetComputeQueue() const { return m_computeQueue; }
    VkQueue GetTransferQueue() const { return m_transferQueue; }
    VkCommandPool GetCommandPool() const { return m_commandPool; }
    VkSurfaceKHR GetSurface() const { return m_surface; }
    VkDescriptorPool GetDescriptorPool() const { return m_descriptorPool; }

    // Descriptor set helpers
    VkDescriptorSet AllocateDescriptorSet(VkDescriptorSetLayout layout);
    void FreeDescriptorSet(VkDescriptorSet set);

    // Debug utilities
    void SetDebugName(VkObjectType objectType, uint64_t handle, const char* name);

private:
    void CreateInstance(const DeviceDesc& desc);
    void SelectPhysicalDevice(VkSurfaceKHR surface);
    void CreateLogicalDevice();
    void CreateAllocator();
    void CreateCommandPool();
    void CreateDescriptorPool();
    void QueryCapabilities();

    // Vulkan objects
    VkInstance m_instance = VK_NULL_HANDLE;
    VkDebugUtilsMessengerEXT m_debugMessenger = VK_NULL_HANDLE;
    VkPhysicalDevice m_physicalDevice = VK_NULL_HANDLE;
    VkDevice m_device = VK_NULL_HANDLE;
    VmaAllocator m_allocator = VK_NULL_HANDLE;
    VkCommandPool m_commandPool = VK_NULL_HANDLE;
    VkDescriptorPool m_descriptorPool = VK_NULL_HANDLE;
    VkSurfaceKHR m_surface = VK_NULL_HANDLE;  // Temporary surface for device selection

    // Queues
    VkQueue m_graphicsQueue = VK_NULL_HANDLE;
    VkQueue m_presentQueue = VK_NULL_HANDLE;
    VkQueue m_computeQueue = VK_NULL_HANDLE;
    VkQueue m_transferQueue = VK_NULL_HANDLE;

    // vk-bootstrap objects
    vkb::Instance m_vkbInstance;
    vkb::PhysicalDevice m_vkbPhysicalDevice;
    vkb::Device m_vkbDevice;

    // Device info
    DeviceCapabilities m_capabilities;
    QueueFamilyIndices m_queueFamilyIndices;
    bool m_enableValidation = true;
    bool m_enableDebugMarkers = true;

    // Debug function pointers
    PFN_vkSetDebugUtilsObjectNameEXT m_vkSetDebugUtilsObjectNameEXT = nullptr;
    PFN_vkCmdBeginDebugUtilsLabelEXT m_vkCmdBeginDebugUtilsLabelEXT = nullptr;
    PFN_vkCmdEndDebugUtilsLabelEXT m_vkCmdEndDebugUtilsLabelEXT = nullptr;
    PFN_vkCmdInsertDebugUtilsLabelEXT m_vkCmdInsertDebugUtilsLabelEXT = nullptr;
};

} // namespace vulkan
} // namespace rhi
