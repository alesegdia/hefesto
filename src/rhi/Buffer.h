#pragma once

#include "RHITypes.h"

namespace rhi {

struct BufferDesc {
    DeviceSize size = 0;
    BufferUsage usage = BufferUsage::None;
    MemoryUsage memoryUsage = MemoryUsage::GpuOnly;
    const char* debugName = nullptr;
};

class Buffer {
public:
    virtual ~Buffer() = default;

    // Non-copyable
    Buffer(const Buffer&) = delete;
    Buffer& operator=(const Buffer&) = delete;

    // Movable
    Buffer(Buffer&&) = default;
    Buffer& operator=(Buffer&&) = default;

    // Getters
    virtual DeviceSize GetSize() const = 0;
    virtual BufferUsage GetUsage() const = 0;
    virtual MemoryUsage GetMemoryUsage() const = 0;

    // Memory mapping
    virtual void* Map() = 0;
    virtual void Unmap() = 0;
    virtual void Flush(DeviceSize offset = 0, DeviceSize size = 0) = 0;
    virtual void Invalidate(DeviceSize offset = 0, DeviceSize size = 0) = 0;

    // Data operations
    virtual void UploadData(const void* data, DeviceSize size, DeviceSize offset = 0) = 0;

protected:
    Buffer() = default;
};

} // namespace rhi
