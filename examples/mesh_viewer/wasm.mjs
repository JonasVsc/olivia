import assert from "node:assert/strict";
import { readFile } from "node:fs/promises";

const { instance } = await WebAssembly.instantiate(await readFile(process.argv[2]));
const { memory, frame, positions, indices, vertex_count, index_count } = instance.exports;
const pointer = frame(0, 0, 0, 960, 540);
const t = new Float32Array(memory.buffer, pointer, 16);
const initial = t.slice();
const xyz = new Float32Array(memory.buffer, positions(), 3 * vertex_count());
const triangles = new Uint16Array(memory.buffer, indices(), index_count());
const original = [xyz.slice(), triangles.slice()];
assert.equal(vertex_count(), 38);
assert.equal(index_count(), 204);
assert.ok(xyz.every(Number.isFinite));
assert.ok(triangles.every(i => i < vertex_count()));
const prepared = await readFile(process.argv[3]);
assert.deepEqual(Buffer.from(memory.buffer, xyz.byteOffset, xyz.byteLength),
                 prepared.subarray(20, 20 + xyz.byteLength));
assert.deepEqual(Buffer.from(memory.buffer, triangles.byteOffset, triangles.byteLength),
                 prepared.subarray(20 + xyz.byteLength));

function close(actual, expected, name) {
    assert.ok(Math.abs(actual - expected) <= 1e-5, `${name}: expected ${expected}, got ${actual}`);
}

function project(row, x, y, z) {
    const dot = i => t[i] * x + t[i + 1] * y + t[i + 2] * z + t[i + 3];
    return dot(row * 4) / dot(12);
}

close(project(0, 0, 0, 0), 0, "center x");
close(project(1, 0, 0, 0), 0, "center y");
close(project(2, 0, 0, 1.65), 0, "near depth");
close(project(2, 0, 0, -8.25), 1, "far depth");
const tip = xyz.findIndex((x, i) => i % 3 === 0 && x === 0 &&
    xyz[i + 1] === Math.fround(0.28) && xyz[i + 2] === 0.25);
assert.ok(tip >= 0 && triangles.includes(tip / 3), "indexed arrow tip");
close(project(1, ...xyz.subarray(tip, tip + 3)), 0.28 * Math.sqrt(3) / 1.5, "tip above center");
close(project(0, 0.5, 0, -0.25) * 960, 540 * Math.sqrt(3) / 4, "plaque width in pixels");

const left = 1, right = 2, up = 4, down = 8;
for (let i = 1; i <= 480; ++i) {
    assert.equal(frame(1 / 120, right, 0, 960, 540), pointer);
    const angle = i * Math.PI / 240;
    close(t[12], -Math.sin(angle), `forward x at tick ${i}`);
    close(t[14], -Math.cos(angle), `forward z at tick ${i}`);
    close(t[15], 1.75, "orbit radius");
}
assert.deepEqual(t, initial);
frame(1 / 15, left | right | up | down, 0, 960, 540);
frame(1 / 15, up, right, 0, 540);
frame(1 / 15, down, right, 960, 0);
assert.deepEqual(t, initial);
frame(1 / 240, 0, left, 960, 540);
assert.deepEqual(t, initial);
frame(1 / 240, 0, 0, 960, 540);
close(t[12], Math.sin(Math.PI / 240), "buffered tap");
frame(1 / 120, right, 0, 960, 540);
assert.deepEqual(t, initial);
for (let i = 0; i < 15; ++i) {
    frame(1 / 15, up | right, 0, 540, 960);
}
const limit = 75 * Math.PI / 180;
close(t[13], -Math.sin(limit), "upper stop");
close(t[12], -Math.cos(limit), "horizontal component at upper stop");
close(t[2], -Math.sqrt(3) * 960 / 540, "portrait aspect");
for (let i = 0; i < 30; ++i) {
    frame(1 / 15, down, 0, 540, 960);
}
close(t[13], Math.sin(limit), "lower stop");

assert.equal(memory.buffer, t.buffer);
assert.equal(positions(), xyz.byteOffset);
assert.equal(indices(), triangles.byteOffset);
assert.deepEqual([xyz, triangles], original);
