import assert from "node:assert/strict";

// Accept only the supported Blender export layout. Never discard an
// unhandled transform, extension, attribute or additional primitive.
export function fields(value, ...allowed) {
    assert(value && typeof value === "object" && !Array.isArray(value), "Expected object");
    for (const key of Object.keys(value)) {
        assert(allowed.includes(key), `Unsupported field: ${key}`);
    }
    return value;
}

export function one(items) {
    assert(Array.isArray(items) && items.length === 1, "Expected one item");
    return items[0];
}

export function payloadSize(vertices, indices) {
    assert(Number.isInteger(vertices) && vertices > 0 && vertices <= 65535, "Invalid vertex count");
    assert(Number.isInteger(indices) && indices > 0 && indices <= 1048576 && indices % 3 === 0,
           "Invalid index count");
    return vertices * 12 + indices * 2;
}

export function validate(bytes, vertices, indices, triangles = bytes.subarray(12 * vertices), position) {
    const min = [Infinity, Infinity, Infinity], max = [-Infinity, -Infinity, -Infinity];
    for (let i = 0; i < vertices * 3; ++i) {
        const x = bytes.readFloatLE(i * 4);
        assert(Number.isFinite(x), `Non-finite position component ${i}`);
        min[i % 3] = Math.min(min[i % 3], x);
        max[i % 3] = Math.max(max[i % 3], x);
    }
    for (let i = 0; i < indices; ++i) {
        assert(triangles.readUInt16LE(i * 2) < vertices, `Index ${i} out of range`);
    }
    if (position) {
        assert(Array.isArray(position.min) && Array.isArray(position.max) &&
               position.min.length === 3 && position.max.length === 3 &&
               min.every((x, i) => x === position.min[i] && max[i] === position.max[i]),
               "Position bounds do not match");
    }
}
