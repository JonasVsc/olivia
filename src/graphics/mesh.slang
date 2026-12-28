struct Transform {
    float4 row0;
    float4 row1;
    float4 row2;
    float4 row3;
};

#ifdef WEBGPU
[[vk::binding(0, 0)]]
#else
[[vk::push_constant]]
#endif
ConstantBuffer<Transform> camera;

struct Vertex {
    float4 position : SV_Position;
    float objectZ : TEXCOORD0;
};

[shader("vertex")]
Vertex vertexMain(float3 position : POSITION) {
    float4 p = float4(position, 1);
    Vertex output;
    output.position = float4(dot(camera.row0, p), dot(camera.row1, p),
                             dot(camera.row2, p), dot(camera.row3, p));
    output.objectZ = position.z;
    return output;
}

[shader("fragment")]
float4 fragmentMain(Vertex input) : SV_Target {
    float3 orange = float3(1.0, 0.55, 0.12);
    float3 blue = float3(0.16, 0.55, 1.0);
    return float4(input.objectZ > 0 ? orange : blue, 1);
}
