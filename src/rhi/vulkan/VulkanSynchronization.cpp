#include "VulkanSynchronization.h"
#include "VulkanDevice.h"

namespace rhi {
namespace vulkan {

// VulkanFence implementation

VulkanFence::VulkanFence(VulkanDevice& device, bool signaled)
    : m_device(device) {
    
    VkFenceCreateInfo fenceInfo = {};
    fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    if (signaled) {
        fenceInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT;
    }

    VK_CHECK(vkCreateFence(device.getDevice(), &fenceInfo, nullptr, &m_fence));
}

VulkanFence::~VulkanFence() {
    if (m_fence != VK_NULL_HANDLE) {
        vkDestroyFence(m_device.getDevice(), m_fence, nullptr);
    }
}

void VulkanFence::wait(uint64_t timeout) {
    VK_CHECK(vkWaitForFences(m_device.getDevice(), 1, &m_fence, VK_TRUE, timeout));
}

void VulkanFence::reset() {
    VK_CHECK(vkResetFences(m_device.getDevice(), 1, &m_fence));
}

bool VulkanFence::isSignaled() const {
    VkResult result = vkGetFenceStatus(m_device.getDevice(), m_fence);
    return result == VK_SUCCESS;
}

// VulkanSemaphore implementation

VulkanSemaphore::VulkanSemaphore(VulkanDevice& device)
    : m_device(device) {
    
    VkSemaphoreCreateInfo semaphoreInfo = {};
    semaphoreInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;

    VK_CHECK(vkCreateSemaphore(device.getDevice(), &semaphoreInfo, nullptr, &m_semaphore));
}

VulkanSemaphore::~VulkanSemaphore() {
    if (m_semaphore != VK_NULL_HANDLE) {
        vkDestroySemaphore(m_device.getDevice(), m_semaphore, nullptr);
    }
}

// VulkanTimelineSemaphore implementation

VulkanTimelineSemaphore::VulkanTimelineSemaphore(VulkanDevice& device, uint64_t initialValue)
    : m_device(device) {
    
    VkSemaphoreTypeCreateInfo timelineCreateInfo = {};
    timelineCreateInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_TYPE_CREATE_INFO;
    timelineCreateInfo.semaphoreType = VK_SEMAPHORE_TYPE_TIMELINE;
    timelineCreateInfo.initialValue = initialValue;

    VkSemaphoreCreateInfo semaphoreInfo = {};
    semaphoreInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
    semaphoreInfo.pNext = &timelineCreateInfo;

    VK_CHECK(vkCreateSemaphore(device.getDevice(), &semaphoreInfo, nullptr, &m_semaphore));
}

VulkanTimelineSemaphore::~VulkanTimelineSemaphore() {
    if (m_semaphore != VK_NULL_HANDLE) {
        vkDestroySemaphore(m_device.getDevice(), m_semaphore, nullptr);
    }
}

uint64_t VulkanTimelineSemaphore::getValue() const {
    uint64_t value = 0;
    VK_CHECK(vkGetSemaphoreCounterValue(m_device.getDevice(), m_semaphore, &value));
    return value;
}

void VulkanTimelineSemaphore::signal(uint64_t value) {
    VkSemaphoreSignalInfo signalInfo = {};
    signalInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_SIGNAL_INFO;
    signalInfo.semaphore = m_semaphore;
    signalInfo.value = value;

    VK_CHECK(vkSignalSemaphore(m_device.getDevice(), &signalInfo));
}

void VulkanTimelineSemaphore::wait(uint64_t value, uint64_t timeout) {
    VkSemaphoreWaitInfo waitInfo = {};
    waitInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_WAIT_INFO;
    waitInfo.semaphoreCount = 1;
    waitInfo.pSemaphores = &m_semaphore;
    waitInfo.pValues = &value;

    VK_CHECK(vkWaitSemaphores(m_device.getDevice(), &waitInfo, timeout));
}

} // namespace vulkan
} // namespace rhi
