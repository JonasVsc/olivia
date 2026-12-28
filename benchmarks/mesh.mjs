// Offline alternatives for the viewer's 68 triangles. Never reorder the
// production mesh on the basis of the simulated cache alone.
import assert from "node:assert/strict";
import { readFileSync, writeFileSync } from "node:fs";

const file = readFileSync(process.argv[2]);
const vertices = file.readUInt32LE(12), indices = file.readUInt32LE(16);
assert.deepEqual([file.toString("ascii", 0, 4), file.readUInt32LE(4), file.readUInt32LE(8),
                  vertices, indices, file.length], ["OMSH", 1, 1, 38, 204, 884]);
const positions = Array.from({ length: vertices }, (_, i) =>
    [0, 1, 2].map(axis => file.readFloatLE(20 + i * 12 + axis * 4)));
const offset = 20 + vertices * 12;
const triangles = Array.from({ length: indices / 3 }, (_, i) =>
    [0, 1, 2].map(corner => file.readUInt16LE(offset + i * 6 + corner * 2)));

function order(greedy) {
    const pending = triangles.slice(), result = [], cache = [];
    let misses = 0;
    while (pending.length) {
        let next = 0;
        if (greedy) {
            // Break ties in export order. Quadratic search for this small fixture.
            const scores = pending.map(t => t.filter(i => cache.includes(i)).length);
            next = scores.indexOf(Math.max(...scores));
        }
        const [triangle] = pending.splice(next, 1);
        result.push(triangle);
        for (const i of triangle) {
            const hit = cache.indexOf(i);
            if (hit < 0) ++misses;
            else cache.splice(hit, 1);
            cache.unshift(i);
            if (cache.length > 16) cache.pop();
        }
    }
    console.log(greedy ? "Greedy" : "Export", misses, "LRU misses");
    return result;
}

const original = order(false), candidate = order(true);
assert.notDeepEqual(original, candidate);
assert.deepEqual(candidate.slice().sort(), original.slice().sort());
candidate.flat().forEach((i, n) => file.writeUInt16LE(i, offset + n * 2));
writeFileSync(process.argv[3], file, { flag: "wx" });

// Quantize independently between each axis's two float32 extrema.
const errors = positions.map(() => []);
for (let axis = 0; axis < 3; ++axis) {
    const values = positions.map(p => p[axis]);
    const min = Math.min(...values), step = (Math.max(...values) - min) / 65535;
    values.forEach((v, i) => {
        const code = Math.round((v - min) / step);
        errors[i].push(min + code * step - v);
    });
}
console.log("uint32 index file bytes", file.length + indices * 2);
console.log("uint16 position file bytes", file.length + 24 - vertices * 6,
            "max error (m)", Math.max(...errors.map(e => Math.hypot(...e))));
