#pragma once

#include "../Swapchain.h"
#include "VulkanTypes.h"
#include <VkBootstrap.h>
#include <vector>
#include <memory>

namespace rhi {
namespace vulkan {

class VulkanDevice;
class VulkanTexture;
class VulkanSemaphore;
class VulkanFence;

class VulkanSwapchain : public Swapchain {
public:
    VulkanSwapchain(VulkanDevice& device, const SwapchainDesc& desc);
    ~VulkanSwapchain() override;

    // Swapchain interface
    Extent2D GetExtent() const override { return m_extent; }
    Format GetFormat() const override { return m_format; }
    uint32_t GetImageCount() const override { return static_cast<uint32_t>(m_images.size()); }
    uint32_t GetCurrentImageIndex() const override { return m_currentImageIndex; }
    PresentMode GetPresentMode() const override { return m_presentMode; }

    Texture* GetTexture(uint32_t index) const override;

    int32_t AcquireNextImage(Semaphore* signalSemaphore = nullptr, 
                             Fence* signalFence = nullptr, 
                             uint64_t timeout = UINT64_MAX) override;
    bool Present(Semaphore* waitSemaphore = nullptr) override;
    void Resize(Extent2D newExtent) override;
    bool NeedsRecreation() const override { return m_needsRecreation; }

    // Vulkan-specific
    VkSwapchainKHR GetHandle() const { return m_swapchain; }
    VkSurfaceKHR GetSurface() const { return m_surface; }
    VulkanTexture* GetImage(uint32_t index) const { return m_images[index].get(); }
    VulkanTexture* GetCurrentImage() const { return m_images[m_currentImageIndex].get(); }

private:
    void CreateSwapchain();
    void DestroySwapchain();
    void GetSwapchainImages();

    VulkanDevice& m_device;
    VkSurfaceKHR m_surface = VK_NULL_HANDLE;
    VkSwapchainKHR m_swapchain = VK_NULL_HANDLE;
    vkb::Swapchain m_vkbSwapchain;

    std::vector<std::unique_ptr<VulkanTexture>> m_images;
    std::vector<VkImageView> m_imageViews;

    Extent2D m_extent;
    Format m_format = Format::B8G8R8A8_SRGB;
    PresentMode m_presentMode = PresentMode::Fifo;
    uint32_t m_currentImageIndex = 0;
    bool m_needsRecreation = false;
    bool m_vsync = true;

    void* m_windowHandle = nullptr;
};

} // namespace vulkan
} // namespace rhi
