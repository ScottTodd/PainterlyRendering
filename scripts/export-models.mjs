import assert from 'node:assert/strict';
import { mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { createRequire } from 'node:module';

const require = createRequire(import.meta.url);
const THREE = require('three');
assert.equal(require('three/package.json').version, '0.66.2');

const models = ['android', 'bunny', 'lamp', 'pool', 'quad', 'sphere', 'teapot', 'watertower'];
const destination = new URL('../VulkanPort/models/', import.meta.url);

function loadGeometry(name) {
    const source = new URL(`../assets/model/${name}.js`, import.meta.url);
    const { geometry } = new THREE.JSONLoader().parse(JSON.parse(readFileSync(source, 'utf8')));
    // Match meshVerticesNormalsUVs.coffee, including the default weighting.
    geometry.computeFaceNormals();
    geometry.computeVertexNormals();
    return geometry;
}

function encodeVector(vector) {
    const values = vector.toArray();
    assert(values.every(Number.isFinite), 'Non-finite source attribute');
    return values.map(value => Object.is(value, -0) ? '-0' : String(value)).join(' ');
}

function exportObj(name, geometry) {
    const positions = geometry.vertices.map(vertex => `v ${encodeVector(vertex)}`);
    const normals = new Map();
    const uvs = new Map();
    const uvLayer = geometry.faceVertexUvs[0];
    function indexAttribute(table, vector) {
        const key = encodeVector(vector);
        if (!table.has(key)) table.set(key, table.size + 1);
        return table.get(key);
    }

    const faces = geometry.faces.map((face, i) => {
        const corners = [face.a, face.b, face.c].map((position, corner) => {
            const normal = indexAttribute(normals, face.vertexNormals[corner]);
            const uv = uvLayer[i]?.[corner];
            const texture = uv === undefined ? '' : indexAttribute(uvs, uv);
            return `${position + 1}/${texture}/${normal}`;
        });
        return `f ${corners.join(' ')}`;
    });

    return [
        `# Generated from assets/model/${name}.js by scripts/export-models.mjs`,
        ...positions,
        ...Array.from(uvs.keys(), value => `vt ${value}`),
        ...Array.from(normals.keys(), value => `vn ${value}`),
        ...faces,
        '',
    ].join('\n');
}

// Read the subset emitted by the exporter. Keep indices so the check can
// distinguish identical coordinates at different source position indices.
function readObj(contents) {
    const attributes = { v: [], vt: [], vn: [] };
    const faces = [];
    for (const line of contents.split(/\r?\n/)) {
        if (!line || line.startsWith('#')) continue;
        const [type, ...fields] = line.split(' ');
        if (type === 'f') {
            assert.equal(fields.length, 3, 'Expected a triangle');
            faces.push(fields.map(field => {
                assert.match(field, /^[1-9]\d*\/(?:[1-9]\d*)?\/[1-9]\d*$/);
                const [position, uv, normal] = field.split('/');
                return { position: Number(position) - 1, uv: uv ? Number(uv) - 1 : null,
                    normal: Number(normal) - 1 };
            }));
        } else {
            assert(Object.hasOwn(attributes, type), `Unexpected OBJ record ${type}`);
            assert.equal(fields.length, type === 'vt' ? 2 : 3);
            const values = fields.map(Number);
            assert(values.every(Number.isFinite), 'Non-finite OBJ attribute');
            attributes[type].push(values);
        }
    }
    return { ...attributes, faces };
}

function bounds(positions) {
    const box = new THREE.Box3().setFromPoints(positions);
    return [box.min.toArray(), box.max.toArray()];
}

function validate(geometry, contents) {
    const obj = readObj(contents);
    assert.equal(obj.v.length, geometry.vertices.length, 'Position count');
    assert.equal(obj.faces.length, geometry.faces.length, 'Triangle count');
    const positions = obj.v.map(values => new THREE.Vector3(...values));
    for (const [i, vertex] of geometry.vertices.entries()) {
        assert.deepEqual(obj.v[i], vertex.toArray(), `Position ${i}`);
    }
    assert.deepEqual(bounds(positions), bounds(geometry.vertices), 'Bounds');

    let uvCorners = 0;
    const degenerate = [];
    for (const [i, face] of geometry.faces.entries()) {
        const sourceIndices = [face.a, face.b, face.c];
        const triangle = obj.faces[i];
        for (const [corner, actual] of triangle.entries()) {
            const label = `Triangle ${i}, corner ${corner}`;
            assert.equal(actual.position, sourceIndices[corner], `${label}: position index`);
            assert.deepEqual(obj.vn[actual.normal], face.vertexNormals[corner].toArray(),
                `${label}: normal`);
            const uv = geometry.faceVertexUvs[0][i]?.[corner];
            assert.equal(actual.uv !== null, uv !== undefined, `${label}: UV presence`);
            if (uv !== undefined) {
                assert.deepEqual(obj.vt[actual.uv], uv.toArray(), `${label}: UV`);
                uvCorners++;
            }
        }
        const sourceArea = THREE.GeometryUtils.triangleArea(
            ...sourceIndices.map(index => geometry.vertices[index]));
        const exportedArea = THREE.GeometryUtils.triangleArea(
            ...triangle.map(({ position }) => positions[position]));
        assert(Number.isFinite(sourceArea), `Triangle ${i}: non-finite area`);
        assert.equal(exportedArea, sourceArea, `Triangle ${i}: area`);
        if (sourceArea === 0) degenerate.push(i);
    }
    return { uvCorners, degenerate };
}

const args = process.argv.slice(2);
assert(args.length === 0 || (args.length === 1 && args[0] === '--check'),
    'Usage: node scripts/export-models.mjs [--check]');
const checkOnly = args.length === 1;
if (!checkOnly) mkdirSync(destination, { recursive: true });

for (const name of models) {
    try {
        const geometry = loadGeometry(name);
        const file = new URL(`${name}.obj`, destination);
        const expected = exportObj(name, geometry);
        assert(expected === exportObj(name, loadGeometry(name)), 'Repeated exports differ');
        if (!checkOnly) writeFileSync(file, expected, 'utf8');
        const stored = readFileSync(file, 'utf8');
        const { uvCorners, degenerate } = validate(geometry, stored);
        assert(stored === expected, 'Stored OBJ differs from the deterministic export');
        console.log(`${name}: PASS | ${geometry.vertices.length} positions | ${geometry.faces.length} triangles | ${uvCorners} UV corners | ${degenerate.length} zero-area triangles`);
        if (degenerate.length) {
            console.log(`  Zero-area triangle indices (zero-based): ${degenerate.join(', ')}`);
        }
    } catch (error) {
        throw new Error(`${name}: ${error.message}`, { cause: error });
    }
}
