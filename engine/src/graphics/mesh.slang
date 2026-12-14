// Matches the packed position, normal and UV fields of graphics::Vertex.
struct Vertex
{
    float4 positionNormalX;
    float4 normalYZUV;
};

struct InstanceData
{
    float4 rotation;
    float3 position;
    uint color;
    float3 scale;
    uint bottomColor;
    float3 inverseScale;
    uint unlit;
};

struct DrawConstants
{
    Vertex* vertices;
    InstanceData* instances;
    float4 viewProjection[4];
};

[[vk::push_constant]] ConstantBuffer<DrawConstants> draw;

struct VertexOutput
{
    float4 position : SV_Position;
    float3 normal : NORMAL;
    float3 color : COLOR;
    nointerpolation uint unlit : TEXCOORD0;
};

float3 linearColor(uint rgb)
{
    float3 c = float3((rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255) / 255.0;
    return select(c <= 0.04045, c / 12.92, pow((c + 0.055) / 1.055, 2.4));
}

float3 rotateVector(float4 q, float3 v)
{
    float3 t = 2.0 * cross(q.xyz, v);
    return v + q.w * t + cross(q.xyz, t);
}

[shader("vertex")]
VertexOutput vertexMain(uint index : SV_VulkanVertexID, uint instanceIndex : SV_VulkanInstanceID)
{
    Vertex vertex = draw.vertices[index];
    InstanceData instance = draw.instances[instanceIndex];
    float3 p = vertex.positionNormalX.xyz;
    float3 n = float3(vertex.positionNormalX.w, vertex.normalYZUV.xy);

    VertexOutput output;
    float3 world = rotateVector(instance.rotation, p * instance.scale) + instance.position;
    output.position = draw.viewProjection[0] * world.x + draw.viewProjection[1] * world.y + draw.viewProjection[2] * world.z + draw.viewProjection[3];
    output.normal = rotateVector(instance.rotation, n * instance.inverseScale);
    output.color = lerp(linearColor(instance.color), linearColor(instance.bottomColor), saturate(vertex.normalYZUV.w));
    output.unlit = instance.unlit;
    return output;
}

[shader("fragment")]
float4 fragmentMain(VertexOutput input) : SV_Target
{
    if (input.unlit != 0)
        return float4(input.color, 1.0);

    float3 normal = input.normal * rsqrt(max(dot(input.normal, input.normal), 1e-12));
    float diffuse = saturate(dot(normal, normalize(float3(0.4, 0.8, 0.6))));
    return float4(input.color * (0.18 + 0.82 * diffuse), 1.0);
}
