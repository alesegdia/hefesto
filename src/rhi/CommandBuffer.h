#pragma once

#include "RHITypes.h"
#include <vector>

namespace rhi {

class CommandBuffer {
public:
    virtual ~CommandBuffer() = default;

    // Non-copyable
    CommandBuffer(const CommandBuffer&) = delete;
    CommandBuffer& operator=(const CommandBuffer&) = delete;

    // Movable
    CommandBuffer(CommandBuffer&&) = default;
    CommandBuffer& operator=(CommandBuffer&&) = default;

    // Recording
    virtual void Begin() = 0;
    virtual void End() = 0;
    virtual void Reset() = 0;

    // Render pass
    virtual void BeginRenderPass(RenderPass* renderPass, const std::vector<ClearColorValue>& clearColors = {}, const ClearDepthStencilValue* depthStencil = nullptr) = 0;
    virtual void BeginRenderPass(RenderPass* renderPass, const std::vector<Texture*>& colorAttachments, Texture* depthAttachment, const std::vector<ClearColorValue>& clearColors = {}, const ClearDepthStencilValue* depthStencil = nullptr) = 0;
    virtual void EndRenderPass() = 0;
    virtual void NextSubpass() = 0;

    // Pipeline binding
    virtual void BindPipeline(Pipeline* pipeline) = 0;
    virtual void BindVertexBuffer(Buffer* buffer, uint32_t binding = 0, DeviceSize offset = 0) = 0;
    virtual void BindIndexBuffer(Buffer* buffer, IndexType indexType, DeviceSize offset = 0) = 0;

    // Dynamic state
    virtual void SetViewport(const Viewport& viewport) = 0;
    virtual void SetScissor(const Rect2D& scissor) = 0;
    // Convenience overloads
    void SetViewport(float x, float y, float width, float height, float minDepth = 0.0f, float maxDepth = 1.0f) {
        SetViewport({x, y, width, height, minDepth, maxDepth});
    }
    void SetScissor(int32_t x, int32_t y, uint32_t width, uint32_t height) {
        SetScissor({{x, y}, {width, height}});
    }
    virtual void SetBlendConstants(float r, float g, float b, float a) = 0;
    virtual void SetDepthBias(float constantFactor, float clamp, float slopeFactor) = 0;
    virtual void SetStencilReference(uint32_t reference) = 0;

    // Draw commands
    virtual void Draw(uint32_t vertexCount, uint32_t instanceCount = 1, uint32_t firstVertex = 0, uint32_t firstInstance = 0) = 0;
    virtual void DrawIndexed(uint32_t indexCount, uint32_t instanceCount = 1, uint32_t firstIndex = 0, int32_t vertexOffset = 0, uint32_t firstInstance = 0) = 0;
    virtual void DrawIndirect(Buffer* buffer, DeviceSize offset, uint32_t drawCount, uint32_t stride) = 0;
    virtual void DrawIndexedIndirect(Buffer* buffer, DeviceSize offset, uint32_t drawCount, uint32_t stride) = 0;

    // Compute commands
    virtual void Dispatch(uint32_t groupCountX, uint32_t groupCountY, uint32_t groupCountZ) = 0;
    virtual void DispatchIndirect(Buffer* buffer, DeviceSize offset) = 0;

    // Transfer commands
    virtual void CopyBuffer(Buffer* src, Buffer* dst, DeviceSize srcOffset, DeviceSize dstOffset, DeviceSize size) = 0;
    virtual void CopyBufferToTexture(Buffer* src, Texture* dst, DeviceSize bufferOffset, const Offset3D& textureOffset, const Extent3D& extent, uint32_t mipLevel = 0, uint32_t arrayLayer = 0) = 0;
    virtual void CopyTextureToBuffer(Texture* src, Buffer* dst, const Offset3D& textureOffset, const Extent3D& extent, DeviceSize bufferOffset, uint32_t mipLevel = 0, uint32_t arrayLayer = 0) = 0;
    virtual void CopyTexture(Texture* src, Texture* dst, const Offset3D& srcOffset, const Offset3D& dstOffset, const Extent3D& extent, uint32_t srcMipLevel = 0, uint32_t dstMipLevel = 0, uint32_t srcArrayLayer = 0, uint32_t dstArrayLayer = 0) = 0;

    // Resource barriers / transitions
    virtual void BufferBarrier(Buffer* buffer) = 0;
    virtual void TextureBarrier(Texture* texture) = 0;

    // Push constants
    virtual void PushConstants(ShaderStage stages, uint32_t offset, uint32_t size, const void* data) = 0;

    // Descriptor binding
    virtual void BindTexture(uint32_t set, uint32_t binding, Texture* texture, Sampler* sampler) = 0;
    virtual void BindUniformBuffer(uint32_t set, uint32_t binding, Buffer* buffer) = 0;

    // Debug markers
    virtual void BeginDebugLabel(const char* name, float r = 1.0f, float g = 1.0f, float b = 1.0f, float a = 1.0f) = 0;
    virtual void EndDebugLabel() = 0;
    virtual void InsertDebugLabel(const char* name, float r = 1.0f, float g = 1.0f, float b = 1.0f, float a = 1.0f) = 0;

protected:
    CommandBuffer() = default;
};

} // namespace rhi
