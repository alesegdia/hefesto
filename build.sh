#!/bin/bash

echo "=== Cleaning previous build ==="
rm -rf build

echo ""
echo "=== Installing Conan dependencies ==="
conan install . --output-folder=build --build=missing --settings=build_type=Release -s compiler.cppstd=17
conan install . --output-folder=build --build=missing --settings=build_type=Debug -s compiler.cppstd=17

if [ $? -ne 0 ]; then
    echo "Error: Conan install failed"
    exit 1
fi

echo ""
echo "=== Configuring CMake ==="
cd build
cmake .. -DCMAKE_TOOLCHAIN_FILE=conan_toolchain.cmake -DCMAKE_BUILD_TYPE=Release

if [ $? -ne 0 ]; then
    echo "Error: CMake configuration failed"
    exit 1
fi

echo ""
echo "=== Building project ==="
cmake --build . --config Release

if [ $? -ne 0 ]; then
    echo "Error: Build failed"
    exit 1
fi

echo ""
echo "=== Build completed successfully! ==="
echo "Executable location: build/Release/VulkanApp.exe (Windows) or build/VulkanApp (Linux/Mac)"
