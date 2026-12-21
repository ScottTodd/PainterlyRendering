# VulkanPort: rotating cube

VulkanPort now uses the modular classes from `External/VkTemplate` to render a rotating 3D cube. The ImGui panel exposes the painterly geometry, stroke, ambient, and light settings saved in `Settings`; the cube shader does not consume those values yet.

## Requirements

- CMake 3.20 or newer
- C++20 compiler
- Vulkan SDK / development headers and loader
- GLFW 3.3 or newer
- `glslc` from the Vulkan SDK
- Internet access on the first CMake configure to fetch GLM and Dear ImGui

## Build and run

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/VulkanPort
```

The window opens at 1280×720. The template's vertex and fragment shaders are compiled to SPIR-V during the build.
