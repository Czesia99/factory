struct VSInput {
    [[vk::location(0)]] float3 inPosition : POSITION;
    [[vk::location(1)]] float3 inNormal : NORMAL;
    [[vk::location(2)]] float2 inTexCoord : TEXCOORD0;
    [[vk::location(3)]] float4 inTangent : TANGENT;
};

struct DirLight {
    float4 direction;
    float4 color;
    float4 ambient;
};

struct UniformBuffer
{
    float4x4 view;
    float4x4 proj;
    DirLight light;
    float3 camPos;

    float4 boundsMin;
    float4 boundsMax;
};

[[vk::binding(0, 0)]] ConstantBuffer<UniformBuffer> ubo;
struct ObjectData {
    float4x4 model;
};
[[vk::binding(1, 0)]] StructuredBuffer<ObjectData> objectBuffer;

struct PushConstants {
    uint objectIndex;
};
[[vk::push_constant]] PushConstants push;

struct VSOutput {
    float4 pos : SV_Position;
    float3 worldPos;
    float3 normal;
    float4 tangent;
    float2 fragTexCoord;
};

[shader("vertex")]
VSOutput vertMain(VSInput input) {
    VSOutput output;

    ObjectData obj = objectBuffer[push.objectIndex];

    // // Calculate World Position
    float4 worldPos = mul(obj.model, float4(input.inPosition, 1.0));
    output.worldPos = worldPos.xyz;

    // // Calculate Screen Position
    output.pos = mul(ubo.proj, mul(ubo.view, worldPos));

    // // Calculate Normal and Tangent in World Space
    float3x3 normalMatrix = (float3x3)obj.model;
    output.normal = normalize(mul(normalMatrix, input.inNormal));
    output.tangent = float4(normalize(mul(normalMatrix, input.inTangent.xyz)), input.inTangent.w);

    output.fragTexCoord = input.inTexCoord;
    return output;
}

[[vk::binding(0, 1)]] Sampler2D diffuseMap;
[[vk::binding(1, 1)]] Sampler2D metallic;
[[vk::binding(2, 1)]] Sampler2D roughnessMap;
[[vk::binding(3, 1)]] Sampler2D normalMap;

[shader("fragment")]
float4 fragMain(VSOutput vertIn) : SV_TARGET
{
    return float4(255, 255, 255, 255);
}
