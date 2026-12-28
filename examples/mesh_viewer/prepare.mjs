import assert from "node:assert/strict";
import { existsSync, readFileSync, statSync, writeFileSync } from "node:fs";

const input = new URL("marker.glb", import.meta.url);
const output = new URL("mesh.c", import.meta.url);

function chunks(file) {
    assert(file.length >= 28 && file.readUInt32LE(0) === 0x46546c67 &&
           file.readUInt32LE(4) === 2 && file.readUInt32LE(8) === file.length,
           "Invalid or truncated GLB 2 header");
    const end = 20 + file.readUInt32LE(12);
    assert(file.readUInt32LE(16) === 0x4e4f534a && end % 4 === 0 &&
           end + 8 <= file.length, "Invalid JSON chunk");
    assert(file.readUInt32LE(end + 4) === 0x004e4942 && file.length % 4 === 0 &&
           end + 8 + file.readUInt32LE(end) === file.length, "Invalid BIN chunk");
    const json = new TextDecoder("utf-8", { fatal: true }).decode(file.subarray(20, end));
    return { doc: JSON.parse(json), bytes: file.subarray(end + 8) };
}

// Accept only the layouts emitted for this example. Never discard an
// unhandled transform, extension, attribute or additional primitive.
function fields(value, ...allowed) {
    assert(value && typeof value === "object" && !Array.isArray(value), "Expected object");
    for (const key of Object.keys(value)) {
        assert(allowed.includes(key), `Unsupported field: ${key}`);
    }
    return value;
}

function one(items) {
    assert(Array.isArray(items) && items.length === 1, "Expected one item");
    return items[0];
}

function decode({ doc, bytes }) {
    fields(doc, "asset", "scene", "scenes", "nodes", "meshes", "accessors", "bufferViews", "buffers");
    assert.equal(fields(doc.asset, "version", "generator").version, "2.0");
    assert.equal(doc.scene, 0);
    assert.equal(one(fields(one(doc.scenes), "name", "nodes").nodes), 0);
    assert.equal(fields(one(doc.nodes), "name", "mesh").mesh, 0);
    const mesh = fields(one(doc.meshes), "name", "primitives");
    const { attributes, indices, mode = 4 } = fields(one(mesh.primitives), "attributes", "indices", "mode");
    assert(mode === 4 && fields(attributes, "POSITION").POSITION === 0 && indices === 1,
           "Expected indexed triangles, POSITION first");
    assert(Array.isArray(doc.accessors) && doc.accessors.length === 2 &&
           Array.isArray(doc.bufferViews) && doc.bufferViews.length === 2,
           "Expected separate position and index views");

    const position = fields(doc.accessors[0], "bufferView", "componentType", "type", "count", "min", "max");
    const index = fields(doc.accessors[1], "bufferView", "componentType", "type", "count");
    assert(position.bufferView === 0 && position.componentType === 5126 && position.type === "VEC3" &&
           Number.isInteger(position.count) && position.count > 0 && position.count <= 65535,
           "Invalid float3 position accessor");
    assert(index.bufferView === 1 && index.componentType === 5123 && index.type === "SCALAR" &&
           Number.isInteger(index.count) && index.count > 0 && index.count <= 1048576 && index.count % 3 === 0,
           "Invalid uint16 index accessor");

    // Each accessor consumes its whole view. No accessor offsets or strides.
    const size = position.count * 12 + index.count * 2;
    assert(fields(one(doc.buffers), "byteLength").byteLength === size &&
           bytes.length === Math.ceil(size / 4) * 4, "Invalid embedded buffer length");
    function view(i, offset, length, target) {
        const v = fields(doc.bufferViews[i], "buffer", "byteLength", "byteOffset", "target");
        assert(v.buffer === 0 && v.byteOffset === offset && v.byteLength === length && v.target === target,
               `Invalid buffer view ${i}`);
    }
    view(0, 0, position.count * 12, 34962);
    view(1, position.count * 12, index.count * 2, 34963);

    const xyz = [], triangles = [];
    const min = [Infinity, Infinity, Infinity], max = [-Infinity, -Infinity, -Infinity];
    for (let i = 0; i < position.count * 3; ++i) {
        const x = bytes.readFloatLE(i * 4);
        assert(Number.isFinite(x), `Non-finite position component ${i}`);
        min[i % 3] = Math.min(min[i % 3], x);
        max[i % 3] = Math.max(max[i % 3], x);
        xyz.push(x);
    }
    assert(Array.isArray(position.min) && Array.isArray(position.max) &&
           position.min.length === 3 && position.max.length === 3 &&
           min.every((x, i) => x === position.min[i] && max[i] === position.max[i]),
           "Position bounds do not match");
    for (let i = 0; i < index.count; ++i) {
        const x = bytes.readUInt16LE(position.count * 12 + i * 2);
        assert(x < position.count, `Index ${i} out of range`);
        triangles.push(x);
    }
    return { xyz, triangles };
}

// Choose a short literal that rounds back to the exported binary32 value.
function literal(x) {
    if (Object.is(x, -0)) return "-0.0f";
    for (let digits = 1; digits <= 9; ++digits) {
        const value = Number(x.toPrecision(digits));
        if (Math.fround(value) !== x) continue;
        const s = String(value);
        return s + (/[.e]/.test(s) ? "f" : ".0f");
    }
    throw new Error(`Cannot encode ${x}`);
}

function rows(items, width) {
    const lines = [];
    for (let i = 0; i < items.length; i += width) {
        lines.push(`    ${items.slice(i, i + width).join(", ")},`);
    }
    return lines.join("\n");
}

function source({ xyz, triangles }) {
    return `// Generated from marker.glb by prepare.mjs.
#include "olivia.h"

static const float positions[] = {
${rows(xyz.map(literal), 3)}
};

static const uint16_t indices[] = {
${rows(triangles, 12)}
};

const olivia_mesh olivia_geometry = {
    .positions = positions,
    .indices = indices,
    .vertex_count = sizeof positions / (3 * sizeof *positions),
    .index_count = sizeof indices / sizeof *indices,
};
`;
}

function checkFailures(file) {
    assert.throws(() => chunks(file.subarray(0, -1)), /truncated/);
    const malformed = Buffer.from(file);
    malformed.writeUInt32LE(0xfffffffc, 12);
    assert.throws(() => chunks(malformed), /JSON chunk/);
    function reject(change, error) {
        const data = chunks(Buffer.from(file));
        change(data.doc, data.bytes);
        assert.throws(() => decode(data), error);
    }
    reject(doc => doc.nodes[0].translation = [1, 0, 0], /translation/);
    reject(doc => doc.accessors[0].componentType = 5123, /position accessor/);
    reject(doc => doc.accessors[1].count -= 1, /index accessor/);
    reject(doc => doc.bufferViews[0].byteStride = 16, /byteStride/);
    reject(doc => doc.bufferViews[1].byteOffset += 4, /buffer view/);
    reject(doc => doc.buffers[0].byteLength -= 4, /buffer length/);
    reject((doc, bytes) => bytes.writeFloatLE(NaN, 0), /Non-finite/);
    reject((doc, bytes) => bytes.writeUInt16LE(doc.accessors[0].count, doc.bufferViews[1].byteOffset),
           /out of range/);
}

try {
    const check = process.argv[2] === "--check";
    assert(process.argv.length === (check ? 3 : 2), "Usage: node prepare.mjs [--check]");
    assert(statSync(input).size <= 3 * 1024 * 1024, "Expected a GLB up to 3 MiB");
    const file = readFileSync(input);
    const geometry = decode(chunks(file));
    const code = source(geometry);
    const current = existsSync(output) && readFileSync(output, "utf8").replaceAll("\r\n", "\n") === code;
    if (check) {
        assert(current, "Stale mesh.c. Run node prepare.mjs");
        checkFailures(file);
    } else if (!current) {
        writeFileSync(output, code);
    }
    console.log(`${geometry.xyz.length / 3} vertices, ${geometry.triangles.length} indices`);
} catch (error) {
    console.error(`prepare.mjs: ${error.message}`);
    process.exitCode = 1;
}
