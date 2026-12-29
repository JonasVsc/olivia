// The C23 core owns widget state and writes a generation, count and
// packed instances. Preserve the buffer between frames with no changes.
function prepareUI(device, format, game) {
    const module = device.createShaderModule({ code: `@ui_wgsl@` });
    const blend = { srcFactor: "src-alpha", dstFactor: "one-minus-src-alpha" };
    const pipeline = device.createRenderPipeline({
        layout: "auto",
        vertex: { module, entryPoint: "vertexMain", buffers: [{
            arrayStride: 24, stepMode: "instance", attributes: [
                { format: "sint32x4", offset: 0, shaderLocation: 0 },
                { format: "uint32x2", offset: 16, shaderLocation: 1 }
            ]
        }] },
        primitive: { topology: "triangle-strip" },
        depthStencil: mesh ? {
            format: "depth24plus", depthWriteEnabled: false, depthCompare: "always"
        } : undefined,
        fragment: { module, entryPoint: "fragmentMain", targets: [{
            format, blend: { color: blend, alpha: { ...blend, srcFactor: "one" } }
        }] }
    });
    const atlas = device.createTexture({
        size: [8, 128], format: "r32uint",
        usage: GPUTextureUsage.TEXTURE_BINDING | GPUTextureUsage.COPY_DST
    });
    device.queue.writeTexture({ texture: atlas }, view(game, Uint32Array, game.ui_atlas(), 1024),
                              { bytesPerRow: 32 }, [8, 128]);
    const windowSize = device.createBuffer({
        size: 16, usage: GPUBufferUsage.UNIFORM | GPUBufferUsage.COPY_DST
    });
    const group = device.createBindGroup({
        layout: pipeline.getBindGroupLayout(0), entries: [
            { binding: 0, resource: { buffer: windowSize } },
            { binding: 1, resource: atlas.createView() }
        ]
    });
    const capacity = 8192;
    const instances = device.createBuffer({
        size: capacity * 24, usage: GPUBufferUsage.VERTEX | GPUBufferUsage.COPY_DST
    });
    const header = view(game, Uint32Array, game.ui_data(), 2);
    const data = view(game, Uint32Array, header.byteOffset + 8, capacity * 6);
    const scale = new Float32Array(4);
    let generation, width, height;

    function pointer(event, kind) {
        if (!event.isPrimary || (kind !== 1 && event.button !== 0)) return;
        const rect = canvas.getBoundingClientRect();
        if (!rect.width || !rect.height) return;
        if (kind === 2) canvas.setPointerCapture(event.pointerId);
        game.ui_event(kind, Math.floor((event.clientX - rect.left) * canvas.width / rect.width),
                      Math.floor((event.clientY - rect.top) * canvas.height / rect.height));
    }
    canvas.addEventListener("pointermove", e => pointer(e, 1));
    canvas.addEventListener("pointerdown", e => pointer(e, 2));
    canvas.addEventListener("pointerup", e => pointer(e, 3));
    canvas.addEventListener("pointerleave", () => game.ui_event(1, -1, -1));
    canvas.addEventListener("pointercancel", () => game.ui_event(6, 0, 0));
    addEventListener("blur", () => game.ui_event(6, 0, 0));
    document.addEventListener("visibilitychange", () => game.ui_event(6, 0, 0));
    addEventListener("keydown", event => {
        if (event.ctrlKey || event.metaKey || event.altKey) return;
        if (event.code !== "Tab" && event.code !== "Enter") return;
        if (!event.repeat) game.ui_event(event.code === "Tab" ? 4 : 5, 0, 0);
        event.preventDefault();
    });

    return pass => {
        const count = header[1];
        if (!count) return;
        if (count > capacity) throw new Error("Invalid UI instance count.");
        if (width !== canvas.width || height !== canvas.height) {
            width = canvas.width;
            height = canvas.height;
            scale[0] = 2 / width;
            scale[1] = -2 / height;
            device.queue.writeBuffer(windowSize, 0, scale);
        }
        if (generation !== header[0]) {
            device.queue.writeBuffer(instances, 0, data, 0, count * 6);
            generation = header[0];
        }
        pass.setPipeline(pipeline);
        pass.setBindGroup(0, group);
        pass.setVertexBuffer(0, instances);
        pass.draw(4, count);
    };
}
