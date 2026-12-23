# Vulkan model-loading handover

The model-loading subsystem is ready for integration with the painterly renderer. The feature branch exports eight WebGL assets, validates their geometry, loads them into indexed CPU meshes, and uploads them for Vulkan preview. The cube remains the default regression fixture. Any of the eight OBJ files can be opened with `--model`, and the Geometry dropdown switches Sphere, Bunny, Teapot, and Quad in one process. The preview renders geometry with the existing color shader. [Build and launch instructions](../VulkanPort/VULKAN_GUIDE.md)

## Architecture

- The exporter uses Three.js 0.66.2 and its legacy JSONLoader, then recomputes sampler-equivalent normals. It retains parsed position indices, triangle order and winding, coordinates, scale, and per-corner UVs. Watertower's 60 zero-area triangles remain in their original positions in the index stream. [Export and validation](../VulkanPort/models/README.md)
- TinyObjLoader v2.0.0rc13 is MIT licensed and pinned to `2945a967c5303b2c8c14174117c45f3302591150`. It parses in double precision before the conversion to float32. The CPU loader keys unified vertices by the full position, normal, and UV index tuple. This preserves seams and normal discontinuities. UV presence is separate from zero UV values. [Dependency and CPU tests](../VulkanPort/ModelLoading/README.md)
- Startup and dropdown selection share the same OBJ-to-Mesh adapter. The GPU buffer stores position, RGB, normal, and UV. Each mesh owns the vertex and index buffers, and each buffer owns its Vulkan allocation. The renderer uploads a candidate, checks a device-idle wait, then swaps mesh ownership, framing, and the active selection. Submission fences and per-image presentation semaphores continue to protect frame resources. [GPU layout and synchronization](../VulkanPort/VULKAN_GUIDE.md)

## Final regression

The review compares `feature/model-loading` at `c65a85b60838b40981778667342109ffbd2cca98` with its base `7785a201bccde5863204c48ccabf2a107d1c2aeb`. The branch was clean at the start. The model-loading commits are `19b191e`, `e63f62b`, `91d9c2f`, and `c65a85b`.

- Ran `node scripts/export-models.mjs --check` and regenerated all eight assets. All checks passed and pre/post SHA-256 hashes matched byte for byte. Original JS assets, committed OBJ contents, the WebGL algorithm, and Vulkan shaders matched their expected revisions.
- Ran `ctest --test-dir VulkanPort/build/model-loading -C Release --output-on-failure`. All 9 CPU tests passed, including index seams, missing UVs, malformed inputs, and preserved degeneracies.
- Ran `cmake --build VulkanPort/build/gpu-model-preview --config Release` on Windows x64 with MSVC 19.51 and Vulkan SDK 1.4.370. The Release build succeeded.
- Ran the desktop previews sequentially on an NVIDIA GeForce RTX 5060 Laptop GPU with `VK_LAYER_KHRONOS_validation`. The cube and all eight CLI previews produced visible geometry and exited 0. Captured logs confirmed the validation layer loaded and showed no Vulkan validation errors.
- In the cube's process, switched Sphere → Bunny → Teapot → Quad → Sphere. Rotation continued and the edited Ambient setting persisted. Renaming only the staged Teapot copy produced a missing-file diagnostic while Sphere stayed selected and visible. Restoring Teapot and retrying cleared the diagnostic. The restored copy matched the source OBJ hash.

| CLI model | Source positions | Unified vertices | Triangles | Uploaded indices | Path tested |
|---|---:|---:|---:|---:|---|
| Android | 3,312 | 3,312 | 6,464 | 19,392 | Relative from repository root |
| Bunny | 8,708 | 8,708 | 17,400 | 52,200 | Absolute from build directory |
| Lamp | 7,084 | 7,084 | 5,152 | 15,456 | Relative from repository root |
| Pool | 40,610 | 40,610 | 63,648 | 190,944 | Absolute from build directory |
| Quad | 4 | 4 | 2 | 6 | Relative from repository root |
| Sphere | 2,452 | 2,599 | 4,900 | 14,700 | Absolute from build directory |
| Teapot | 6,640 | 6,640 | 12,672 | 38,016 | Relative from repository root |
| Watertower | 3,853 | 3,853 | 2,188 | 6,564 | Absolute from build directory |

The repository-root path tests used an isolated `git archive` copy of the committed source. The build-directory tests also exercised the dropdown's configured asset path independently of the current directory. A missing CLI model returned exit 1 with a path-specific diagnostic.

The isolated source copy produced the same eight OBJ hashes, built the full Release application in a new build directory, and passed all nine CPU tests. It used the existing npm installation through `NODE_PATH` and the documented CMake overrides for local TinyObjLoader, GLM and ImGui sources, plus the existing GLFW package. No new dependency installation or online dependency-fetch build was run. The first parallel MSBuild attempt stalled and was interrupted. The serial retry completed. Existing build directories and dependency caches were retained. [Offline reproduction commands](../VulkanPort/VULKAN_GUIDE.md#offline-build)

## Integration and limitations

- Merge against the application entry point at `VulkanPort/CMakeLists.txt`. Coordinate overlapping changes in `VulkanContext`, `VulkanPipeline`, `Mesh`, and `VulkanSync` with anyone editing render passes or the frame loop. Keep the per-image synchronization rules when adding new passes. CMake configures absolute paths for staged OBJ assets and shaders, so relocating a build requires a new configure. The older nested VkTemplate project is outside the verified build path.
- The preview uses a constant vertex color. Normals and UVs are uploaded and currently unused by the shaders. When a painterly pass consumes them, enable the matching input locations and retain missing-UV behavior. Preserve source topology and triangle order wherever the port relies on WebGL's area-based sampling. A split GPU vertex at a seam should not change how smooth normals are derived or how strokes are assigned in the original algorithm.
- Bounce is disabled pending a simulation implementation. There is no depth buffer. Overlapping front-facing surfaces can overwrite nearer surfaces, and the quad disappears while back-facing. The preview uses a fixed camera and automatic rotation.
- Concurrent-process access violations seen in Milestone 3 remain unresolved. The final regression used one process at a time. GPU allocation failure was not injected and no dedicated leak profiling was performed. Validation results apply to the exercised paths.
- The overall renderer still needs the camera-space position pass, the outline and stroke pass, offscreen PNG output, and verification against deterministic WebGL captures. Full painterly equivalence, pass-level verification, and the SSIM ≥ 0.95 acceptance criterion have not been established. [Project acceptance criteria](../SPEC.md)

## Files and proposed pull request

New branch files include `scripts/export-models.mjs`, the eight OBJ files and export docs under `VulkanPort/models/`, the CPU loader and tests under `VulkanPort/ModelLoading/`, and `External/VkTemplate/ObjPreview.cpp/.hpp`. Existing code changes are in the Vulkan CMake entry point, `main.cpp`, `Mesh`, `VulkanBuffer`, `VulkanContext`, `VulkanPipeline`, and `VulkanSync`. The final handover updates the setup guides and removes the generated root `imgui.ini` from the working tree while ignoring future copies.

**Suggested title**

Add deterministic OBJ export and Vulkan model previews

**Suggested description**

Exports eight original WebGL models to verified OBJ files and adds a pinned TinyObjLoader CPU path, indexed Vulkan uploads, startup OBJ selection, and synchronized ImGui switching for Sphere, Bunny, Teapot, and Quad. Includes CPU regression tests and Windows build and validation instructions. The cube and all eight CLI previews rendered sequentially with Vulkan validation enabled, and runtime switching recovered from a missing staged model. Painterly passes and image-equivalence acceptance remain follow-on work.

**Session record**

Codex session `01a2a496-ba4f-77f3-8bff-cd0d44bdabcc`. The configured agent is Codex, based on GPT-6. Exact model version, token usage, and cost are unavailable. The user approved each milestone and independently verified geometry, CPU tests, GPU previews, and runtime switching before final review. No commit, push, merge, or pull request was made for this handover.
