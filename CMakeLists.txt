cmake_minimum_required(VERSION 3.15)
project(VulkanApp VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Find packages
find_package(VulkanLoader REQUIRED)
find_package(glfw3 REQUIRED)
find_package(vk-bootstrap REQUIRED)
find_package(VulkanMemoryAllocator REQUIRED)
find_package(imgui REQUIRED)
find_package(stb REQUIRED)

# Determine imgui bindings directory from the Conan package folder
if(DEFINED imgui_PACKAGE_FOLDER_RELEASE)
    set(IMGUI_BINDINGS_DIR "${imgui_PACKAGE_FOLDER_RELEASE}/res/bindings")
elseif(DEFINED imgui_PACKAGE_FOLDER_DEBUG)
    set(IMGUI_BINDINGS_DIR "${imgui_PACKAGE_FOLDER_DEBUG}/res/bindings")
endif()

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
        Vulkan::Loader
        glfw
        vk-bootstrap::vk-bootstrap
        GPUOpen::VulkanMemoryAllocator
)
set_target_properties(HefestoRHI PROPERTIES FOLDER "Engine")

# Main executable (legacy)
add_executable(${PROJECT_NAME} src/main.cpp)
target_link_libraries(${PROJECT_NAME} PRIVATE HefestoRHI)
set_target_properties(${PROJECT_NAME} PROPERTIES VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")

# Discover and build all samples
file(GLOB SAMPLE_DIRS RELATIVE ${CMAKE_SOURCE_DIR}/samples ${CMAKE_SOURCE_DIR}/samples/*)

foreach(SAMPLE ${SAMPLE_DIRS})
    if(IS_DIRECTORY ${CMAKE_SOURCE_DIR}/samples/${SAMPLE})
        # Convert folder name to PascalCase executable name (e.g. advanced_lighting -> AdvancedLightingDemo)
        string(REPLACE "_" ";" SAMPLE_PARTS ${SAMPLE})
        set(SAMPLE_TARGET_NAME "")
        foreach(PART ${SAMPLE_PARTS})
            string(SUBSTRING ${PART} 0 1 FIRST_CHAR)
            string(TOUPPER ${FIRST_CHAR} FIRST_CHAR_UPPER)
            string(LENGTH ${PART} PART_LEN)
            math(EXPR REST_LEN "${PART_LEN} - 1")
            string(SUBSTRING ${PART} 1 ${REST_LEN} REST)
            string(APPEND SAMPLE_TARGET_NAME "${FIRST_CHAR_UPPER}${REST}")
        endforeach()
        string(APPEND SAMPLE_TARGET_NAME "Demo")

        file(GLOB_RECURSE SAMPLE_SOURCES
            samples/${SAMPLE}/*.cpp
            samples/${SAMPLE}/*.h
            samples/${SAMPLE}/*.hpp
        )
        add_executable(${SAMPLE_TARGET_NAME} ${SAMPLE_SOURCES})
        target_link_libraries(${SAMPLE_TARGET_NAME} PRIVATE HefestoRHI)
        set_target_properties(${SAMPLE_TARGET_NAME} PROPERTIES
            VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
            FOLDER "Samples"
        )

        if(SAMPLE STREQUAL "advanced_lighting")
            target_sources(${SAMPLE_TARGET_NAME} PRIVATE
                ${IMGUI_BINDINGS_DIR}/imgui_impl_vulkan.cpp
                ${IMGUI_BINDINGS_DIR}/imgui_impl_glfw.cpp
            )
            target_link_libraries(${SAMPLE_TARGET_NAME} PRIVATE imgui::imgui stb::stb)
            target_include_directories(${SAMPLE_TARGET_NAME} PRIVATE
                ${IMGUI_BINDINGS_DIR}
                ${imgui_PACKAGE_FOLDER_RELEASE}/include
            )
        endif()

        # Copy all shaders to sample's build directory
        file(GLOB SHADER_FILES ${CMAKE_SOURCE_DIR}/shaders/*.spv)
        add_custom_command(TARGET ${SAMPLE_TARGET_NAME} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E make_directory $<TARGET_FILE_DIR:${SAMPLE_TARGET_NAME}>/shaders
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                ${SHADER_FILES}
                $<TARGET_FILE_DIR:${SAMPLE_TARGET_NAME}>/shaders/
            COMMENT "Copying shaders for ${SAMPLE_TARGET_NAME}"
        )
    endif()
endforeach()
