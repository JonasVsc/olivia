struct Transform {
    float4 centerScale;
};

#ifdef WEBGPU
[[vk::binding(0, 0)]]
#else
[[vk::push_constant]]
#endif
ConstantBuffer<Transform> player;

struct Vertex {
    float4 position : SV_Position;
    float3 color : COLOR0;
};

[shader("vertex")]
Vertex vertexMain(uint id : SV_VulkanVertexID) {
    static const float2 points[] = { float2(0, 1), float2(-1, -1), float2(1, -1) };
    static const float3 colors[] = {
        float3(0.96, 1.00, 0.70),
        float3(0.12, 0.95, 0.74),
        float3(0.16, 0.55, 1.00)
    };
    Vertex output;
    float2 p = player.centerScale.xy + points[id] * player.centerScale.zw;
    output.position = float4(p, 0, 1);
    output.color = colors[id];
    return output;
}

[shader("fragment")]
float4 fragmentMain(Vertex input) : SV_Target {
    return float4(input.color, 1);
}
