#pragma once

#include "../Texture.h"
#include "VulkanTypes.h"
#include <vk_mem_alloc.h>

namespace rhi {
namespace vulkan {

class VulkanDevice;

class VulkanTexture : public Texture {
public:
    VulkanTexture(VulkanDevice& device, const TextureDesc& desc);
    // Constructor for swapchain images (external ownership)
    VulkanTexture(VulkanDevice& device, VkImage image, VkImageView imageView, 
                  const TextureDesc& desc, bool ownsImage = false);
    ~VulkanTexture() override;

    // Texture interface
    TextureType getType() const override { return m_type; }
    Format getFormat() const override { return m_format; }
    Extent3D getExtent() const override { return m_extent; }
    uint32_t getMipLevels() const override { return m_mipLevels; }
    uint32_t getArrayLayers() const override { return m_arrayLayers; }
    TextureUsage getUsage() const override { return m_usage; }

    // Vulkan-specific
    VkImage getHandle() const { return m_image; }
    VkImageView getImageView() const { return m_imageView; }
    VmaAllocation getAllocation() const { return m_allocation; }
    VkImageAspectFlags getAspectFlags() const;

private:
    void createImageView();

    VulkanDevice& m_device;
    VkImage m_image = VK_NULL_HANDLE;
    VkImageView m_imageView = VK_NULL_HANDLE;
    VmaAllocation m_allocation = VK_NULL_HANDLE;
    bool m_ownsImage = true;

    TextureType m_type = TextureType::Texture2D;
    Format m_format = Format::R8G8B8A8_UNORM;
    Extent3D m_extent = {1, 1, 1};
    uint32_t m_mipLevels = 1;
    uint32_t m_arrayLayers = 1;
    TextureUsage m_usage = TextureUsage::Sampled;
};

} // namespace vulkan
} // namespace rhi
