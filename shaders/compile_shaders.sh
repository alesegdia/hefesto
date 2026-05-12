#!/bin/bash
# Compile shaders script for Linux/macOS

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$SCRIPT_DIR"

# Try to find glslc
if command -v glslc &> /dev/null; then
    GLSLC=glslc
elif [ -n "$VULKAN_SDK" ] && [ -f "$VULKAN_SDK/bin/glslc" ]; then
    GLSLC="$VULKAN_SDK/bin/glslc"
else
    echo "Error: glslc not found. Make sure Vulkan SDK is installed."
    exit 1
fi

echo "Compiling shaders..."

$GLSLC cube.vert -o cube.vert.spv || { echo "Failed to compile cube.vert"; exit 1; }
$GLSLC cube.frag -o cube.frag.spv || { echo "Failed to compile cube.frag"; exit 1; }

echo "Shaders compiled successfully!"
