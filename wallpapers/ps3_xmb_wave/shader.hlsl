// DreamWave - Authentic PS3 XMB Silk Wave & Sparkles (HLSL ps_5_0)
cbuffer WallpaperParams : register(b0) {
    float2 uResolution;
    float  uTime;
    float  uSpeed;
    float4 uBgTop;        // rgb = bgTop,         a = intensity
    float4 uBgBottom;     // rgb = bgBottom,      a = sparkle density
    float4 uWavePrimary;  // rgb = wavePrimary,   a = angle (rad)
    float4 uWaveSecondary;// rgb = waveSecondary, a = scale
    float4 uParticleColor;// rgb = particleColor, a = thickness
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

float WaveCurve(float x, float t, float phase, float f1, float f2, float a1, float a2) {
    return sin(x * f1 + t * 0.42 + phase) * a1
         + sin(x * f2 - t * 0.27 + phase * 1.7) * a2
         + cos(x * (f1 * 0.55) + t * 0.19 - phase * 0.8) * (a2 * 0.75);
}

float2 RibbonLayer(float2 p, float t, float phase, float yOffset, float widthScale, float freqScale) {
    float x = p.x;
    float curve = yOffset + WaveCurve(x, t, phase, 1.35 * freqScale, 2.65 * freqScale, 0.11, 0.045);
    float thickness = widthScale * (0.11 + 0.055 * sin(x * 1.9 - t * 0.35 + phase * 2.1));
    float d = p.y - curve;

    float topRim = exp(-abs(d) * (28.0 / max(widthScale, 0.30)));
    float botRim = exp(-abs(d + thickness) * (22.0 / max(widthScale, 0.30))) * 0.55;
    float inside = smoothstep(-thickness * 1.35, -thickness * 0.15, d)
                 * (1.0 - smoothstep(-0.01, thickness * 0.45, d));

    float sheen = 0.72 + 0.28 * sin(x * 2.4 + t * 0.5 + phase);
    return float2((topRim + botRim) * sheen, inside * (0.28 + 0.18 * sheen));
}

float SparkleLayer(float2 uv, float aspect, float t, float scale, float speed, float seed) {
    float2 p = float2(uv.x * aspect, uv.y) * scale;
    p.x -= t * speed * 0.28;
    p.y += t * speed * 0.14;
    float2 id = floor(p);
    float2 gv = frac(p) - 0.5;
    float rnd = Hash21(id + seed);
    if (rnd < 0.72) return 0.0;
    float rnd2 = Hash21(id * 1.37 + seed + 19.1);
    float2 offset = float2(
        sin(t * (0.4 + rnd * 0.5) + rnd2 * 6.2831) * 0.28,
        cos(t * (0.35 + rnd2 * 0.4) + rnd * 6.2831) * 0.28
    );
    float dist = length(gv - offset);
    float radius = 0.035 + 0.055 * rnd2;
    float bokeh = smoothstep(radius, radius * 0.18, dist);
    float twinkle = 0.45 + 0.55 * sin(t * (1.2 + rnd * 2.2) + rnd2 * 6.2831);
    return bokeh * twinkle * (0.5 + 0.5 * rnd);
}

float4 PSMain(PSInput input) : SV_TARGET {
    float2 uv = input.uv;
    float aspect = uResolution.x / max(uResolution.y, 1.0);
    float t = uTime;
    float intensity = uBgTop.a;
    float particleDensity = uBgBottom.a;
    float angle = uWavePrimary.a;
    float scale = max(uWaveSecondary.a, 0.25);
    float thick = max(uParticleColor.a, 0.25);

    float2 gradUv = Rotate2D(uv - 0.5, angle * 0.5) + 0.5;
    float gradT = saturate(gradUv.y * 0.92 + (1.0 - gradUv.x) * 0.14);
    float3 col = lerp(uBgTop.rgb, uBgBottom.rgb, gradT);

    float2 centered = (uv - 0.5) * float2(aspect, 1.0);
    col += uWaveSecondary.rgb * exp(-dot(centered, centered) * 1.15) * 0.12 * intensity;

    float2 p = Rotate2D(float2((uv.x - 0.5) * aspect, (0.5 - uv.y) * 2.0), angle) / scale;
    float2 r1 = RibbonLayer(p, t * 0.95, 0.0,  -0.02, 1.15 * thick, 0.95);
    float2 r2 = RibbonLayer(p, t * 0.80, 1.85,  0.06, 0.95 * thick, 1.12);
    float2 r3 = RibbonLayer(p, t * 1.10, 3.60, -0.09, 0.80 * thick, 1.28);
    float2 r4 = RibbonLayer(p, t * 0.65, 5.10,  0.14, 1.35 * thick, 0.78);

    float horizMask = 0.82 + 0.18 * cos((uv.x - 0.5) * 3.14159);
    float3 waveAccum = 0.0;
    waveAccum += (uWavePrimary.rgb * r1.x * 0.62 + uWaveSecondary.rgb * r1.y * 0.55);
    waveAccum += (uWavePrimary.rgb * r2.x * 0.48 + uWaveSecondary.rgb * r2.y * 0.45);
    waveAccum += (lerp(uWavePrimary.rgb, uParticleColor.rgb, 0.35) * r3.x * 0.36 + uWavePrimary.rgb * r3.y * 0.28);
    waveAccum += (uWaveSecondary.rgb * (r4.x * 0.32 + r4.y * 0.42));

    float3 waveColor = waveAccum * horizMask * intensity;
    col = 1.0 - (1.0 - saturate(col)) * (1.0 - saturate(waveColor * 0.88));
    col += waveColor * 0.16;

    if (particleDensity > 0.001) {
        float sp = 0.0;
        sp += SparkleLayer(uv, aspect, t, 7.0,  0.55, 11.3) * 0.55;
        sp += SparkleLayer(uv, aspect, t, 13.0, 0.90, 47.9) * 0.40;
        sp += SparkleLayer(uv, aspect, t, 21.0, 1.30, 83.1) * 0.25;
        col += uParticleColor.rgb * sp * particleDensity * 0.75;
    }

    col *= 1.0 - dot(uv - 0.5, uv - 0.5) * 0.35;
    float dither = (Hash21(input.pos.xy + frac(t)) - 0.5) / 255.0;
    return float4(saturate(col + dither), 1.0);
}
