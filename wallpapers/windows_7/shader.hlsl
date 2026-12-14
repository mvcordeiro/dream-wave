#include "../study.hlsli"

float3 paint(float2 p, float2 uv, float t)
{
    float3 color = imageAt(uv);

    float caption = smoothstep(.34, .366, uv.x) * (1. - smoothstep(.618, .652, uv.x));
    caption *= smoothstep(.114, .142, uv.y) * (1. - smoothstep(.257, .266, uv.y));
    float3 left = imageAt(float2(.341, uv.y));
    float3 right = imageAt(float2(.65, uv.y));
    float blend = clamp((uv.x - .341) / .309, 0., 1.);
    float3 blue = lerp(left, right, blend) + float3(-.034, .006, .032) * sin(PI * blend);
    color = lerp(color, blue, caption);
    for (int i = 0; i < 3; i++)
    {
        float k = float(i);
        float x = uv.x;
        float curve = .024 + .21 * x + .09 * sin(x * 4. + k * .32 + t * .19) + .014 * k;
        float d = uv.y - curve;
        float head = frac(t * .084 + .24 * k);
        float light = glow(x - head, .11) * sin(PI * head);
        color += float3(.54, .91, 1.) * (glow(d, .002) * (.2 + light) + glow(d, .022) * light * .45);
        color += float3(.92, 1., 1.) * glow(length(float2(x - head, d)), .007) * sin(PI * head);
    }
    for (int j = 0; j < 14; j++)
    {
        float n = float(j);
        float2 q = p - float2(.82 * sin(n * 7.1) + .05 * sin(t * .31 + n), fmod(t * .027 + n * .37, 1.22) - .61);
        float d = length(q) - .013 - .044 * hash(float2(n, 8.));
        color += float3(.36, .75, 1.) * (.047 * (1. - smoothstep(-.01, .01, d)) + .084 * glow(d, .004));
    }
    return color;
}
