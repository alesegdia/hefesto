# Hefesto

A basic Vulkan application using GLFW and Conan for dependency management.

## Prerequisites

- CMake 3.15 or higher
- Conan 2.x
- Vulkan SDK installed on your system
- C++17 compatible compiler

## Building

1. Install dependencies with Conan:
```bash
conan install . --output-folder=build --build=missing
```

2. Configure the project:
```bash
cd build
cmake .. -DCMAKE_TOOLCHAIN_FILE=conan_toolchain.cmake -DCMAKE_BUILD_TYPE=Release
```

3. Build the project:
```bash
cmake --build .
```

## Running

After building, run the executable:
```bash
./VulkanApp  # On Linux/Mac
VulkanApp.exe  # On Windows
```

## Project Structure

- `src/main.cpp` - Main application entry point with basic Vulkan initialization
- `CMakeLists.txt` - CMake configuration
- `conanfile.txt` - Conan dependencies (GLFW and Vulkan)

## Features

- GLFW window creation
- Vulkan instance initialization
- Basic application loop

## Troubleshooting

### C++ Standard Error with Conan

If you encounter an error like:
```
ERROR: There are invalid packages:
vk-bootstrap/1.3.296: Invalid: Current cppstd (14) is lower than the required C++ standard (17).
```

This means your Conan profile is set to C++14, but the project requires C++17. To fix this:

1. Check your current profile:
```bash
conan profile show
```

2. Either regenerate the default profile:
```bash
conan profile detect --force
```

3. Or manually edit your profile (usually at `~/.conan2/profiles/default` on Linux/Mac or `%USERPROFILE%\.conan2\profiles\default` on Windows) and change:
```
compiler.cppstd=14
```
to:
```
compiler.cppstd=17
```
