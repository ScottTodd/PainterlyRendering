# CPU model loading

The loader uses [TinyObjLoader v2.0.0rc13](https://github.com/tinyobjloader/tinyobjloader/tree/2945a967c5303b2c8c14174117c45f3302591150), pinned in CMake to commit `2945a967c5303b2c8c14174117c45f3302591150`. The upstream source is [MIT licensed](https://github.com/tinyobjloader/tinyobjloader/blob/2945a967c5303b2c8c14174117c45f3302591150/LICENSE). CMake FetchContent builds its double-precision library target. The public CPU model uses float32 attributes and uint32 indices without including TinyObjLoader or Vulkan headers.

## Windows build and test

Run from the repository root with Git, CMake 3.20 or newer, and Visual Studio C++ desktop build tools. CPU-only configuration needs no Vulkan SDK, GLFW, GPU, or shader compiler.

```powershell
node scripts/export-models.mjs --check
cmake -S VulkanPort -B VulkanPort/build/model-loading -A x64 -DPAINTERLY_CPU_ONLY=ON -DBUILD_TESTING=ON
cmake --build VulkanPort/build/model-loading --config Release
ctest --test-dir VulkanPort/build/model-loading -C Release --verbose
```

For an offline configuration, use a local checkout of the pinned source. Prepare the checkout on a machine that can reach GitHub, then copy it to the offline machine if needed.

```powershell
git clone --branch v2.0.0rc13 --depth 1 https://github.com/tinyobjloader/tinyobjloader.git VulkanPort/build/deps/tinyobjloader-src
$tinyobjSource = (Resolve-Path VulkanPort/build/deps/tinyobjloader-src).Path
if ((git -C $tinyobjSource rev-parse HEAD) -ne '2945a967c5303b2c8c14174117c45f3302591150') {
    throw 'TinyObjLoader checkout does not match the pinned commit'
}
cmake -S VulkanPort -B VulkanPort/build/model-loading -A x64 -DPAINTERLY_CPU_ONLY=ON -DBUILD_TESTING=ON "-DFETCHCONTENT_SOURCE_DIR_TINYOBJLOADER:PATH=$tinyobjSource"
cmake --build VulkanPort/build/model-loading --config Release
ctest --test-dir VulkanPort/build/model-loading -C Release --verbose
```

## Input and output

`painterly::loadObjModel(path)` loads the triangle geometry used by this project. It expects three components for positions and normals, two for texture coordinates, normals on every corner, and UVs on either every corner or none. It preserves face order across shape boundaries and retains zero-area triangles. It combines corners only when all three source indices match. `sourcePositionCount` includes unused source positions. The unified vertex array contains only positions referenced by faces, with additional vertices at UV seams and normal discontinuities. `hasUVs` distinguishes a mesh with absent UVs from one with authored zero UVs.

The module validates geometry tokens before parsing because upstream can silently default malformed numbers or drop short faces. Triangulation is disabled and the preview uses only the OBJ geometry records. CTest compares ordered corners against an independent reader for the generated OBJ subset using float32 rounding tolerances. It also checks malformed files, missing files, seams, absent UVs, and the original Watertower degeneracies. The Vulkan app uses this same loader for command-line previews and dropdown selections. [GPU integration and runtime verification](../VULKAN_GUIDE.md)
