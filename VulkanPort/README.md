# VulkanPort: first triangle

A small native Vulkan application that opens a GLFW window and draws a colored triangle. The vertex data is generated in the vertex shader, so no model or buffer setup is needed yet. CMake builds the same sources on Windows and Linux.

## Requirements

- CMake 3.20 or newer
- A C++20 compiler
- Vulkan SDK / Vulkan development headers and loader
- GLFW 3.3 or newer (with its CMake package files)
- Slang SDK with `slangc` on `PATH`
- Internet access on the first CMake configure to fetch Dear ImGui v1.93.1

### Linux setup

On Ubuntu/Debian, install the compiler, Vulkan, and GLFW packages:

```sh
sudo apt install build-essential cmake ninja-build libvulkan-dev vulkan-tools libglfw3-dev
```

Slang is distributed separately. Download the Linux archive for your CPU architecture from the [Slang releases page](https://github.com/shader-slang/slang/releases) (for most PCs, choose the `linux-x86_64` archive), then extract it somewhere in your home directory:


```sh
mkdir -p "$HOME/opt/slang"
SLANG_ARCHIVE="$HOME/Downloads/slang-VERSION-linux-x86_64.tar.gz" # Replace VERSION with the downloaded release version.
tar -xzf "$SLANG_ARCHIVE" -C "$HOME/opt/slang"
find "$HOME/opt/slang" -type f -name slangc -print
```

Add the `bin` directory containing `slangc` to `PATH`. For example, if it is `$HOME/opt/slang/bin`, add this line to `~/.bashrc` and open a new terminal:

```sh
export PATH="$HOME/opt/slang/bin:$PATH"
```

Confirm it is available before building:

```sh
slangc -version
```

### Windows setup

Install the [Vulkan SDK](https://www.lunarg.com/vulkan-sdk/) and [Slang SDK](https://github.com/shader-slang/slang/releases), and make sure `slangc` is on `PATH`. One option for GLFW is vcpkg:

```powershell
vcpkg install glfw3:x64-windows
```

Pass the vcpkg toolchain file when configuring (path depends on where vcpkg was installed):

```powershell
cmake -S . -B build -A x64 -DCMAKE_TOOLCHAIN_FILE=C:/path/to/vcpkg/scripts/buildsystems/vcpkg.cmake
cmake --build build --config Release
```

## Build and run on Linux

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/VulkanPort
```

The executable compiles the Slang sources in `shaders/` to SPIR-V with `slangc` as part of the build. It needs a Vulkan-capable GPU/driver and a desktop session for the window.

## Settings panel

The Dear ImGui panel exposes the geometry, border, ambient, stroke layer, and light values stored in `Settings/ParametersController`. The current triangle demo shader does not read those settings yet, so adjusting the panel changes the settings model but not the rendered triangle.
