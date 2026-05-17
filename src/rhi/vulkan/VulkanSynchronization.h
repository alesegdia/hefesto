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

    void Wait(uint64_t timeout = UINT64_MAX) override;
    void Reset() override;
    bool IsSignaled() const override;

    // Vulkan-specific
    VkFence GetHandle() const { return m_fence; }

private:
    VulkanDevice& m_device;
    VkFence m_fence = VK_NULL_HANDLE;
};

class VulkanSemaphore : public Semaphore {
public:
    explicit VulkanSemaphore(VulkanDevice& device);
    ~VulkanSemaphore() override;

    // Vulkan-specific
    VkSemaphore GetHandle() const { return m_semaphore; }

private:
    VulkanDevice& m_device;
    VkSemaphore m_semaphore = VK_NULL_HANDLE;
};

class VulkanTimelineSemaphore : public TimelineSemaphore {
public:
    VulkanTimelineSemaphore(VulkanDevice& device, uint64_t initialValue = 0);
    ~VulkanTimelineSemaphore() override;

    uint64_t GetValue() const override;
    void Signal(uint64_t value) override;
    void Wait(uint64_t value, uint64_t timeout = UINT64_MAX) override;

    // Vulkan-specific
    VkSemaphore GetHandle() const { return m_semaphore; }

private:
    VulkanDevice& m_device;
    VkSemaphore m_semaphore = VK_NULL_HANDLE;
};

} // namespace vulkan
} // namespace rhi
