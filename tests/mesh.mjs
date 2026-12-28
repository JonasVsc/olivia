import assert from "node:assert/strict";
import { spawnSync } from "node:child_process";
import { mkdtempSync, readFileSync, rmSync, statSync, utimesSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { fileURLToPath } from "node:url";

const tool = fileURLToPath(new URL("../tools/mesh.mjs", import.meta.url));
const marker = readFileSync(process.argv[2]);
const end = 20 + marker.readUInt32LE(12);
const payload = marker.subarray(end + 8);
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
function glb(change) {
    const doc = JSON.parse(marker.subarray(20, end).toString());
    const bytes = Buffer.from(payload);
    change(doc, bytes);
    const json = Buffer.from(JSON.stringify(doc));
    const padded = Buffer.alloc(Math.ceil(json.length / 4) * 4, 0x20);
    json.copy(padded);
    const length = Math.ceil(doc.buffers[0].byteLength / 4) * 4;
    const file = Buffer.concat([marker.subarray(0, 20), padded, marker.subarray(end, end + 8),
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
    for (const [offset, value, error] of [[0, 0, /header/], [4, 2, /version/], [8, 0, /layout/],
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
} finally {
    rmSync(directory, { recursive: true, force: true });
}
