#pragma once

#include "../RenderPass.h"
#include "VulkanTypes.h"
#include <vector>

namespace rhi {
namespace vulkan {

class VulkanDevice;
class VulkanTexture;

class VulkanRenderPass : public RenderPass {
public:
    VulkanRenderPass(VulkanDevice& device, const RenderPassDesc& desc);
    ~VulkanRenderPass() override;

    uint32_t GetAttachmentCount() const override { return m_attachmentCount; }
    uint32_t GetSubpassCount() const override { return m_subpassCount; }

    // Vulkan-specific
    VkRenderPass GetHandle() const { return m_renderPass; }
    VkFramebuffer GetFramebuffer() const { return m_framebuffer; }
    Extent2D GetExtent() const { return m_extent; }

    // Create framebuffer for this render pass
    void CreateFramebuffer(const std::vector<VulkanTexture*>& attachments, Extent2D extent);

private:
    VulkanDevice& m_device;
    VkRenderPass m_renderPass = VK_NULL_HANDLE;
    VkFramebuffer m_framebuffer = VK_NULL_HANDLE;
    
    uint32_t m_attachmentCount = 0;
    uint32_t m_subpassCount = 0;
    Extent2D m_extent = {0, 0};
};

class VulkanFramebuffer : public Framebuffer {
public:
    VulkanFramebuffer(VulkanDevice& device, const FramebufferDesc& desc);
    ~VulkanFramebuffer() override;

    Extent2D GetExtent() const override { return m_extent; }
    uint32_t GetLayerCount() const override { return m_layers; }

    // Vulkan-specific
    VkFramebuffer GetHandle() const { return m_framebuffer; }

private:
    VulkanDevice& m_device;
    VkFramebuffer m_framebuffer = VK_NULL_HANDLE;
    Extent2D m_extent = {0, 0};
    uint32_t m_layers = 1;
};

} // namespace vulkan
} // namespace rhi
