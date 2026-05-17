#pragma once

#include "RHITypes.h"

namespace rhi {

class Fence {
public:
    virtual ~Fence() = default;

    // Non-copyable
    Fence(const Fence&) = delete;
    Fence& operator=(const Fence&) = delete;

    // Movable
    Fence(Fence&&) = default;
    Fence& operator=(Fence&&) = default;

    // Wait for the fence to be signaled
    virtual void Wait(uint64_t timeout = UINT64_MAX) = 0;
    
    // Reset the fence to unsignaled state
    virtual void Reset() = 0;
    
    // Check if the fence is currently signaled
    virtual bool IsSignaled() const = 0;

protected:
    Fence() = default;
};

class Semaphore {
public:
    virtual ~Semaphore() = default;

    // Non-copyable
    Semaphore(const Semaphore&) = delete;
    Semaphore& operator=(const Semaphore&) = delete;

    // Movable
    Semaphore(Semaphore&&) = default;
    Semaphore& operator=(Semaphore&&) = default;

protected:
    Semaphore() = default;
};

// Timeline semaphore for more advanced synchronization (Vulkan 1.2+)
class TimelineSemaphore {
public:
    virtual ~TimelineSemaphore() = default;

    // Non-copyable
    TimelineSemaphore(const TimelineSemaphore&) = delete;
    TimelineSemaphore& operator=(const TimelineSemaphore&) = delete;

    // Movable
    TimelineSemaphore(TimelineSemaphore&&) = default;
    TimelineSemaphore& operator=(TimelineSemaphore&&) = default;

    // Get the current value of the semaphore
    virtual uint64_t GetValue() const = 0;
    
    // Signal the semaphore to a specific value
    virtual void Signal(uint64_t value) = 0;
    
    // Wait until the semaphore reaches at least the specified value
    virtual void Wait(uint64_t value, uint64_t timeout = UINT64_MAX) = 0;

protected:
    TimelineSemaphore() = default;
};

} // namespace rhi
