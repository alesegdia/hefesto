#include "VulkanDevice.h"
#include "VulkanBuffer.h"
#include "VulkanTexture.h"
#include "VulkanSwapchain.h"
#include "VulkanCommandBuffer.h"
#include "VulkanPipeline.h"
#include "VulkanRenderPass.h"
#include "VulkanShader.h"
#include "VulkanSampler.h"
#include "VulkanSynchronization.h"

#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>

#include <stdexcept>
#include <iostream>

namespace rhi {
namespace vulkan {

VulkanDevice::VulkanDevice(const DeviceDesc& desc) 
    : m_enableValidation(desc.enableValidation)
    , m_enableDebugMarkers(desc.enableDebugMarkers) {
    CreateInstance(desc);
    
    // Create surface from window handle for physical device selection
    VkSurfaceKHR surface = VK_NULL_HANDLE;
    if (desc.windowHandle) {
        GLFWwindow* window = static_cast<GLFWwindow*>(desc.windowHandle);
        if (glfwCreateWindowSurface(m_instance, window, nullptr, &surface) != VK_SUCCESS) {
            throw std::runtime_error("Failed to create window surface for device selection");
        }
        m_surface = surface;
    }
    
    SelectPhysicalDevice(surface);
    CreateLogicalDevice();
    CreateAllocator();
    CreateCommandPool();
    CreateDescriptorPool();
    QueryCapabilities();
}

VulkanDevice::~VulkanDevice() {
    WaitIdle();

    if (m_commandPool != VK_NULL_HANDLE) {
        vkDestroyCommandPool(m_device, m_commandPool, nullptr);
    }

    if (m_descriptorPool != VK_NULL_HANDLE) {
        vkDestroyDescriptorPool(m_device, m_descriptorPool, nullptr);
    }

    if (m_allocator != VK_NULL_HANDLE) {
        vmaDestroyAllocator(m_allocator);
    }

    if (m_surface != VK_NULL_HANDLE) {
        vkDestroySurfaceKHR(m_instance, m_surface, nullptr);
    }

    vkb::destroy_device(m_vkbDevice);
    vkb::destroy_instance(m_vkbInstance);
}

void VulkanDevice::CreateInstance(const DeviceDesc& desc) {
    vkb::InstanceBuilder builder;
    
    auto inst_ret = builder
        .set_app_name(desc.applicationName)
        .set_engine_name("Hefesto")
        .require_api_version(1, 2, 0)
        .request_validation_layers(m_enableValidation)
        .use_default_debug_messenger()
        .build();

    if (!inst_ret) {
        throw std::runtime_error("Failed to create Vulkan instance: " + inst_ret.error().message());
    }

    m_vkbInstance = inst_ret.value();
    m_instance = m_vkbInstance.instance;
    m_debugMessenger = m_vkbInstance.debug_messenger;

    // Load debug function pointers
    if (m_enableDebugMarkers) {
        m_vkSetDebugUtilsObjectNameEXT = reinterpret_cast<PFN_vkSetDebugUtilsObjectNameEXT>(
            vkGetInstanceProcAddr(m_instance, "vkSetDebugUtilsObjectNameEXT"));
        m_vkCmdBeginDebugUtilsLabelEXT = reinterpret_cast<PFN_vkCmdBeginDebugUtilsLabelEXT>(
            vkGetInstanceProcAddr(m_instance, "vkCmdBeginDebugUtilsLabelEXT"));
        m_vkCmdEndDebugUtilsLabelEXT = reinterpret_cast<PFN_vkCmdEndDebugUtilsLabelEXT>(
            vkGetInstanceProcAddr(m_instance, "vkCmdEndDebugUtilsLabelEXT"));
        m_vkCmdInsertDebugUtilsLabelEXT = reinterpret_cast<PFN_vkCmdInsertDebugUtilsLabelEXT>(
            vkGetInstanceProcAddr(m_instance, "vkCmdInsertDebugUtilsLabelEXT"));
    }
}

void VulkanDevice::SelectPhysicalDevice(VkSurfaceKHR surface) {
    vkb::PhysicalDeviceSelector selector{m_vkbInstance};
    
    if (surface != VK_NULL_HANDLE) {
        selector.set_surface(surface);
    }
    
    auto phys_ret = selector
        .set_minimum_version(1, 2)
        .prefer_gpu_device_type(vkb::PreferredDeviceType::discrete)
        .select();

    if (!phys_ret) {
        throw std::runtime_error("Failed to select physical device: " + phys_ret.error().message());
    }

    m_vkbPhysicalDevice = phys_ret.value();
    m_physicalDevice = m_vkbPhysicalDevice.physical_device;
}

void VulkanDevice::CreateLogicalDevice() {
    vkb::DeviceBuilder deviceBuilder{m_vkbPhysicalDevice};

    auto dev_ret = deviceBuilder.build();
    if (!dev_ret) {
        throw std::runtime_error("Failed to create logical device: " + dev_ret.error().message());
    }

    m_vkbDevice = dev_ret.value();
    m_device = m_vkbDevice.device;

    // Get queues
    auto graphics_queue_ret = m_vkbDevice.get_queue(vkb::QueueType::graphics);
    if (graphics_queue_ret) {
        m_graphicsQueue = graphics_queue_ret.value();
        m_queueFamilyIndices.graphics = m_vkbDevice.get_queue_index(vkb::QueueType::graphics).value();
    }

    auto present_queue_ret = m_vkbDevice.get_queue(vkb::QueueType::present);
    if (present_queue_ret) {
        m_presentQueue = present_queue_ret.value();
        m_queueFamilyIndices.present = m_vkbDevice.get_queue_index(vkb::QueueType::present).value();
    }

    auto compute_queue_ret = m_vkbDevice.get_queue(vkb::QueueType::compute);
    if (compute_queue_ret) {
        m_computeQueue = compute_queue_ret.value();
        m_queueFamilyIndices.compute = m_vkbDevice.get_queue_index(vkb::QueueType::compute).value();
    }

    auto transfer_queue_ret = m_vkbDevice.get_queue(vkb::QueueType::transfer);
    if (transfer_queue_ret) {
        m_transferQueue = transfer_queue_ret.value();
        m_queueFamilyIndices.transfer = m_vkbDevice.get_queue_index(vkb::QueueType::transfer).value();
    }
}

void VulkanDevice::CreateAllocator() {
    VmaAllocatorCreateInfo allocatorInfo = {};
    allocatorInfo.vulkanApiVersion = VK_API_VERSION_1_2;
    allocatorInfo.physicalDevice = m_physicalDevice;
    allocatorInfo.device = m_device;
    allocatorInfo.instance = m_instance;

    VK_CHECK(vmaCreateAllocator(&allocatorInfo, &m_allocator));
}

void VulkanDevice::CreateCommandPool() {
    VkCommandPoolCreateInfo poolInfo = {};
    poolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    poolInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    poolInfo.queueFamilyIndex = static_cast<uint32_t>(m_queueFamilyIndices.graphics);

    VK_CHECK(vkCreateCommandPool(m_device, &poolInfo, nullptr, &m_commandPool));
}

void VulkanDevice::CreateDescriptorPool() {
    // Large pool to support immediate-mode descriptor binding in the command buffer
    std::vector<VkDescriptorPoolSize> poolSizes = {
        {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,          512},
        {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,  512},
        {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,          128},
        {VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,           128},
        {VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,           128},
        {VK_DESCRIPTOR_TYPE_SAMPLER,                 128},
    };

    VkDescriptorPoolCreateInfo poolInfo = {};
    poolInfo.sType         = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    poolInfo.flags         = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT;
    poolInfo.maxSets       = 1024;
    poolInfo.poolSizeCount = static_cast<uint32_t>(poolSizes.size());
    poolInfo.pPoolSizes    = poolSizes.data();

    VK_CHECK(vkCreateDescriptorPool(m_device, &poolInfo, nullptr, &m_descriptorPool));
}

VkDescriptorSet VulkanDevice::AllocateDescriptorSet(VkDescriptorSetLayout layout) {
    VkDescriptorSetAllocateInfo allocInfo = {};
    allocInfo.sType              = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    allocInfo.descriptorPool     = m_descriptorPool;
    allocInfo.descriptorSetCount = 1;
    allocInfo.pSetLayouts        = &layout;

    VkDescriptorSet set = VK_NULL_HANDLE;
    VK_CHECK(vkAllocateDescriptorSets(m_device, &allocInfo, &set));
    return set;
}

void VulkanDevice::FreeDescriptorSet(VkDescriptorSet set) {
    if (set != VK_NULL_HANDLE) {
        vkFreeDescriptorSets(m_device, m_descriptorPool, 1, &set);
    }
}

void VulkanDevice::QueryCapabilities() {
    VkPhysicalDeviceProperties props;
    vkGetPhysicalDeviceProperties(m_physicalDevice, &props);

    m_capabilities.deviceName = props.deviceName;
    m_capabilities.driverVersion = std::to_string(VK_VERSION_MAJOR(props.driverVersion)) + "." +
                                   std::to_string(VK_VERSION_MINOR(props.driverVersion)) + "." +
                                   std::to_string(VK_VERSION_PATCH(props.driverVersion));
    m_capabilities.maxTextureSize = props.limits.maxImageDimension2D;
    m_capabilities.maxUniformBufferSize = props.limits.maxUniformBufferRange;
    m_capabilities.maxStorageBufferSize = props.limits.maxStorageBufferRange;
    m_capabilities.maxPushConstantSize = props.limits.maxPushConstantsSize;
    m_capabilities.maxBoundDescriptorSets = props.limits.maxBoundDescriptorSets;

    VkPhysicalDeviceFeatures features;
    vkGetPhysicalDeviceFeatures(m_physicalDevice, &features);

    m_capabilities.supportsGeometryShader = features.geometryShader;
    m_capabilities.supportsTessellation = features.tessellationShader;
    m_capabilities.supportsComputeShader = true; // Always available in Vulkan
    m_capabilities.supportsMultiDrawIndirect = features.multiDrawIndirect;

    VkPhysicalDeviceMemoryProperties memProps;
    vkGetPhysicalDeviceMemoryProperties(m_physicalDevice, &memProps);

    for (uint32_t i = 0; i < memProps.memoryHeapCount; ++i) {
        if (memProps.memoryHeaps[i].flags & VK_MEMORY_HEAP_DEVICE_LOCAL_BIT) {
            m_capabilities.dedicatedVideoMemory = memProps.memoryHeaps[i].size;
            break;
        }
    }
}

std::unique_ptr<Buffer> VulkanDevice::CreateBuffer(const BufferDesc& desc) {
    return std::make_unique<VulkanBuffer>(*this, desc);
}

std::unique_ptr<Texture> VulkanDevice::CreateTexture(const TextureDesc& desc) {
    return std::make_unique<VulkanTexture>(*this, desc);
}

std::unique_ptr<Swapchain> VulkanDevice::CreateSwapchain(const SwapchainDesc& desc) {
    return std::make_unique<VulkanSwapchain>(*this, desc);
}

std::unique_ptr<Sampler> VulkanDevice::CreateSampler(const SamplerDesc& desc) {
    return std::make_unique<VulkanSampler>(*this, desc);
}

std::unique_ptr<Shader> VulkanDevice::CreateShader(const ShaderDesc& desc) {
    return std::make_unique<VulkanShader>(*this, desc);
}

std::unique_ptr<Pipeline> VulkanDevice::CreatePipeline(const PipelineDesc& desc) {
    return std::make_unique<VulkanPipeline>(*this, desc);
}

std::unique_ptr<RenderPass> VulkanDevice::CreateRenderPass(const RenderPassDesc& desc) {
    return std::make_unique<VulkanRenderPass>(*this, desc);
}

std::unique_ptr<CommandBuffer> VulkanDevice::CreateCommandBuffer() {
    return std::make_unique<VulkanCommandBuffer>(*this);
}

std::unique_ptr<Fence> VulkanDevice::CreateFence(bool signaled) {
    return std::make_unique<VulkanFence>(*this, signaled);
}

std::unique_ptr<Semaphore> VulkanDevice::CreateSemaphore() {
    return std::make_unique<VulkanSemaphore>(*this);
}

void VulkanDevice::SubmitCommandBuffer(CommandBuffer* commandBuffer,
                                       Fence* signalFence,
                                       const std::vector<Semaphore*>& waitSemaphores,
                                       const std::vector<Semaphore*>& signalSemaphores) {
    auto* vkCmdBuffer = static_cast<VulkanCommandBuffer*>(commandBuffer);
    VkCommandBuffer cmdBuffer = vkCmdBuffer->GetHandle();

    std::vector<VkSemaphore> vkWaitSemaphores;
    std::vector<VkPipelineStageFlags> waitStages;
    for (auto* sem : waitSemaphores) {
        vkWaitSemaphores.push_back(static_cast<VulkanSemaphore*>(sem)->GetHandle());
        waitStages.push_back(VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT);
    }

    std::vector<VkSemaphore> vkSignalSemaphores;
    for (auto* sem : signalSemaphores) {
        vkSignalSemaphores.push_back(static_cast<VulkanSemaphore*>(sem)->GetHandle());
    }

    VkSubmitInfo submitInfo = {};
    submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submitInfo.waitSemaphoreCount = static_cast<uint32_t>(vkWaitSemaphores.size());
    submitInfo.pWaitSemaphores = vkWaitSemaphores.data();
    submitInfo.pWaitDstStageMask = waitStages.data();
    submitInfo.commandBufferCount = 1;
    submitInfo.pCommandBuffers = &cmdBuffer;
    submitInfo.signalSemaphoreCount = static_cast<uint32_t>(vkSignalSemaphores.size());
    submitInfo.pSignalSemaphores = vkSignalSemaphores.data();

    VkFence vkFence = signalFence ? static_cast<VulkanFence*>(signalFence)->GetHandle() : VK_NULL_HANDLE;
    VK_CHECK(vkQueueSubmit(m_graphicsQueue, 1, &submitInfo, vkFence));
}

void VulkanDevice::WaitIdle() {
    if (m_device != VK_NULL_HANDLE) {
        vkDeviceWaitIdle(m_device);
    }
}

void VulkanDevice::WaitForFence(Fence* fence, uint64_t timeout) {
    auto* vkFence = static_cast<VulkanFence*>(fence);
    vkFence->Wait(timeout);
}

void VulkanDevice::ResetFence(Fence* fence) {
    auto* vkFence = static_cast<VulkanFence*>(fence);
    vkFence->Reset();
}

void VulkanDevice::SetDebugName(VkObjectType objectType, uint64_t handle, const char* name) {
    if (m_vkSetDebugUtilsObjectNameEXT && name) {
        VkDebugUtilsObjectNameInfoEXT nameInfo = {};
        nameInfo.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_OBJECT_NAME_INFO_EXT;
        nameInfo.objectType = objectType;
        nameInfo.objectHandle = handle;
        nameInfo.pObjectName = name;
        m_vkSetDebugUtilsObjectNameEXT(m_device, &nameInfo);
    }
}

} // namespace vulkan

// Factory function implementation
std::unique_ptr<Device> createDevice(const DeviceDesc& desc) {
    return std::make_unique<vulkan::VulkanDevice>(desc);
}

} // namespace rhi
