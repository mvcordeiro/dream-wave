#pragma once

namespace BuiltinWallpapers {

struct BuiltinPackDef {
    const wchar_t* id;
    const char* ini;
    const char* hlsl;
};

inline const char* kPs3Ini = R"([Wallpaper]
schema_version=2
name=PS3 XMB Wave
subtitle=Iconic flowing silk ribbons and floating sparkles

[Defaults]
bg_top=#051438
bg_bottom=#12458F
wave_primary=#6BC0FF
wave_secondary=#2973E0
particle_color=#DCF2FF
speed=1.00
intensity=1.00
particles=0.75
angle=0.0
scale=1.00
thickness=1.00
)";

inline const char* kPs3Shader = R"(// DreamWave - Authentic PS3 XMB Silk Wave & Sparkles (HLSL ps_5_0)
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
)";

inline const char* kAuroraIni = R"([Wallpaper]
schema_version=2
name=Aurora Borealis
subtitle=Flowing polar light curtains and starry night sky

[Defaults]
bg_top=#040B1A
bg_bottom=#0B1E33
wave_primary=#36F0B5
wave_secondary=#4D7BFF
particle_color=#D8FFF4
speed=0.85
intensity=1.05
particles=0.65
angle=0.0
scale=1.00
thickness=1.00
)";

inline const char* kAuroraShader = R"(// DreamWave - Aurora Borealis Curtains (HLSL ps_5_0)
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
)";

inline const char* kPlasmaIni = R"([Wallpaper]
schema_version=2
name=Liquid Silk Plasma
subtitle=Iridescent fluid waves with glossy specular sheen

[Defaults]
bg_top=#100728
bg_bottom=#241252
wave_primary=#FF5CC8
wave_secondary=#4D88FF
particle_color=#FFE0FA
speed=0.90
intensity=1.00
particles=0.50
angle=12.0
scale=1.00
thickness=1.00
)";

inline const char* kPlasmaShader = R"(// DreamWave - Liquid Silk Plasma (HLSL ps_5_0)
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
)";

inline const char* kNeonIni = R"([Wallpaper]
schema_version=2
name=Synthwave Horizon
subtitle=Glowing retro-futuristic perspective wave grid

[Defaults]
bg_top=#08041A
bg_bottom=#2B0A47
wave_primary=#FF3B9A
wave_secondary=#00E5FF
particle_color=#FFE6F7
speed=1.00
intensity=1.05
particles=0.70
angle=0.0
scale=1.00
thickness=1.00
)";

inline const char* kNeonShader = R"(// DreamWave - Synthwave Horizon Grid (HLSL ps_5_0)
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
)";

inline const char* kNebulaIni = R"([Wallpaper]
schema_version=2
name=Cosmic Nebula
subtitle=Slow-drifting deep space clouds & parallax starfield

[Defaults]
bg_top=#03040E
bg_bottom=#110B2E
wave_primary=#8E54FF
wave_secondary=#22B8FF
particle_color=#EEF5FF
speed=0.70
intensity=1.05
particles=0.95
angle=0.0
scale=1.00
thickness=1.00
)";

inline const char* kNebulaShader = R"(// DreamWave - Cosmic Nebula & Parallax Starfield (HLSL ps_5_0)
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
)";

inline const char* kCausticsIni = R"([Wallpaper]
schema_version=2
name=Ocean Caustics
subtitle=Classic DreamScene shimmering sunlit underwater waves

[Defaults]
bg_top=#021F3B
bg_bottom=#064B73
wave_primary=#5CE6FF
wave_secondary=#148FC4
particle_color=#D4FBFF
speed=0.85
intensity=1.00
particles=0.65
angle=0.0
scale=1.00
thickness=1.00
)";

inline const char* kCausticsShader = R"(// DreamWave - Ocean Caustics (Classic DreamScene Vibe, HLSL ps_5_0)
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
)";

inline const BuiltinPackDef kAllPacks[] = {
    { L"ps3_xmb_wave",   kPs3Ini,      kPs3Shader },
    { L"aurora_silk",    kAuroraIni,   kAuroraShader },
    { L"liquid_plasma",  kPlasmaIni,   kPlasmaShader },
    { L"neon_horizon",   kNeonIni,     kNeonShader },
    { L"cosmic_nebula",  kNebulaIni,   kNebulaShader },
    { L"ocean_caustics", kCausticsIni, kCausticsShader },
};

} // namespace BuiltinWallpapers
