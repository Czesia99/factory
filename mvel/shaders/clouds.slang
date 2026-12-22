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
};

struct MaterialParams
{
    float4 boundsMin;
    float4 boundsMax;
    float4 cloudOffsetScale;
    float4 densityParams;
}

[[vk::binding(0, 0)]] ConstantBuffer<UniformBuffer> ubo;
struct ObjectData {
    float4x4 model;
};

[[vk::binding(1, 0)]] StructuredBuffer<ObjectData> objectBuffer;

[[vk::binding(1, 1)]] ConstantBuffer<MaterialParams> params;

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

// [[vk::binding(2, 1)]] Sampler2D roughnessMap;
// [[vk::binding(3, 1)]] Sampler2D normalMap;

float2 rayBoxDst(float3 boundsMin, float3 boundsMax, float3 rayOrigin, float3 rayDir)
{
    float3 t0 = (boundsMin - rayOrigin) / rayDir;
    float3 t1 = (boundsMax - rayOrigin) / rayDir;

    float3 tmin = min(t0, t1);
    float3 tmax = max(t0, t1);

    float dstA = max(max(tmin.x, tmin.y), tmin.z);
    float dstB = min(tmax.x, min(tmax.y, tmax.z));

    float dstToBox = max(0, dstA);
    float dstInsideBox = max(0, dstB - dstToBox);

    return float2(dstToBox, dstInsideBox);
}

#define PI 3.14159265359

float GetIntegerNoise(float2 p)
{
    p = 53.7 * frac(
                   p * 0.3183099 + float2(0.71, 0.113)
    );

    return frac(p.x * p.y * (p.x + p.y));
}

float Hash(float f)
{
    return frac(sin(f) * 43758.5453);
}

float Hash21(float2 v)
{
    return Hash(dot(v, float2(253.14, 453.74)));
}

float Hash31(float3 v)
{
    return Hash(dot(v, float3(253.14, 453.74, 183.3)));
}

float3 Random3D(float3 p)
{
    float3 h = float3(
        dot(p, float3(127.1, 311.7, 217.3)),
        dot(p, float3(269.5, 183.3, 431.1)),
        dot(p, float3(365.6, 749.9, 323.7))
    );

    return frac(sin(h) * 437158.5453);
}

float2 Rotate2D(float2 v, float theta)
{
    float c = cos(theta);
    float s = sin(theta);

    return float2(
        c * v.x - s * v.y,
        s * v.x + c * v.y
    );
}

float4 GetWorleyNoise3D(float3 uvw)
{
    float3 p = floor(uvw);

    float4 res = float4(1.0, 1.0, 1.0, 1.0);

    for (int x = -1; x <= 1; ++x)
    {
        for (int y = -1; y <= 1; ++y)
        {
            for (int z = -1; z <= 1; ++z)
            {
                float3 gp = p + float3(x, y, z);

                float3 v = Random3D(gp);
                float3 diff = gp + v - uvw;

                float d = length(diff);

                if (d < res.x)
                {
                    res.xyz = float3(d, res.x, res.y);
                }
                else if (d < res.y)
                {
                    res.xyz = float3(res.x, d, res.y);
                }
                else if (d < res.z)
                {
                    res.z = d;
                }

                res.w = Hash31(gp);
            }
        }
    }

    return res;
}

float fBMWorley(float3 x, float lacunarity, float gain, int numOctaves)
{
    float total = 0.0;
    float frequency = 1.0;
    float amplitude = 1.0;
    float totalAmplitude = 0.0;

    for (int i = 0; i < numOctaves; ++i)
    {
        totalAmplitude += amplitude;

        float4 n = GetWorleyNoise3D(x * frequency);
        total += amplitude * n.x;

        frequency *= lacunarity;
        amplitude *= gain;
    }

    return totalAmplitude > 0.0 ? total / totalAmplitude : 0.0;
}

float sampleDensity(float3 position)
{
    float3 uvw = position * params.cloudOffsetScale.w + params.cloudOffsetScale.xyz;

    float n = fBMWorley(uvw, 2.0, 0.5, 2);

    return max(0.0, n - params.densityParams.x) * max(0.0, params.densityParams.y);
}

[shader("fragment")]
float4 fragMain(VSOutput vertIn) : SV_TARGET
{
    float4 color = float4(1.0);

    float3 rayOrigin = ubo.camPos;
    float3 rayDir = normalize(vertIn.worldPos - rayOrigin);

    float2 rayBoxInfo = rayBoxDst(params.boundsMin.xyz, params.boundsMax.xyz, rayOrigin, rayDir);
    float dstToBox = rayBoxInfo.x;
    float dstInsideBox = rayBoxInfo.y;

    int NumSteps = 24;
    float dstTravelled = 0;
    float stepSize = dstInsideBox / NumSteps;
    // float dstLimit = min(depth - dstToBox, dstInsideBox);
    float dstLimit = dstInsideBox;

    float totalDensity = 0;
    while (dstTravelled < dstLimit)
    {
        float3 rayPos = rayOrigin + rayDir * (dstToBox + dstTravelled);
        totalDensity += sampleDensity(rayPos) * stepSize;
        dstTravelled += stepSize;
    }
    float absorption = 1.0; // À ajuster selon l'échelle de ta scène.
    float transmittance = exp(-max(totalDensity, 0.0) * absorption);
    float alpha = 1.0 - transmittance;

    float3 cloudColor = float3(1.0, 1.0, 1.0);
    return float4(cloudColor, alpha);

}
