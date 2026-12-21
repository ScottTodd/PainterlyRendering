# Vulkan setup and rendering guide

This guide describes the current `VulkanPort` implementation: a 1280×720 GLFW window, a rotating colored cube, and an ImGui settings panel. The Vulkan classes are in `External/VkTemplate`; the settings model is in `Settings`.

## Project layout

- `main.cpp` creates `VulkanContext` and starts its loop.
- `External/VkTemplate/VulkanContext.*` owns initialization, the frame loop, and Vulkan object lifetime.
- `External/VkTemplate/VulkanInstance.*`, `VulkanDevice.*`, and `VulkanWindow.*` create the Vulkan instance, GPU device, and GLFW window/surface.
- `External/VkTemplate/VulkanSwapChain.*`, `VulkanFrameBuffer.*`, and `VulkanRenderPass.*` manage the images that are drawn to and presented.
- `External/VkTemplate/VulkanPipeline.*` builds the graphics pipeline from the compiled shaders.
- `External/VkTemplate/VulkanCommand.*` records the cube and ImGui draw commands.
- `External/VkTemplate/CubeMesh.*` and `Mesh.*` provide the cube's vertices, indices, and GPU buffers.
- `External/VkTemplate/Camera.*` and `Timer.*` provide the view/projection matrices and animation time.
- `Settings/ParametersController.*` stores the painterly settings edited by the ImGui panel.
- `vertex.vert` and `fragment.frag` are GLSL shader sources. CMake compiles them to SPIR-V in the build directory.

## Build dependencies

CMake requires Vulkan, GLFW, and `glslc` from the Vulkan SDK. It uses installed GLM when available; otherwise it fetches GLM 1.0.3. It fetches Dear ImGui v1.93.1 and builds its GLFW and Vulkan backends.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/VulkanPort
```

The first configure needs network access if GLM is not installed or if the ImGui source has not already been fetched.

## Startup sequence

`VulkanContext::init()` creates objects in dependency order:

1. **Window and surface.** `VulkanWindow` starts GLFW and creates the 1280×720 window. `VulkanInstance` creates a `VkInstance`; GLFW then creates a `VkSurfaceKHR` for that window.
2. **Device and queues.** `VulkanDevice` selects a physical GPU that supports graphics and presentation, creates a logical device, and obtains graphics and present queues. By default it prefers a suitable NVIDIA GPU, falling back to the first suitable GPU if NVIDIA is unavailable. `VulkanContext` can optionally receive an exact preferred device name as its fourth constructor argument; if that name is missing or unsuitable, startup reports an error instead of silently choosing another GPU.
3. **Swapchain.** `VulkanSwapchain` chooses a supported surface format and present mode, creates swapchain images, and makes an image view for each image. These images are the rotating set of render targets shown by the window.
4. **Render pass and framebuffers.** The render pass describes the color attachment and its clear/present layouts. A framebuffer binds each swapchain image view to that render pass.
5. **Graphics pipeline.** `VulkanPipeline` loads `vert.spv` and `frag.spv`, creates shader modules, defines vertex input and rasterization state, and creates the pipeline layout and graphics pipeline.
6. **Uniform buffers and descriptors.** Two uniform buffers are allocated, one for each frame in flight. Descriptor sets connect each buffer to the vertex shader's uniform block at set 0, binding 0.
7. **Commands, synchronization, and UI.** `VulkanCommand` allocates one command buffer per swapchain image. `VulkanSync` creates per-frame semaphores and fences. ImGui is initialized with the same device, graphics queue, and render pass.
8. **Scene state.** The camera, timer, and `CubeMesh` are created. The mesh uploads its vertex and index data to Vulkan buffers.

The creation order matters because Vulkan objects refer to objects created earlier. Cleanup follows the reverse dependency order after waiting for the device to finish its work.

## What the graphics pipeline does

The pipeline is the fixed configuration Vulkan uses when drawing. Here it contains:

- **Vertex input:** each `Vertex` has a 3D position and RGB color. `Mesh` describes their formats and offsets to the pipeline.
- **Input assembly:** indices are interpreted as independent triangles.
- **Viewport and scissor:** map clip-space output to the swapchain extent and limit drawing to the window.
- **Rasterization:** fills triangles and culls back-facing ones. `CubeMesh` uses counter-clockwise face indices. `Camera::getProjectionMatrix()` flips projection Y for Vulkan, and the pipeline uses `VK_FRONT_FACE_COUNTER_CLOCKWISE` to match the resulting framebuffer winding.
- **Multisampling and color blending:** currently one sample and opaque output.
- **Pipeline layout:** describes the descriptor set layout used for the MVP uniform buffer.

The vertex shader applies the model, view, and projection transforms:

```text
clip position = projection × view × model × vertex position
```

`model` rotates the cube around the Y axis. `view` comes from the camera. `projection` is a perspective projection. The vertex shader passes the vertex color to the fragment shader, which writes it to the color attachment.

## One frame

```mermaid
sequenceDiagram
    participant App as VulkanContext
    participant Sync as VulkanSync
    participant GPU as Graphics queue
    participant Swap as Swapchain
    participant UI as ImGui

    App->>UI: Start UI frame and build settings panel
    App->>Sync: Wait for current frame fence
    App->>Swap: Acquire available image
    App->>App: Update MVP uniform buffer
    App->>App: Record cube draw and ImGui draw data
    App->>GPU: Submit command buffer, waiting on image-available semaphore
    GPU->>Swap: Render into acquired image
    GPU-->>Sync: Signal render-finished semaphore and frame fence
    App->>Swap: Present image, waiting on render-finished semaphore
```

The loop uses two frames in flight so CPU work for a later frame can overlap GPU work for an earlier one. The fence prevents the CPU from reusing per-frame resources before that frame finishes. The image-available semaphore prevents rendering before the swapchain image is ready; the render-finished semaphore prevents presentation before drawing is complete.

The command buffer is selected by acquired swapchain image, while the uniform buffer and synchronization objects are selected by current frame. These indices serve different purposes.

## Main Vulkan concepts in this project

| Concept | Role here |
| --- | --- |
| Instance | Application-level Vulkan connection and extension setup. |
| Physical device | The selected GPU and its supported features/queues. |
| Logical device | The application's handle for creating resources and submitting work to that GPU. |
| Surface | The platform window target supplied by GLFW. |
| Swapchain | Presentable images exchanged with the window system. |
| Image view | A typed view of an image used as a render attachment. |
| Render pass | Declares attachment use and layout transitions for a draw pass. |
| Framebuffer | Connects concrete image views to a render pass. |
| Shader module | SPIR-V code loaded from the generated `.spv` files. |
| Graphics pipeline | Shader stages plus vertex, raster, and output state. |
| Uniform buffer | Per-frame CPU-written matrices read by the vertex shader. |
| Descriptor set | Binds a uniform buffer to the shader binding declared in GLSL. |
| Command buffer | Recorded GPU work: begin render pass, bind pipeline/descriptors/mesh, draw, and render ImGui. |
| Queue | Ordered execution stream for graphics work or presentation. |
| Semaphore | Synchronizes GPU queue operations and image presentation. |
| Fence | Lets the CPU wait for submitted GPU work to finish. |

For example, the optional preference can be supplied when constructing the context:

```cpp
VulkanContext app(1280, 720, "Rotating Vulkan Cube", "NVIDIA GeForce RTX 4070");
```

The name must match the Vulkan physical-device name reported by the driver. Leave out the fourth argument to prefer NVIDIA, with automatic fallback to another suitable GPU.

## Settings and rendering responsibilities

The ImGui panel currently edits `Settings/ParametersController`, but the cube shaders only read the MVP matrices and vertex colors. The painterly controls therefore change settings data without changing the cube's appearance.

At present, `VulkanContext` owns the settings instance and calls the ImGui panel code. This is a convenient demo arrangement, not a requirement of Vulkan. A cleaner application design would put the settings model and panel in the app/UI layer, then pass only render-relevant values to the renderer. The renderer can accept generic ImGui draw data without knowing which settings produced it.

## Current limits

- The render pass has no depth attachment or depth test. Back-face culling works for the convex cube, but more complex or intersecting geometry needs depth buffering.
- The window can be resized, but the swapchain, framebuffers, and pipeline are not recreated after a resize or out-of-date swapchain.
- Vulkan validation is disabled because the validation layer is not guaranteed to be installed. Enabling it requires `VK_LAYER_KHRONOS_validation` on the system.
- ImGui's settings panel is fixed at 500×680 pixels and placed near the upper-left corner.
