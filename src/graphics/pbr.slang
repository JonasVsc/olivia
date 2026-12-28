struct Camera {
    float4 row0;
    float4 row1;
    float4 row2;
    float4 row3;
    float4 eye;
};

struct Material {
    float4 base;
    float4 factors; // metallic, roughness, unused, unused
};

#ifdef WEBGPU
[[vk::binding(0, 0)]] ConstantBuffer<Camera> camera;
[[vk::binding(1, 0)]] ConstantBuffer<Material> surface;
#else
struct Constants {
    Camera camera;
    Material surface;
};
[[vk::push_constant]] ConstantBuffer<Constants> draw;
#define camera draw.camera
#define surface draw.surface
#endif
[[vk::binding(2, 0)]] Texture2D<float4> baseColor;
[[vk::binding(3, 0)]] Texture2D<float4> metallicRoughness;
[[vk::binding(4, 0)]] SamplerState filtering;

struct Vertex {
    float4 position : SV_Position;
    float3 world : TEXCOORD0;
    float3 normal : TEXCOORD1;
    float2 uv : TEXCOORD2;
};

[shader("vertex")]
Vertex vertexMain(float3 position : POSITION, float3 normal : NORMAL, float2 uv : TEXCOORD0) {
    float4 p = float4(position, 1);
    Vertex output;
    output.position = float4(dot(camera.row0, p), dot(camera.row1, p),
                             dot(camera.row2, p), dot(camera.row3, p));
    output.world = position;
    output.normal = normal;
    output.uv = uv;
    return output;
}

float3 direction(float3 v) {
    return v * rsqrt(max(dot(v, v), 1e-16));
}

// Smith G1(x) / (2x). Cancel the BRDF denominator before evaluating at grazing angles.
float visibility(float x, float alpha2) {
    return 1 / (x + sqrt(alpha2 + (1 - alpha2) * x * x));
}

float srgb(float x) {
    return x <= 0.0031308 ? 12.92 * x : 1.055 * pow(x, 1.0 / 2.4) - 0.055;
}

[shader("fragment")]
float4 fragmentMain(Vertex input) : SV_Target {
    float3 base = surface.base.rgb * baseColor.Sample(filtering, input.uv).rgb;
    float2 factors = surface.factors.xy * metallicRoughness.Sample(filtering, input.uv).bg;
    float metallic = factors.x;
    float roughness = max(0.045, factors.y);
    float3 n = direction(input.normal);
    float3 v = direction(camera.eye.xyz - input.world);
    float3 l = normalize(float3(1, 1, 2));
    float nl = saturate(dot(n, l));
    float nv = saturate(dot(n, v));
    if (nl == 0 || nv == 0) {
        return float4(0, 0, 0, 1);
    }

    const float pi = 3.14159265;
    float3 h = direction(v + l);
    float nh = saturate(dot(n, h));
    float alpha = roughness * roughness;
    float alpha2 = alpha * alpha;
    float d = nh * nh * (alpha2 - 1) + 1;
    float ggx = alpha2 / (pi * d * d);
    float smith = visibility(nl, alpha2) * visibility(nv, alpha2);
    float3 f0 = lerp(float3(0.04), base, metallic);
    float3 fresnel = f0 + (1 - f0) * pow(1 - saturate(dot(v, h)), 5.0);
    float3 diffuse = (1 - fresnel) * (1 - metallic) * base / pi;
    float3 radiance = 3 * nl * (diffuse + fresnel * ggx * smith);
    float3 mapped = radiance / (1 + radiance);
    return float4(srgb(mapped.r), srgb(mapped.g), srgb(mapped.b), 1);
}
