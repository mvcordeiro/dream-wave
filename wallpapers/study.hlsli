cbuffer WallpaperParams : register(b0)
{
    float2 uResolution;
    float uTime, uSpeed;
    float4 uBgTop, uBgBottom, uWavePrimary, uWaveSecondary, uParticleColor;
    float2 crop;
    int scene;
    float padding;
};
struct PSInput
{
    float4 pos : SV_POSITION;
    float2 uv : TEXCOORD0;
};
Texture2D photo : register(t0);
SamplerState linearClamp : register(s0);
float3 imageAt(float2 uv)
{
    float2 coord = (uv - .5) * crop + .5;
    return photo.SampleLevel(linearClamp, float2(coord.x, 1. - coord.y), 0).rgb;
}
#define PI 3.14159265
float hash(float2 p)
{
    return frac(sin(dot(p, float2(127.1, 311.7))) * 43758.5453);
}
float valueNoise(float2 p)
{
    float2 i = floor(p), f = frac(p);
    f = f * f * (3. - 2. * f);
    return lerp(lerp(hash(i), hash(i + float2(1, 0)), f.x), lerp(hash(i + float2(0, 1)), hash(i + 1.), f.x), f.y);
}
float fb(float2 p)
{
    float s = 0., a = .52;
    for (int i = 0; i < 5; i++)
    {
        s += a * valueNoise(p);
        p = mul(p, float2x2(1.65, 1.22, -1.22, 1.65)) + 3.;
        a *= .48;
    }
    return s;
}
float glow(float x, float w)
{
    return exp(-abs(x) / w);
}
float stroke(float x, float w)
{
    return 1. - smoothstep(w, w + .0025, abs(x));
}
float stars(float2 p, float scale, float density)
{
    float2 g = p * scale, cell = floor(g), f = frac(g);
    float h = hash(cell);
    float2 pt = .18 + .64 * float2(hash(cell + 7.), hash(cell + 19.));
    return step(1. - density, h) * exp(-85. * length(f - pt)) * (.4 + h);
}

float3 paint(float2 p, float2 uv, float t);

float4 PSMain(PSInput input) : SV_TARGET
{
    float2 uv = (float2(input.uv.x, 1. - input.uv.y) - .5) / max(1., uWaveSecondary.a) + .5;
    float2 p = (uv - .5) * float2(uResolution.x / uResolution.y, 1.);
    float3 color = paint(p, uv, uTime + 4.);
    float vignette = 1. - .22 * smoothstep(.31, 1., length(p));
    float grain = hash(input.pos.xy) * .014 - .007;
    float luminance = dot(color, float3(.2126, .7152, .0722));
    color = lerp(luminance.xxx, color, uBgBottom.a);
    color = (color - .18) * uParticleColor.a + .18;
    return float4(saturate(color * uBgTop.a * vignette + grain), 1.);
}
