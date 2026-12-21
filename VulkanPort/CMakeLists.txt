cmake_minimum_required(VERSION 3.20)
project(VulkanPort LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Vulkan REQUIRED)
find_package(glfw3 3.3 CONFIG REQUIRED)
include(FetchContent)

FetchContent_Declare(imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG v1.93.1
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(imgui)

if(TARGET glfw)
    set(GLFW_TARGET glfw)
elseif(TARGET glfw3::glfw)
    set(GLFW_TARGET glfw3::glfw)
else()
    message(FATAL_ERROR "The glfw3 package did not provide a known CMake target")
endif()

find_program(SLANGC_EXECUTABLE NAMES slangc REQUIRED)
set(SHADER_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/shaders")
set(SHADER_OUTPUT_DIR "${CMAKE_CURRENT_BINARY_DIR}/shaders")
file(MAKE_DIRECTORY "${SHADER_OUTPUT_DIR}")

function(compile_slang_shader source entry stage output)
    add_custom_command(
        OUTPUT "${SHADER_OUTPUT_DIR}/${output}"
        COMMAND "${SLANGC_EXECUTABLE}" "${SHADER_SOURCE_DIR}/${source}"
            -target spirv -entry "${entry}" -stage "${stage}"
            -o "${SHADER_OUTPUT_DIR}/${output}"
        DEPENDS "${SHADER_SOURCE_DIR}/${source}"
        VERBATIM)
endfunction()

compile_slang_shader(triangle.vert.slang vertexMain vertex triangle.vert.spv)
compile_slang_shader(triangle.frag.slang fragmentMain fragment triangle.frag.spv)
add_custom_target(VulkanPortShaders DEPENDS
    "${SHADER_OUTPUT_DIR}/triangle.vert.spv"
    "${SHADER_OUTPUT_DIR}/triangle.frag.spv")

add_library(imgui STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_vulkan.cpp)
target_include_directories(imgui PUBLIC ${imgui_SOURCE_DIR})
target_link_libraries(imgui PUBLIC Vulkan::Vulkan ${GLFW_TARGET})

add_executable(VulkanPort main.cpp Settings/ParametersController.cpp)
add_dependencies(VulkanPort VulkanPortShaders)
target_link_libraries(VulkanPort PRIVATE Vulkan::Vulkan ${GLFW_TARGET} imgui)
target_compile_definitions(VulkanPort PRIVATE
    GLFW_INCLUDE_VULKAN
    VULKANPORT_SHADER_DIR="${SHADER_OUTPUT_DIR}")

if(MSVC)
    target_compile_options(VulkanPort PRIVATE /W4 /permissive-)
else()
    target_compile_options(VulkanPort PRIVATE -Wall -Wextra -Wpedantic)
endif()
