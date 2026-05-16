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

$GLSLC cube.vert         -o cube.vert.spv         || { echo "Failed: cube.vert";         exit 1; }
$GLSLC cube.frag         -o cube.frag.spv         || { echo "Failed: cube.frag";         exit 1; }
$GLSLC lighting.vert     -o lighting.vert.spv     || { echo "Failed: lighting.vert";     exit 1; }
$GLSLC lighting.frag     -o lighting.frag.spv     || { echo "Failed: lighting.frag";     exit 1; }
$GLSLC shadow_depth.vert -o shadow_depth.vert.spv || { echo "Failed: shadow_depth.vert"; exit 1; }
$GLSLC shadow_depth.frag -o shadow_depth.frag.spv || { echo "Failed: shadow_depth.frag"; exit 1; }
$GLSLC fullscreen.vert   -o fullscreen.vert.spv   || { echo "Failed: fullscreen.vert";   exit 1; }
$GLSLC blur.frag         -o blur.frag.spv         || { echo "Failed: blur.frag";         exit 1; }
$GLSLC composite.frag    -o composite.frag.spv    || { echo "Failed: composite.frag";    exit 1; }
$GLSLC grid.vert         -o grid.vert.spv         || { echo "Failed: grid.vert";         exit 1; }
$GLSLC grid.frag         -o grid.frag.spv         || { echo "Failed: grid.frag";         exit 1; }

echo "All shaders compiled successfully!"
