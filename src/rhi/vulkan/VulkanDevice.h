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
    const DeviceCapabilities& getCapabilities() const override { return m_capabilities; }
    const QueueFamilyIndices& getQueueFamilyIndices() const override { return m_queueFamilyIndices; }

    // Resource creation
    std::unique_ptr<Buffer> createBuffer(const BufferDesc& desc) override;
    std::unique_ptr<Texture> createTexture(const TextureDesc& desc) override;
    std::unique_ptr<Swapchain> createSwapchain(const SwapchainDesc& desc) override;
    std::unique_ptr<Sampler> createSampler(const SamplerDesc& desc) override;
    std::unique_ptr<Shader> createShader(const ShaderDesc& desc) override;
    std::unique_ptr<Pipeline> createPipeline(const PipelineDesc& desc) override;
    std::unique_ptr<RenderPass> createRenderPass(const RenderPassDesc& desc) override;
    std::unique_ptr<CommandBuffer> createCommandBuffer() override;

    // Synchronization primitives
    std::unique_ptr<Fence> createFence(bool signaled = false) override;
    std::unique_ptr<Semaphore> createSemaphore() override;

    // Queue operations
    void submitCommandBuffer(CommandBuffer* commandBuffer,
                            Fence* signalFence = nullptr,
                            const std::vector<Semaphore*>& waitSemaphores = {},
                            const std::vector<Semaphore*>& signalSemaphores = {}) override;

    // Synchronization
    void waitIdle() override;
    void waitForFence(Fence* fence, uint64_t timeout = UINT64_MAX) override;
    void resetFence(Fence* fence) override;

    // Vulkan-specific getters
    VkInstance getInstance() const { return m_instance; }
    VkPhysicalDevice getPhysicalDevice() const { return m_physicalDevice; }
    VkDevice getDevice() const { return m_device; }
    VmaAllocator getAllocator() const { return m_allocator; }
    VkQueue getGraphicsQueue() const { return m_graphicsQueue; }
    VkQueue getPresentQueue() const { return m_presentQueue; }
    VkQueue getComputeQueue() const { return m_computeQueue; }
    VkQueue getTransferQueue() const { return m_transferQueue; }
    VkCommandPool getCommandPool() const { return m_commandPool; }
    VkSurfaceKHR getSurface() const { return m_surface; }
    VkDescriptorPool getDescriptorPool() const { return m_descriptorPool; }

    // Descriptor set helpers
    VkDescriptorSet allocateDescriptorSet(VkDescriptorSetLayout layout);
    void freeDescriptorSet(VkDescriptorSet set);

    // Debug utilities
    void setDebugName(VkObjectType objectType, uint64_t handle, const char* name);

private:
    void createInstance(const DeviceDesc& desc);
    void selectPhysicalDevice(VkSurfaceKHR surface);
    void createLogicalDevice();
    void createAllocator();
    void createCommandPool();
    void createDescriptorPool();
    void queryCapabilities();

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
