#pragma once

#include "RHITypes.h"
#include <memory>
#include <string>
#include <vector>

namespace rhi {

struct DeviceDesc {
    bool enableValidation = true;
    bool enableDebugMarkers = true;
    const char* applicationName = "Hefesto Application";
    uint32_t applicationVersion = 1;
    void* windowHandle = nullptr;  // Required for proper GPU selection with present support
};

struct DeviceCapabilities {
    std::string deviceName;
    std::string driverVersion;
    uint64_t dedicatedVideoMemory = 0;
    uint32_t maxTextureSize = 0;
    uint32_t maxUniformBufferSize = 0;
    uint32_t maxStorageBufferSize = 0;
    uint32_t maxPushConstantSize = 0;
    uint32_t maxBoundDescriptorSets = 0;
    bool supportsGeometryShader = false;
    bool supportsTessellation = false;
    bool supportsComputeShader = false;
    bool supportsMultiDrawIndirect = false;
    bool supportsBindless = false;
    bool supportsRayTracing = false;
    bool supportsMeshShaders = false;
};

struct QueueFamilyIndices {
    int32_t graphics = -1;
    int32_t compute = -1;
    int32_t transfer = -1;
    int32_t present = -1;

    bool isComplete() const {
        return graphics >= 0 && present >= 0;
    }
};

// Forward declarations for resource creation
struct BufferDesc;
struct TextureDesc;
struct SwapchainDesc;
struct SamplerDesc;
struct ShaderDesc;
struct PipelineDesc;
struct RenderPassDesc;

class Device {
public:
    virtual ~Device() = default;

    // Non-copyable
    Device(const Device&) = delete;
    Device& operator=(const Device&) = delete;

    // Movable
    Device(Device&&) = default;
    Device& operator=(Device&&) = default;

    // Device info
    virtual const DeviceCapabilities& getCapabilities() const = 0;
    virtual const QueueFamilyIndices& getQueueFamilyIndices() const = 0;

    // Resource creation
    virtual std::unique_ptr<Buffer> createBuffer(const BufferDesc& desc) = 0;
    virtual std::unique_ptr<Texture> createTexture(const TextureDesc& desc) = 0;
    virtual std::unique_ptr<Swapchain> createSwapchain(const SwapchainDesc& desc) = 0;
    virtual std::unique_ptr<Sampler> createSampler(const SamplerDesc& desc) = 0;
    virtual std::unique_ptr<Shader> createShader(const ShaderDesc& desc) = 0;
    virtual std::unique_ptr<Pipeline> createPipeline(const PipelineDesc& desc) = 0;
    virtual std::unique_ptr<RenderPass> createRenderPass(const RenderPassDesc& desc) = 0;
    virtual std::unique_ptr<CommandBuffer> createCommandBuffer() = 0;

    // Synchronization primitives
    virtual std::unique_ptr<Fence> createFence(bool signaled = false) = 0;
    virtual std::unique_ptr<Semaphore> createSemaphore() = 0;

    // Queue operations
    virtual void submitCommandBuffer(CommandBuffer* commandBuffer, 
                                     Fence* signalFence = nullptr,
                                     const std::vector<Semaphore*>& waitSemaphores = {},
                                     const std::vector<Semaphore*>& signalSemaphores = {}) = 0;

    // Synchronization
    virtual void waitIdle() = 0;
    virtual void waitForFence(Fence* fence, uint64_t timeout = UINT64_MAX) = 0;
    virtual void resetFence(Fence* fence) = 0;

protected:
    Device() = default;
};

// Factory function to create a device (implemented in backend-specific code)
std::unique_ptr<Device> createDevice(const DeviceDesc& desc);

} // namespace rhi
