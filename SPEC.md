# Project Specification

**Project:** Porting a WebGL Painterly Renderer to Vulkan/C++, Verified by Image Comparison

**Team:** Yurii Kokhanchuk, Dorota Siciak

## 1. Objective

Port the existing CoffeeScript/WebGL painterly renderer to C++/Vulkan using Slang shaders. Preserve its rendering behaviour and verify the correctness of the port through reproducible image comparisons against the original implementation.

Coding agents perform most of the implementation, while the team defines specifications, reviews changes and verifies results.

The original renderer has **two explicit rendering passes**: (1) expanded geometry is rendered into a floating-point camera-space position texture used for visibility/depth checks; (2) outlines and alpha-blended brushstrokes are rendered into the final colour image. Stroke layers, lighting, orientation and curvature calculations are not additional rendering passes. See [Graphics.draw](assets/script/Graphics.coffee) and the [position-buffer shader](assets/shader/depth.fs.glsl).

## 2. Acceptance Criteria

- **AC1 – Reproducible reference:** The original WebGL renderer can be built and executed from a clean clone using documented commands.

- **AC2 – Deterministic capture:** Repeated rendering with identical scene parameters, camera pose, resolution and stroke data produces equivalent reference images within a documented tolerance.

- **AC3 – Vulkan execution:** The Vulkan renderer produces an offscreen PNG image without requiring an interactive window.

- **AC4 – Rendering equivalence:** The Vulkan output achieves SSIM ≥ 0.95 against the corresponding WebGL reference for every selected test scene.

- **AC5 – Pass-level verification:** The first pass's camera-space position texture can be exported and compared against the corresponding WebGL reference buffer. The second pass's final colour image is verified under AC4.

- **AC6 – Automated verification:** A documented command computes SSIM and PSNR, generates difference images and reports whether the acceptance threshold is met.

- **AC7 – Performance:** Frame times are recorded for both implementations under equivalent rendering conditions.

- **AC8 – Agent accountability:** Agent sessions, available cost information, human interventions and verification results are documented.

## 3. Edge Cases

| Edge case | Expected result |
| --- | --- |
| Identical input rendered twice | Equivalent reference images within the established tolerance |
| Missing reference image | Verification fails with a clear error message |
| Different image resolutions | Comparison is rejected without implicit resizing |
| Missing or corrupted scene asset | Execution fails with an informative diagnostic |
| Deliberately corrupted candidate image | Verification detects the introduced error |
| Different random seeds or stroke data | Input mismatch is identified before comparison |
| Unsupported GPU or Vulkan configuration | Renderer exits with an actionable diagnostic |

## 4. Project Slices

1. **Reference capture:** Reproducible WebGL execution, deterministic inputs and automated image export.

2. **Verification harness:** SSIM, PSNR, difference images and executable acceptance checks.

3. **Vulkan foundation:** Offscreen rendering, image export and Slang shader compilation.

4. **Pass-by-pass port:** Incrementally port the two original passes, comparing the camera-space position buffer first and the final outline/brushstroke image second.

5. **Full pipeline and evaluation:** Final image comparison, performance benchmarking and documentation of agent effectiveness.

## 5. Out of Scope

- Redesigning the original painterly rendering algorithm.
- Introducing new artistic styles or rendering features.
- Developing a new graphical user interface.
- Interactive Vulkan window and swapchain support unless time permits.
- Optimisation beyond what is necessary for functional equivalence and meaningful benchmarking.

If the full port cannot be completed, the fallback is a reproducible WebGL reference and verification harness plus a verified Vulkan implementation of the first, camera-space position pass. Explicitly document the unimplemented second-pass outline/brushstroke rendering and other remaining limitations; this partial result does not establish full rendering equivalence.
