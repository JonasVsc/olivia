import assert from "node:assert/strict";
import { spawnSync } from "node:child_process";
import { mkdtempSync, readFileSync, rmSync, statSync, utimesSync, writeFileSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";
import { crc32, deflateSync } from "node:zlib";
import { texture } from "../tools/png.mjs";

const tool = fileURLToPath(new URL("../tools/mesh.mjs", import.meta.url));
const marker = readFileSync(process.argv[2]);
const reference = readFileSync(join(dirname(process.argv[2]), "reference.glb"));
const payload = marker.subarray(28 + marker.readUInt32LE(12));
const directory = mkdtempSync(join(process.cwd(), "mesh-"));
const input = join(directory, "input");
const binary = join(directory, "assets", "marker.omesh");
const source = join(directory, "mesh.c");

function run(target, file, output, error) {
    const result = spawnSync(process.execPath, [tool, target, file, output], { encoding: "utf8" });
    if (result.error) throw result.error;
    assert.equal(result.status, error ? 1 : 0, result.stderr || `Expected ${error}`);
    if (error) assert.match(result.stderr, error);
}

// Change one part of the export while keeping the enclosing chunk lengths valid.
function glb(change, model = marker) {
    const end = 20 + model.readUInt32LE(12);
    const doc = JSON.parse(model.subarray(20, end).toString());
    const bytes = Buffer.from(model.subarray(end + 8));
    change(doc, bytes);
    const json = Buffer.from(JSON.stringify(doc));
    const padded = Buffer.alloc(Math.ceil(json.length / 4) * 4, 0x20);
    json.copy(padded);
    const length = Math.ceil(doc.buffers[0].byteLength / 4) * 4;
    const file = Buffer.concat([model.subarray(0, 20), padded, model.subarray(end, end + 8),
                                bytes.subarray(0, length)]);
    file.writeUInt32LE(file.length, 8);
    file.writeUInt32LE(padded.length, 12);
    file.writeUInt32LE(length, 20 + padded.length);
    return file;
}

function unchanged(output) {
    const bytes = readFileSync(output);
    utimesSync(output, 1, 1);
    const time = statSync(output, { bigint: true }).mtimeNs;
    return () => {
        assert.deepEqual(readFileSync(output), bytes);
        assert.equal(statSync(output, { bigint: true }).mtimeNs, time);
    };
}

function checkPbr() {
    writeFileSync(input, reference);
    run("desktop-pbr", input, binary);
    const mesh = readFileSync(binary);
    const words = (offset, length) => Array.from({ length }, (_, i) => mesh.readUInt32LE(offset + i * 4));
    const pixel = offset => [...mesh.subarray(offset, offset + 4)];
    assert.deepEqual(words(4, 6), [2, 2, 6433, 35718, 4, 2]);
    const draws = 28 + 6433 * 32, maps = draws + 4 * 40, data = maps + 2 * 20;
    const bytes = 349532;
    assert.equal(mesh.length, data + 2 * bytes + 35718 * 2);
    assert.deepEqual(words(draws, 4), [0, 6, 0, 1]);
    assert.deepEqual(words(draws + 40, 4), [6, 11904, 0xffffffff, 0xffffffff]);
    assert.equal(mesh.readFloatLE(draws + 40 + 32), 0);
    assert.equal(mesh.readFloatLE(draws + 80 + 36), 0.25);
    assert.equal(mesh.readFloatLE(draws + 120 + 36), 0.75);
    assert.deepEqual(words(maps, 10), [512, 128, 10, 1, bytes, 512, 128, 10, 0, bytes]);
    assert.deepEqual(pixel(data), [255, 72, 72, 255]);
    assert.deepEqual(pixel(data + 4 * (512 * 64 + 192)), [128, 128, 128, 255]);
    assert.deepEqual(pixel(data + bytes), [255, 160, 32, 255]);
    // A black and white checker becomes sRGB 188. The green and blue
    // channels of the data map average as linear values, including 1D mips.
    assert.deepEqual(pixel(data + 512 * 128 * 4 + 256 * 56 * 4), [188, 188, 188, 255]);
    assert.deepEqual(pixel(data + 2 * bytes - 4), [255, 128, 80, 255]);
    const checkBinary = unchanged(binary);
    run("web-pbr", input, binary);
    checkBinary();
    run("c", binary, source);
    assert.match(readFileSync(source, "utf8"), /const olivia_pbr olivia_surface/);
    const checkSource = unchanged(source);

    function reject(change, error) {
        writeFileSync(input, glb(change, reference));
        run("desktop-pbr", input, binary, error);
        checkBinary();
    }
    reject(doc => delete doc.meshes[0].primitives[0].material, /material reference/);
    reject(doc => doc.materials[2].normalTexture = { index: 0 }, /Polished copper.*normalTexture/);
    reject(doc => doc.materials[1].pbrMetallicRoughness.roughnessFactor = 1.1, /Ceramic.*roughness/);
    reject(doc => doc.materials[0].pbrMetallicRoughness.baseColorTexture.index = -1, /Chart.*texture reference/);
    reject(doc => doc.samplers[0].wrapS = 33071, /Chart.*wrapping/);
    reject((doc, bin) => bin[doc.bufferViews[4].byteOffset + 50] ^= 1, /Chart.*CRC/);
    reject((doc, bin) => {
        const image = bin.subarray(doc.bufferViews[4].byteOffset);
        image.writeUInt32BE(4096, 16);
        image.writeUInt32BE(crc32(image.subarray(12, 29)), 29);
    }, /Chart.*dimensions/);
    reject((doc, bin) => bin.writeFloatLE(0, 56), /unit normal/);
    reject((doc, bin) => bin.writeFloatLE(Infinity, 96), /texture coordinates/);
    // A chart index cannot address the first sphere before rebasing.
    reject((doc, bin) => bin.writeUInt16LE(4, 128), /out of range/);

    for (const [offset, value, error] of [[draws, 3, /draw range/], [draws + 8, 1, /draw texture/],
                                          [draws + 32, 0x7fc00000, /roughness/], [maps + 8, 9, /mip/],
                                          [maps + 16, bytes - 4, /mip/]]) {
        const invalid = Buffer.from(mesh);
        invalid.writeUInt32LE(value, offset);
        writeFileSync(input, invalid);
        run("c", input, source, error);
        checkSource();
    }
    writeFileSync(input, mesh.subarray(0, -4));
    run("c", input, source, /mip/);
    checkSource();

    writeFileSync(input, glb(doc => {
        doc.meshes[0].primitives[1].material = 0;
    }, reference));
    run("desktop-pbr", input, binary);
    assert.equal(readFileSync(binary).readUInt32LE(24), 2, "Repeated materials should share textures");
    writeFileSync(input, glb(doc => {
        doc.materials[0] = {};
    }, reference));
    run("desktop-pbr", input, binary);
    run("c", binary, source);
    assert.match(readFileSync(source, "utf8"), /\.textures = NULL/);
}

function checkPng() {
    function chunk(tag, data) {
        const result = Buffer.alloc(data.length + 12);
        result.writeUInt32BE(data.length);
        result.write(tag, 4);
        data.copy(result, 8);
        result.writeUInt32BE(crc32(result.subarray(4, -4)), result.length - 4);
        return result;
    }
    function png(raw, metadata = []) {
        return Buffer.concat([Buffer.from("89504e470d0a1a0a", "hex"),
                              chunk("IHDR", Buffer.from("00000002000000040806000000", "hex")),
                              ...metadata, chunk("IDAT", deflateSync(Buffer.from(raw))),
                              chunk("IEND", Buffer.alloc(0))]);
    }
    // Four RGBA rows filtered with Sub, Up, Average and Paeth.
    const raw = [1, 10, 20, 30, 40, 10, 10, 10, 10,
                 2, 10, 10, 10, 10, 10, 10, 10, 10,
                 3, 20, 20, 20, 20, 10, 10, 10, 10,
                 4, 10, 10, 10, 10, 10, 10, 10, 10];
    const { pixels } = texture(png(raw), 0, 44);
    assert.deepEqual(texture(png(raw, [chunk("sRGB", Buffer.of(3))]), 0, 44).pixels, pixels);
    assert.throws(() => texture(png(raw, [chunk("FAKE", Buffer.of(0))]), 0, 44), /Unsupported PNG chunk/);
    assert.deepEqual([...pixels.subarray(16, 32)], [30, 35, 40, 45, 40, 47, 55, 62,
                                                    40, 45, 50, 55, 50, 57, 65, 72]);
    assert.throws(() => texture(png(raw), 0, 43), /budget/);
    assert.throws(() => texture(png([...raw, 0]), 0, 44), { code: "ERR_BUFFER_TOO_LARGE" });
    assert.throws(() => texture(png(raw.slice(0, -1)), 0, 44), /stream/);
}

try {
    writeFileSync(input, marker);
    run("desktop", input, binary);
    const mesh = readFileSync(binary);
    assert.deepEqual(mesh.subarray(0, 4), Buffer.from("OMSH"));
    assert.deepEqual([4, 8, 12, 16].map(offset => mesh.readUInt32LE(offset)), [1, 1, 38, 204]);
    assert.deepEqual(mesh.subarray(20), payload);
    const checkBinary = unchanged(binary);
    run("desktop", input, binary);
    run("web", input, binary);
    run("unknown", input, binary, /Usage/);
    run("desktop", input, input, /different files/);
    assert.deepEqual(readFileSync(input), marker);
    checkBinary();

    function reject(file, error) {
        writeFileSync(input, file);
        run("desktop", input, binary, error);
        checkBinary();
    }
    reject(Buffer.alloc(3 * 1024 * 1024 + 1), /3 MiB/);
    reject(marker.subarray(0, -1), /truncated/);
    const malformed = Buffer.from(marker);
    malformed.writeUInt32LE(0xfffffffc, 12);
    reject(malformed, /JSON chunk/);
    reject(glb(doc => doc.nodes[0].translation = [1, 0, 0]), /translation/);
    reject(glb(doc => doc.accessors[0].componentType = 5123), /position accessor/);
    reject(glb(doc => doc.accessors[0].count = 65536), /vertex count/);
    reject(glb(doc => doc.accessors[1].count -= 1), /index count/);
    reject(glb(doc => doc.accessors[1].count = 1048578), /index count/);
    reject(glb(doc => doc.bufferViews[0].byteStride = 16), /byteStride/);
    reject(glb(doc => doc.bufferViews[1].byteOffset += 4), /buffer view/);
    reject(glb(doc => doc.buffers[0].byteLength -= 4), /buffer length/);
    reject(glb(doc => doc.accessors[0].min[0] = 0), /bounds/);
    reject(glb((doc, bytes) => bytes.writeFloatLE(NaN, 0)), /Non-finite/);
    reject(glb((doc, bytes) => bytes.writeUInt16LE(38, 456)), /out of range/);

    run("c", binary, source);
    const checkSource = unchanged(source);
    run("c", binary, source);
    checkSource();
    function rejectMesh(file, error) {
        writeFileSync(input, file);
        run("c", input, source, error);
        checkSource();
    }
    for (const [offset, value, error] of [[0, 0, /header/], [4, 3, /version/], [8, 0, /layout/],
                                          [12, 0, /vertex count/], [16, 1, /index count/],
                                          [20, 0x7f800000, /Non-finite/], [476, 38, /out of range/]]) {
        const invalid = Buffer.from(mesh);
        invalid.writeUInt32LE(value, offset);
        rejectMesh(invalid, error);
    }
    rejectMesh(mesh.subarray(0, -1), /length/);
    rejectMesh(Buffer.concat([mesh, Buffer.alloc(1)]), /length/);

    // One fewer triangle leaves two padding bytes in the GLB only.
    writeFileSync(input, glb((doc, bytes) => {
        doc.accessors[1].count -= 3;
        doc.bufferViews[1].byteLength -= 6;
        doc.buffers[0].byteLength -= 6;
        bytes.fill(0, doc.buffers[0].byteLength);
    }));
    run("desktop", input, binary);
    const shorter = readFileSync(binary);
    assert.equal(shorter.readUInt32LE(16), 201);
    assert.deepEqual(shorter.subarray(20), payload.subarray(0, -6));
    run("c", binary, source);
    checkPng();
    checkPbr();
} finally {
    rmSync(directory, { recursive: true, force: true });
}
