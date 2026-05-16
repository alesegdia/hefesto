#include "VulkanCommandBuffer.h"
#include "VulkanDevice.h"
#include "VulkanBuffer.h"
#include "VulkanTexture.h"
#include "VulkanPipeline.h"
#include "VulkanRenderPass.h"
#include "VulkanSampler.h"
#include <stdexcept>
#include <iostream>

namespace rhi {
namespace vulkan {

VulkanCommandBuffer::VulkanCommandBuffer(VulkanDevice& device)
    : m_device(device) {
    
    VkCommandBufferAllocateInfo allocInfo = {};
    allocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    allocInfo.commandPool = device.getCommandPool();
    allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    allocInfo.commandBufferCount = 1;

    VK_CHECK(vkAllocateCommandBuffers(device.getDevice(), &allocInfo, &m_commandBuffer));
}

VulkanCommandBuffer::~VulkanCommandBuffer() {
    if (m_commandBuffer != VK_NULL_HANDLE) {
        vkFreeCommandBuffers(m_device.getDevice(), m_device.getCommandPool(), 1, &m_commandBuffer);
    }
}

void VulkanCommandBuffer::begin() {
    VkCommandBufferBeginInfo beginInfo = {};
    beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;

    VK_CHECK(vkBeginCommandBuffer(m_commandBuffer, &beginInfo));
}

void VulkanCommandBuffer::end() {
    VK_CHECK(vkEndCommandBuffer(m_commandBuffer));
}

void VulkanCommandBuffer::reset() {
    VK_CHECK(vkResetCommandBuffer(m_commandBuffer, 0));
    m_currentPipeline = nullptr;
    m_currentRenderPass = nullptr;
    m_currentPipelineLayout = VK_NULL_HANDLE;

    // Free descriptor sets allocated during the previous recording
    for (VkDescriptorSet set : m_allocatedDescriptorSets) {
        m_device.freeDescriptorSet(set);
    }
    m_allocatedDescriptorSets.clear();
    m_pendingTextures.clear();
    m_pendingBuffers.clear();
    m_descriptorsDirty = false;
}

void VulkanCommandBuffer::beginRenderPass(RenderPass* renderPass,
                                          const std::vector<ClearColorValue>& clearColors,
                                          const ClearDepthStencilValue* depthStencil) {
    auto* vkRenderPass = static_cast<VulkanRenderPass*>(renderPass);
    m_currentRenderPass = vkRenderPass;

    std::vector<VkClearValue> clearValues;
    for (const auto& color : clearColors) {
        VkClearValue clearValue;
        clearValue.color = {{color.r, color.g, color.b, color.a}};
        clearValues.push_back(clearValue);
    }

    if (depthStencil) {
        VkClearValue clearValue;
        clearValue.depthStencil = {depthStencil->depth, depthStencil->stencil};
        clearValues.push_back(clearValue);
    }

    VkRenderPassBeginInfo beginInfo = {};
    beginInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    beginInfo.renderPass = vkRenderPass->getHandle();
    beginInfo.framebuffer = vkRenderPass->getFramebuffer();
    beginInfo.renderArea.offset = {0, 0};
    beginInfo.renderArea.extent = {vkRenderPass->getExtent().width, vkRenderPass->getExtent().height};
    beginInfo.clearValueCount = static_cast<uint32_t>(clearValues.size());
    beginInfo.pClearValues = clearValues.data();

    vkCmdBeginRenderPass(m_commandBuffer, &beginInfo, VK_SUBPASS_CONTENTS_INLINE);
}

void VulkanCommandBuffer::endRenderPass() {
    vkCmdEndRenderPass(m_commandBuffer);
    m_currentRenderPass = nullptr;
}

void VulkanCommandBuffer::beginRenderPass(RenderPass* renderPass,
                                          const std::vector<Texture*>& colorAttachments,
                                          Texture* depthAttachment,
                                          const std::vector<ClearColorValue>& clearColors,
                                          const ClearDepthStencilValue* depthStencil) {
    auto* vkRenderPass = static_cast<VulkanRenderPass*>(renderPass);

    std::vector<VulkanTexture*> attachments;
    Extent2D extent = {1, 1};

    for (auto* tex : colorAttachments) {
        auto* vkTex = static_cast<VulkanTexture*>(tex);
        attachments.push_back(vkTex);
        auto ext = vkTex->getExtent();
        extent.width = ext.width;
        extent.height = ext.height;
    }

    if (depthAttachment) {
        auto* vkDepth = static_cast<VulkanTexture*>(depthAttachment);
        attachments.push_back(vkDepth);
        if (colorAttachments.empty()) {
            auto ext = vkDepth->getExtent();
            extent.width = ext.width;
            extent.height = ext.height;
        }
    }

    vkRenderPass->createFramebuffer(attachments, extent);
    beginRenderPass(renderPass, clearColors, depthStencil);
}

void VulkanCommandBuffer::nextSubpass() {
    vkCmdNextSubpass(m_commandBuffer, VK_SUBPASS_CONTENTS_INLINE);
}

void VulkanCommandBuffer::bindPipeline(Pipeline* pipeline) {
    auto* vkPipeline = static_cast<VulkanPipeline*>(pipeline);
    m_currentPipeline = vkPipeline;
    m_currentPipelineLayout = vkPipeline->getLayout();

    // Clear stale bindings from the previous pipeline — each pipeline has its
    // own descriptor set layout so writing to bindings that don't exist in the
    // new layout causes device-lost.
    m_pendingTextures.clear();
    m_pendingBuffers.clear();
    m_descriptorsDirty = false;

    VkPipelineBindPoint bindPoint = vkPipeline->isCompute() ? 
        VK_PIPELINE_BIND_POINT_COMPUTE : VK_PIPELINE_BIND_POINT_GRAPHICS;

    vkCmdBindPipeline(m_commandBuffer, bindPoint, vkPipeline->getHandle());
}

void VulkanCommandBuffer::bindVertexBuffer(Buffer* buffer, uint32_t binding, DeviceSize offset) {
    auto* vkBuffer = static_cast<VulkanBuffer*>(buffer);
    VkBuffer buffers[] = {vkBuffer->getHandle()};
    VkDeviceSize offsets[] = {offset};

    vkCmdBindVertexBuffers(m_commandBuffer, binding, 1, buffers, offsets);
}

void VulkanCommandBuffer::bindIndexBuffer(Buffer* buffer, IndexType indexType, DeviceSize offset) {
    auto* vkBuffer = static_cast<VulkanBuffer*>(buffer);
    vkCmdBindIndexBuffer(m_commandBuffer, vkBuffer->getHandle(), offset, toVkIndexType(indexType));
}

void VulkanCommandBuffer::setViewport(const Viewport& viewport) {
    VkViewport vkViewport;
    vkViewport.x = viewport.x;
    vkViewport.y = viewport.y;
    vkViewport.width = viewport.width;
    vkViewport.height = viewport.height;
    vkViewport.minDepth = viewport.minDepth;
    vkViewport.maxDepth = viewport.maxDepth;

    vkCmdSetViewport(m_commandBuffer, 0, 1, &vkViewport);
}

void VulkanCommandBuffer::setScissor(const Rect2D& scissor) {
    VkRect2D vkScissor;
    vkScissor.offset = {scissor.offset.x, scissor.offset.y};
    vkScissor.extent = {scissor.extent.width, scissor.extent.height};

    vkCmdSetScissor(m_commandBuffer, 0, 1, &vkScissor);
}

void VulkanCommandBuffer::setBlendConstants(float r, float g, float b, float a) {
    float blendConstants[4] = {r, g, b, a};
    vkCmdSetBlendConstants(m_commandBuffer, blendConstants);
}

void VulkanCommandBuffer::setDepthBias(float constantFactor, float clamp, float slopeFactor) {
    vkCmdSetDepthBias(m_commandBuffer, constantFactor, clamp, slopeFactor);
}

void VulkanCommandBuffer::setStencilReference(uint32_t reference) {
    vkCmdSetStencilReference(m_commandBuffer, VK_STENCIL_FACE_FRONT_AND_BACK, reference);
}

void VulkanCommandBuffer::draw(uint32_t vertexCount, uint32_t instanceCount,
                               uint32_t firstVertex, uint32_t firstInstance) {
    flushDescriptors();
    vkCmdDraw(m_commandBuffer, vertexCount, instanceCount, firstVertex, firstInstance);
}

void VulkanCommandBuffer::drawIndexed(uint32_t indexCount, uint32_t instanceCount,
                                      uint32_t firstIndex, int32_t vertexOffset,
                                      uint32_t firstInstance) {
    flushDescriptors();
    vkCmdDrawIndexed(m_commandBuffer, indexCount, instanceCount, firstIndex, vertexOffset, firstInstance);
}

void VulkanCommandBuffer::drawIndirect(Buffer* buffer, DeviceSize offset,
                                       uint32_t drawCount, uint32_t stride) {
    auto* vkBuffer = static_cast<VulkanBuffer*>(buffer);
    vkCmdDrawIndirect(m_commandBuffer, vkBuffer->getHandle(), offset, drawCount, stride);
}

void VulkanCommandBuffer::drawIndexedIndirect(Buffer* buffer, DeviceSize offset,
                                              uint32_t drawCount, uint32_t stride) {
    auto* vkBuffer = static_cast<VulkanBuffer*>(buffer);
    vkCmdDrawIndexedIndirect(m_commandBuffer, vkBuffer->getHandle(), offset, drawCount, stride);
}

void VulkanCommandBuffer::dispatch(uint32_t groupCountX, uint32_t groupCountY, uint32_t groupCountZ) {
    vkCmdDispatch(m_commandBuffer, groupCountX, groupCountY, groupCountZ);
}

void VulkanCommandBuffer::dispatchIndirect(Buffer* buffer, DeviceSize offset) {
    auto* vkBuffer = static_cast<VulkanBuffer*>(buffer);
    vkCmdDispatchIndirect(m_commandBuffer, vkBuffer->getHandle(), offset);
}

void VulkanCommandBuffer::copyBuffer(Buffer* src, Buffer* dst,
                                     DeviceSize srcOffset, DeviceSize dstOffset,
                                     DeviceSize size) {
    auto* vkSrc = static_cast<VulkanBuffer*>(src);
    auto* vkDst = static_cast<VulkanBuffer*>(dst);

    VkBufferCopy copyRegion = {};
    copyRegion.srcOffset = srcOffset;
    copyRegion.dstOffset = dstOffset;
    copyRegion.size = size;

    vkCmdCopyBuffer(m_commandBuffer, vkSrc->getHandle(), vkDst->getHandle(), 1, &copyRegion);
}

void VulkanCommandBuffer::copyBufferToTexture(Buffer* src, Texture* dst,
                                              DeviceSize bufferOffset,
                                              const Offset3D& textureOffset,
                                              const Extent3D& extent,
                                              uint32_t mipLevel, uint32_t arrayLayer) {
    auto* vkSrc = static_cast<VulkanBuffer*>(src);
    auto* vkDst = static_cast<VulkanTexture*>(dst);

    VkBufferImageCopy region = {};
    region.bufferOffset = bufferOffset;
    region.bufferRowLength = 0;
    region.bufferImageHeight = 0;
    region.imageSubresource.aspectMask = vkDst->getAspectFlags();
    region.imageSubresource.mipLevel = mipLevel;
    region.imageSubresource.baseArrayLayer = arrayLayer;
    region.imageSubresource.layerCount = 1;
    region.imageOffset = {textureOffset.x, textureOffset.y, textureOffset.z};
    region.imageExtent = {extent.width, extent.height, extent.depth};

    vkCmdCopyBufferToImage(m_commandBuffer, vkSrc->getHandle(), vkDst->getHandle(),
                           VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
}

void VulkanCommandBuffer::copyTextureToBuffer(Texture* src, Buffer* dst,
                                              const Offset3D& textureOffset,
                                              const Extent3D& extent,
                                              DeviceSize bufferOffset,
                                              uint32_t mipLevel, uint32_t arrayLayer) {
    auto* vkSrc = static_cast<VulkanTexture*>(src);
    auto* vkDst = static_cast<VulkanBuffer*>(dst);

    VkBufferImageCopy region = {};
    region.bufferOffset = bufferOffset;
    region.bufferRowLength = 0;
    region.bufferImageHeight = 0;
    region.imageSubresource.aspectMask = vkSrc->getAspectFlags();
    region.imageSubresource.mipLevel = mipLevel;
    region.imageSubresource.baseArrayLayer = arrayLayer;
    region.imageSubresource.layerCount = 1;
    region.imageOffset = {textureOffset.x, textureOffset.y, textureOffset.z};
    region.imageExtent = {extent.width, extent.height, extent.depth};

    vkCmdCopyImageToBuffer(m_commandBuffer, vkSrc->getHandle(),
                           VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                           vkDst->getHandle(), 1, &region);
}

void VulkanCommandBuffer::copyTexture(Texture* src, Texture* dst,
                                      const Offset3D& srcOffset, const Offset3D& dstOffset,
                                      const Extent3D& extent,
                                      uint32_t srcMipLevel, uint32_t dstMipLevel,
                                      uint32_t srcArrayLayer, uint32_t dstArrayLayer) {
    auto* vkSrc = static_cast<VulkanTexture*>(src);
    auto* vkDst = static_cast<VulkanTexture*>(dst);

    VkImageCopy region = {};
    region.srcSubresource.aspectMask = vkSrc->getAspectFlags();
    region.srcSubresource.mipLevel = srcMipLevel;
    region.srcSubresource.baseArrayLayer = srcArrayLayer;
    region.srcSubresource.layerCount = 1;
    region.srcOffset = {srcOffset.x, srcOffset.y, srcOffset.z};
    region.dstSubresource.aspectMask = vkDst->getAspectFlags();
    region.dstSubresource.mipLevel = dstMipLevel;
    region.dstSubresource.baseArrayLayer = dstArrayLayer;
    region.dstSubresource.layerCount = 1;
    region.dstOffset = {dstOffset.x, dstOffset.y, dstOffset.z};
    region.extent = {extent.width, extent.height, extent.depth};

    vkCmdCopyImage(m_commandBuffer, vkSrc->getHandle(), VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                   vkDst->getHandle(), VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
}

void VulkanCommandBuffer::bufferBarrier(Buffer* buffer) {
    auto* vkBuffer = static_cast<VulkanBuffer*>(buffer);

    VkBufferMemoryBarrier barrier = {};
    barrier.sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER;
    barrier.srcAccessMask = VK_ACCESS_MEMORY_WRITE_BIT;
    barrier.dstAccessMask = VK_ACCESS_MEMORY_READ_BIT;
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.buffer = vkBuffer->getHandle();
    barrier.offset = 0;
    barrier.size = VK_WHOLE_SIZE;

    vkCmdPipelineBarrier(m_commandBuffer,
                         VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
                         VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
                         0, 0, nullptr, 1, &barrier, 0, nullptr);
}

void VulkanCommandBuffer::textureBarrier(Texture* texture) {
    auto* vkTexture = static_cast<VulkanTexture*>(texture);

    VkImageMemoryBarrier barrier = {};
    barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    barrier.srcAccessMask = VK_ACCESS_MEMORY_WRITE_BIT;
    barrier.dstAccessMask = VK_ACCESS_MEMORY_READ_BIT;
    barrier.oldLayout = VK_IMAGE_LAYOUT_GENERAL;
    barrier.newLayout = VK_IMAGE_LAYOUT_GENERAL;
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.image = vkTexture->getHandle();
    barrier.subresourceRange.aspectMask = vkTexture->getAspectFlags();
    barrier.subresourceRange.baseMipLevel = 0;
    barrier.subresourceRange.levelCount = VK_REMAINING_MIP_LEVELS;
    barrier.subresourceRange.baseArrayLayer = 0;
    barrier.subresourceRange.layerCount = VK_REMAINING_ARRAY_LAYERS;

    vkCmdPipelineBarrier(m_commandBuffer,
                         VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
                         VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
                         0, 0, nullptr, 0, nullptr, 1, &barrier);
}

void VulkanCommandBuffer::pushConstants(ShaderStage stages, uint32_t offset,
                                        uint32_t size, const void* data) {
    if (m_currentPipelineLayout != VK_NULL_HANDLE) {
        vkCmdPushConstants(m_commandBuffer, m_currentPipelineLayout,
                          toVkShaderStage(stages), offset, size, data);
    }
}

void VulkanCommandBuffer::bindTexture(uint32_t set, uint32_t binding, Texture* texture, Sampler* sampler) {
    auto* vkTex     = static_cast<VulkanTexture*>(texture);
    auto* vkSampler = static_cast<VulkanSampler*>(sampler);
    (void)set; // currently only set 0 supported

    PendingTextureBind pb;
    pb.view    = vkTex->getImageView();
    pb.sampler = vkSampler->getHandle();
    m_pendingTextures[binding] = pb;
    m_descriptorsDirty = true;
}

void VulkanCommandBuffer::bindUniformBuffer(uint32_t set, uint32_t binding, Buffer* buffer) {
    auto* vkBuf = static_cast<VulkanBuffer*>(buffer);
    (void)set; // currently only set 0 supported

    PendingBufferBind pb;
    pb.buffer = vkBuf->getHandle();
    pb.offset = 0;
    pb.range  = VK_WHOLE_SIZE;
    m_pendingBuffers[binding] = pb;
    m_descriptorsDirty = true;
}

void VulkanCommandBuffer::flushDescriptors() {
    if (!m_descriptorsDirty || !m_currentPipeline) return;
    if (m_pendingTextures.empty() && m_pendingBuffers.empty()) return;

    VkDescriptorSetLayout layout = m_currentPipeline->getDescriptorSetLayout();
    if (layout == VK_NULL_HANDLE) {
        std::cerr << "[flushDescriptors] ERROR: descriptor set layout is VK_NULL_HANDLE" << std::endl;
        return;
    }

    VkDescriptorSet descriptorSet = m_device.allocateDescriptorSet(layout);
    if (descriptorSet == VK_NULL_HANDLE) {
        std::cerr << "[flushDescriptors] ERROR: failed to allocate descriptor set" << std::endl;
        return;
    }
    m_allocatedDescriptorSets.push_back(descriptorSet);

    /*
    std::cout << "[flushDescriptors] Updating descriptor set: "
              << m_pendingTextures.size() << " texture(s), "
              << m_pendingBuffers.size() << " buffer(s)" << std::endl;
              */
    std::vector<VkWriteDescriptorSet> writes;
    std::vector<VkDescriptorImageInfo>  imageInfos;
    std::vector<VkDescriptorBufferInfo> bufferInfos;

    imageInfos.reserve(m_pendingTextures.size());
    bufferInfos.reserve(m_pendingBuffers.size());

    for (const auto& [binding, tb] : m_pendingTextures) {
        if (tb.view == VK_NULL_HANDLE || tb.sampler == VK_NULL_HANDLE) {
            std::cerr << "[flushDescriptors]   WARN: texture binding=" << binding
                      << " has null view or sampler" << std::endl;
        }
        std::cout << "[flushDescriptors]   texture binding=" << binding << std::endl;
        imageInfos.push_back({tb.sampler, tb.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL});

        VkWriteDescriptorSet write = {};
        write.sType           = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        write.dstSet          = descriptorSet;
        write.dstBinding      = binding;
        write.dstArrayElement = 0;
        write.descriptorCount = 1;
        write.descriptorType  = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        write.pImageInfo      = &imageInfos.back();
        writes.push_back(write);
    }

    for (const auto& [binding, bb] : m_pendingBuffers) {
        if (bb.buffer == VK_NULL_HANDLE) {
            std::cerr << "[flushDescriptors]   WARN: buffer binding=" << binding << " is null" << std::endl;
        }
        std::cout << "[flushDescriptors]   buffer binding=" << binding << std::endl;
        bufferInfos.push_back({bb.buffer, bb.offset, bb.range});

        VkWriteDescriptorSet write = {};
        write.sType           = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        write.dstSet          = descriptorSet;
        write.dstBinding      = binding;
        write.dstArrayElement = 0;
        write.descriptorCount = 1;
        write.descriptorType  = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
        write.pBufferInfo     = &bufferInfos.back();
        writes.push_back(write);
    }

    if (!writes.empty()) {
        vkUpdateDescriptorSets(m_device.getDevice(),
                               static_cast<uint32_t>(writes.size()), writes.data(),
                               0, nullptr);
    }

    vkCmdBindDescriptorSets(m_commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
                            m_currentPipelineLayout, 0, 1, &descriptorSet, 0, nullptr);

    m_descriptorsDirty = false;
}

void VulkanCommandBuffer::beginDebugLabel(const char* name, float r, float g, float b, float a) {
    // Debug labels are handled through device extension functions
    // For now, this is a no-op as we need to access device function pointers
    (void)name; (void)r; (void)g; (void)b; (void)a;
}

void VulkanCommandBuffer::endDebugLabel() {
    // No-op for now
}

void VulkanCommandBuffer::insertDebugLabel(const char* name, float r, float g, float b, float a) {
    // No-op for now
    (void)name; (void)r; (void)g; (void)b; (void)a;
}

void VulkanCommandBuffer::transitionImageLayout(VkImage image, VkFormat format,
                                                VkImageLayout oldLayout, VkImageLayout newLayout,
                                                uint32_t mipLevels, uint32_t arrayLayers) {
    VkImageMemoryBarrier barrier = {};
    barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    barrier.oldLayout = oldLayout;
    barrier.newLayout = newLayout;
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.image = image;
    barrier.subresourceRange.baseMipLevel = 0;
    barrier.subresourceRange.levelCount = mipLevels;
    barrier.subresourceRange.baseArrayLayer = 0;
    barrier.subresourceRange.layerCount = arrayLayers;

    // Determine aspect mask
    if (format == VK_FORMAT_D32_SFLOAT || format == VK_FORMAT_D16_UNORM) {
        barrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
    } else if (format == VK_FORMAT_D24_UNORM_S8_UINT || format == VK_FORMAT_D32_SFLOAT_S8_UINT) {
        barrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT;
    } else {
        barrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    }

    VkPipelineStageFlags srcStage;
    VkPipelineStageFlags dstStage;

    if (oldLayout == VK_IMAGE_LAYOUT_UNDEFINED && newLayout == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL) {
        barrier.srcAccessMask = 0;
        barrier.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        srcStage = VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;
        dstStage = VK_PIPELINE_STAGE_TRANSFER_BIT;
    } else if (oldLayout == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL && 
               newLayout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) {
        barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
        srcStage = VK_PIPELINE_STAGE_TRANSFER_BIT;
        dstStage = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
    } else if (oldLayout == VK_IMAGE_LAYOUT_UNDEFINED && 
               newLayout == VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL) {
        barrier.srcAccessMask = 0;
        barrier.dstAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT | 
                               VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
        srcStage = VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;
        dstStage = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
    } else if (oldLayout == VK_IMAGE_LAYOUT_UNDEFINED && 
               newLayout == VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL) {
        barrier.srcAccessMask = 0;
        barrier.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | 
                               VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
        srcStage = VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;
        dstStage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    } else {
        // Generic fallback
        barrier.srcAccessMask = VK_ACCESS_MEMORY_WRITE_BIT;
        barrier.dstAccessMask = VK_ACCESS_MEMORY_READ_BIT;
        srcStage = VK_PIPELINE_STAGE_ALL_COMMANDS_BIT;
        dstStage = VK_PIPELINE_STAGE_ALL_COMMANDS_BIT;
    }

    vkCmdPipelineBarrier(m_commandBuffer, srcStage, dstStage, 0,
                         0, nullptr, 0, nullptr, 1, &barrier);
}

} // namespace vulkan
} // namespace rhi
