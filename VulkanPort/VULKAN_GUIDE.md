# Vulkan setup and rendering guide

The Vulkan application opens a 1280×720 GLFW window with an ImGui settings panel. It previews a rotating colored cube by default or loads a triangle OBJ at startup. The Geometry dropdown can switch the running preview to sphere, bunny, teapot, or quad. The Vulkan classes are in `External/VkTemplate` and the settings model is in `Settings`.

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

CMake requires Vulkan, GLFW, and `glslc` from the Vulkan SDK. It uses installed GLM when available and fetches GLM 1.0.3 otherwise. It fetches Dear ImGui v1.93.1 and builds its GLFW and Vulkan backends. The OBJ loader uses the pinned [TinyObjLoader dependency](ModelLoading/README.md).

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/VulkanPort
```

The first configure needs network access for dependencies without an installed package or a local source override.

## Windows startup previews

From the repository root, with the Vulkan SDK, Visual Studio C++ tools, and GLFW available, configure and build in Release. This example uses the repository-local GLFW install documented in the root [README](../README.md).

```powershell
cmake -S VulkanPort -B VulkanPort/build/gpu-model-preview -A x64 "-DCMAKE_PREFIX_PATH=$PWD/VulkanPort/build/deps/glfw-install"
cmake --build VulkanPort/build/gpu-model-preview --config Release
ctest --test-dir VulkanPort/build/gpu-model-preview -C Release --output-on-failure
```

If configuring offline, append `-DFETCHCONTENT_SOURCE_DIR_TINYOBJLOADER:PATH=<path>`, `-DFETCHCONTENT_SOURCE_DIR_GLM:PATH=<path>`, and `-DFETCHCONTENT_SOURCE_DIR_IMGUI:PATH=<path>` for the dependencies provided from local source. Use the versions pinned in CMake. The [CPU loader guide](ModelLoading/README.md) shows how to verify the TinyObjLoader checkout.

Close each window before launching the next preview. To enable the SDK validation layer for these launches, first confirm that `vulkaninfo --summary` lists `VK_LAYER_KHRONOS_validation`.

```powershell
$env:VK_INSTANCE_LAYERS = 'VK_LAYER_KHRONOS_validation'
$preview = '.\VulkanPort\build\gpu-model-preview\Release\VulkanPort.exe'
& $preview
& $preview --model '.\VulkanPort\models\sphere.obj'
& $preview --model '.\VulkanPort\models\bunny.obj'
& $preview --model '.\VulkanPort\models\android.obj'
Remove-Item Env:VK_INSTANCE_LAYERS
```

`--model` takes an OBJ path relative to the launch directory or an absolute path. OBJ startup logs report source positions, unified vertices, triangles, indices, and uploaded counts. Android should report UVs absent. The preview uses a constant vertex color and a bounds-based model matrix to fit the object while preserving its uploaded coordinates. The OBJ preview camera is offset horizontally to leave room for the settings panel.

## Verify runtime switching on Windows

Launch one copy of the Release executable. Use the **Geometry** dropdown to select sphere, bunny, teapot, quad, then sphere again. Keep the same window open throughout. Check that the selected name and silhouette update together and that the rotation continues. Set Border or Ambient to a different value and confirm the setting survives a model switch. Those settings remain editable during the preview. Bounce is visible and disabled because it requires simulation. Launch with no arguments to start at the cube, or with any of the eight OBJ paths to start at that asset. The initial dropdown readout is `Cube` or `Startup OBJ` until a bundled choice succeeds.

CMake stages the four dropdown assets in the build directory's `models` folder. For a recoverable failure test, temporarily rename a **staged copy**. With the validation layer enabled as shown above, run these commands from the repository root:

```powershell
$build = (Resolve-Path .\VulkanPort\build\gpu-model-preview).Path
$staged = Join-Path $build 'models\teapot.obj'
$backup = "$staged.disabled"
if (!(Test-Path -LiteralPath $staged) -or (Test-Path -LiteralPath $backup)) {
    throw 'Expected a staged teapot and no existing backup'
}
Move-Item -LiteralPath $staged -Destination $backup
try {
    & (Join-Path $build 'Release\VulkanPort.exe')
} finally {
    Move-Item -LiteralPath $backup -Destination $staged
}
```

In that window, select bunny, then teapot. The panel should show the missing-file diagnostic while bunny stays selected and visible. Select another valid model to clear the error. Close the window to restore the staged copy. The source OBJ files are outside this procedure.

The renderer handles a selection between the UI frame and the next graphics submission. It loads and uploads a candidate with the same code used at startup, then checks `vkDeviceWaitIdle` before retiring the previous mesh. The next command buffer recording binds the new buffers. A load or upload failure leaves the active mesh and selected name in place. Switching can briefly stall while files load and graphics work finishes. The preview has a fixed camera and automatic rotation.

## Startup sequence

`VulkanContext::init()` creates objects in dependency order:

1. **Window and surface.** `VulkanWindow` starts GLFW and creates the 1280×720 window. `VulkanInstance` creates a `VkInstance`; GLFW then creates a `VkSurfaceKHR` for that window.
2. **Device and queues.** `VulkanDevice` selects a physical GPU that supports graphics and presentation, creates a logical device, and obtains graphics and present queues. By default it prefers a suitable NVIDIA GPU, falling back to the first suitable GPU if NVIDIA is unavailable. `VulkanContext` can optionally receive an exact preferred device name as its fourth constructor argument; if that name is missing or unsuitable, startup reports an error instead of silently choosing another GPU.
3. **Swapchain.** `VulkanSwapchain` chooses a supported surface format and present mode, creates swapchain images, and makes an image view for each image. These images are the rotating set of render targets shown by the window.
4. **Render pass and framebuffers.** The render pass describes the color attachment and its clear/present layouts. A framebuffer binds each swapchain image view to that render pass.
5. **Graphics pipeline.** `VulkanPipeline` loads `vert.spv` and `frag.spv`, creates shader modules, defines vertex input and rasterization state, and creates the pipeline layout and graphics pipeline.
6. **Uniform buffers and descriptors.** Two uniform buffers are allocated, one for each frame in flight. Descriptor sets connect each buffer to the vertex shader's uniform block at set 0, binding 0.
7. **Commands, synchronization, and UI.** `VulkanCommand` allocates one command buffer per swapchain image. `VulkanSync` creates per-frame semaphores and fences. ImGui is initialized with the same device, graphics queue, and render pass.
8. **Scene state.** The camera and timer are created before entering the frame loop. Mesh upload happens after logical device creation, using either the cube or the selected OBJ's CPU vertices and indices.

The creation order matters because Vulkan objects refer to objects created earlier. Cleanup follows the reverse dependency order after waiting for the device to finish its work.

## What the graphics pipeline does

The pipeline is the fixed configuration Vulkan uses when drawing. Here it contains:

- **Vertex input:** each `Vertex` holds a 3D position, RGB color, normal, and UV. Offsets and stride come from `offsetof` and `sizeof`. With the default GLM build, the layout is 44 bytes. The preview pipeline binds locations 0 and 1, which are the inputs consumed by the existing shader.
- **Input assembly:** indices are interpreted as independent triangles.
- **Viewport and scissor:** map clip-space output to the swapchain extent and limit drawing to the window.
- **Rasterization:** fills triangles and culls back-facing ones. `CubeMesh` uses counter-clockwise face indices. `Camera::getProjectionMatrix()` flips projection Y for Vulkan, and the pipeline uses `VK_FRONT_FACE_COUNTER_CLOCKWISE` to match the resulting framebuffer winding.
- **Multisampling and color blending:** currently one sample and opaque output.
- **Pipeline layout:** describes the descriptor set layout used for the MVP uniform buffer.

The vertex shader applies the model, view, and projection transforms:

```text
clip position = projection × view × model × vertex position
```

`model` rotates the geometry around the Y axis and includes the OBJ preview framing transform when applicable. `view` comes from the camera. `projection` is a perspective projection. The vertex shader passes the vertex color to the fragment shader, which writes it to the color attachment.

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

The command buffer and render-finished semaphore are selected by acquired swapchain image. Before re-recording a command buffer, the CPU waits for the fence associated with its last submission. Uniform buffers, acquire semaphores, and submission fences are selected by frame slot.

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

- The render pass has no depth attachment or depth test. Overlapping front-facing triangles can draw over nearer surfaces in submission order, especially on concave models. Single-sided models such as the quad can disappear during the back-facing part of a rotation. The constant preview color shows silhouettes with limited interior shape detail.
- The window can be resized, but the swapchain, framebuffers, and pipeline are not recreated after a resize or out-of-date swapchain.
- Vulkan validation is opt-in. The Windows preview commands show how to enable the installed `VK_LAYER_KHRONOS_validation` for the launch.
- ImGui's settings panel is fixed at 500×680 pixels and placed near the upper-left corner.
