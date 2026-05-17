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
    TextureType GetType() const override { return m_type; }
    Format GetFormat() const override { return m_format; }
    Extent3D GetExtent() const override { return m_extent; }
    uint32_t GetMipLevels() const override { return m_mipLevels; }
    uint32_t GetArrayLayers() const override { return m_arrayLayers; }
    TextureUsage GetUsage() const override { return m_usage; }

    // Vulkan-specific
    VkImage GetHandle() const { return m_image; }
    VkImageView GetImageView() const { return m_imageView; }
    VmaAllocation GetAllocation() const { return m_allocation; }
    VkImageAspectFlags GetAspectFlags() const;

private:
    void CreateImageView();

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
