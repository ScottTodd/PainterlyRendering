# Original WebGL model exports

These eight OBJ files are generated from `assets/model/` for the Vulkan port.
The WebGL renderer continues to read the original JSON. The Vulkan app can
load any of these OBJ files at startup. CMake copies Sphere, Bunny, Teapot, and
Quad into the build directory for the Geometry dropdown.

From the repository root, with the existing npm dependencies available, run:

```powershell
node scripts/export-models.mjs
node scripts/export-models.mjs --check
```

The first command regenerates and validates all eight files. The second reads
the files without rewriting them. Both commands parse each source twice with
the pinned Three.js 0.66.2 JSONLoader and compare the resulting OBJ bytes.

The exporter retains the loader's object-space positions, position indices,
triangle order and winding, and first-layer per-corner UVs. It recomputes face
and vertex normals using the same calls as the WebGL sampler. Normal and UV
indices are independent. An absent UV uses the OBJ `v//vn` form, while an
authored zero UV has a texture index. Values use round-trip JavaScript number
serialization, including signed zero. OBJ files use LF line endings.

Validation parses the resulting OBJ and checks counts, ordered corner indices,
position, normal and UV values, UV presence, bounds, and each triangle's area.
It prints zero-based indices for zero-area triangles and retains these triangles
in the model. Watertower has 60 such triangles in the parsed source. The export
carries geometry and sampler attributes. Legacy material, color, and morph
metadata remain in the original assets. This check covers geometry equivalence.
