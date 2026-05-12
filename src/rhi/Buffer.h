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
    virtual DeviceSize getSize() const = 0;
    virtual BufferUsage getUsage() const = 0;
    virtual MemoryUsage getMemoryUsage() const = 0;

    // Memory mapping
    virtual void* map() = 0;
    virtual void unmap() = 0;
    virtual void flush(DeviceSize offset = 0, DeviceSize size = 0) = 0;
    virtual void invalidate(DeviceSize offset = 0, DeviceSize size = 0) = 0;

    // Data operations
    virtual void uploadData(const void* data, DeviceSize size, DeviceSize offset = 0) = 0;

protected:
    Buffer() = default;
};

} // namespace rhi
