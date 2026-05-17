#include "VulkanBuffer.h"
#include "VulkanDevice.h"
#include <cstring>
#include <stdexcept>

namespace rhi {
namespace vulkan {

VulkanBuffer::VulkanBuffer(VulkanDevice& device, const BufferDesc& desc)
    : m_device(device)
    , m_size(desc.size)
    , m_usage(desc.usage)
    , m_memoryUsage(desc.memoryUsage) {
    
    VkBufferCreateInfo bufferInfo = {};
    bufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    bufferInfo.size = desc.size;
    bufferInfo.usage = toVkBufferUsage(desc.usage);
    bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

    VmaAllocationCreateInfo allocInfo = {};
    
    switch (desc.memoryUsage) {
        case MemoryUsage::GpuOnly:
            allocInfo.usage = VMA_MEMORY_USAGE_GPU_ONLY;
            break;
        case MemoryUsage::CpuOnly:
            allocInfo.usage = VMA_MEMORY_USAGE_CPU_ONLY;
            allocInfo.flags = VMA_ALLOCATION_CREATE_MAPPED_BIT;
            break;
        case MemoryUsage::CpuToGpu:
            allocInfo.usage = VMA_MEMORY_USAGE_CPU_TO_GPU;
            allocInfo.flags = VMA_ALLOCATION_CREATE_MAPPED_BIT;
            break;
        case MemoryUsage::GpuToCpu:
            allocInfo.usage = VMA_MEMORY_USAGE_GPU_TO_CPU;
            allocInfo.flags = VMA_ALLOCATION_CREATE_MAPPED_BIT;
            break;
    }

    VK_CHECK(vmaCreateBuffer(device.GetAllocator(), &bufferInfo, &allocInfo, 
                             &m_buffer, &m_allocation, &m_allocationInfo));

    // If persistently mapped, store the pointer
    if (allocInfo.flags & VMA_ALLOCATION_CREATE_MAPPED_BIT) {
        m_mappedData = m_allocationInfo.pMappedData;
    }

    // Set debug name
    if (desc.debugName) {
        device.SetDebugName(VK_OBJECT_TYPE_BUFFER, reinterpret_cast<uint64_t>(m_buffer), desc.debugName);
    }
}

VulkanBuffer::~VulkanBuffer() {
    if (m_buffer != VK_NULL_HANDLE) {
        vmaDestroyBuffer(m_device.GetAllocator(), m_buffer, m_allocation);
    }
}

void* VulkanBuffer::Map() {
    if (m_mappedData) {
        return m_mappedData;
    }

    void* data = nullptr;
    VK_CHECK(vmaMapMemory(m_device.GetAllocator(), m_allocation, &data));
    m_mappedData = data;
    return data;
}

void VulkanBuffer::Unmap() {
    // Only Unmap if not persistently mapped
    if (m_memoryUsage == MemoryUsage::GpuOnly && m_mappedData) {
        vmaUnmapMemory(m_device.GetAllocator(), m_allocation);
        m_mappedData = nullptr;
    }
}

void VulkanBuffer::Flush(DeviceSize offset, DeviceSize size) {
    if (size == 0) {
        size = m_size - offset;
    }
    vmaFlushAllocation(m_device.GetAllocator(), m_allocation, offset, size);
}

void VulkanBuffer::Invalidate(DeviceSize offset, DeviceSize size) {
    if (size == 0) {
        size = m_size - offset;
    }
    vmaInvalidateAllocation(m_device.GetAllocator(), m_allocation, offset, size);
}

void VulkanBuffer::UploadData(const void* data, DeviceSize size, DeviceSize offset) {
    if (m_memoryUsage == MemoryUsage::GpuOnly) {
        // Need staging buffer for GPU-only memory
        // For now, throw an error - staging buffer upload should be implemented
        throw std::runtime_error("Cannot directly upload to GPU-only buffer. Use staging buffer.");
    }

    void* mapped = Map();
    std::memcpy(static_cast<char*>(mapped) + offset, data, static_cast<size_t>(size));
    Flush(offset, size);
}

} // namespace vulkan
} // namespace rhi
