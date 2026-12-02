// Anime-style lighting adapted from ZaneAtega/Three-js-Anime-Shader.
#ifndef ANIME_OUTLINE
#define ANIME_OUTLINE 0
#endif

struct VSInput {
    [[vk::location(0)]] float3 position : POSITION;
    [[vk::location(1)]] float3 normal : NORMAL;
    [[vk::location(2)]] float2 uv : TEXCOORD0;
};

struct VSOutput {
    float4 position : SV_Position;
    float3 worldPos : TEXCOORD0;
    float3 normal : TEXCOORD1;
    float2 uv : TEXCOORD2;
};

struct DirLight {
    float4 direction;
    float4 color;
    float4 ambient;
};

struct UniformBuffer {
    column_major float4x4 view;
    column_major float4x4 proj;
    DirLight light;
    float3 camPos;
};

struct ObjectData {
    column_major float4x4 model;
};

struct PushConstants {
    uint objectIndex;
};

[[vk::binding(0, 0)]] ConstantBuffer<UniformBuffer> ubo;
[[vk::binding(1, 0)]] StructuredBuffer<ObjectData> objectBuffer;
[[vk::binding(0, 1)]] Sampler2D diffuseMap;
[[vk::push_constant]] PushConstants push;

// The current material layout binds textures, but no per-material uniforms.
static const float4 baseColor = float4(1.0);
static const bool hasTexture = true;
static const float alphaCutoff = 0.0;

static const float3 lightTint = float3(1.0);
static const float3 rimTint = float3(1.0);
static const float3 ambientTint = float3(1.0);
static const float3 shadowTint = float3(1.5);
static const float tintStrength = 2.0;
static const float glossiness = 1.0;
static const float specularStrength = 0.25;
static const float specThreshold = 0.5;
static const float rimAmount = 0.75;
static const float shadowThreshold = 0.7;
static const float shadowSoftness = 0.001;
static const float saturation = 1.2;
static const float counterExposure = 0.5;
static const float gammaExponent = 1.0; // The sRGB swapchain handles encoding.
static const float skinSaturationBoost = 2.0;
static const bool skinMaskDebug = false;

static const float outlineThickness = 0.001;
static const float outlineDarkness = 0.5;
static const float outlineLightInfluence = 0.5;
static const float outlineMaxBrightness = 1.0;
static const float3 LUM = float3(0.2126, 0.7152, 0.0722);

[shader("vertex")]
VSOutput vertMain(VSInput input)
{
    float3 p = input.position;
#if ANIME_OUTLINE
    p += normalize(input.normal) * outlineThickness;
#endif

    float4x4 model = objectBuffer[push.objectIndex].model;
    float4 world = mul(model, float4(p, 1.0));
    VSOutput output;
    output.worldPos = world.xyz;
    output.normal = normalize(mul((float3x3)model, input.normal));
    output.uv = input.uv;
    output.position = mul(ubo.proj, mul(ubo.view, world));
    return output;
}

float3 adjustSat(float3 color, float amount)
{
    return lerp(float3(dot(color, LUM)), color, amount);
}

// Hajime Uchimura's GT tonemap.
float gtTonemap(float x)
{
    const float P = 1.0;
    const float m = 0.22;
    const float l = 0.40;
    const float a = 1.0;
    const float c = 1.33;
    const float l0 = (P - m) * l / a;
    const float S0 = m + l0;
    const float S1 = m + a * l0;
    const float C2 = a * P / (P - S1);
    float shoulder = P - (P - S1) * exp(-C2 * (x - S0) / P);
    float linear = m + a * (x - m);
    float toe = m * pow(max(x, 0.0) / m, c);
    float w0 = 1.0 - smoothstep(0.0, m, x);
    float w2 = x < (m + l) ? 0.0 : 1.0;
    return toe * w0 + linear * (1.0 - w0 - w2) + shoulder * w2;
}

[shader("fragment")]
float4 fragMain(VSOutput input) : SV_Target
{
    float4 albedo = baseColor;
    if (hasTexture)
        albedo *= diffuseMap.Sample(input.uv);
    if (alphaCutoff > 0.0 && albedo.a < alphaCutoff)
        discard;

    float3 color = albedo.rgb;
    float warmth = color.r - max(color.g, color.b);
    float yellow = color.g - color.b;
    float skinMask = smoothstep(0.0, 0.05, warmth) * smoothstep(-0.02, 0.03, yellow);
    if (skinMaskDebug)
        return float4(skinMask, 0.0, 0.0, 1.0);
    float3 diffuseColor = adjustSat(color, lerp(1.0, skinSaturationBoost, skinMask));

    float3 N = normalize(input.normal);
    float3 L = -normalize(ubo.light.direction.xyz); // Engine stores the ray direction.
    float3 V = normalize(ubo.camPos - input.worldPos);
    float3 H = normalize(L + V);
    float3 lightColor = ubo.light.color.rgb * ubo.light.color.a;
    float intensity = clamp(ubo.light.ambient.a, 0.0, 1.25);
    float boosted = intensity * 4.0;
    float ambientGain = 1.25 * boosted / (1.25 + boosted);
    float3 ambientColor = ubo.light.ambient.rgb * ambientGain;

    float rawNdotL = saturate(dot(N, L));
    float band = smoothstep(shadowThreshold - shadowSoftness, shadowThreshold + shadowSoftness, rawNdotL);
    float3 direct = lightColor * band * adjustSat(lightTint, tintStrength);

    float specRaw = pow(saturate(dot(N, H)), 1000.0 / max(glossiness, 1.0));
    float specBand = smoothstep(specThreshold - 0.02, specThreshold + 0.02, specRaw);
    float fresnel = 0.04 + 0.96 * pow(1.0 - saturate(dot(H, V)), 5.0);
    float3 specular = specBand * band * lightColor * fresnel * specularStrength;

    float rimRaw = (1.0 - saturate(dot(V, N))) * pow(rawNdotL, 0.2);
    float rim = smoothstep(rimAmount - 0.01, rimAmount + 0.01, rimRaw);
    float3 lighting = direct + specular + rim * lightColor * adjustSat(rimTint, tintStrength);

#if ANIME_OUTLINE
    float3 outline = diffuseColor * outlineDarkness;
    outline *= lerp(float3(1.0), lighting, outlineLightInfluence);
    // return float4(min(float3(outlineMaxBrightness), outline), 1.0);
    return float4(0.0, 0.0, 0.0, 1.0);
#else
    float3 lit = diffuseColor * (ambientColor * adjustSat(ambientTint, tintStrength) + lighting);
    lit *= lerp(float3(1.0), adjustSat(shadowTint, tintStrength), 1.0 - band);
    lit *= counterExposure;
    float3 graded = adjustSat(float3(gtTonemap(lit.r), gtTonemap(lit.g), gtTonemap(lit.b)), saturation);
    if (gammaExponent > 1.001)
        graded = pow(max(graded, float3(0.0)), float3(1.0 / gammaExponent));
    return float4(graded, albedo.a);
#endif
}
