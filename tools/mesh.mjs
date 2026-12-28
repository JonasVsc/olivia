import assert from "node:assert/strict";
import { mkdirSync, readFileSync, renameSync, statSync, unlinkSync, writeFileSync } from "node:fs";
import { dirname } from "node:path";
import { fields, one, payloadSize, validate } from "./gltf.mjs";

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

async function compile({ doc, bytes }, pbr) {
    const allowed = ["asset", "scene", "scenes", "nodes", "meshes", "accessors", "bufferViews", "buffers"];
    assert.equal(fields(doc.asset, "version", "generator").version, "2.0");
    assert.equal(doc.scene, 0);
    assert.equal(one(fields(one(doc.scenes), "name", "nodes").nodes), 0);
    assert.equal(fields(one(doc.nodes), "name", "mesh").mesh, 0);
    const mesh = fields(one(doc.meshes), "name", "primitives");
    if (pbr) {
        // Diagnose material extensions by name before checking extensionsUsed.
        const { compilePbr } = await import("./pbr.mjs");
        const binary = compilePbr(doc, bytes, mesh.primitives);
        fields(doc, ...allowed, "materials", "textures", "images", "samplers");
        return binary;
    }
    fields(doc, ...allowed);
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

    validate(bytes, position.count, index.count, undefined, position);
    // The GLB views are already little-endian and packed. Omit BIN padding.
    const header = Buffer.alloc(headerSize);
    magic.copy(header);
    header.writeUInt32LE(1, 4); // Version
    header.writeUInt32LE(1, 8); // Layout: float32 triples followed by uint16 indices
    header.writeUInt32LE(position.count, 12);
    header.writeUInt32LE(index.count, 16);
    return Buffer.concat([header, bytes.subarray(0, size)]);
}

async function decode(file) {
    assert(file.length >= headerSize && file.subarray(0, 4).equals(magic), "Invalid OMSH header");
    const version = file.readUInt32LE(4);
    assert(version === 1 || version === 2, "Unsupported OMSH version");
    assert(file.readUInt32LE(8) === version, "Unsupported OMSH layout");
    const vertices = file.readUInt32LE(12), indices = file.readUInt32LE(16);
    const size = payloadSize(vertices, indices);
    if (version === 2) {
        const { decodePbr } = await import("./pbr.mjs");
        const pbr = decodePbr(file, vertices, indices);
        validate(pbr.positions, vertices, indices, pbr.triangles);
        return pbr;
    }
    assert(file.length === headerSize + size, "Invalid OMSH length");
    validate(file.subarray(headerSize), vertices, indices);
    return { positions: file.subarray(headerSize, headerSize + vertices * 12),
             triangles: file.subarray(headerSize + vertices * 12) };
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

function floats(data) {
    return Array.from({ length: data.length / 4 }, (_, i) => literal(data.readFloatLE(i * 4)));
}

function source({ positions, triangles, normalUv, draws, textures }) {
    const geometry = `// Generated from OMSH by tools/mesh.mjs.
#include "olivia.h"

static const float positions[] = {
${rows(floats(positions), 3)}
};

static const uint16_t indices[] = {
${rows(Array.from({ length: triangles.length / 2 }, (_, i) => triangles.readUInt16LE(i * 2)), 12)}
};
`;
    if (!draws) return geometry + `
const olivia_mesh olivia_geometry = {
    .positions = positions,
    .indices = indices,
    .vertex_count = sizeof positions / (3 * sizeof *positions),
    .index_count = sizeof indices / sizeof *indices,
};
`;
    const drawRows = draws.map(({ first, count, base, mr, factors }) => {
        const [r, g, b, a, metallic, roughness] = factors.map(literal);
        return `    {${first}, ${count}, ${base}u, ${mr}u, {${r}, ${g}, ${b}, ${a}}, ${metallic}, ${roughness}},`;
    });
    let maps = "";
    if (textures.length) {
        const descriptors = textures.map(({ w, h, levels, srgb, pixels }, i) => {
            maps += `\nstatic const uint8_t pixels_${i}[] = {\n${rows(pixels, 16)}\n};\n`;
            return `    {${w}, ${h}, ${levels}, ${srgb}, sizeof pixels_${i}, pixels_${i}},`;
        });
        maps += `\nstatic const olivia_texture textures[] = {\n${descriptors.join("\n")}\n};\n`;
    }
    return geometry + `
static const float normal_uv[] = {
${rows(floats(normalUv), 5)}
};

static const olivia_draw draws[] = {
${drawRows.join("\n")}
};
${maps}
const olivia_pbr olivia_surface = {
    .mesh = {positions, indices, ${positions.length / 12}, ${triangles.length / 2}},
    .normal_uv = normal_uv,
    .draws = draws,
    .textures = ${textures.length ? "textures" : "NULL"},
    .draw_count = ${draws.length},
    .texture_count = ${textures.length},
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
    assert(process.argv.length === 5 && ["desktop", "web", "desktop-pbr", "web-pbr", "c"].includes(target),
           "Usage: node tools/mesh.mjs <desktop|web|desktop-pbr|web-pbr|c> <input> <output>");
    const inputStat = statSync(input, { bigint: true });
    const pbr = target.endsWith("-pbr");
    const limit = pbr || target === "c" ? 36 : 3;
    const metadata = target === "c" ? 28 + 256 * 60 : 0;
    assert(inputStat.size <= limit * 1024 * 1024 + metadata, `Expected a file up to ${limit} MiB plus metadata`);
    const file = readFileSync(input);
    const mesh = target === "c" ? file : await compile(chunks(file), pbr);
    publish(input, inputStat, output, target === "c" ? Buffer.from(source(await decode(mesh))) : mesh);
    console.log(`${mesh.readUInt32LE(12)} vertices, ${mesh.readUInt32LE(16)} indices`);
} catch (error) {
    console.error(`mesh.mjs: ${input ?? ""}: ${error.message}`);
    process.exitCode = 1;
}
