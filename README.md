# Repository link and commit hash
Repository link: https://github.com/ds24p/PainterlyRendering
Commit hash: [ebeb4e0]

# Object-Space Painterly Rendering

The original CoffeeScript/WebGL renderer runs alongside an initial C++20/Vulkan
foundation. Vulkan currently renders a coloured triangle, not the painterly scene.

See [SPEC.md](SPEC.md) for project acceptance criteria, [M1.md](M1.md) for the
milestone summary, [agent setup](docs/agent-setup.md) for security and evidence,
and [WebGL reference documentation](docs/webgl-reference.md) for capture and metrics.

## From clean clone to first agent run

Run these commands from the repository root in PowerShell. Agents must obtain
approval before installing dependencies or downloading executable code.

### 1. Prerequisites and checkout

Install Git and Node.js/npm. The legacy WebGL build was tested with Node 26.13.1
and npm 11.20.0; its old engine declaration produces compatibility warnings.

```powershell
git clone https://github.com/ds24p/PainterlyRendering.git
cd PainterlyRendering
```

For Vulkan on Windows, install Visual Studio C++ desktop build tools, CMake 3.20+,
the [Vulkan SDK](https://vulkan.lunarg.com/sdk/home), and a Vulkan-capable GPU/driver.
The tested SDK 1.4.370.0 includes Slang. Open a new terminal and check
`slangc -version`; otherwise install [Slang](https://github.com/shader-slang/slang/releases)
and add its executable directory to PATH.

### 2. Build and run WebGL

```powershell
npm ci
npm run build
npm start
```

Open [localhost:3000](http://localhost:3000) and check the scene and controls.
`npm start` builds assets, starts the server and watches for changes; Ctrl+C stops it.
Do not expose this development server to untrusted networks. Optional legacy
documentation generation is excluded from startup because of an incompatible dependency.

### 3. Build and run Vulkan

GLFW must provide CMake package files. If it is not already installed, this
source-build route installs it inside the ignored build directory:

```powershell
git clone --branch 3.5.1 --depth 1 https://github.com/glfw/glfw.git VulkanPort/build/deps/glfw-src
cmake -S VulkanPort/build/deps/glfw-src -B VulkanPort/build/deps/glfw-build -A x64 -DGLFW_BUILD_DOCS=OFF -DGLFW_BUILD_TESTS=OFF -DGLFW_BUILD_EXAMPLES=OFF -DCMAKE_INSTALL_PREFIX:PATH="$PWD/VulkanPort/build/deps/glfw-install"
cmake --build VulkanPort/build/deps/glfw-build --config Release --target install
cmake -S VulkanPort -B VulkanPort/build -A x64 -DCMAKE_PREFIX_PATH:PATH="$PWD/VulkanPort/build/deps/glfw-install"
cmake --build VulkanPort/build --config Release
& ./VulkanPort/build/Release/VulkanPort.exe
```

Set `$env:VULKAN_SDK` to the SDK installation if discovery fails. If necessary,
add `-DSLANGC_EXECUTABLE:FILEPATH=<full-path-to-slangc.exe>` to the Vulkan configure
command. Expect a coloured triangle in a native window. Offscreen PNG rendering
and WebGL–Vulkan equivalence remain unimplemented.
See [VulkanPort/README.md](VulkanPort/README.md) for Linux instructions.

### 4. Review the hook and start Codex

Use an installed Codex CLI. If missing, an approved installation of the tested
npm client is `npm install --global @openai/codex@0.172.0`.
Run `codex --version` and `codex login`; complete authentication yourself.

Review [AGENTS.md](AGENTS.md), [.codex/config.toml](.codex/config.toml),
[.codex/hooks.json](.codex/hooks.json) and the
[hook script](scripts/agent-session-start.mjs) before trusting them.
Start `codex` from the repository root and review the new checkout's workspace-trust
prompt. Project settings require workspace trust. Use `/hooks` to review and trust
the project hook; this persists local user trust. Do not bypass review.

If global settings must remain unchanged, use the reviewed, per-process hook
activation procedure in [agent setup](docs/agent-setup.md#reproducing-agent-verification).
That document also covers effective settings, network probes and private transcripts.
No MCP server is required, but existing user MCP settings remain inherited.

### 5. Run basic reference verification

After building assets, use installed Chrome/Edge, or set `BROWSER_PATH` to its
executable:

```powershell
npm run reference:check
```

The runner manages its own loopback server and fresh browser processes; no separate
`npm start` or browser download is needed. It replays the saved 1000x500 sphere
reference, compares images and exercises negative checks. Results go to ignored
`artifacts/reference/`; verification does not overwrite `references/sphere-v1/`.

See [WebGL reference documentation](docs/webgl-reference.md) for the recorded 11/11
PASS result, capture, benchmarking, metrics and limitations. A new clean-clone
installation and Linux execution have not been independently verified.
