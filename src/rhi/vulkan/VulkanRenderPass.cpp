#include "VulkanRenderPass.h"
#include "VulkanDevice.h"
#include "VulkanTexture.h"
#include <stdexcept>

namespace rhi {
namespace vulkan {

VulkanRenderPass::VulkanRenderPass(VulkanDevice& device, const RenderPassDesc& desc)
    : m_device(device)
    , m_attachmentCount(static_cast<uint32_t>(desc.attachments.size()))
    , m_subpassCount(static_cast<uint32_t>(desc.subpasses.size())) {
    
    // Convert attachments
    std::vector<VkAttachmentDescription> attachments;
    for (const auto& att : desc.attachments) {
        VkAttachmentDescription attachment = {};
        attachment.format = toVkFormat(att.format);
        attachment.samples = static_cast<VkSampleCountFlagBits>(att.samples);
        attachment.loadOp = toVkAttachmentLoadOp(att.loadOp);
        attachment.storeOp = toVkAttachmentStoreOp(att.storeOp);
        attachment.stencilLoadOp = toVkAttachmentLoadOp(att.stencilLoadOp);
        attachment.stencilStoreOp = toVkAttachmentStoreOp(att.stencilStoreOp);
        attachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        
        // Determine final layout based on format
        if (att.format == Format::D16_UNORM || att.format == Format::D24_UNORM_S8_UINT ||
            att.format == Format::D32_FLOAT || att.format == Format::D32_FLOAT_S8_UINT) {
            attachment.finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
        } else {
            attachment.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
        }
        
        attachments.push_back(attachment);
    }

    // Convert subpasses
    // Pre-allocate to avoid reallocation and pointer invalidation
    std::vector<std::vector<VkAttachmentReference>> colorRefs(desc.subpasses.size());
    std::vector<std::vector<VkAttachmentReference>> inputRefs(desc.subpasses.size());
    std::vector<VkAttachmentReference> depthRefs(desc.subpasses.size());
    std::vector<bool> hasDepthRef(desc.subpasses.size(), false);

    for (size_t i = 0; i < desc.subpasses.size(); ++i) {
        const auto& sub = desc.subpasses[i];

        for (const auto& ref : sub.colorAttachments) {
            VkAttachmentReference colorRef = {};
            colorRef.attachment = ref.attachment;
            colorRef.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
            colorRefs[i].push_back(colorRef);
        }

        for (const auto& ref : sub.inputAttachments) {
            VkAttachmentReference inputRef = {};
            inputRef.attachment = ref.attachment;
            inputRef.layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
            inputRefs[i].push_back(inputRef);
        }

        if (sub.depthStencilAttachment) {
            depthRefs[i].attachment = sub.depthStencilAttachment->attachment;
            depthRefs[i].layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
            hasDepthRef[i] = true;
        }
    }

    // Now build subpass descriptions with stable pointers
    std::vector<VkSubpassDescription> subpasses;
    for (size_t i = 0; i < desc.subpasses.size(); ++i) {
        VkSubpassDescription subpass = {};
        subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
        subpass.colorAttachmentCount = static_cast<uint32_t>(colorRefs[i].size());
        subpass.pColorAttachments = colorRefs[i].empty() ? nullptr : colorRefs[i].data();
        subpass.inputAttachmentCount = static_cast<uint32_t>(inputRefs[i].size());
        subpass.pInputAttachments = inputRefs[i].empty() ? nullptr : inputRefs[i].data();
        subpass.pDepthStencilAttachment = hasDepthRef[i] ? &depthRefs[i] : nullptr;

        subpasses.push_back(subpass);
    }

    // Default subpass if none specified
    static VkAttachmentReference defaultColorRef = {0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    if (subpasses.empty()) {
        VkSubpassDescription subpass = {};
        subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
        subpass.colorAttachmentCount = 1;
        subpass.pColorAttachments = &defaultColorRef;
        subpasses.push_back(subpass);
        m_subpassCount = 1;
    }

    // Convert dependencies
    std::vector<VkSubpassDependency> dependencies;
    for (const auto& dep : desc.dependencies) {
        VkSubpassDependency dependency = {};
        dependency.srcSubpass = dep.srcSubpass == UINT32_MAX ? VK_SUBPASS_EXTERNAL : dep.srcSubpass;
        dependency.dstSubpass = dep.dstSubpass == UINT32_MAX ? VK_SUBPASS_EXTERNAL : dep.dstSubpass;
        dependency.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
        dependency.srcAccessMask = 0;
        dependency.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
        dependency.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
        dependencies.push_back(dependency);
    }

    // Default dependency if none specified
    if (dependencies.empty()) {
        VkSubpassDependency dependency = {};
        dependency.srcSubpass = VK_SUBPASS_EXTERNAL;
        dependency.dstSubpass = 0;
        dependency.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | 
                                  VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
        dependency.srcAccessMask = 0;
        dependency.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | 
                                  VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
        dependency.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | 
                                   VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
        dependencies.push_back(dependency);
    }

    VkRenderPassCreateInfo renderPassInfo = {};
    renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    renderPassInfo.attachmentCount = static_cast<uint32_t>(attachments.size());
    renderPassInfo.pAttachments = attachments.data();
    renderPassInfo.subpassCount = static_cast<uint32_t>(subpasses.size());
    renderPassInfo.pSubpasses = subpasses.data();
    renderPassInfo.dependencyCount = static_cast<uint32_t>(dependencies.size());
    renderPassInfo.pDependencies = dependencies.data();

    VK_CHECK(vkCreateRenderPass(device.getDevice(), &renderPassInfo, nullptr, &m_renderPass));

    if (desc.debugName) {
        device.setDebugName(VK_OBJECT_TYPE_RENDER_PASS, 
                           reinterpret_cast<uint64_t>(m_renderPass), desc.debugName);
    }
}

VulkanRenderPass::~VulkanRenderPass() {
    if (m_framebuffer != VK_NULL_HANDLE) {
        vkDestroyFramebuffer(m_device.getDevice(), m_framebuffer, nullptr);
    }
    if (m_renderPass != VK_NULL_HANDLE) {
        vkDestroyRenderPass(m_device.getDevice(), m_renderPass, nullptr);
    }
}

void VulkanRenderPass::createFramebuffer(const std::vector<VulkanTexture*>& attachments, 
                                         Extent2D extent) {
    // Destroy old framebuffer if exists
    if (m_framebuffer != VK_NULL_HANDLE) {
        vkDestroyFramebuffer(m_device.getDevice(), m_framebuffer, nullptr);
        m_framebuffer = VK_NULL_HANDLE;
    }

    m_extent = extent;

    std::vector<VkImageView> imageViews;
    for (auto* texture : attachments) {
        imageViews.push_back(texture->getImageView());
    }

    VkFramebufferCreateInfo framebufferInfo = {};
    framebufferInfo.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
    framebufferInfo.renderPass = m_renderPass;
    framebufferInfo.attachmentCount = static_cast<uint32_t>(imageViews.size());
    framebufferInfo.pAttachments = imageViews.data();
    framebufferInfo.width = extent.width;
    framebufferInfo.height = extent.height;
    framebufferInfo.layers = 1;

    VK_CHECK(vkCreateFramebuffer(m_device.getDevice(), &framebufferInfo, nullptr, &m_framebuffer));
}

// VulkanFramebuffer implementation

VulkanFramebuffer::VulkanFramebuffer(VulkanDevice& device, const FramebufferDesc& desc)
    : m_device(device)
    , m_extent(desc.extent)
    , m_layers(desc.layers) {
    
    if (!desc.renderPass) {
        throw std::runtime_error("Framebuffer requires a valid render pass");
    }

    auto* renderPass = static_cast<VulkanRenderPass*>(desc.renderPass);

    std::vector<VkImageView> imageViews;
    for (auto* texture : desc.attachments) {
        auto* vkTexture = static_cast<VulkanTexture*>(texture);
        imageViews.push_back(vkTexture->getImageView());
    }

    VkFramebufferCreateInfo framebufferInfo = {};
    framebufferInfo.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
    framebufferInfo.renderPass = renderPass->getHandle();
    framebufferInfo.attachmentCount = static_cast<uint32_t>(imageViews.size());
    framebufferInfo.pAttachments = imageViews.data();
    framebufferInfo.width = desc.extent.width;
    framebufferInfo.height = desc.extent.height;
    framebufferInfo.layers = desc.layers;

    VK_CHECK(vkCreateFramebuffer(device.getDevice(), &framebufferInfo, nullptr, &m_framebuffer));

    if (desc.debugName) {
        device.setDebugName(VK_OBJECT_TYPE_FRAMEBUFFER, 
                           reinterpret_cast<uint64_t>(m_framebuffer), desc.debugName);
    }
}

VulkanFramebuffer::~VulkanFramebuffer() {
    if (m_framebuffer != VK_NULL_HANDLE) {
        vkDestroyFramebuffer(m_device.getDevice(), m_framebuffer, nullptr);
    }
}

} // namespace vulkan
} // namespace rhi
