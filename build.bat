@echo off
setlocal enabledelayedexpansion

echo === Cleaning previous build ===
if exist build (
    rmdir /s /q build
)

echo.
echo === Installing Conan dependencies ===
conan install . --output-folder=build --build=missing --settings=compiler.cppstd=17

if !errorlevel! neq 0 (
    echo Error: Conan install failed
    exit /b 1
)

echo.
echo === Configuring CMake ===
cd build
cmake .. -DCMAKE_TOOLCHAIN_FILE=conan_toolchain.cmake -DCMAKE_BUILD_TYPE=Release

if !errorlevel! neq 0 (
    echo Error: CMake configuration failed
    exit /b 1
)

echo.
echo === Building project ===
cmake --build . --config Release

if !errorlevel! neq 0 (
    echo Error: Build failed
    exit /b 1
)

echo.
echo === Build completed successfully! ===
echo Executable location: build\Release\VulkanApp.exe
cd ..
