#include "VulkanTexture.h"
#include "VulkanDevice.h"
#include "../RHI.h"
#include <stdexcept>

namespace rhi {
namespace vulkan {

VulkanTexture::VulkanTexture(VulkanDevice& device, const TextureDesc& desc)
    : m_device(device)
    , m_type(desc.type)
    , m_format(desc.format)
    , m_extent(desc.extent)
    , m_mipLevels(desc.mipLevels)
    , m_arrayLayers(desc.arrayLayers)
    , m_usage(desc.usage)
    , m_ownsImage(true) {
    
    VkImageCreateInfo imageInfo = {};
    imageInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    imageInfo.imageType = toVkImageType(desc.type);
    imageInfo.format = toVkFormat(desc.format);
    imageInfo.extent.width = desc.extent.width;
    imageInfo.extent.height = desc.extent.height;
    imageInfo.extent.depth = desc.extent.depth;
    imageInfo.mipLevels = desc.mipLevels;
    imageInfo.arrayLayers = desc.type == TextureType::TextureCube ? 6 * desc.arrayLayers : desc.arrayLayers;
    imageInfo.samples = VK_SAMPLE_COUNT_1_BIT;
    imageInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
    imageInfo.usage = toVkImageUsage(desc.usage);
    imageInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    imageInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;

    if (desc.type == TextureType::TextureCube) {
        imageInfo.flags = VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT;
    }

    VmaAllocationCreateInfo allocInfo = {};
    allocInfo.usage = VMA_MEMORY_USAGE_GPU_ONLY;

    VK_CHECK(vmaCreateImage(device.getAllocator(), &imageInfo, &allocInfo,
                            &m_image, &m_allocation, nullptr));

    createImageView();

    // Set debug name
    if (desc.debugName) {
        device.setDebugName(VK_OBJECT_TYPE_IMAGE, reinterpret_cast<uint64_t>(m_image), desc.debugName);
    }
}

VulkanTexture::VulkanTexture(VulkanDevice& device, VkImage image, VkImageView imageView,
                             const TextureDesc& desc, bool ownsImage)
    : m_device(device)
    , m_image(image)
    , m_imageView(imageView)
    , m_type(desc.type)
    , m_format(desc.format)
    , m_extent(desc.extent)
    , m_mipLevels(desc.mipLevels)
    , m_arrayLayers(desc.arrayLayers)
    , m_usage(desc.usage)
    , m_ownsImage(ownsImage) {
}

VulkanTexture::~VulkanTexture() {
    if (m_ownsImage) {
        if (m_imageView != VK_NULL_HANDLE) {
            vkDestroyImageView(m_device.getDevice(), m_imageView, nullptr);
        }
        if (m_image != VK_NULL_HANDLE && m_allocation != VK_NULL_HANDLE) {
            vmaDestroyImage(m_device.getAllocator(), m_image, m_allocation);
        }
    }
}

VkImageAspectFlags VulkanTexture::getAspectFlags() const {
    if (isDepthFormat(m_format)) {
        VkImageAspectFlags flags = VK_IMAGE_ASPECT_DEPTH_BIT;
        if (hasStencilComponent(m_format)) {
            flags |= VK_IMAGE_ASPECT_STENCIL_BIT;
        }
        return flags;
    }
    return VK_IMAGE_ASPECT_COLOR_BIT;
}

void VulkanTexture::createImageView() {
    VkImageViewCreateInfo viewInfo = {};
    viewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    viewInfo.image = m_image;
    viewInfo.viewType = toVkImageViewType(m_type);
    viewInfo.format = toVkFormat(m_format);
    viewInfo.subresourceRange.aspectMask = getAspectFlags();
    viewInfo.subresourceRange.baseMipLevel = 0;
    viewInfo.subresourceRange.levelCount = m_mipLevels;
    viewInfo.subresourceRange.baseArrayLayer = 0;
    viewInfo.subresourceRange.layerCount = m_type == TextureType::TextureCube ? 6 * m_arrayLayers : m_arrayLayers;

    VK_CHECK(vkCreateImageView(m_device.getDevice(), &viewInfo, nullptr, &m_imageView));
}

} // namespace vulkan
} // namespace rhi
