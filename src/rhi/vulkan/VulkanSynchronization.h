#pragma once

#include "../Synchronization.h"
#include "VulkanTypes.h"

namespace rhi {
namespace vulkan {

class VulkanDevice;

class VulkanFence : public Fence {
public:
    VulkanFence(VulkanDevice& device, bool signaled = false);
    ~VulkanFence() override;

    void wait(uint64_t timeout = UINT64_MAX) override;
    void reset() override;
    bool isSignaled() const override;

    // Vulkan-specific
    VkFence getHandle() const { return m_fence; }

private:
    VulkanDevice& m_device;
    VkFence m_fence = VK_NULL_HANDLE;
};

class VulkanSemaphore : public Semaphore {
public:
    explicit VulkanSemaphore(VulkanDevice& device);
    ~VulkanSemaphore() override;

    // Vulkan-specific
    VkSemaphore getHandle() const { return m_semaphore; }

private:
    VulkanDevice& m_device;
    VkSemaphore m_semaphore = VK_NULL_HANDLE;
};

class VulkanTimelineSemaphore : public TimelineSemaphore {
public:
    VulkanTimelineSemaphore(VulkanDevice& device, uint64_t initialValue = 0);
    ~VulkanTimelineSemaphore() override;

    uint64_t getValue() const override;
    void signal(uint64_t value) override;
    void wait(uint64_t value, uint64_t timeout = UINT64_MAX) override;

    // Vulkan-specific
    VkSemaphore getHandle() const { return m_semaphore; }

private:
    VulkanDevice& m_device;
    VkSemaphore m_semaphore = VK_NULL_HANDLE;
};

} // namespace vulkan
} // namespace rhi
