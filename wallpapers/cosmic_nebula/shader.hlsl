// DreamWave - Cosmic Nebula & Parallax Starfield (HLSL ps_5_0)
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

float ValueNoise(float2 p) {
    float2 i = floor(p);
    float2 f = frac(p);
    f = f * f * (3.0 - 2.0 * f);
    float a = Hash21(i);
    float b = Hash21(i + float2(1.0, 0.0));
    float c = Hash21(i + float2(0.0, 1.0));
    float d = Hash21(i + float2(1.0, 1.0));
    return lerp(lerp(a, b, f.x), lerp(c, d, f.x), f.y);
}

float Fbm(float2 p) {
    float v = 0.0;
    float amp = 0.5;
    [unroll]
    for (int i = 0; i < 4; ++i) {
        v += amp * ValueNoise(p);
        p = p * 2.04 + float2(17.1, 9.2);
        amp *= 0.5;
    }
    return v;
}

float2 Rotate2D(float2 p, float a) {
    float s = sin(a), c = cos(a);
    return float2(p.x * c - p.y * s, p.x * s + p.y * c);
}

float StarField(float2 uv, float aspect, float t, float scale, float speed, float seed) {
    float2 p = float2(uv.x * aspect, uv.y) * scale;
    p.x += t * speed;
    float2 id = floor(p);
    float2 gv = frac(p) - 0.5;
    float rnd = Hash21(id + seed);
    if (rnd < 0.80) return 0.0;
    float2 off = float2(Hash21(id + seed + 3.1) - 0.5, Hash21(id + seed + 7.7) - 0.5) * 0.55;
    float d = length(gv - off);
    float s = smoothstep(0.065, 0.008, d);
    float tw = 0.5 + 0.5 * sin(t * (1.8 + rnd * 2.5) + rnd * 31.4);
    return s * tw;
}

float4 PSMain(PSInput input) : SV_TARGET {
    float2 uv = input.uv;
    float aspect = uResolution.x / max(uResolution.y, 1.0);
    float t = uTime * 0.25;
    float intensity = uBgTop.a;
    float stars = uBgBottom.a;
    float angle = uWavePrimary.a;
    float scale = max(uWaveSecondary.a, 0.25);
    float thick = max(uParticleColor.a, 0.25);

    float3 col = lerp(uBgTop.rgb, uBgBottom.rgb, uv.y);
    float2 p = Rotate2D((uv - 0.5) * float2(aspect, 1.0), angle) * (2.2 / scale);

    float n1 = Fbm(p + float2(t * 0.35, -t * 0.20));
    float n2 = Fbm(p * 1.45 + float2(n1 * 1.4, -t * 0.30));
    float cloud = smoothstep(0.28 / thick, 0.85, n2);

    float3 nebCol = lerp(uWaveSecondary.rgb, uWavePrimary.rgb, saturate(n1 * 1.25));
    col += nebCol * cloud * 0.78 * intensity;
    col += uParticleColor.rgb * pow(saturate(n2), 4.0) * 0.35 * intensity;

    if (stars > 0.001) {
        float st = 0.0;
        st += StarField(uv, aspect, t, 14.0, 0.12, 5.1) * 0.85;
        st += StarField(uv, aspect, t, 26.0, 0.22, 19.4) * 0.55;
        st += StarField(uv, aspect, t, 42.0, 0.35, 61.2) * 0.35;
        col += uParticleColor.rgb * st * stars * 0.9;
    }

    float dither = (Hash21(input.pos.xy + frac(t)) - 0.5) / 255.0;
    return float4(saturate(col + dither), 1.0);
}
