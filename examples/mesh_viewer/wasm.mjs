import assert from "node:assert/strict";
import { readFile } from "node:fs/promises";

const { instance } = await WebAssembly.instantiate(await readFile(process.argv[2]));
const { memory, frame, positions, indices, vertex_count, index_count } = instance.exports;
const prepared = await readFile(process.argv[3]);
const pbr = prepared.readUInt32LE(4) === 2;
assert.equal(Boolean(instance.exports.normal_uv), pbr);
const pointer = frame(0, 0, 0, 960, 540);
assert.ok(pointer, "valid first frame");
assert.equal(Boolean(instance.exports.scene_error), Boolean(process.argv[4]));

// Compute expected placement from the project, independently of the Wasm
// decoder. Resolve by ID even if the mesh precedes its ancestors.
const scene = process.argv[4] && await readFile(process.argv[4]);
const nodes = new Map();
if (scene) {
    for (let i = 48; i < scene.length; i += 40) {
        nodes.set(scene.readUInt32LE(i), {
            parent: scene.readUInt32LE(i + 4),
            local: [24, 28, 32, 36].map(offset => scene.readFloatLE(i + offset))
        });
    }
}
function world(id) {
    if (!id) return [0, 0, 0, 1];
    const { parent, local } = nodes.get(id);
    const base = world(parent);
    return local.map((v, i) => Math.fround((i < 3 ? base[i] : 0) + Math.fround(v * base[3])));
}
const [x, y, z, scale] = world(scene && scene.readUInt32LE(12));
const t = new Float32Array(memory.buffer, pointer, pbr ? 20 : 16);
const initial = t.slice();
const xyz = new Float32Array(memory.buffer, positions(), 3 * vertex_count());
const triangles = new Uint16Array(memory.buffer, indices(), index_count());
const original = [xyz.slice(), triangles.slice()];
assert.equal(vertex_count(), prepared.readUInt32LE(12));
assert.equal(index_count(), prepared.readUInt32LE(16));
assert.ok(xyz.every(Number.isFinite));
assert.ok(triangles.every(i => i < vertex_count()));

function checkStorage() {
    let offset = pbr ? 28 : 20;
    function compare(address, length) {
        assert.ok(address > 0);
        assert.deepEqual(Buffer.from(memory.buffer, address, length),
                         prepared.subarray(offset, offset + length));
        offset += length;
    }
    compare(positions(), xyz.byteLength);
    if (pbr) {
        const { normal_uv, draw_count, texture_count, draw_range, texture_info } = instance.exports;
        assert.equal(draw_count(), prepared.readUInt32LE(20));
        assert.equal(texture_count(), prepared.readUInt32LE(24));
        compare(normal_uv(), vertex_count() * 20);
        for (let i = 0; i < draw_count(); i++) compare(draw_range(i), 40);
        for (let i = 0; i < texture_count(); i++) compare(texture_info(i), 20);
        for (let i = 0; i < texture_count(); i++) {
            const [size, pixels] = new Uint32Array(memory.buffer, texture_info(i) + 16, 2);
            compare(pixels, size);
        }
        assert.equal(draw_range(-1), 0);
        assert.equal(draw_range(draw_count()), 0);
        assert.equal(texture_info(-1), 0);
        assert.equal(texture_info(texture_count()), 0);
    }
    compare(indices(), triangles.byteLength);
    assert.equal(offset, prepared.length);
}
checkStorage();

function close(actual, expected, name, magnitude = 1) {
    assert.ok(Math.abs(actual - expected) <= 1e-5 * Math.max(magnitude, Math.abs(expected)),
              `${name}: expected ${expected}, got ${actual}`);
}

function clip(row, x, y, z) {
    const i = row * 4;
    return t[i] * x + t[i + 1] * y + t[i + 2] * z + t[i + 3];
}

const sx = Math.sqrt(3) * 540 / 960;
close(t[3], sx * x, "center x");
close(t[7], Math.sqrt(3) * y, "center y");
close(clip(2, 0, 0, (1.65 - z) / scale), 0, "near depth", 1 + Math.abs(z));
close(clip(2, 0, 0, (-8.25 - z) / scale), 10, "far depth", 1 + Math.abs(z));
if (pbr) {
    assert.equal(instance.exports.draw_count(), 4);
    assert.equal(instance.exports.texture_count(), 2);
} else {
    assert.equal(vertex_count(), 38);
    assert.equal(index_count(), 204);
    const tip = xyz.findIndex((x, i) => i % 3 === 0 && x === 0 &&
        xyz[i + 1] === Math.fround(0.28) && xyz[i + 2] === 0.25);
    assert.ok(tip >= 0 && triangles.includes(tip / 3), "indexed arrow tip");
    close(clip(1, ...xyz.subarray(tip, tip + 3)), (y + 0.28 * scale) * Math.sqrt(3), "tip height");
    close(clip(0, 0.5, 0, -0.25), (x + 0.5 * scale) * sx, "plaque edge");
    close(clip(3, 0.5, 0, -0.25), 1.75 - z + 0.25 * scale, "plaque distance");
    if (scale === 1 && !x && !y && !z) {
        const tipPosition = xyz.subarray(tip, tip + 3);
        close(clip(1, ...tipPosition) / clip(3, ...tipPosition), 0.28 * Math.sqrt(3) / 1.5,
              "tip above center");
        close(clip(0, 0.5, 0, -0.25) * 960 / clip(3, 0.5, 0, -0.25),
              540 * Math.sqrt(3) / 4, "plaque width in pixels");
    }
}

const left = 1, right = 2, up = 4, down = 8;
for (let i = 1; i <= 480; ++i) {
    assert.equal(frame(1 / 120, right, 0, 960, 540), pointer);
    const angle = i * Math.PI / 240;
    close(t[12], -Math.sin(angle) * scale, `forward x at tick ${i}`);
    close(t[14], -Math.cos(angle) * scale, `forward z at tick ${i}`);
    close(t[15], 1.75 - x * Math.sin(angle) - z * Math.cos(angle), "orbit distance",
          1 + Math.abs(x) + Math.abs(z));
    if (pbr) {
        close(t[16], (1.75 * Math.sin(angle) - x) / scale, "eye x", 1 + 1 / scale);
        close(t[17], -y / scale, "eye y");
        close(t[18], (1.75 * Math.cos(angle) - z) / scale, "eye z", 1 + 1 / scale);
        assert.equal(t[19], 1);
    }
}
assert.deepEqual(t, initial);
frame(1 / 15, left | right | up | down, 0, 960, 540);
frame(1 / 15, up, right, 0, 540);
frame(1 / 15, down, right, 960, 0);
assert.deepEqual(t, initial);
frame(1 / 240, 0, left, 960, 540);
assert.deepEqual(t, initial);
frame(1 / 240, 0, 0, 960, 540);
close(t[12], scale * Math.sin(Math.PI / 240), "buffered tap");
frame(1 / 120, right, 0, 960, 540);
assert.deepEqual(t, initial);
for (let i = 0; i < 15; ++i) {
    frame(1 / 15, up | right, 0, 540, 960);
}
const limit = 75 * Math.PI / 180;
close(t[13], -scale * Math.sin(limit), "upper stop");
close(t[12], -scale * Math.cos(limit), "horizontal component at upper stop");
close(t[2], -scale * Math.sqrt(3) * 960 / 540, "portrait aspect");
for (let i = 0; i < 30; ++i) {
    frame(1 / 15, down, 0, 540, 960);
}
close(t[13], scale * Math.sin(limit), "lower stop");
if (pbr) close(t[17], (-1.75 * Math.sin(limit) - y) / scale, "lower eye", 1 + 1 / scale);

assert.equal(memory.buffer, t.buffer);
assert.equal(positions(), xyz.byteOffset);
assert.equal(indices(), triangles.byteOffset);
assert.deepEqual([xyz, triangles], original);
checkStorage();

if (instance.exports.ui_data) {
    const { ui_event, ui_data, ui_atlas, ui_bounds } = instance.exports;
    const offset = ui_data();
    const header = new Uint32Array(memory.buffer, offset, 2);
    assert.ok(header[1] > 0 && header[1] <= 8192);
    assert.ok(offset + 8 + header[1] * 24 <= memory.buffer.byteLength);
    assert.ok(ui_atlas() > 0 && ui_atlas() + 4096 <= memory.buffer.byteLength);
    function pressReset() {
        const bounds = ui_bounds(3, 0);
        assert.ok(bounds, "HUD_RESET");
        const [x, y, w, h] = new Int32Array(memory.buffer, bounds, 4);
        assert.ok(w > 0 && h > 0);
        ui_event(2, x + (w >> 1), y + (h >> 1));
    }
    assert.equal(ui_bounds(0, 0), 0);
    pressReset();
    frame(0, 0, 0, 960, 540);
    assert.notDeepEqual(t, initial, "discard old click on resize");
    frame(0, 0, 0, 0, 0);
    assert.equal(header[1], 0, "no stale quads");
    frame(0, 0, 0, 960, 540);
    pressReset();
    ui_event(1, 400, 210);
    ui_event(3, 400, 210);
    frame(0, 0, 0, 960, 540);
    assert.deepEqual(t, initial, "button reset");
    const before = header[0];
    frame(0, 0, 0, 960, 540);
    assert.equal(header[0], before, "idle generation");
    for (let i = 0; i < 15; i++) frame(1 / 15, right, 0, 960, 540);
    assert.notEqual(header[0], before);
    const quads = new Uint32Array(memory.buffer, offset + 8, header[1] * 6);
    const text = Array.from(quads).filter((word, i) => i % 6 === 5 && word)
        .map(word => String.fromCharCode(word & 255)).join("");
    assert.ok(text.includes("90.00"), text);
    ui_event(6, 0, 0);
    frame(0, 0, 0, 960, 540);
    ui_event(4, 0, 0);
    ui_event(5, 0, 0);
    assert.equal(frame(0, 0, 0, 960, 540), pointer);
    assert.deepEqual(t, initial, "keyboard reset");
    assert.equal(ui_data(), offset);
}
