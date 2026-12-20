# M1 WebGL reference thin slice

## Run from the repository root

Prerequisites: the existing project dependencies plus the three approved dev
packages, and installed Chrome or Edge. On a clean clone use `npm ci`; no browser
download is needed. `BROWSER_PATH` can select an installed Chrome/Edge executable.
Browser runs use a fresh process/profile, DPR 1 and Chromium's sandbox enabled.
The runner starts/stops its own loopback-only server; `npm start` is not required.
Network requests outside that origin are blocked in the test browser.

```powershell
npm run build
npm run reference:check
npm run reference:verify
npm run reference:benchmark
npm run reference:interactive
```

`reference:check` includes another fresh-browser replay and all negative checks.
Default candidate directories under `artifacts/reference/` have unique names and
are ignored by Git. Supply explicit paths only when they are new:

```powershell
npm run reference:verify -- references/sphere-v1 artifacts/reference/my-new-run
npm run image:compare -- references/sphere-v1/reference.png artifacts/reference/my-new-run/candidate.png artifacts/reference/my-comparison --exact
```

To intentionally create a DIFFERENT reference realization, use a new directory:

```powershell
npm run reference:create -- references/sphere-v2
```

Creation refuses an existing destination. Verification never invokes creation or
changes reference files. `image:compare` alone compares images; the integrated
verification additionally checks dataset and asset identity before capture.

Exit codes: comparison/capture `0` success, `1` valid comparison below acceptance,
`2` input/capture error. The acceptance suite exits `0` only when positive checks
pass AND every expected negative case fails correctly; unexpected failures exit `1`.

## Scene, data and readiness

`?reference=1` selects `ReferenceScene.coffee`; ordinary startup still constructs
`ParametersGame`. Reference mode constructs no Game loop, physics, UI controllers
or trackball controls. It renders only on explicit request. Graphics.draw and all
four original GLSL shaders are unchanged.

The fixed scene uses the sphere at identity transform, camera `(0,0,2)` looking
at the origin with up `(0,1,0)`, FOV 75, near .1/far 1000, 1000x500 pixels and DPR 1.
It uses the original six dim fill lights and three fixed white key lights from
the default UI directions, ambient 0, border .1 and depth-proxy expansion .1.
One layer has 500 strokes, stroke1, no object texture, size .3 (uniform 150 pixels),
curvature 1, rotation enabled, depth epsilon .6, specular intensity 2/power 4,
minimum/fade-in 0. HSL `(0,.5,.25)` initializes colours; resulting RGB values are
saved, not recomputed on import. The actual complete preset is in strokes.json.

The readiness promise waits for resource loads, canvas/depth-target initialization
and layer uniforms. A draw compiles/uploads resources; dimensions, stroke count,
size, sampler count, GL errors and capture content are checked. Console/page/local
asset errors fail the run; asynchronous readiness has a 30-second timeout.

Dataset format `painterly-strokes`, version 1: object-space ordered positions,
normals, UVs and RGB colours, UV availability, stroke/layer settings, texture names,
scene parameters and asset checksums. Only this one-layer preset is supported in
M1. Import reconstructs existing Three.js inputs directly, preserving numbers and
order; it does not call the random sampler. Export/import arrays are deep-compared.
Orientation, curvature, lighting and visibility still use the original shaders.

The manifest records reference/dataset checksums, asset hashes, source revision,
renderer source hashes, browser/GPU conditions and capture checks. HEAD alone is
not sufficient provenance: this task has uncommitted changes. References are
protected by command contracts and exclusive writes, not OS-level immutable ACLs.

## Image contract and actual acceptance results

Raw RGBA PNGs are retained. Pixel replay compares decoded RGBA exactly (zero
tolerance), not PNG compression bytes. SSIM/PSNR and difference PNG use RGB over
opaque white: round `(channel*alpha + 255*(255-alpha))/255` on encoded 8-bit values.
No colour-profile correction or image resizing is performed. SSIM uses ssim.js
5.0.1, Gaussian 11x11 window (library sigma 1.5), K1 .01, K2 .03, 8-bit range,
MATLAB RGB-to-luminance conversion and **no downsampling**. PSNR uses RGB MSE and
peak 255. Zero MSE is JSON `psnrDb: null, psnrInfinite: true`, not an invalid number.
Difference PNG is unamplified absolute RGB error, with opaque alpha.

Executed on 20 December 2026:

| Check | Observed result |
| --- | --- |
| Reference creation | 500 strokes; 161,731 non-white pixels; 6,266 distinct visible RGB colours |
| Fresh-process replay | **PASS**, SSIM 1, PSNR infinite, 0 differing RGBA pixels, 0 sampler calls |
| Inverted candidate, SSIM gate alone | **FAIL as expected**, SSIM **0.1420970870** < .95, comparator exit 1; exact-pixel gate disabled for this negative test |
| Resolution mismatch, missing reference/candidate, malformed PNG | Each rejected with exit 2 |
| Changed stroke data | Rejected by dataset identity check |
| Reference-output/recreation protection | Both rejected; all three reference checksums unchanged |
| Known synthetic images | Identical-image SSIM 1/MSE 0; black-vs-white MSE 65025/PSNR 0 dB/SSIM approximately .00009999 |
| Final acceptance suite | **11 checks PASS**, suite exit 0 |
| Interactive smoke | Default entry has no reference API; camera drag changes image; pause/play works; capture is nonblank |
| Visual inspection | Original baseline, reference, fresh replay and dragged interactive sphere inspected; all contain shaded brushstroke spheres |
| Lint/build | 35 CoffeeScript files lint-free; development bundle built successfully |

Evidence: `references/sphere-v1/{strokes.json,reference.png,manifest.json}`;
`artifacts/reference/final-acceptance/checks.json`, its `fresh-replay/metrics.json`,
`corruption/metrics.json` and both difference images; `artifacts/reference/benchmark/capture.json`;
`artifacts/reference/interactive-smoke/smoke.json`. Visual white-background previews
are under `artifacts/reference/visual/`. Successful replay occurred in multiple
separate Chrome processes on this machine; this is not cross-GPU verification.

## Original baseline BEFORE renderer changes

Reproducible procedure: build the unmodified application, then run:

```powershell
node scripts/reference/capture.mjs baseline .m1-private/reference/NEW-original-baseline-run
```

To reproduce the original revision exactly, use the saved pre-implementation
source/hash record rather than replacing the current working tree. This command
now measures the ordinary interactive branch; the historical untouched measurement
was completed before any renderer source edit.

Historical source HEAD: `855b9e0037e2f62222bbecb46bebbfbf3b3c4f0a`.
Renderer sources matched the pre-implementation hashes; existing Express/package
fixes were already present. Evidence is under
`.m1-private/reference/original-baseline-corrected/`, with provenance and raw samples.

Conditions for both runs: Windows, Chrome **158.0.8127.108**, headless, fresh
profile, hardware **ANGLE/Intel Graphics/D3D11**, 1000x500, DPR 1, 60 warm-up draws
and 120 measured draws (119 frame intervals). Original scene uses interactive
defaults and an unfrozen random realization; reference uses the exported realization.
CPU times use performance.now; background OS/application load was not controlled.

| Measurement | Original interactive baseline | Fixed imported reference |
| --- | --- | --- |
| Frame interval median / p95 | **8.30 / 8.50 ms** | **8.30 / 8.50 ms** |
| CPU median / p95 | **0.60 / 1.10 ms**, whole game-loop callback | **0.40 / 0.70 ms**, Graphics.draw submission only |
| GPU execution time | Not measured | Not measured |

These CPU columns measure different scopes; **do not claim a speedup**. Frame
intervals are browser/vsync pacing, not GPU render latency. GPU timer-query support
was available but not instrumented. No gl.finish timing or GPU execution claim is
made. Timing excludes PNG encoding/loading, and each result is one short run.

The first baseline attempt incorrectly included Playwright's own RAF polling,
producing zero intervals. It is retained as invalid evidence at
`.m1-private/reference/original-baseline/`. The corrected runner identifies only
Game.gameLoop callbacks and stores their source text; corrected measurement
preceded renderer edits. No acceptance criterion was relaxed.

## Versions, interventions and verification limit

Installed ONLY the three explicitly approved dev packages:
**playwright-core 1.66.1, pngjs 7.0.0, ssim.js 5.0.1**; Node 26.13.1/npm 11.20.0.
Existing legacy dependency warnings remain; no audit-fix or unrelated upgrades ran.
No browser download, Vulkan/shader/config edit, commit or push occurred.

Human interventions: approval of architecture/packages and explicit host permissions
to launch Chrome and bind the local test server. Chromium sandboxing stayed enabled;
no sandbox-bypass flags were added. Agent corrected its timing instrumentation and
one overlong comment caught by lint; neither correction changed shader mathematics.
Raw parent-session snapshots are preserved privately with
`node scripts/export-checkpoint.mjs 01a26739-9232-7d30-88ec-67284deb6a71`.

Highest supported verification level: **local end-to-end artifact verification**,
including fresh-process exact replay, metric calibration, negative tests and visual
inspection. This supports the first reference/verification slice of SPEC. It does
not establish Vulkan equivalence, offscreen Vulkan output, intermediate-pass
comparison, GPU performance, clean-clone installation or cross-machine determinism.
