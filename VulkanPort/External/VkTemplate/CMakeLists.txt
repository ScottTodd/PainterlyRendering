cmake_minimum_required(VERSION 3.20)
project(VulkanCube LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Vulkan REQUIRED)
find_package(glfw3 3.3 CONFIG REQUIRED)
find_program(GLSLC_EXECUTABLE NAMES glslc REQUIRED)
include(FetchContent)

FetchContent_Declare(imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG v1.93.1
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(imgui)

find_package(glm CONFIG QUIET)
if(NOT TARGET glm::glm)
    FetchContent_Declare(glm
        GIT_REPOSITORY https://github.com/g-truc/glm.git
        GIT_TAG 1.0.3
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(glm)
endif()

if(TARGET glfw)
    set(GLFW_TARGET glfw)
elseif(TARGET glfw3::glfw)
    set(GLFW_TARGET glfw3::glfw)
else()
    message(FATAL_ERROR "The glfw3 package did not provide a known CMake target")
endif()

set(SHADER_OUTPUT_DIR "${CMAKE_CURRENT_BINARY_DIR}/shaders")
file(MAKE_DIRECTORY "${SHADER_OUTPUT_DIR}")
add_custom_command(
    OUTPUT "${SHADER_OUTPUT_DIR}/vert.spv"
    COMMAND "${GLSLC_EXECUTABLE}" -fshader-stage=vert
        "${CMAKE_CURRENT_SOURCE_DIR}/vertex.vert"
        -o "${SHADER_OUTPUT_DIR}/vert.spv"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/vertex.vert"
    VERBATIM)
add_custom_command(
    OUTPUT "${SHADER_OUTPUT_DIR}/frag.spv"
    COMMAND "${GLSLC_EXECUTABLE}" -fshader-stage=frag
        "${CMAKE_CURRENT_SOURCE_DIR}/fragment.frag"
        -o "${SHADER_OUTPUT_DIR}/frag.spv"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/fragment.frag"
    VERBATIM)
add_custom_target(VulkanCubeShaders DEPENDS
    "${SHADER_OUTPUT_DIR}/vert.spv" "${SHADER_OUTPUT_DIR}/frag.spv")

add_library(imgui STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_vulkan.cpp)
target_include_directories(imgui PUBLIC ${imgui_SOURCE_DIR})
target_link_libraries(imgui PUBLIC Vulkan::Vulkan ${GLFW_TARGET})

file(GLOB PROJECT_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp")
add_executable(VulkanCube ${PROJECT_SOURCES} Settings/ParametersController.cpp)
add_dependencies(VulkanCube VulkanCubeShaders)
target_link_libraries(VulkanCube PRIVATE Vulkan::Vulkan ${GLFW_TARGET} glm::glm imgui)
target_compile_definitions(VulkanCube PRIVATE VULKAN_CUBE_SHADER_DIR="${SHADER_OUTPUT_DIR}")

if(MSVC)
    target_compile_options(VulkanCube PRIVATE /W4 /permissive-)
else()
    target_compile_options(VulkanCube PRIVATE -Wall -Wextra -Wpedantic)
endif()
