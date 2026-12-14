// DreamWave - Ocean Caustics (Classic DreamScene Vibe, HLSL ps_5_0)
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

float CausticPattern(float2 p, float t) {
    float2 i = p;
    float c = 1.0;
    float inten = 0.045;
    [unroll]
    for (int n = 0; n < 4; ++n) {
        float nt = t * (1.0 - (2.4 / float(n + 1)));
        i = p + float2(cos(nt - i.x) + sin(nt + i.y), sin(nt - i.y) + cos(nt + i.x));
        c += 1.0 / max(length(float2(p.x / (sin(i.x + nt) / inten), p.y / (cos(i.y + nt) / inten))), 0.001);
    }
    c /= 4.0;
    c = 1.15 - pow(saturate(c), 1.4);
    return pow(saturate(abs(c)), 7.5);
}

float4 PSMain(PSInput input) : SV_TARGET {
    float2 uv = input.uv;
    float aspect = uResolution.x / max(uResolution.y, 1.0);
    float t = uTime * 0.45;
    float intensity = uBgTop.a;
    float bubbles = uBgBottom.a;
    float angle = uWavePrimary.a;
    float scale = max(uWaveSecondary.a, 0.25);
    float thick = max(uParticleColor.a, 0.25);

    float3 col = lerp(uBgTop.rgb, uBgBottom.rgb, pow(1.0 - uv.y, 0.9));

    float2 p = Rotate2D((uv - 0.5) * float2(aspect, 1.0), angle) * (3.8 / scale);
    float caust = CausticPattern(p, t);
    float caustSoft = CausticPattern(p * 0.72 + 1.3, t * 0.75);

    // Sunlit volumetric rays from the surface
    float ray = 0.5 + 0.5 * sin((uv.x * aspect * 3.5 + uv.y * 1.4) + sin(t * 0.7) * 0.6);
    float rayFade = pow(1.0 - uv.y, 1.6) * ray;

    col += uWaveSecondary.rgb * (caustSoft * 0.55 + rayFade * 0.35) * intensity;
    col += uWavePrimary.rgb * pow(caust, 1.0 / thick) * 0.85 * intensity;

    // Gentle rising underwater bubbles
    if (bubbles > 0.001) {
        float2 bp = float2(uv.x * aspect, uv.y) * 11.0;
        bp.y += t * 1.1;
        float2 id = floor(bp);
        float2 gv = frac(bp) - 0.5;
        float rnd = Hash21(id + 9.2);
        if (rnd > 0.76) {
            gv.x += sin(t * 2.0 + rnd * 20.0) * 0.16;
            float d = length(gv);
            float ring = smoothstep(0.11, 0.08, d) * smoothstep(0.03, 0.08, d);
            float dotCore = smoothstep(0.08, 0.01, d) * 0.35;
            col += uParticleColor.rgb * (ring * 0.7 + dotCore) * bubbles * 0.65;
        }
    }

    float dither = (Hash21(input.pos.xy + frac(t)) - 0.5) / 255.0;
    return float4(saturate(col + dither), 1.0);
}
