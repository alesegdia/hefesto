#include "VulkanSwapchain.h"
#include "VulkanDevice.h"
#include "VulkanTexture.h"
#include "VulkanSynchronization.h"

#include <GLFW/glfw3.h>
#include <stdexcept>

namespace rhi {
namespace vulkan {

VulkanSwapchain::VulkanSwapchain(VulkanDevice& device, const SwapchainDesc& desc)
    : m_device(device)
    , m_extent(desc.extent)
    , m_format(desc.format)
    , m_presentMode(desc.presentMode)
    , m_vsync(desc.vsync)
    , m_windowHandle(desc.windowHandle) {
    
    // Use the surface from the device (created during device initialization)
    m_surface = device.getSurface();
    if (m_surface == VK_NULL_HANDLE) {
        throw std::runtime_error("Device was not initialized with a window handle - no surface available");
    }
    
    createSwapchain();
    getSwapchainImages();

    if (desc.debugName) {
        device.setDebugName(VK_OBJECT_TYPE_SWAPCHAIN_KHR, 
                           reinterpret_cast<uint64_t>(m_swapchain), desc.debugName);
    }
}

VulkanSwapchain::~VulkanSwapchain() {
    destroySwapchain();
    // Note: Surface is owned by VulkanDevice, not destroyed here
}

Texture* VulkanSwapchain::getTexture(uint32_t index) const {
    return m_images[index].get();
}

void VulkanSwapchain::createSwapchain() {
    vkb::SwapchainBuilder swapchainBuilder{
        m_device.getPhysicalDevice(),
        m_device.getDevice(),
        m_surface
    };

    VkPresentModeKHR presentMode = toVkPresentMode(m_presentMode);
    if (m_vsync && m_presentMode == PresentMode::Immediate) {
        presentMode = VK_PRESENT_MODE_FIFO_KHR;
    }

    auto swap_ret = swapchainBuilder
        .set_desired_format({toVkFormat(m_format), VK_COLOR_SPACE_SRGB_NONLINEAR_KHR})
        .set_desired_present_mode(presentMode)
        .set_desired_extent(m_extent.width, m_extent.height)
        .set_old_swapchain(m_swapchain)
        .build();

    if (!swap_ret) {
        throw std::runtime_error("Failed to create swapchain: " + swap_ret.error().message());
    }

    // Destroy old swapchain if exists
    if (m_swapchain != VK_NULL_HANDLE) {
        vkb::destroy_swapchain(m_vkbSwapchain);
    }

    m_vkbSwapchain = swap_ret.value();
    m_swapchain = m_vkbSwapchain.swapchain;
    m_extent.width = m_vkbSwapchain.extent.width;
    m_extent.height = m_vkbSwapchain.extent.height;
    m_format = fromVkFormat(m_vkbSwapchain.image_format);
    m_needsRecreation = false;
}

void VulkanSwapchain::destroySwapchain() {
    m_images.clear();
    m_imageViews.clear();

    if (m_swapchain != VK_NULL_HANDLE) {
        vkb::destroy_swapchain(m_vkbSwapchain);
        m_swapchain = VK_NULL_HANDLE;
    }
}

void VulkanSwapchain::getSwapchainImages() {
    auto images = m_vkbSwapchain.get_images().value();
    auto imageViews = m_vkbSwapchain.get_image_views().value();

    m_images.clear();
    m_imageViews = imageViews;

    TextureDesc texDesc;
    texDesc.type = TextureType::Texture2D;
    texDesc.format = m_format;
    texDesc.extent = {m_extent.width, m_extent.height, 1};
    texDesc.mipLevels = 1;
    texDesc.arrayLayers = 1;
    texDesc.usage = TextureUsage::ColorAttachment;

    for (size_t i = 0; i < images.size(); ++i) {
        m_images.push_back(std::make_unique<VulkanTexture>(
            m_device, images[i], imageViews[i], texDesc, false));
    }
}

int32_t VulkanSwapchain::acquireNextImage(Semaphore* signalSemaphore, 
                                          Fence* signalFence, 
                                          uint64_t timeout) {
    VkSemaphore vkSemaphore = signalSemaphore ? 
        static_cast<VulkanSemaphore*>(signalSemaphore)->getHandle() : VK_NULL_HANDLE;
    VkFence vkFence = signalFence ? 
        static_cast<VulkanFence*>(signalFence)->getHandle() : VK_NULL_HANDLE;

    VkResult result = vkAcquireNextImageKHR(
        m_device.getDevice(), 
        m_swapchain, 
        timeout, 
        vkSemaphore, 
        vkFence, 
        &m_currentImageIndex);

    if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR) {
        m_needsRecreation = true;
        if (result == VK_ERROR_OUT_OF_DATE_KHR) {
            return -1;
        }
    } else if (result != VK_SUCCESS) {
        throw std::runtime_error("Failed to acquire swapchain image");
    }

    return static_cast<int32_t>(m_currentImageIndex);
}

bool VulkanSwapchain::present(Semaphore* waitSemaphore) {
    VkSemaphore vkSemaphore = waitSemaphore ? 
        static_cast<VulkanSemaphore*>(waitSemaphore)->getHandle() : VK_NULL_HANDLE;

    VkPresentInfoKHR presentInfo = {};
    presentInfo.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
    
    if (waitSemaphore) {
        presentInfo.waitSemaphoreCount = 1;
        presentInfo.pWaitSemaphores = &vkSemaphore;
    }

    presentInfo.swapchainCount = 1;
    presentInfo.pSwapchains = &m_swapchain;
    presentInfo.pImageIndices = &m_currentImageIndex;

    VkResult result = vkQueuePresentKHR(m_device.getPresentQueue(), &presentInfo);

    if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR) {
        m_needsRecreation = true;
        return false;
    } else if (result != VK_SUCCESS) {
        throw std::runtime_error("Failed to present swapchain image");
    }

    return true;
}

void VulkanSwapchain::resize(Extent2D newExtent) {
    m_device.waitIdle();
    
    m_extent = newExtent;
    
    // Clear old images first
    m_images.clear();
    for (auto& view : m_imageViews) {
        vkDestroyImageView(m_device.getDevice(), view, nullptr);
    }
    m_imageViews.clear();

    createSwapchain();
    getSwapchainImages();
}

} // namespace vulkan
} // namespace rhi
