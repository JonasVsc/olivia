// Inlined only for a PBR page. Check all borrowed wasm32 views before
// creating any GPU assets. The descriptors match the assertions in web.c.
function readSurface(game, vertexCount, indexCount) {
    const attributes = view(game, Float32Array, game.normal_uv(), vertexCount * 5);
    const drawCount = game.draw_count(), textureCount = game.texture_count();
    if (drawCount < 1 || drawCount > 256 || textureCount < 0 || textureCount > 256 ||
        !attributes.every(Number.isFinite)) {
        throw new Error("Invalid surface data.");
    }
    for (let i = 0; i < attributes.length; i += 5) {
        const x = attributes[i], y = attributes[i + 1], z = attributes[i + 2];
        const length2 = x * x + y * y + z * z;
        if (length2 < 0.99 * 0.99 || length2 > 1.01 * 1.01) {
            throw new Error("Invalid surface normal.");
        }
    }
    let total = 0;
    const dimension = n => n > 0 && n <= 2048 && !(n & (n - 1));
    const textures = Array.from({ length: textureCount }, (_, i) => {
        const [width, height, levels, srgb, bytes, offset] =
            view(game, Uint32Array, game.texture_info(i), 6);
        if (!dimension(width) || !dimension(height) || srgb > 1 ||
            (levels !== 1 && levels !== 1 + Math.log2(Math.max(width, height)))) {
            throw new Error("Invalid texture layout.");
        }
        const pixels = view(game, Uint8Array, offset, bytes);
        let size = 0;
        const mips = Array.from({ length: levels }, (_, level) => {
            const w = Math.max(1, width >> level), h = Math.max(1, height >> level);
            const start = size;
            size += w * h * 4;
            return { w, h, start };
        });
        total += size;
        if (size !== bytes || total > 32 * 1024 * 1024) {
            throw new Error("Invalid mip chain.");
        }
        return { width, height, srgb, pixels, mips };
    });
    const valid = (index, srgb) => index === 0xffffffff || textures[index]?.srgb === srgb;
    let next = 0;
    const draws = Array.from({ length: drawCount }, (_, i) => {
        const offset = game.draw_range(i) >>> 0;
        const [first, count, base, mr] = view(game, Uint32Array, offset, 10);
        const factors = view(game, Float32Array, offset + 16, 6);
        if (first !== next || !count || count % 3 || count > indexCount - first ||
            !valid(base, 1) || !valid(mr, 0) || factors[3] !== 1 ||
            !factors.every(x => x >= 0 && x <= 1)) {
            throw new Error("Invalid material or draw range.");
        }
        next += count;
        return { first, count, base, mr, factors };
    });
    if (next !== indexCount) throw new Error("Incomplete draw ranges.");
    return { attributes, textures, draws };
}

function bindMaterials(device, surface, layout, camera, upload) {
    function image({ width, height, srgb, pixels, mips }) {
        const texture = device.createTexture({
            size: [width, height], mipLevelCount: mips.length,
            format: srgb ? "rgba8unorm-srgb" : "rgba8unorm",
            usage: GPUTextureUsage.TEXTURE_BINDING | GPUTextureUsage.COPY_DST
        });
        mips.forEach(({ w, h, start }, mipLevel) => {
            device.queue.writeTexture({ texture, mipLevel }, pixels,
                { offset: start, bytesPerRow: w * 4 }, [w, h]);
        });
        return texture.createView();
    }
    const textures = surface.textures.map(image);
    const white = image({ width: 1, height: 1, pixels: new Uint8Array(4).fill(255),
                          mips: [{ w: 1, h: 1, start: 0 }] });
    const sampler = device.createSampler({
        addressModeU: "repeat", addressModeV: "repeat",
        minFilter: "linear", magFilter: "linear", mipmapFilter: "linear"
    });
    return surface.draws.map(({ first, count, base, mr, factors }) => {
        const values = new Float32Array(8);
        values.set(factors);
        const buffer = upload(values, GPUBufferUsage.UNIFORM);
        const group = device.createBindGroup({ layout, entries: [
            { binding: 0, resource: { buffer: camera } },
            { binding: 1, resource: { buffer } },
            { binding: 2, resource: textures[base] ?? white },
            { binding: 3, resource: textures[mr] ?? white },
            { binding: 4, resource: sampler }
        ] });
        return { first, count, group };
    });
}
