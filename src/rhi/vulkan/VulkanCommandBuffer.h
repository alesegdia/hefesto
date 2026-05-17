#pragma once

#include "../CommandBuffer.h"
#include "VulkanTypes.h"
#include <unordered_map>
#include <vector>

namespace rhi {
namespace vulkan {

class VulkanDevice;
class VulkanBuffer;
class VulkanTexture;
class VulkanPipeline;
class VulkanRenderPass;

class VulkanCommandBuffer : public CommandBuffer {
public:
    explicit VulkanCommandBuffer(VulkanDevice& device);
    ~VulkanCommandBuffer() override;

    // Recording
    void Begin() override;
    void End() override;
    void Reset() override;

    // Render pass
    void BeginRenderPass(RenderPass* renderPass, 
                        const std::vector<ClearColorValue>& clearColors = {}, 
                        const ClearDepthStencilValue* depthStencil = nullptr) override;
    void BeginRenderPass(RenderPass* renderPass,
                        const std::vector<Texture*>& colorAttachments,
                        Texture* depthAttachment,
                        const std::vector<ClearColorValue>& clearColors = {},
                        const ClearDepthStencilValue* depthStencil = nullptr) override;
    void EndRenderPass() override;
    void NextSubpass() override;

    // Pipeline binding
    void BindPipeline(Pipeline* pipeline) override;
    void BindVertexBuffer(Buffer* buffer, uint32_t binding = 0, DeviceSize offset = 0) override;
    void BindIndexBuffer(Buffer* buffer, IndexType indexType, DeviceSize offset = 0) override;

    // Dynamic state
    void SetViewport(const Viewport& viewport) override;
    void SetScissor(const Rect2D& scissor) override;
    void SetBlendConstants(float r, float g, float b, float a) override;
    void SetDepthBias(float constantFactor, float clamp, float slopeFactor) override;
    void SetStencilReference(uint32_t reference) override;

    // Draw commands
    void Draw(uint32_t vertexCount, uint32_t instanceCount = 1, 
              uint32_t firstVertex = 0, uint32_t firstInstance = 0) override;
    void DrawIndexed(uint32_t indexCount, uint32_t instanceCount = 1, 
                     uint32_t firstIndex = 0, int32_t vertexOffset = 0, 
                     uint32_t firstInstance = 0) override;
    void DrawIndirect(Buffer* buffer, DeviceSize offset, 
                      uint32_t drawCount, uint32_t stride) override;
    void DrawIndexedIndirect(Buffer* buffer, DeviceSize offset, 
                             uint32_t drawCount, uint32_t stride) override;

    // Compute commands
    void Dispatch(uint32_t groupCountX, uint32_t groupCountY, uint32_t groupCountZ) override;
    void DispatchIndirect(Buffer* buffer, DeviceSize offset) override;

    // Transfer commands
    void CopyBuffer(Buffer* src, Buffer* dst, 
                    DeviceSize srcOffset, DeviceSize dstOffset, DeviceSize size) override;
    void CopyBufferToTexture(Buffer* src, Texture* dst, 
                             DeviceSize bufferOffset, const Offset3D& textureOffset, 
                             const Extent3D& extent, uint32_t mipLevel = 0, 
                             uint32_t arrayLayer = 0) override;
    void CopyTextureToBuffer(Texture* src, Buffer* dst, 
                             const Offset3D& textureOffset, const Extent3D& extent, 
                             DeviceSize bufferOffset, uint32_t mipLevel = 0, 
                             uint32_t arrayLayer = 0) override;
    void CopyTexture(Texture* src, Texture* dst, 
                     const Offset3D& srcOffset, const Offset3D& dstOffset, 
                     const Extent3D& extent, uint32_t srcMipLevel = 0, 
                     uint32_t dstMipLevel = 0, uint32_t srcArrayLayer = 0, 
                     uint32_t dstArrayLayer = 0) override;

    // Resource barriers
    void BufferBarrier(Buffer* buffer) override;
    void TextureBarrier(Texture* texture) override;

    // Push constants
    void PushConstants(ShaderStage stages, uint32_t offset, 
                       uint32_t size, const void* data) override;

    // Descriptor binding
    void BindTexture(uint32_t set, uint32_t binding, Texture* texture, Sampler* sampler) override;
    void BindUniformBuffer(uint32_t set, uint32_t binding, Buffer* buffer) override;

    // Debug markers
    void BeginDebugLabel(const char* name, float r = 1.0f, float g = 1.0f, 
                         float b = 1.0f, float a = 1.0f) override;
    void EndDebugLabel() override;
    void InsertDebugLabel(const char* name, float r = 1.0f, float g = 1.0f, 
                          float b = 1.0f, float a = 1.0f) override;

    // Vulkan-specific
    VkCommandBuffer GetHandle() const { return m_commandBuffer; }

    // Utility for image layout transitions
    void TransitionImageLayout(VkImage image, VkFormat format,
                               VkImageLayout oldLayout, VkImageLayout newLayout,
                               uint32_t mipLevels = 1, uint32_t arrayLayers = 1);

private:
    // Pending descriptor binding state
    struct PendingTextureBind  { VkImageView view; VkSampler sampler; };
    struct PendingBufferBind   { VkBuffer buffer; VkDeviceSize offset; VkDeviceSize range; };

    void FlushDescriptors();

    VulkanDevice& m_device;
    VkCommandBuffer m_commandBuffer = VK_NULL_HANDLE;
    
    // Current state tracking
    VulkanPipeline* m_currentPipeline = nullptr;
    VulkanRenderPass* m_currentRenderPass = nullptr;
    VkPipelineLayout m_currentPipelineLayout = VK_NULL_HANDLE;

    // Pending descriptor bindings: binding index -> resource
    std::unordered_map<uint32_t, PendingTextureBind> m_pendingTextures;
    std::unordered_map<uint32_t, PendingBufferBind>  m_pendingBuffers;
    bool m_descriptorsDirty = false;

    // Descriptor sets allocated this recording; freed on Reset()
    std::vector<VkDescriptorSet> m_allocatedDescriptorSets;
};

} // namespace vulkan
} // namespace rhi
