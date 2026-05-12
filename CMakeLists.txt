cmake_minimum_required(VERSION 3.15)
project(VulkanApp VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Find packages
find_package(Vulkan REQUIRED)
find_package(glfw3 REQUIRED)
find_package(vk-bootstrap REQUIRED)
find_package(VulkanMemoryAllocator REQUIRED)

# RHI source files
set(RHI_SOURCES
    src/rhi/vulkan/VmaImpl.cpp
    src/rhi/vulkan/VulkanDevice.cpp
    src/rhi/vulkan/VulkanBuffer.cpp
    src/rhi/vulkan/VulkanTexture.cpp
    src/rhi/vulkan/VulkanSwapchain.cpp
    src/rhi/vulkan/VulkanCommandBuffer.cpp
    src/rhi/vulkan/VulkanPipeline.cpp
    src/rhi/vulkan/VulkanRenderPass.cpp
    src/rhi/vulkan/VulkanShader.cpp
    src/rhi/vulkan/VulkanSampler.cpp
    src/rhi/vulkan/VulkanSynchronization.cpp
)

set(RHI_HEADERS
    src/rhi/RHI.h
    src/rhi/RHITypes.h
    src/rhi/Device.h
    src/rhi/Buffer.h
    src/rhi/Texture.h
    src/rhi/Swapchain.h
    src/rhi/CommandBuffer.h
    src/rhi/Pipeline.h
    src/rhi/RenderPass.h
    src/rhi/Shader.h
    src/rhi/Sampler.h
    src/rhi/Synchronization.h
    src/rhi/vulkan/VulkanBackend.h
    src/rhi/vulkan/VulkanTypes.h
    src/rhi/vulkan/VulkanDevice.h
    src/rhi/vulkan/VulkanBuffer.h
    src/rhi/vulkan/VulkanTexture.h
    src/rhi/vulkan/VulkanSwapchain.h
    src/rhi/vulkan/VulkanCommandBuffer.h
    src/rhi/vulkan/VulkanPipeline.h
    src/rhi/vulkan/VulkanRenderPass.h
    src/rhi/vulkan/VulkanShader.h
    src/rhi/vulkan/VulkanSampler.h
    src/rhi/vulkan/VulkanSynchronization.h
)

# Create RHI library
add_library(HefestoRHI STATIC
    ${RHI_SOURCES}
    ${RHI_HEADERS}
)

target_include_directories(HefestoRHI PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)

target_link_libraries(HefestoRHI
    PUBLIC
        Vulkan::Vulkan
        glfw
        vk-bootstrap::vk-bootstrap
        GPUOpen::VulkanMemoryAllocator
)

# Main executable (legacy)
add_executable(${PROJECT_NAME} src/main.cpp)
target_link_libraries(${PROJECT_NAME} PRIVATE HefestoRHI)

# Cube sample
add_executable(CubeDemo samples/cube/main.cpp)
target_link_libraries(CubeDemo PRIVATE HefestoRHI)

# Copy shaders to build directory
add_custom_command(TARGET CubeDemo POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory $<TARGET_FILE_DIR:CubeDemo>/shaders
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        ${CMAKE_SOURCE_DIR}/shaders/cube.vert.spv
        ${CMAKE_SOURCE_DIR}/shaders/cube.frag.spv
        $<TARGET_FILE_DIR:CubeDemo>/shaders/
    COMMENT "Copying shaders to build directory"
)
