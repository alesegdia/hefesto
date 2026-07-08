# Vulkan Synchronisation Structures

This document explains the synchronisation objects used in the render loop and
why there are multiple instances of each.  All code references come from
`samples/advanced_lighting/main.cpp` and `samples/advanced_lighting/types.h`.

---

## The Core Problem: Nothing is Synchronised by Default

The GPU is a completely separate processor running asynchronously.  When you
call `vkQueueSubmit`, you are placing work in a queue and returning
immediately.  The GPU starts executing that work whenever it is ready — which
may be long after your CPU code has moved on.

This creates three concrete hazards:

1. **CPU re-uses a command buffer while the GPU is still reading it.**
2. **The GPU starts rendering to a swapchain image that the presentation
   engine has not finished reading yet.**
3. **The presentation engine tries to display an image that the GPU has not
   finished rendering yet.**

Each synchronisation primitive solves one of these hazards.

---

## The Three Primitives

### Semaphore — GPU-to-GPU signal

A semaphore is purely a GPU-side synchronisation object.  The CPU cannot wait
on it or query it.

```
vkQueueSubmit  ──signals──►  semaphore  ──blocks──►  next vkQueueSubmit/Present
```

Two semaphores are created per frame slot (declared in `AdvancedLightingDemo`):

```cpp
// samples/advanced_lighting/main.cpp – member declarations
std::vector<std::unique_ptr<rhi::Semaphore>> m_imageAvailableSems;
std::vector<std::unique_ptr<rhi::Semaphore>> m_renderFinishedSems;
```

| Member | Purpose |
|--------|---------|
| `m_imageAvailableSems[i]` | Signals when the swapchain image is free to render into |
| `m_renderFinishedSems[i]` | Signals when rendering is done and the image is ready to present |

**`m_imageAvailableSems`**

`AcquireNextImage` signals this semaphore when the presentation engine has
finished reading the swapchain image.  The submit call lists it as a *wait*
semaphore, so the GPU pipeline stalls at the colour-attachment-output stage
until the image is safe to write.

```cpp
// DrawFrame() — acquire signals m_imageAvailableSems[m_currentFrame]
int32_t imgIdx = m_swapchain->AcquireNextImage(
    m_imageAvailableSems[m_currentFrame].get());

// Submit — GPU waits on imageAvailableSems before writing pixels
std::vector<rhi::Semaphore*> ws = {m_imageAvailableSems[m_currentFrame].get()};
std::vector<rhi::Semaphore*> ss = {m_renderFinishedSems[m_currentFrame].get()};
m_device->SubmitCommandBuffer(cmd,
                              m_inFlightFences[m_currentFrame].get(),
                              ws,   // wait semaphores
                              ss);  // signal semaphores
```

**`m_renderFinishedSems`**

The submit call signals this semaphore when all commands have finished.
`Present` waits on it before handing the image to the display.

```cpp
bool ok = m_swapchain->Present(m_renderFinishedSems[m_currentFrame].get());
```

---

### Fence — GPU-to-CPU signal

A fence is a CPU-visible flag.  The GPU signals it when a submitted batch of
work is complete.  The CPU can wait on it or poll it.

```
vkQueueSubmit (signals fence)  ──►  GPU executes  ──►  fence becomes signalled
vkWaitForFences (CPU blocks)   ──►  continues when fence is signalled
```

`AdvancedLightingDemo` holds one fence per frame slot:

```cpp
std::vector<std::unique_ptr<rhi::Fence>> m_inFlightFences;
```

In `DrawFrame()` the sequence is:

```cpp
// 1. CPU waits until the GPU has finished the PREVIOUS use of this frame slot.
m_device->WaitForFence(m_inFlightFences[m_currentFrame].get());

// 2. Reset the fence to unsignalled before submitting new work.
m_device->ResetFence(m_inFlightFences[m_currentFrame].get());

// 3. Submit — the GPU will signal the fence when done.
m_device->SubmitCommandBuffer(cmd, m_inFlightFences[m_currentFrame].get(), ws, ss);
```

The fence is created in the *signalled* state (`true`) in `CreateSyncObjects()`:

```cpp
// CreateSyncObjects()
m_inFlightFences.push_back(m_device->CreateFence(true));
```

This is important: on the very first frame, `WaitForFence` would block forever
if the fence started unsignalled.  Starting it signalled means the first wait
returns immediately without having to special-case frame 0.

---

### Command Buffer — recorded list of GPU commands

A command buffer is not a synchronisation primitive in the strict sense, but
its lifetime is tightly coupled to synchronisation.

The CPU records all GPU work (shadow pass, HDR lighting pass, bloom passes,
composite pass, ImGui) into a command buffer.  That recording can only happen
safely when the GPU is **not** still executing it.  The fence above
guarantees this: `WaitForFence` proves the GPU has finished with the previous
use of this slot, and only then do you call `Reset()` and re-record.

```cpp
auto* cmd = m_commandBuffers[m_currentFrame].get();
cmd->Reset();                                          // safe because fence was waited on
RecordCommandBuffer(cmd, static_cast<uint32_t>(imgIdx));
```

`RecordCommandBuffer` is where the multi-pass work happens — shadow pass first,
then the full HDR lighting pass, bloom, and the composite/ImGui pass — all
recorded into this single command buffer for the frame slot.

---

## Why Multiple Copies? — Frames in Flight

`MAX_FRAMES = 2` (defined in `types.h`) means the CPU is allowed to be
preparing frame **N+1** while the GPU is still executing frame **N**.  This is
called *pipelining* and it keeps both processors busy.

```
Time ──────────────────────────────────────────────────────────────►

Frame slot 0: CPU records ──► GPU renders ──► present
Frame slot 1:        CPU records ──► GPU renders ──► present
Frame slot 0:                    CPU records ──► GPU renders ──► ...
```

If there were only one set of objects, the CPU would have to wait for the GPU
to fully finish frame N before it could even start recording frame N+1.  The
GPU would sit idle during that CPU work.

`CreateSyncObjects()` creates exactly `MAX_FRAMES` copies of each object:

```cpp
for (uint32_t i = 0; i < MAX_FRAMES; ++i) {
    m_inFlightFences.push_back(m_device->CreateFence(true));
    m_imageAvailableSems.push_back(m_device->CreateSemaphore());
    m_renderFinishedSems.push_back(m_device->CreateSemaphore());
    m_commandBuffers.push_back(m_device->CreateCommandBuffer());
}
```

Each slot owns its own copy of every object because none of them can be shared:

| Object | Why it can't be shared between slots |
|--------|-------------------------------------|
| `m_commandBuffers[i]` | Cannot re-record while the GPU is still executing it |
| `m_inFlightFences[i]` | Each slot needs its own CPU-wait point |
| `m_imageAvailableSems[i]` | Each acquire/submit pair needs its own GPU signal channel |
| `m_renderFinishedSems[i]` | Each submit/present pair needs its own GPU signal channel |

`m_currentFrame` selects the active slot and advances modulo `MAX_FRAMES` at
the end of every frame:

```cpp
m_currentFrame = (m_currentFrame + 1) % MAX_FRAMES;
```

---

## Full `DrawFrame()` Walk-Through

The complete function (verbatim from the sample) is short because the
synchronisation pattern is always the same:

```cpp
void DrawFrame() {
    m_device->WaitForFence(m_inFlightFences[m_currentFrame].get());   // 1
    int32_t imgIdx = m_swapchain->AcquireNextImage(                   // 2
        m_imageAvailableSems[m_currentFrame].get());
    if (imgIdx < 0 || ...) { RecreateSwapchain(); return; }
    m_device->ResetFence(m_inFlightFences[m_currentFrame].get());     // 3
    UpdateUniforms();
    auto* cmd = m_commandBuffers[m_currentFrame].get();
    cmd->Reset();                                                      // 4
    RecordCommandBuffer(cmd, static_cast<uint32_t>(imgIdx));          // 5
    std::vector<rhi::Semaphore*> ws = {m_imageAvailableSems[m_currentFrame].get()};
    std::vector<rhi::Semaphore*> ss = {m_renderFinishedSems[m_currentFrame].get()};
    m_device->SubmitCommandBuffer(                                     // 6
        cmd, m_inFlightFences[m_currentFrame].get(), ws, ss);
    m_swapchain->Present(m_renderFinishedSems[m_currentFrame].get()); // 7
    m_currentFrame = (m_currentFrame + 1) % MAX_FRAMES;              // 8
}
```

Step by step:

| Step | CPU action | GPU effect |
|------|-----------|------------|
| 1 | CPU blocks on fence[F] | Waits until GPU finished slot F last time |
| 2 | AcquireNextImage, signals imageAvailableSems[F] | Presentation engine signals when image is free |
| 3 | Reset fence[F] to unsignalled | — |
| 4 | Reset commandBuffers[F] | — (safe: fence confirmed GPU is done) |
| 5 | Re-record all passes into cmd[F] | — |
| 6 | Submit cmd[F] | GPU waits on imageAvailableSems[F], renders, then signals fence[F] + renderFinishedSems[F] |
| 7 | Present | Display waits on renderFinishedSems[F] before showing image |
| 8 | Advance m_currentFrame | — |

---

## Common Mistakes

**Forgetting to reset the fence before submit.**  If you wait, then submit
without resetting, the fence is still signalled from last time.  The next
`WaitForFence` returns immediately even though the GPU has not actually
finished the new work.

**Creating fences unsignalled.**  The first frame would wait forever because
no GPU work has been submitted yet to signal the fence.

**Using the same semaphore for two simultaneous acquires.**  If `MAX_FRAMES`
were larger than the number of swapchain images and you reused semaphores, two
outstanding acquires would target the same semaphore and the second signal
would be lost.

**Re-recording a command buffer while the GPU is executing it.**  This is
exactly what the fence prevents.  Without the wait, the GPU may still be
reading command data while the CPU overwrites it — undefined behaviour on the
GPU side.
