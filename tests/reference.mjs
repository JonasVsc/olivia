// Compare raw Vulkan UNORM captures with a web canvas or Blender viewport.
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";

const paths = process.argv.slice(2);
const mode = paths[0]?.startsWith("--") ? paths.shift() : "";
assert(paths.length === 3 && ["", "--copper", "--marker", "--placed"].includes(mode),
       "Usage: node tests/reference.mjs [--copper|--marker|--placed] game.ppm editor.ppm view.ppm");
const width = 960, height = 540;
const images = paths.map(path => {
    const raw = readFileSync(path);
    const start = raw.length - width * height * 3;
    assert(start > 0 && /^P6\s+960\s+540\s+255\s$/.test(raw.toString("ascii", 0, start)), path);
    return raw.subarray(start);
});
const rgb = (image, x, y) => {
    const start = 3 * (width * y + x);
    return [...image.subarray(start, start + 3)];
};
const foreground = (a, i) => a[i] !== 5 || a[i + 1] !== 7 || a[i + 2] !== 14;

function compare(a, b) {
    let pixels = 0, failed = 0, max = 0;
    for (let i = 0; i < a.length; i += 3) {
        if (!foreground(a, i) && !foreground(b, i)) continue;
        ++pixels;
        const delta = Math.max(Math.abs(a[i] - b[i]), Math.abs(a[i+1] - b[i+1]),
                               Math.abs(a[i+2] - b[i+2]));
        max = Math.max(max, delta);
        if (delta > 3) ++failed;
    }
    return { pixels, failed, max };
}

// Independent double-precision reference. Reconstruct the ray through
// the pixel center and use the flat chart's known normal (0, 0, 1).
const swatches = [
    "FF4848", "FF9024", "FFD839", "6AE06C", "30DDD2", "3F92FF", "876BFF", "EE5DB1",
    "FFFFFF", "DDDDDD", "B0B0B0", "808080", "4D4D4D", "202020", "481E5D", "1BA7EC"
];
const normalize = v => v.map(x => x / Math.hypot(...v));
const focal = height * Math.sqrt(3) / 2;
function expected(x, y, tile) {
    const light = normalize([1, 1, 2]);
    const eye = normalize([width / 2 - x - 0.5, y + 0.5 - height / 2, focal]);
    const half = normalize(light.map((l, i) => l + eye[i]));
    const vh = eye.reduce((sum, v, i) => sum + v * half[i], 0);
    const metal = (tile < 8 ? 32 : 128) / 255;
    const rough = (tile < 8 ? 160 : 96) / 255;
    const a2 = rough ** 4;
    const d = a2 / (Math.PI * (1 + (a2 - 1) * half[2] ** 2) ** 2);
    const mask = cos => 2 / (1 + Math.sqrt(1 + a2 * (cos ** -2 - 1)));
    const specular = d * mask(light[2]) * mask(eye[2]) / (4 * light[2] * eye[2]);
    return [...Buffer.from(swatches[tile], "hex")].map(byte => {
        const srgb = byte / 255;
        const base = srgb <= 0.04045 ? srgb / 12.92 : ((srgb + 0.055) / 1.055) ** 2.4;
        const f0 = metal * base + (1 - metal) * 0.04;
        const f = f0 + (1 - f0) * (1 - vh) ** 5;
        const lambert = base * (1 - metal) / Math.PI;
        const energy = 3 * light[2] * (lambert * (1 - f) + specular * f);
        const linear = energy / (1 + energy);
        return Math.round(255 * (linear <= 0.0031308 ? 12.92 * linear :
                                 1.055 * linear ** (1 / 2.4) - 0.055));
    });
}

for (let i = 1; i < images.length; ++i) {
    const result = compare(images[0], images[i]);
    console.log(paths[i], result);
    assert(result.pixels > 0 && result.failed * 100 <= result.pixels, "Foreground mismatch");
}
for (const [i, image] of images.entries()) {
    assert.deepEqual(rgb(image, 0, 0), [5, 7, 14], "clear color");
    if (mode === "--marker" || mode === "--placed") {
        const placed = mode === "--placed";
        const plaque = [];
        for (let x = 0; x < width; ++x) {
            if (rgb(image, x, 270)[2] >= 252) plaque.push(x);
        }
        const center = (plaque[0] + plaque.at(-1) + 1) / 2;
        const span = plaque.at(-1) - plaque[0] + 1;
        console.log(paths[i], { center, span });
        assert(Math.abs(center - (placed ? 542 : 480)) <= 2, "Plaque position");
        assert(Math.abs(span - (placed ? 125 : 234)) <= 2, "Plaque width");
        // The front face of the arrow is closer than the plaque.
        const [x, y, dx, dy] = placed ? [552, 295, 18, 34] : [480, 325, 40, 74];
        assert(rgb(image, x, 270 - dy)[0] >= 252, "Missing upward tip");
        assert(rgb(image, x + dx, y)[0] >= 252, "Missing right tab");
        assert(rgb(image, x - dx, y)[2] >= 252, "Unexpected left tab");
        continue;
    }
    let max = 0;
    for (let tile = 0; tile < 16; ++tile) {
        const x = Math.floor(width / 2 + ((tile % 8 + 0.5) * 0.33 - 1.32) * focal / 1.75);
        const y = Math.floor(height / 2 + (tile < 8 ? 0.37 : 0.59) * focal / 1.75);
        const actual = rgb(image, x, y);
        const target = expected(x, y, tile);
        const error = Math.max(...actual.map((v, k) => Math.abs(v - target[k])));
        assert(error <= 3, `${paths[i]} tile ${tile} expected ${target}, got ${actual}`);
        max = Math.max(max, error);
    }
    // Compare highlight spans at the same red-channel threshold.
    function bright(start, end) {
        let count = 0;
        for (let x = start; x < end; ++x) {
            if (rgb(image, x, 164)[0] > 150) ++count;
        }
        return count;
    }
    const smooth = bright(355, 605), rough = bright(625, 875);
    const [r, g, b] = rgb(image, 200, 200);
    console.log(paths[i], { chartMax: max, smooth, rough, ceramic: [r, g, b] });
    assert(g > r + 50 && b > r + 50, "Unexpected ceramic");
    if (mode === "--copper") {
        assert(smooth > 80 && rough > 80, "Expected two broad copper reflections");
    } else {
        assert(smooth > 0 && rough > smooth, "Unexpected finishes");
    }
}
