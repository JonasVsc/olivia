struct Window {
    float2 scale;
    float2 padding;
};

#ifdef WEBGPU
[[vk::binding(0, 0)]]
#else
[[vk::push_constant]]
#endif
ConstantBuffer<Window> window;
[[vk::binding(1, 0)]]
Texture2D<uint> atlas;

struct Vertex {
    float4 position : SV_Position;
    float2 uv : TEXCOORD0;
    nointerpolation uint glyph : TEXCOORD1;
    float4 color : COLOR0;
};

[shader("vertex")]
Vertex vertexMain(uint id : SV_VulkanVertexID, int4 rect : POSITION, uint2 data : TEXCOORD0) {
    Vertex v;
    float2 corner = float2(id & 1, id >> 1);
    float2 offset = corner * float2(rect.zw);
    v.position = float4((float2(rect.xy) + offset) * window.scale + float2(-1, 1), 0, 1);
    uint bits = data.y;
    v.glyph = bits & 255;
    v.uv = (offset + float2((bits >> 8) & 255, (bits >> 16) & 255)) / max(1u, bits >> 24);
    uint c = data.x;
    v.color = float4((c >> 16) & 255, (c >> 8) & 255, c & 255, c >> 24) / 255.0;
    return v;
}

[shader("fragment")]
float4 fragmentMain(Vertex input) : SV_Target {
    if (input.glyph != 0) {
        uint2 pixel = min(uint2(input.uv), uint2(4, 7));
        uint mask = atlas.Load(int3(pixel.y, input.glyph, 0));
        if ((mask & (16u >> pixel.x)) == 0) {
            discard;
        }
    }
    return input.color;
}
