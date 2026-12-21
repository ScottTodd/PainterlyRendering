# Rotating Vulkan Cube

This project uses the repository's Vulkan context, device, swapchain, command, mesh, camera, and timer classes to draw a colored 3D cube rotating at 45 degrees per second.

## Requirements

- CMake 3.20 or newer
- C++17 compiler
- Vulkan SDK / development headers and loader
- GLFW 3.3 or newer
- GLM
- `glslc` from the Vulkan SDK

## Build and run

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/VulkanCube
```

The shader sources in `vertex.vert` and `fragment.frag` are compiled to SPIR-V during the build. The template's existing `CubeMesh`, `Camera`, and `Timer` classes are used by `VulkanContext` to animate the cube.

## License

MIT License - see the upstream repository's license information.
