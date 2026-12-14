#include "../study.hlsli"

float3 aero(float2 uv, float t)
{
    float2 q = (uv - .5) * crop + .5;
    float id = float(scene);
    float3 color = imageAt(uv);
    if (scene == 9 || scene == 11 || scene == 14 || scene == 15)
    {
        float level = scene == 14 ? .61 : (scene == 15 ? .30 : .21);
        float distance = level - q.y;
        float ripple = sin(q.y * 170. + t * 1.35 + sin(21. * q.x + t * .44));
        float water = smoothstep(0., .085, distance);
        if (scene == 9 || scene == 15)
            water *= 1. - smoothstep(.32, .63, q.x);
        if (scene == 11)
            water *= 1. - smoothstep(.05, .38, abs(q.x - .51));
        if (scene == 14)
            water = .47 + .53 * water;
        color = imageAt(uv + water * float2(.0028 * ripple, .004 * sin(q.x * 27. + t * .83 + q.y * 10.)));
        color += float3(.08, .14, .16) * water * pow(max(0., ripple), 13.) * valueNoise(q * 52.);
    }
    if (scene == 16)
    {
        float a = t * .29;
        float2 ray = (q - float2(.743, .627)) * float2(1.6, 1.);
        color += float3(.62, .91, .54) * glow(length(ray - .238 * float2(cos(a), sin(a))), .052);
    }
    if (scene == 8)
        color += float3(1., .78, .32) * (.13 + .075 * sin(t * .42)) * exp(-5. * length(q - float2(.78, .7)));
    for (int i = 0; i < 22; i++)
    {
        float n = float(i) + id * 30.;
        float seed = hash(float2(n, 3.));
        float speed = .022 + .043 * seed;
        float phase = t * speed + hash(float2(n, 6.));
        float x = hash(float2(n, 9.)) + .046 * sin(t * .49 + n);
        float y = frac(phase) * 1.2 - .1;
        float2 delta = (uv - float2(x, y)) * float2(1.778, 1.);
        float r = length(delta);
        if (scene == 10 || scene == 14)
        {
            float radius = .006 + .027 * seed * seed;
            float bubble = 1. - smoothstep(radius - .002, radius, r);
            if (scene == 14)
                bubble *= 1. - smoothstep(.54, .64, q.y);
            float3 glass = imageAt(uv - delta * .51) + .42 * glow(r - radius + .002, .002);
            glass += .85 * glow(length(delta - radius * float2(-.37, .57)), .003);
            color = lerp(color, glass, bubble);
        }
        else if (scene == 12 || scene == 17)
        {
            float2 leaf = (uv - float2(frac(x + t * .036), 1. - y)) * float2(1.778, 1.);
            float a = n + t * .84;
            leaf = mul(leaf, float2x2(cos(a), sin(a), -sin(a), cos(a)));
            float shape = length(float2(leaf.x, leaf.y * (2.6 + sin(a)))) + abs(leaf.x) * .45;
            float3 pigment = scene == 12 ? float3(1., .35 + .54 * seed, .61) : float3(.55, .84, .09);
            color = lerp(color, pigment, .84 * (1. - smoothstep(.015 * seed, .015 * seed + .003, shape)));
        }
        else
        {
            color += float3(1., .96, .66) * glow(r, .0018 + .003 * seed) * (.55 + .4 * sin(t + n));
        }
    }
    return color;
}
float3 garden(float2 p, float2 uv, float t)
{
    float3 color = imageAt(uv);

    color *= float3(.92, 1.12, 1.04);
    for (int i = 0; i < 17; i++)
    {
        float n = float(i);
        float seed = hash(float2(n, 4.));
        float radius = .015 + .055 * seed * seed;
        float y = fmod(hash(float2(n, 7.)) * 1.3 + t * (.018 + .017 * seed), 1.3) - .65;
        float2 center = float2(.8 * sin(n * 18.3) + .039 * sin(t * .6 + n), y);
        float2 local = (p - center) / radius;
        float r = length(local);
        float z = sqrt(max(0., 1. - r * r));
        float3 glass = imageAt(uv - local * radius * float2(.46, .82) * z);
        float3 rim = .57 + .42 * cos(float3(0., 2., 4.) + local.y * 4. + r * 7.);
        glass += rim * .58 * glow(r - .94, .071) + .09 * pow(1. - z, 2.);
        glass += .84 * exp(-34. * length((local - float2(-.37, .63)) * float2(.53, 1.)));
        glass += .39 * glow(r - .77, .05) * smoothstep(.46, .8, local.y - local.x);
        color = lerp(color, glass, 1. - smoothstep(.94, 1., r));
    }
    color += float3(.8, 1., .45) * stars(p - float2(.012, .03) * t, 12., .22);
    return color;
}

float3 paint(float2 p, float2 uv, float t)
{
    return scene == 0 ? garden(p, uv, t) : aero(uv, t);
}
