struct VSInput {
    [[vk::location(0)]] float3 inPosition : POSITION;
};

struct DirLight {
    float4 direction;
    float4 color;
    float4 ambient;
};

struct UniformBuffer {
    float4x4 view;
    float4x4 proj;
    DirLight light;
    float3 camPos;
};

struct ObjBufferObject {
    float4x4 model;
};

struct PushConstants {
    uint objectIndex;
};
[[vk::push_constant]] PushConstants push;

[[vk::binding(0, 0)]] ConstantBuffer<UniformBuffer> ubo;
[[vk::binding(1, 0)]] StructuredBuffer<ObjBufferObject> objectSSBO;

[shader("vertex")]
float4 vertMain(VSInput input) : SV_Position {
    float4x4 model = objectSSBO[push.objectIndex].model;
    return mul(ubo.proj, mul(ubo.view, mul(model, float4(input.inPosition, 1.0))));
}

[shader("fragment")]
float4 fragMain() : SV_TARGET {
    return float4(0.0, 1.0, 0.0, 1.0);
}
