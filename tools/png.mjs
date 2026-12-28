import assert from "node:assert/strict";
import zlib from "node:zlib";

// A power-of-two chain may reach one texel in one dimension before the other.
export function mipLayout(width, height, baseOnly = false) {
    for (const size of [width, height]) {
        assert(size && size <= 2048 && !(size & (size - 1)), "Invalid texture dimensions");
    }
    let levels = 1, size = width * height * 4;
    while (!baseOnly && (width > 1 || height > 1)) {
        width = Math.max(1, width / 2);
        height = Math.max(1, height / 2);
        size += width * height * 4;
        ++levels;
    }
    return { levels, size };
}

function paeth(a, b, c) {
    const p = a + b - c;
    const x = Math.abs(p - a), y = Math.abs(p - b), z = Math.abs(p - c);
    if (x <= y && x <= z) return a;
    return y <= z ? b : c;
}

function unfilter(bytes, pixels, width, height, channels) {
    let src = 0, dst = 0;
    const stride = width * channels + 1;
    for (let y = 0; y < height; ++y) {
        const filter = bytes[src++];
        assert(filter <= 4, "Unsupported PNG filter");
        for (let x = 0; x < width; ++x) {
            for (let i = 0; i < channels; ++i) {
                const a = x ? bytes[src - channels] : 0;
                const b = y ? bytes[src - stride] : 0;
                const c = x && y ? bytes[src - stride - channels] : 0;
                if (filter === 1) bytes[src] += a;
                if (filter === 2) bytes[src] += b;
                if (filter === 3) bytes[src] += (a + b) >> 1;
                if (filter === 4) bytes[src] += paeth(a, b, c);
                pixels[dst++] = bytes[src++];
            }
            if (channels === 3) pixels[dst++] = 255;
        }
    }
}

const linear = Array.from({ length: 256 }, (_, i) => {
    const x = i / 255;
    return x <= 0.04045 ? x / 12.92 : ((x + 0.055) / 1.055) ** 2.4;
});

function encode(x) {
    return Math.round(255 * (x <= 0.0031308 ? 12.92 * x : 1.055 * x ** (1 / 2.4) - 0.055));
}

function mipmaps(pixels, width, height, srgb) {
    // Reduce each 2x2 footprint. Repeat the sole column or row for 1D levels.
    let src = 0, dst = width * height * 4;
    while (width > 1 || height > 1) {
        const right = width > 1 ? 4 : 0, down = height > 1 ? width * 4 : 0;
        for (let y = 0; y < height; y += 2) {
            for (let x = 0; x < width; x += 2) {
                for (let i = 0; i < 4; ++i) {
                    const k = src + 4 * (y * width + x) + i;
                    const a = pixels[k], b = pixels[k + right];
                    const c = pixels[k + down], d = pixels[k + down + right];
                    pixels[dst++] = srgb && i < 3
                        ? encode((linear[a] + linear[b] + linear[c] + linear[d]) / 4)
                        : Math.round((a + b + c + d) / 4);
                }
            }
        }
        src += width * height * 4;
        width = Math.max(1, width / 2);
        height = Math.max(1, height / 2);
    }
}

// Only the embedded, non-interlaced RGB8/RGBA8 subset used by the exporter.
// The material slot determines the transfer function, never PNG metadata.
export function texture(file, srgb, remaining) {
    assert(file.subarray(0, 8).equals(Buffer.from("89504e470d0a1a0a", "hex")), "Invalid PNG signature");
    let offset = 8;
    function chunk() {
        assert(offset + 12 <= file.length, "Truncated PNG");
        const start = offset + 4, end = start + 4 + file.readUInt32BE(offset);
        assert(end + 4 <= file.length, "Truncated PNG chunk");
        assert(zlib.crc32(file.subarray(start, end)) === file.readUInt32BE(end), "Invalid PNG CRC");
        offset = end + 4;
        return { tag: file.toString("latin1", start, start + 4), data: file.subarray(start + 4, end) };
    }
    const { tag, data } = chunk();
    assert(tag === "IHDR" && data.length === 13 && data[8] === 8 && [2, 6].includes(data[9]) &&
           !data[10] && !data[11] && !data[12], "Expected non-interlaced RGB8 or RGBA8 PNG");
    const width = data.readUInt32BE(0), height = data.readUInt32BE(4);
    const { levels, size } = mipLayout(width, height);
    assert(size <= remaining, "Texture budget exceeded");
    // Blender adds these ancillary chunks when packing a painted image.
    // Verify their CRCs but never inflate an embedded profile or apply it.
    const metadata = new Set(["cICP", "iCCP", "sRGB", "gAMA", "cHRM", "eXIf", "oFFs", "pHYs"]);
    const blocks = [];
    for (;;) {
        const { tag, data } = chunk();
        if (tag === "IEND") {
            assert(!data.length && offset === file.length && blocks.length, "Invalid PNG end");
            break;
        }
        if (!blocks.length && metadata.delete(tag)) continue;
        assert(tag === "IDAT" && blocks.length < 4096, "Unsupported PNG chunk or too many chunks");
        blocks.push(data);
    }
    const channels = data[9] === 2 ? 3 : 4;
    const length = (width * channels + 1) * height;
    const compressed = Buffer.concat(blocks);
    const { buffer, engine } = zlib.inflateSync(compressed, { maxOutputLength: length, info: true });
    assert(buffer.length === length && engine.bytesWritten === compressed.length, "Invalid PNG stream");
    const pixels = Buffer.alloc(size);
    unfilter(buffer, pixels, width, height, channels);
    mipmaps(pixels, width, height, srgb);
    return { width, height, levels, srgb, pixels };
}
