// DreamWave - Liquid Silk Plasma (HLSL ps_5_0)
cbuffer WallpaperParams : register(b0) {
    float2 uResolution;
    float  uTime;
    float  uSpeed;
    float4 uBgTop;
    float4 uBgBottom;
    float4 uWavePrimary;
    float4 uWaveSecondary;
    float4 uParticleColor;
};

struct PSInput {
    float4 pos : SV_POSITION;
    float2 uv  : TEXCOORD0;
};

float Hash21(float2 p) {
    p = frac(p * float2(127.1, 311.7));
    p += dot(p, p + 34.5);
    return frac(p.x * p.y);
}

float2 Rotate2D(float2 p, float a) {
    float s = sin(a), c = cos(a);
    return float2(p.x * c - p.y * s, p.x * s + p.y * c);
}

float4 PSMain(PSInput input) : SV_TARGET {
    float2 uv = input.uv;
    float aspect = uResolution.x / max(uResolution.y, 1.0);
    float t = uTime * 0.45;
    float intensity = uBgTop.a;
    float shimmer = uBgBottom.a;
    float angle = uWavePrimary.a;
    float scale = max(uWaveSecondary.a, 0.25);
    float thick = max(uParticleColor.a, 0.25);

    float2 p = Rotate2D((uv - 0.5) * float2(aspect, 1.0), angle) * (2.6 / scale);

    // Smooth domain-warped liquid folds
    [unroll]
    for (int i = 1; i <= 4; ++i) {
        float fi = (float)i;
        p.x += (0.45 / fi) * sin(fi * p.y * 1.4 + t * (1.1 + fi * 0.25) + fi);
        p.y += (0.45 / fi) * cos(fi * p.x * 1.3 - t * (0.9 + fi * 0.20) + fi * 1.7);
    }

    float waveA = 0.5 + 0.5 * sin(p.x * 1.5 + p.y * 1.2);
    float waveB = 0.5 + 0.5 * cos(p.x * 1.1 - p.y * 1.6 + t);
    float ridge = pow(saturate(1.0 - abs(sin(p.x + p.y))), 3.5 / thick);

    float3 baseBg = lerp(uBgTop.rgb, uBgBottom.rgb, saturate(uv.y));
    float3 fluid = lerp(uWaveSecondary.rgb, uWavePrimary.rgb, waveA);
    fluid = lerp(baseBg, fluid, saturate(0.35 + 0.55 * waveB) * intensity);

    // Glossy specular silk crest
    fluid += lerp(uWavePrimary.rgb, uParticleColor.rgb, 0.65) * ridge * (0.35 + 0.45 * shimmer) * intensity;

    fluid *= 1.0 - dot(uv - 0.5, uv - 0.5) * 0.30;
    float dither = (Hash21(input.pos.xy + frac(t)) - 0.5) / 255.0;
    return float4(saturate(fluid + dither), 1.0);
}
