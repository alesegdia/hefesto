@echo off
REM Compile shaders script for Windows
REM Requires glslc from Vulkan SDK

set VULKAN_SDK_BIN=%VULKAN_SDK%\Bin

if not exist "%VULKAN_SDK_BIN%\glslc.exe" (
    echo Error: glslc.exe not found. Make sure Vulkan SDK is installed and VULKAN_SDK is set.
    exit /b 1
)

echo Compiling shaders...

"%VULKAN_SDK_BIN%\glslc.exe" cube.vert -o cube.vert.spv
if %errorlevel% neq 0 (
    echo Failed to compile cube.vert
    exit /b 1
)

"%VULKAN_SDK_BIN%\glslc.exe" cube.frag -o cube.frag.spv
if %errorlevel% neq 0 (
    echo Failed to compile cube.frag
    exit /b 1
)

echo Shaders compiled successfully!
