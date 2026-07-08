# Vulkan Learning Notes

## Why do I need several frames of data? (`MAX_FRAMES_IN_FLIGHT`)

`MAX_FRAMES_IN_FLIGHT = 2` enables **CPU/GPU parallelism**. Without it, the CPU would submit a frame, then sit idle waiting for the GPU to finish before submitting the next one.

With multiple frames in flight, the CPU works on frame N+1 while the GPU is still rendering frame N:

```
Without (1 frame):   CPU[submit]─wait──CPU[submit]─wait──...
                               GPU[render]         GPU[render]

With (2 frames):     CPU[submit frame 0]──CPU[submit frame 1]──CPU[submit frame 0]──...
                               GPU[render frame 0]───GPU[render frame 1]───...
```

This is why per-frame resources are duplicated:

| Resource | Why duplicated |
|---|---|
| `m_commandBuffers` | Can't re-record a buffer the GPU is still executing |
| `m_inFlightFences` | Tracks completion of each frame independently |
| `m_imageAvailableSemaphores` | Each acquire is for a different in-flight frame |
| `m_renderFinishedSemaphores` | Each submit signals its own semaphore for present |

The `m_currentFrame = (m_currentFrame + 1) % MAX_FRAMES_IN_FLIGHT` rotation at the end of `drawFrame()` cycles through these sets. The fence wait at the top of `drawFrame()` ensures you don't overwrite frame N's resources until the GPU is actually done with them.

Setting it to `1` is safe but wastes throughput. Setting it too high just adds latency without benefit — `2` is typically the sweet spot.

### Could I take advantage of more than 2?

**2 is enough for this project.** The sample uses `PresentMode::Fifo` with `vsync = true`, which means the GPU will block on `present()` waiting for the display's refresh anyway — a third frame would just queue up and sit idle.

| Scenario | Optimal frames in flight |
|---|---|
| VSync / FIFO (this project) | 2 — CPU and GPU stay in lockstep with the display |
| No VSync / MAILBOX | 3 — triple buffering lets the GPU always have work while the display picks the latest finished frame |
| No VSync / IMMEDIATE | 2–3 — depends on GPU/CPU balance; tearing is allowed so latency matters more |

The cost of adding more frames is **input latency** (rendering frames that haven't been displayed yet) and **memory** (each duplicated resource costs more VRAM). Beyond 3, the gains are essentially zero.

---

## What does `PresentMode` do?

`PresentMode` controls how rendered frames are handed off to the display.

| Mode | Behavior | Tearing | Latency |
|---|---|---|---|
| **`Fifo`** (this project) | Frames queue up; GPU waits for the next vblank to present. Like traditional VSync. | No | Higher |
| **`FifoRelaxed`** | Same as Fifo, but if the queue drains (GPU too slow), the next frame is shown immediately. | Sometimes | Medium |
| **`Mailbox`** | Only one frame waits in the queue; new frames replace the waiting one. GPU never blocks. | No | Low |
| **`Immediate`** | Frames go to screen as soon as they're done, no waiting for vblank. | Yes | Lowest |

```
Fifo:      display: [F0][F1][F2][F3]  — strict queue, waits for vblank
                                         GPU stalls if queue is full

Mailbox:   display: [F0][  ][F3][  ]  — F1, F2 were discarded, latest wins
                                         GPU never stalls, lowest latency

Immediate: display: [F0][F2][F3][F1]  — shown the moment they're done
                                         can tear mid-scanline
```

`Fifo` is **guaranteed to be available** on all Vulkan implementations. `Mailbox` is the preferred choice for games where you want low latency without tearing — but you must check device support first.

### What are the use cases of each mode? Can I use Fifo for all games?

Technically yes, but players will notice on competitive titles.

| Mode | Best use case |
|---|---|
| **`Fifo`** | Safe default. Cinematic/turn-based games, anything where frame pacing matters more than raw speed. Good for dev/debug builds. |
| **`FifoRelaxed`** | Same as Fifo but less stuttery when the GPU can't keep up with the display refresh. Good for games with variable frame times. |
| **`Mailbox`** | Action games, shooters. Low latency without tearing — the "premium VSync". Use when the GPU renders faster than the display refreshes. |
| **`Immediate`** | Benchmarking, uncapped FPS competitive games. Players often pair this with an external frame limiter. |

The practical pattern most engines follow — check availability and fall back:

```
Mailbox   → Fifo  (for "quality" / VSync-on setting)
Immediate → Fifo  (for "performance" / VSync-off setting)
```

The problem with Fifo specifically is on high-refresh displays (144Hz+) with fast-paced games — Fifo adds a full frame of latency because the GPU must wait for vblank before the frame reaches the screen. At 144Hz that's ~7ms of extra lag, which competitive players can feel.

For this learning project, **Fifo is the right choice**.

### Do I need to expose PresentMode to the player, or is it just an internal device setting?

It's both — it's a device setting, but one typically **exposed to the player** as a graphics option.

**What you control in code:** You pick the mode when creating the swapchain and must recreate it if the player changes it at runtime (same as changing resolution).

**What the player sees:** Most games surface this as a "VSync" toggle or dropdown:

```
VSync:  Off          → Immediate (or Mailbox as fallback)
        On           → Fifo (or Mailbox if available)
        Fast/Adaptive→ Mailbox / FifoRelaxed
```

**What you don't need to worry about:** The OS compositor, driver, and display handle the actual signal to the monitor — you just tell Vulkan your preference and it negotiates with the hardware.

The main runtime implication is that **changing present mode requires swapchain recreation**, the same path already in place for window resize (`recreateSwapchain()`). So the plumbing is already there — you'd just store the chosen mode and pass it into `SwapchainDesc` on recreation.

For this project, none of this is needed. It only becomes relevant when adding a settings menu.

---

## How does `CreateGeometry` differentiate between the cube, plane, and sphere if they all go into the same buffers?

All three meshes share **one vertex buffer and one index buffer**. The trick is that each mesh is described by a `MeshHandle` — a lightweight struct that records a window into the shared index buffer:

```cpp
struct MeshHandle {
    uint32_t indexOffset;  // first index in the shared index buffer
    uint32_t indexCount;   // how many indices belong to this mesh
};
```

`CreateGeometry` builds the buffers by calling each generator in sequence, and snapshots `idx.size()` before and after each call to record those window boundaries:

```
Combined index buffer:
[ cube indices 0–35 ][ plane indices 36–41 ][ sphere indices 42–N ]
       ^                      ^                       ^
  cubeMesh                planeMesh               sphereMesh
  .indexOffset = 0        .indexOffset = 36       .indexOffset = 42
  .indexCount  = 36       .indexCount  = 6        .indexCount  = …
```

The vertex buffer is laid out the same way — all generators receive the *same* `verts` vector and each one appends to it. Crucially, every generator captures `uint32_t base = verts.size()` **before** it pushes its own vertices, then emits indices as `base + 0`, `base + 1`, etc. This makes the indices **absolute** with respect to the combined vertex buffer from the start, not relative to each mesh's own section.

At draw time, `DrawSceneObjects` calls:

```cpp
cmd->DrawIndexed(obj.mesh.indexCount, 1, obj.mesh.indexOffset, 0, 0);
```

The `firstIndex` parameter (`indexOffset`) shifts into the correct region of the index buffer. Those indices already point to the right vertices. The vertex and index buffer bindings never change between objects — only `indexOffset`/`indexCount` differ per draw call.

This pattern is called **sub-allocation into a monolithic buffer** (sometimes "mega-buffer"). The GPU binding overhead is minimal because `BindVertexBuffer` / `BindIndexBuffer` are called once per frame, not once per mesh.

### What would change if I added a new mesh?

1. Call your new `generateXxx(verts, idx)` in `CreateGeometry`, capturing `indexOffset` before and computing `indexCount` after — exactly the same pattern as cube/plane/sphere.
2. Store a new `MeshHandle` member.
3. Assign it when creating scene objects.

The GPU buffers are static (created once at startup), so adding a mesh means recreating them. This is fine for a learning project. A production renderer would use a streaming/patch approach, but that is unnecessary complexity here.

### Common mistakes

- **Forgetting `base`:** If a generator starts indices from `0` instead of `verts.size()`, it will reference the wrong vertices once it is not the first mesh in the buffer.
- **Using `vertexOffset` instead of absolute indices:** Vulkan's `vkCmdDrawIndexed` has a `vertexOffset` parameter (the `0` in the call above) that shifts all indices by a constant. You could use that to keep per-mesh indices starting from `0`, but then `indexOffset` alone wouldn't be enough — you'd also need to track a `vertexOffset` per mesh. The absolute-index approach used here avoids that extra field.
