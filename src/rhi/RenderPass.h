#pragma once

#include "RHITypes.h"
#include <vector>

namespace rhi {

enum class AttachmentLoadOp {
    Load,
    Clear,
    DontCare
};

enum class AttachmentStoreOp {
    Store,
    DontCare
};

struct AttachmentDesc {
    Format format = Format::R8G8B8A8_UNORM;
    uint32_t samples = 1;
    AttachmentLoadOp loadOp = AttachmentLoadOp::Clear;
    AttachmentStoreOp storeOp = AttachmentStoreOp::Store;
    AttachmentLoadOp stencilLoadOp = AttachmentLoadOp::DontCare;
    AttachmentStoreOp stencilStoreOp = AttachmentStoreOp::DontCare;
    // Hint to the backend: set finalLayout = PRESENT_SRC_KHR (for swapchain images)
    // or SHADER_READ_ONLY_OPTIMAL (for intermediate render targets that will be sampled)
    bool isPresent = false;  // true only for the final swapchain attachment
    bool isSampled = true;   // true for intermediate textures sampled in later passes
};

struct AttachmentReference {
    uint32_t attachment = 0;
};

struct SubpassDesc {
    std::vector<AttachmentReference> colorAttachments;
    std::vector<AttachmentReference> inputAttachments;
    AttachmentReference* depthStencilAttachment = nullptr;
    std::vector<uint32_t> preserveAttachments;
};

struct SubpassDependency {
    uint32_t srcSubpass = 0;
    uint32_t dstSubpass = 0;
    // Pipeline stages and access flags would be defined here
    // Simplified for now
};

struct RenderPassDesc {
    std::vector<AttachmentDesc> attachments;
    std::vector<SubpassDesc> subpasses;
    std::vector<SubpassDependency> dependencies;
    const char* debugName = nullptr;
};

struct FramebufferDesc {
    RenderPass* renderPass = nullptr;
    std::vector<Texture*> attachments;
    Extent2D extent;
    uint32_t layers = 1;
    const char* debugName = nullptr;
};

class RenderPass {
public:
    virtual ~RenderPass() = default;

    // Non-copyable
    RenderPass(const RenderPass&) = delete;
    RenderPass& operator=(const RenderPass&) = delete;

    // Movable
    RenderPass(RenderPass&&) = default;
    RenderPass& operator=(RenderPass&&) = default;

    virtual uint32_t getAttachmentCount() const = 0;
    virtual uint32_t getSubpassCount() const = 0;

protected:
    RenderPass() = default;
};

class Framebuffer {
public:
    virtual ~Framebuffer() = default;

    // Non-copyable
    Framebuffer(const Framebuffer&) = delete;
    Framebuffer& operator=(const Framebuffer&) = delete;

    // Movable
    Framebuffer(Framebuffer&&) = default;
    Framebuffer& operator=(Framebuffer&&) = default;

    virtual Extent2D getExtent() const = 0;
    virtual uint32_t getLayerCount() const = 0;

protected:
    Framebuffer() = default;
};

} // namespace rhi
