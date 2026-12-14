#include "../study.hlsli"

float3 paint(float2 p, float2 uv, float t)
{
    float3 c = 0;

    c = lerp(float3(.039, .087, .118), float3(.012, .024, .063), uv.y);
    c += float3(.66, .77, .87) * (stars(p, 76., .37) + .3 * stars(p, 113., .26));
    for (int j = 0; j < 2; j++)
    {
        float k = float(j);
        float x = p.x;
        float hem = .105 + .16 * sin(2.8 * x + .47 + t * .13 + k * .6) + .058 * sin(7. * x - t * .21) + k * .105;
        float height = p.y - hem;
        float rays = .37 + .63 * valueNoise(float2(x * 102. + 2. * sin(height * 4.) + k * 11., t * .19));
        float width = exp(-3.2 * abs(x - .27 - k * .12));
        float veil = smoothstep(-.013, .035, height) * exp(-max(0., height) * 6.5) * rays;
        float3 hue = lerp(float3(.12, .98, .62), float3(.21, .43, 1.), .37 * k + .55 * smoothstep(.025, .28, height));
        c += hue * width * (veil * .66 + glow(height, .021) * (.13 + .21 * rays)) * (1. - .30 * k);
    }
    float ridge = -.335 + fb(float2(p.x * 4., 7.)) * .15;
    c = lerp(float3(.015, .025, .042), c, smoothstep(ridge, ridge + .007, p.y));
    float front = -.428 + fb(float2(p.x * 6., 13.)) * .12;
    c = lerp(float3(.008, .014, .028), c, smoothstep(front, front + .006, p.y));
    return c;
}
