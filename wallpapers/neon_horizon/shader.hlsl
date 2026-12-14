// DreamWave - Synthwave Horizon Grid (HLSL ps_5_0)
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
    p = frac(p * float2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return frac(p.x * p.y);
}

float2 Rotate2D(float2 p, float a) {
    float s = sin(a), c = cos(a);
    return float2(p.x * c - p.y * s, p.x * s + p.y * c);
}

float4 PSMain(PSInput input) : SV_TARGET {
    float2 uv = input.uv;
    float aspect = uResolution.x / max(uResolution.y, 1.0);
    float t = uTime;
    float intensity = uBgTop.a;
    float starDensity = uBgBottom.a;
    float angle = uWavePrimary.a;
    float scale = max(uWaveSecondary.a, 0.25);
    float thick = max(uParticleColor.a, 0.25);

    float2 p = Rotate2D(float2((uv.x - 0.5) * aspect, 0.5 - uv.y), angle);
    float horizon = -0.04;

    // Sky gradient + horizon glow
    float skyT = saturate((p.y - horizon) * 1.8);
    float3 col = lerp(uBgBottom.rgb, uBgTop.rgb, skyT);
    float horizGlow = exp(-abs(p.y - horizon) * (10.0 / thick));
    col += uWavePrimary.rgb * horizGlow * 0.65 * intensity;

    // Retro sun disc above horizon
    float2 sunPos = float2(0.0, horizon + 0.19);
    float sunDist = length((p - sunPos) / (0.20 * scale));
    if (p.y > horizon && sunDist < 1.0) {
        float stripe = smoothstep(0.0, 0.12, sin((p.y - horizon) * 85.0 - t * 1.4) + 0.55 + (p.y - horizon) * 2.5);
        float3 sunCol = lerp(uWavePrimary.rgb, uParticleColor.rgb, saturate((p.y - horizon) * 2.6));
        float edge = smoothstep(1.0, 0.94, sunDist);
        col = lerp(col, sunCol * intensity, edge * stripe * 0.85);
    }

    // Perspective glowing grid below horizon
    if (p.y < horizon) {
        float depth = max(horizon - p.y, 0.004);
        float z = (0.35 * scale) / depth;
        float x = p.x * z;
        float gx = abs(frac(x * 1.2 + 0.5) - 0.5);
        float gz = abs(frac(z * 0.9 - t * 0.85) - 0.5);

        float lineW = 0.032 * thick;
        float lineX = smoothstep(lineW, 0.0, gx);
        float lineZ = smoothstep(lineW * 1.2, 0.0, gz);
        float grid = max(lineX, lineZ);

        float fade = exp(-depth * 2.2) * saturate(depth * 18.0);
        float3 gridCol = lerp(uWaveSecondary.rgb, uWavePrimary.rgb, saturate(depth * 1.8));
        col += gridCol * grid * (0.35 + 0.95 * fade) * intensity;
    } else if (starDensity > 0.001) {
        float2 sp = float2(uv.x * aspect, uv.y) * 28.0;
        float2 id = floor(sp);
        float2 gv = frac(sp) - 0.5;
        float rnd = Hash21(id);
        if (rnd > 0.85) {
            float star = smoothstep(0.08, 0.01, length(gv));
            float tw = 0.5 + 0.5 * sin(t * 2.4 + rnd * 50.0);
            col += uParticleColor.rgb * star * tw * starDensity * 0.7;
        }
    }

    float dither = (Hash21(input.pos.xy + frac(t)) - 0.5) / 255.0;
    return float4(saturate(col + dither), 1.0);
}
