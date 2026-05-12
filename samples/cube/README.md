# Cube Demo - Hefesto RHI

This sample demonstrates how to use the Hefesto RHI to render a rotating 3D cube.

## Features

- Device and swapchain creation
- Vertex and index buffer creation
- Shader loading (SPIR-V)
- Graphics pipeline setup
- Render pass with depth buffer
- Push constants for MVP matrix
- Frame synchronization with fences and semaphores
- Window resize handling

## Building

### Prerequisites

1. Vulkan SDK installed with `glslc` compiler
2. CMake 3.15+
3. Dependencies installed via Conan (GLFW, vk-bootstrap, VMA)

### Compile Shaders

Before running the sample, compile the shaders:

```bash
cd shaders
# Windows
compile_shaders.bat

# Linux/macOS
./compile_shaders.sh
```

### Build the Project

```bash
cd build
cmake --build . --target CubeDemo
```

### Run

```bash
./CubeDemo
```

## Controls

- Close window to exit

## Code Structure

The sample demonstrates:

1. **Initialization**
   - GLFW window creation
   - RHI device creation with validation layers
   - Swapchain creation

2. **Resource Creation**
   - Depth buffer texture
   - Render pass with color and depth attachments
   - Vertex/fragment shaders from SPIR-V
   - Graphics pipeline with vertex input, rasterization, depth test
   - Vertex and index buffers with cube geometry

3. **Render Loop**
   - Fence-based frame synchronization
   - Swapchain image acquisition
   - Command buffer recording
   - MVP matrix calculation with rotation
   - Push constants for shader uniforms
   - Indexed draw call
   - Present with semaphore synchronization

## Cube Geometry

The cube is defined with 24 vertices (4 per face for flat shading) and 36 indices.
Each face has a distinct color:

- Front: Red
- Back: Green
- Top: Blue
- Bottom: Yellow
- Right: Magenta
- Left: Cyan
