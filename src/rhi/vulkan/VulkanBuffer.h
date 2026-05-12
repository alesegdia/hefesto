#pragma once

#include "../Buffer.h"
#include "VulkanTypes.h"
#include <vk_mem_alloc.h>

namespace rhi {
namespace vulkan {

class VulkanDevice;

class VulkanBuffer : public Buffer {
public:
    VulkanBuffer(VulkanDevice& device, const BufferDesc& desc);
    ~VulkanBuffer() override;

    // Buffer interface
    DeviceSize getSize() const override { return m_size; }
    BufferUsage getUsage() const override { return m_usage; }
    MemoryUsage getMemoryUsage() const override { return m_memoryUsage; }

    void* map() override;
    void unmap() override;
    void flush(DeviceSize offset = 0, DeviceSize size = 0) override;
    void invalidate(DeviceSize offset = 0, DeviceSize size = 0) override;
    void uploadData(const void* data, DeviceSize size, DeviceSize offset = 0) override;

    // Vulkan-specific
    VkBuffer getHandle() const { return m_buffer; }
    VmaAllocation getAllocation() const { return m_allocation; }

private:
    VulkanDevice& m_device;
    VkBuffer m_buffer = VK_NULL_HANDLE;
    VmaAllocation m_allocation = VK_NULL_HANDLE;
    VmaAllocationInfo m_allocationInfo = {};

    DeviceSize m_size = 0;
    BufferUsage m_usage = BufferUsage::None;
    MemoryUsage m_memoryUsage = MemoryUsage::GpuOnly;
    void* m_mappedData = nullptr;
};

} // namespace vulkan
} // namespace rhi
