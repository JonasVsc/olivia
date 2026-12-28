import assert from "node:assert/strict";
import { fields, one, payloadSize, validate } from "./gltf.mjs";
import { mipLayout, texture } from "./png.mjs";

const absent = 0xffffffff;
const pixelBudget = 32 * 1024 * 1024;
const headerBytes = 28, drawBytes = 40, textureBytes = 20;

function at(items, index, kind) {
    assert(Array.isArray(items) && Number.isInteger(index) && index >= 0 && index < items.length,
           `Invalid ${kind} reference`);
    return items[index];
}

function checkFactors(factors) {
    assert(factors.length === 6 && factors[3] === 1 &&
           factors.every(x => Number.isFinite(x) && x >= 0 && x <= 1),
           "Expected opaque RGBA, metallic and roughness in [0,1]");
}

function checkAttributes(data) {
    for (let pos = 0; pos < data.length; pos += 20) {
        const x = data.readFloatLE(pos), y = data.readFloatLE(pos + 4), z = data.readFloatLE(pos + 8);
        const length2 = x * x + y * y + z * z;
        assert(length2 >= 0.99 * 0.99 && length2 <= 1.01 * 1.01, "Expected a unit normal");
        assert(Number.isFinite(data.readFloatLE(pos + 12)) && Number.isFinite(data.readFloatLE(pos + 16)),
               "Non-finite texture coordinates");
    }
}

function material(mat, index, map) {
    try {
        const { alphaMode = "OPAQUE", doubleSided = false, pbrMetallicRoughness = {} } =
            fields(mat, "name", "alphaMode", "doubleSided", "pbrMetallicRoughness");
        assert(alphaMode === "OPAQUE" && doubleSided === false, "Expected opaque single-sided material");
        const { baseColorFactor = [1, 1, 1, 1], metallicFactor = 1, roughnessFactor = 1,
                baseColorTexture, metallicRoughnessTexture } =
            fields(pbrMetallicRoughness, "baseColorFactor", "metallicFactor", "roughnessFactor",
                   "baseColorTexture", "metallicRoughnessTexture");
        assert(Array.isArray(baseColorFactor), "Invalid base color");
        const factors = [...baseColorFactor, metallicFactor, roughnessFactor];
        checkFactors(factors);
        return { base: map(baseColorTexture, 1), mr: map(metallicRoughnessTexture, 0), factors };
    } catch (error) {
        throw new Error(`Material ${mat?.name ?? index}: ${error.message}`);
    }
}

export function compilePbr(doc, bytes, primitives) {
    assert(Array.isArray(primitives) && primitives.length > 0 && primitives.length <= 256,
           "Expected 1..256 indexed primitives");
    const { byteLength } = fields(one(doc.buffers), "byteLength");
    assert(Number.isInteger(byteLength) && bytes.length === Math.ceil(byteLength / 4) * 4 &&
           Array.isArray(doc.bufferViews), "Invalid embedded buffer length");
    let end = 0;
    for (const v of doc.bufferViews) {
        fields(v, "buffer", "byteLength", "byteOffset", "target");
        assert(v.buffer === 0 && v.byteOffset === Math.ceil(end / 4) * 4 &&
               Number.isInteger(v.byteLength) && v.byteLength > 0 && v.byteLength <= byteLength - v.byteOffset,
               "Invalid buffer view");
        end = v.byteOffset + v.byteLength;
    }
    assert(end === byteLength || Math.ceil(end / 4) * 4 === byteLength, "Invalid buffer length");
    function view(index, target) {
        const v = at(doc.bufferViews, index, "buffer view");
        assert(v.target === target, "Invalid buffer view target");
        return bytes.subarray(v.byteOffset, v.byteOffset + v.byteLength);
    }
    function accessor(index, type, stride, position = false) {
        const a = at(doc.accessors, index, "accessor");
        fields(a, "bufferView", "componentType", "type", "count", ...(position ? ["min", "max"] : []));
        const data = view(a.bufferView, type === "SCALAR" ? 34963 : 34962);
        assert(a.type === type && a.componentType === (type === "SCALAR" ? 5123 : 5126) &&
               Number.isInteger(a.count) && data.length === a.count * stride, `Invalid ${type} accessor`);
        return { ...a, data };
    }

    const textures = [], loaded = new Map();
    let remaining = pixelBudget;
    function map(info, srgb) {
        if (info === undefined) return absent;
        const { index, texCoord = 0 } = fields(info, "index", "texCoord");
        assert(texCoord === 0, "Expected TEXCOORD_0");
        const { source, sampler } = fields(at(doc.textures, index, "texture"), "source", "sampler");
        if (sampler !== undefined) {
            const { magFilter = 9729, minFilter = 9987, wrapS = 10497, wrapT = 10497 } =
                fields(at(doc.samplers, sampler, "sampler"), "magFilter", "minFilter", "wrapS", "wrapT");
            assert(magFilter === 9729 && minFilter === 9987 && wrapS === 10497 && wrapT === 10497,
                   "Expected linear filtering, trilinear mipmaps and repeat wrapping");
        }
        // The same image used as color and as data needs two different mip chains.
        const image = fields(at(doc.images, source, "image"), "name", "bufferView", "mimeType");
        assert(image.mimeType === "image/png", "Expected embedded PNG");
        const key = `${source}/${srgb}`;
        if (!loaded.has(key)) {
            assert(textures.length < 256, "Too many textures");
            const item = texture(view(image.bufferView), srgb, remaining);
            remaining -= item.pixels.length;
            loaded.set(key, textures.length);
            textures.push(item);
        }
        return loaded.get(key);
    }

    const positions = [], attributes = [], triangles = [], draws = [];
    let vertices = 0, indices = 0;
    for (const primitive of primitives) {
        const p = fields(primitive, "attributes", "indices", "mode", "material");
        assert(p.mode === undefined || p.mode === 4, "Expected triangles");
        const mat = material(at(doc.materials, p.material, "material"), p.material, map);
        const attrs = fields(p.attributes, "POSITION", "NORMAL", "TEXCOORD_0");
        const xyz = accessor(attrs.POSITION, "VEC3", 12, true);
        const n = accessor(attrs.NORMAL, "VEC3", 12);
        const uv = accessor(attrs.TEXCOORD_0, "VEC2", 8);
        const ix = accessor(p.indices, "SCALAR", 2);
        assert(n.count === xyz.count && uv.count === xyz.count, "Inconsistent attribute counts");
        payloadSize(xyz.count, ix.count);
        payloadSize(vertices + xyz.count, indices + ix.count);
        validate(xyz.data, xyz.count, ix.count, ix.data, xyz);
        positions.push(xyz.data);
        const normalUv = Buffer.alloc(xyz.count * 20);
        for (let i = 0; i < xyz.count; ++i) {
            n.data.copy(normalUv, i * 20, i * 12, i * 12 + 12);
            uv.data.copy(normalUv, i * 20 + 12, i * 8, i * 8 + 8);
        }
        checkAttributes(normalUv);
        attributes.push(normalUv);
        const rebased = Buffer.alloc(ix.data.length);
        for (let i = 0; i < ix.data.length; i += 2) {
            rebased.writeUInt16LE(vertices + ix.data.readUInt16LE(i), i);
        }
        triangles.push(rebased);
        const draw = Buffer.alloc(drawBytes);
        draw.writeUInt32LE(indices, 0);
        draw.writeUInt32LE(ix.count, 4);
        draw.writeUInt32LE(mat.base, 8);
        draw.writeUInt32LE(mat.mr, 12);
        mat.factors.forEach((x, i) => draw.writeFloatLE(x, 16 + 4 * i));
        draws.push(draw);
        vertices += xyz.count;
        indices += ix.count;
    }
    const header = Buffer.alloc(headerBytes);
    header.write("OMSH");
    [2, 2, vertices, indices, draws.length, textures.length].forEach((x, i) => header.writeUInt32LE(x, 4 + i * 4));
    const descriptors = textures.map(({ width, height, levels, srgb, pixels }) => {
        const descriptor = Buffer.alloc(textureBytes);
        [width, height, levels, srgb, pixels.length].forEach((x, i) => descriptor.writeUInt32LE(x, 4 * i));
        return descriptor;
    });
    return Buffer.concat([header, ...positions, ...attributes, ...draws, ...descriptors,
                          ...textures.map(t => t.pixels), ...triangles]);
}

// Validate prepared files again at the embedding boundary, including files
// modified independently of the GLB compiler.
export function decodePbr(file, vertices, indices) {
    assert(file.length >= headerBytes && file.readUInt32LE(8) === 2, "Invalid PBR header or layout");
    const n = file.readUInt32LE(20), m = file.readUInt32LE(24);
    assert(n > 0 && n <= 256 && m <= 256, "Invalid PBR counts");
    const metadata = headerBytes + vertices * 32;
    const descriptors = metadata + n * drawBytes;
    let pos = descriptors + m * textureBytes;
    const limit = file.length - indices * 2;
    assert(pos <= limit && limit - pos <= pixelBudget, "Invalid PBR length");
    const normalUv = file.subarray(headerBytes + vertices * 12, metadata);
    checkAttributes(normalUv);
    const textures = [];
    for (let i = 0; i < m; ++i) {
        const offset = descriptors + textureBytes * i;
        const [w, h, levels, srgb, size] = Array.from({ length: 5 }, (_, j) => file.readUInt32LE(offset + j * 4));
        const layout = mipLayout(w, h, levels === 1);
        assert(srgb <= 1 && levels === layout.levels && size === layout.size && pos + size <= limit,
               "Invalid mip chain");
        textures.push({ w, h, levels, srgb, pixels: file.subarray(pos, pos + size) });
        pos += size;
    }
    assert(pos === limit, "Invalid texture payload length");
    const draws = [];
    let next = 0;
    for (let i = 0; i < n; ++i) {
        const offset = metadata + drawBytes * i;
        const [first, count, base, mr] = Array.from({ length: 4 }, (_, j) => file.readUInt32LE(offset + j * 4));
        assert(first === next && count > 0 && count % 3 === 0 && count <= indices - next, "Invalid draw range");
        assert((base === absent || textures[base]?.srgb === 1) && (mr === absent || textures[mr]?.srgb === 0),
               "Invalid draw texture");
        const factors = Array.from({ length: 6 }, (_, j) => file.readFloatLE(offset + 16 + j * 4));
        checkFactors(factors);
        draws.push({ first, count, base, mr, factors });
        next += count;
    }
    assert(next === indices, "Incomplete draw ranges");
    return { positions: file.subarray(headerBytes, headerBytes + vertices * 12), normalUv,
             triangles: file.subarray(limit), draws, textures };
}
