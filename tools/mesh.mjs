import assert from "node:assert/strict";
import { mkdirSync, readFileSync, renameSync, statSync, unlinkSync, writeFileSync } from "node:fs";
import { dirname } from "node:path";

const magic = Buffer.from("OMSH");
const headerSize = 20;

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

// Accept only the supported Blender export layout. Never discard an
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

function payloadSize(vertices, indices) {
    assert(Number.isInteger(vertices) && vertices > 0 && vertices <= 65535, "Invalid vertex count");
    assert(Number.isInteger(indices) && indices > 0 && indices <= 1048576 && indices % 3 === 0,
           "Invalid index count");
    return vertices * 12 + indices * 2;
}

function validate(bytes, vertices, indices) {
    const min = [Infinity, Infinity, Infinity], max = [-Infinity, -Infinity, -Infinity];
    for (let i = 0; i < vertices * 3; ++i) {
        const x = bytes.readFloatLE(i * 4);
        assert(Number.isFinite(x), `Non-finite position component ${i}`);
        min[i % 3] = Math.min(min[i % 3], x);
        max[i % 3] = Math.max(max[i % 3], x);
    }
    for (let i = 0; i < indices; ++i) {
        assert(bytes.readUInt16LE(vertices * 12 + i * 2) < vertices, `Index ${i} out of range`);
    }
    return { min, max };
}

function compile({ doc, bytes }) {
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
    assert(position.bufferView === 0 && position.componentType === 5126 && position.type === "VEC3",
           "Invalid float3 position accessor");
    assert(index.bufferView === 1 && index.componentType === 5123 && index.type === "SCALAR",
           "Invalid uint16 index accessor");

    // Each accessor consumes its whole view. No accessor offsets or strides.
    const size = payloadSize(position.count, index.count);
    assert(fields(one(doc.buffers), "byteLength").byteLength === size &&
           bytes.length === Math.ceil(size / 4) * 4, "Invalid embedded buffer length");
    function view(i, offset, length, target) {
        const v = fields(doc.bufferViews[i], "buffer", "byteLength", "byteOffset", "target");
        assert(v.buffer === 0 && v.byteOffset === offset && v.byteLength === length && v.target === target,
               `Invalid buffer view ${i}`);
    }
    view(0, 0, position.count * 12, 34962);
    view(1, position.count * 12, index.count * 2, 34963);

    const { min, max } = validate(bytes, position.count, index.count);
    assert(Array.isArray(position.min) && Array.isArray(position.max) &&
           position.min.length === 3 && position.max.length === 3 &&
           min.every((x, i) => x === position.min[i] && max[i] === position.max[i]),
           "Position bounds do not match");
    // The GLB views are already little-endian and packed. Omit BIN padding.
    const header = Buffer.alloc(headerSize);
    magic.copy(header);
    header.writeUInt32LE(1, 4); // Version
    header.writeUInt32LE(1, 8); // Layout: float32 triples followed by uint16 indices
    header.writeUInt32LE(position.count, 12);
    header.writeUInt32LE(index.count, 16);
    return Buffer.concat([header, bytes.subarray(0, size)]);
}

function decode(file) {
    assert(file.length >= headerSize && file.subarray(0, 4).equals(magic), "Invalid OMSH header");
    assert(file.readUInt32LE(4) === 1, "Unsupported OMSH version");
    assert(file.readUInt32LE(8) === 1, "Unsupported OMSH layout");
    const vertices = file.readUInt32LE(12), indices = file.readUInt32LE(16);
    const bytes = file.subarray(headerSize);
    assert(bytes.length === payloadSize(vertices, indices), "Invalid OMSH length");
    validate(bytes, vertices, indices);
    const xyz = Array.from({ length: vertices * 3 }, (_, i) => bytes.readFloatLE(i * 4));
    const triangles = Array.from({ length: indices }, (_, i) => bytes.readUInt16LE(vertices * 12 + i * 2));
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
    return `// Generated from OMSH by tools/mesh.mjs.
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

function publish(input, inputStat, output, contents) {
    function checkInput() {
        const now = statSync(input, { bigint: true });
        assert(now.dev === inputStat.dev && now.ino === inputStat.ino &&
               now.size === inputStat.size && now.mtimeNs === inputStat.mtimeNs,
               "Input changed during preparation. Rebuild to retry.");
    }
    const previous = statSync(output, { bigint: true, throwIfNoEntry: false });
    if (previous) {
        assert(previous.dev !== inputStat.dev || previous.ino !== inputStat.ino,
               "Input and output must be different files");
        if (previous.size === BigInt(contents.length) && readFileSync(output).equals(contents)) {
            checkInput();
            return;
        }
    }
    mkdirSync(dirname(output), { recursive: true });
    const temporary = `${output}.${process.pid}.tmp`;
    try {
        writeFileSync(temporary, contents, { flag: "wx" });
        checkInput();
        renameSync(temporary, output);
    } catch (error) {
        if (error.code !== "EEXIST" && statSync(temporary, { throwIfNoEntry: false })) {
            unlinkSync(temporary);
        }
        throw error;
    }
}

const [target, input, output] = process.argv.slice(2);
try {
    assert(process.argv.length === 5 && ["desktop", "web", "c"].includes(target),
           "Usage: node tools/mesh.mjs <desktop|web|c> <input> <output>");
    const inputStat = statSync(input, { bigint: true });
    assert(inputStat.size <= 3 * 1024 * 1024, "Expected a file up to 3 MiB");
    const file = readFileSync(input);
    const mesh = target === "c" ? file : compile(chunks(file));
    publish(input, inputStat, output, target === "c" ? Buffer.from(source(decode(mesh))) : mesh);
    console.log(`${mesh.readUInt32LE(12)} vertices, ${mesh.readUInt32LE(16)} indices`);
} catch (error) {
    console.error(`mesh.mjs: ${input ?? ""}: ${error.message}`);
    process.exitCode = 1;
}
