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
    void* windowHandle = nullptr;  // Required for proper GPU selection with Present support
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

    bool IsComplete() const {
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
    virtual const DeviceCapabilities& GetCapabilities() const = 0;
    virtual const QueueFamilyIndices& GetQueueFamilyIndices() const = 0;

    // Resource creation
    virtual std::unique_ptr<Buffer> CreateBuffer(const BufferDesc& desc) = 0;
    virtual std::unique_ptr<Texture> CreateTexture(const TextureDesc& desc) = 0;
    virtual std::unique_ptr<Swapchain> CreateSwapchain(const SwapchainDesc& desc) = 0;
    virtual std::unique_ptr<Sampler> CreateSampler(const SamplerDesc& desc) = 0;
    virtual std::unique_ptr<Shader> CreateShader(const ShaderDesc& desc) = 0;
    virtual std::unique_ptr<Pipeline> CreatePipeline(const PipelineDesc& desc) = 0;
    virtual std::unique_ptr<RenderPass> CreateRenderPass(const RenderPassDesc& desc) = 0;
    virtual std::unique_ptr<CommandBuffer> CreateCommandBuffer() = 0;

    // Synchronization primitives
    virtual std::unique_ptr<Fence> CreateFence(bool signaled = false) = 0;
    virtual std::unique_ptr<Semaphore> CreateSemaphore() = 0;

    // Queue operations
    virtual void SubmitCommandBuffer(CommandBuffer* commandBuffer, 
                                     Fence* signalFence = nullptr,
                                     const std::vector<Semaphore*>& waitSemaphores = {},
                                     const std::vector<Semaphore*>& signalSemaphores = {}) = 0;

    // Synchronization
    virtual void WaitIdle() = 0;
    virtual void WaitForFence(Fence* fence, uint64_t timeout = UINT64_MAX) = 0;
    virtual void ResetFence(Fence* fence) = 0;

protected:
    Device() = default;
};

// Factory function to create a device (implemented in backend-specific code)
std::unique_ptr<Device> createDevice(const DeviceDesc& desc);

} // namespace rhi
