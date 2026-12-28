import assert from "node:assert/strict";
import { readFile } from "node:fs/promises";

const { instance } = await WebAssembly.instantiate(await readFile(process.argv[2]));
const { memory, frame } = instance.exports;
const pointer = frame(0, 0, 0, 960, 540);
const t = new Float32Array(memory.buffer, pointer, 4);
assert.equal(t[0], 0);
assert.equal(t[1], 0);
assert.ok(Math.abs(t[2] - 0.0675) < 1e-6);
assert.ok(Math.abs(t[3] - 0.12) < 1e-6);
for (let i = 0; i < 60; ++i) {
    assert.equal(frame(1 / 60, 2 | 4, 0, 960, 540), pointer);
}
assert.ok(Math.abs(t[0] + t[2] - 1) < 1e-6);
assert.ok(Math.abs(t[1] + t[3] - 1) < 1e-6);
frame(1 / 15, 0, 1 | 8, 540, 960);
assert.ok(t[0] < 1 - t[2] && t[1] < 1 - t[3]);
assert.ok(Math.abs(t[2] - 0.12) < 1e-6);
assert.ok(Math.abs(t[0] - (1 - t[2]) * 119 / 120) < 1e-6);
