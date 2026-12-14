// DreamWave - Aurora Borealis Curtains (HLSL ps_5_0)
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
    p = frac(p * float2(234.34, 435.345));
    p += dot(p, p + 34.23);
    return frac(p.x * p.y);
}

float2 Rotate2D(float2 p, float a) {
    float s = sin(a), c = cos(a);
    return float2(p.x * c - p.y * s, p.x * s + p.y * c);
}

float4 PSMain(PSInput input) : SV_TARGET {
    float2 uv = input.uv;
    float aspect = uResolution.x / max(uResolution.y, 1.0);
    float t = uTime * 0.6;
    float intensity = uBgTop.a;
    float starDensity = uBgBottom.a;
    float angle = uWavePrimary.a;
    float scale = max(uWaveSecondary.a, 0.25);
    float thick = max(uParticleColor.a, 0.25);

    float3 col = lerp(uBgTop.rgb, uBgBottom.rgb, pow(uv.y, 1.1));
    float2 p = Rotate2D(float2((uv.x - 0.5) * aspect, 0.5 - uv.y), angle) / scale;
    p.y += 0.5;

    float3 auroraCol = 0.0;
    [unroll]
    for (int i = 0; i < 4; ++i) {
        float fi = (float)i;
        float sway = sin(p.x * (1.8 + fi * 0.55) + t * (0.7 + fi * 0.15) + fi * 1.7) * 0.18
                   + cos(p.x * (3.1 - fi * 0.3) - t * 0.45 + fi * 2.3) * 0.08;
        float baseH = 0.34 + fi * 0.07 + sway;
        float curtain = smoothstep(baseH - 0.08 * thick, baseH + 0.04 * thick, p.y)
                      * exp(-max(0.0, p.y - baseH) * ((4.2 - fi * 0.4) / thick));
        float streaks = 0.65 + 0.35 * sin(p.x * (14.0 + fi * 5.0) + sway * 10.0 + t * 1.1);
        float band = curtain * streaks * (0.42 - fi * 0.06);
        float3 bandColor = lerp(uWavePrimary.rgb, uWaveSecondary.rgb, saturate((p.y - baseH) * 2.2 + fi * 0.18));
        auroraCol += bandColor * band;
    }

    col += auroraCol * intensity;

    if (starDensity > 0.001) {
        float2 sp = float2(uv.x * aspect, uv.y) * 26.0;
        float2 id = floor(sp);
        float2 gv = frac(sp) - 0.5;
        float rnd = Hash21(id);
        if (rnd > 0.84) {
            float star = smoothstep(0.09, 0.01, length(gv));
            float twinkle = 0.55 + 0.45 * sin(t * 2.8 + rnd * 40.0);
            col += uParticleColor.rgb * star * twinkle * starDensity * (1.0 - uv.y * 0.6) * 0.7;
        }
    }

    float dither = (Hash21(input.pos.xy + frac(t)) - 0.5) / 255.0;
    return float4(saturate(col + dither), 1.0);
}
