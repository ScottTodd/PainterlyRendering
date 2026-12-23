cmake_minimum_required(VERSION 3.20)
project(VulkanPort LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(PAINTERLY_CPU_ONLY "Build model loading without Vulkan or GLFW" OFF)
include(CTest)
add_subdirectory(ModelLoading)
if(PAINTERLY_CPU_ONLY)
    return()
endif()

find_package(Vulkan REQUIRED)
find_package(glfw3 3.3 CONFIG REQUIRED)
find_program(GLSLC_EXECUTABLE NAMES glslc REQUIRED)
include(FetchContent)

find_package(glm CONFIG QUIET)
if(NOT TARGET glm::glm)
    FetchContent_Declare(glm
        GIT_REPOSITORY https://github.com/g-truc/glm.git
        GIT_TAG 1.0.3
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(glm)
endif()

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

set(VK_TEMPLATE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/External/VkTemplate")
set(SHADER_OUTPUT_DIR "${CMAKE_CURRENT_BINARY_DIR}/shaders")
file(MAKE_DIRECTORY "${SHADER_OUTPUT_DIR}")
add_custom_command(
    OUTPUT "${SHADER_OUTPUT_DIR}/vert.spv"
    COMMAND "${GLSLC_EXECUTABLE}" -fshader-stage=vert
        "${VK_TEMPLATE_DIR}/vertex.vert" -o "${SHADER_OUTPUT_DIR}/vert.spv"
    DEPENDS "${VK_TEMPLATE_DIR}/vertex.vert"
    VERBATIM)
add_custom_command(
    OUTPUT "${SHADER_OUTPUT_DIR}/frag.spv"
    COMMAND "${GLSLC_EXECUTABLE}" -fshader-stage=frag
        "${VK_TEMPLATE_DIR}/fragment.frag" -o "${SHADER_OUTPUT_DIR}/frag.spv"
    DEPENDS "${VK_TEMPLATE_DIR}/fragment.frag"
    VERBATIM)
add_custom_target(VulkanPortShaders DEPENDS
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

file(GLOB VK_TEMPLATE_SOURCES CONFIGURE_DEPENDS "${VK_TEMPLATE_DIR}/*.cpp")
list(REMOVE_ITEM VK_TEMPLATE_SOURCES "${VK_TEMPLATE_DIR}/main.cpp")
add_library(VkTemplateCore STATIC
    ${VK_TEMPLATE_SOURCES}
    "${CMAKE_CURRENT_SOURCE_DIR}/Settings/ParametersController.cpp")
target_include_directories(VkTemplateCore PUBLIC "${VK_TEMPLATE_DIR}")
target_link_libraries(VkTemplateCore PUBLIC Vulkan::Vulkan ${GLFW_TARGET} glm::glm imgui)
target_link_libraries(VkTemplateCore PRIVATE PainterlyModelLoading)
set(MODEL_PREVIEW_DIR "${CMAKE_CURRENT_BINARY_DIR}/models")
foreach(model sphere bunny teapot quad)
    configure_file("models/${model}.obj" "${MODEL_PREVIEW_DIR}/${model}.obj" COPYONLY)
endforeach()
target_compile_definitions(VkTemplateCore PRIVATE
    VULKAN_CUBE_SHADER_DIR="${SHADER_OUTPUT_DIR}"
    VULKAN_MODEL_PREVIEW_DIR="${MODEL_PREVIEW_DIR}")

add_executable(VulkanPort main.cpp)
add_dependencies(VulkanPort VulkanPortShaders)
target_link_libraries(VulkanPort PRIVATE VkTemplateCore)

if(MSVC)
    target_compile_options(VulkanPort PRIVATE /W4 /permissive-)
    target_compile_options(VkTemplateCore PRIVATE /W4 /permissive-)
else()
    target_compile_options(VulkanPort PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(VkTemplateCore PRIVATE -Wall -Wextra -Wpedantic)
endif()
