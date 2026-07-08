@echo off
REM Compile shaders script for Windows
REM Requires glslc from Vulkan SDK

set VULKAN_SDK_BIN=%VULKAN_SDK%\Bin

if not exist "%VULKAN_SDK_BIN%\glslc.exe" (
    echo Error: glslc.exe not found. Make sure Vulkan SDK is installed and VULKAN_SDK is set.
    exit /b 1
)

echo Compiling shaders...

set GLSLC="%VULKAN_SDK_BIN%\glslc.exe"

%GLSLC% cube.vert              -o cube.vert.spv              || exit /b 1
%GLSLC% cube.frag              -o cube.frag.spv              || exit /b 1
%GLSLC% lighting.vert          -o lighting.vert.spv          || exit /b 1
%GLSLC% lighting.frag          -o lighting.frag.spv          || exit /b 1
%GLSLC% shadow_depth.vert      -o shadow_depth.vert.spv      || exit /b 1
%GLSLC% shadow_depth.frag      -o shadow_depth.frag.spv      || exit /b 1
%GLSLC% fullscreen.vert        -o fullscreen.vert.spv        || exit /b 1
%GLSLC% blur.frag              -o blur.frag.spv              || exit /b 1
%GLSLC% composite.frag         -o composite.frag.spv         || exit /b 1
%GLSLC% grid.vert              -o grid.vert.spv              || exit /b 1
%GLSLC% grid.frag              -o grid.frag.spv              || exit /b 1
%GLSLC% gizmo.vert             -o gizmo.vert.spv             || exit /b 1
%GLSLC% gizmo.frag             -o gizmo.frag.spv             || exit /b 1

echo All shaders compiled successfully!
