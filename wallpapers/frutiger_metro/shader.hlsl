#include "../study.hlsli"

float3 paint(float2 p, float2 uv, float t)
{
    float3 color = imageAt(uv);

    float beat = pow(.5 + .5 * cos(t * PI * 3.2), 5.);
    for (int i = 0; i < 4; i++)
    {
        float2 centerPx = i == 0 ? float2(82., 82.) : float2(49., 95.);
        if (i == 2)
            centerPx = float2(264., 245.);
        if (i == 3)
            centerPx = float2(67., 278.);
        float2 center = (float2(centerPx.x / 533., 1. - centerPx.y / 300.) - .5) / crop + .5;
        float2 q = (uv - center) * float2(1.778, 1.);
        if (i >= 2)
            q.y = (q.y - .06 * q.x) * 4.25;
        float radius = i == 0 ? .102 : .074;
        if (i >= 2)
            radius = i == 2 ? .154 : .19;
        float d = length(q);
        float mask = 1. - smoothstep(.55, 1., d / radius);
        color = lerp(color, imageAt(uv - (uv - center) * beat * .10), mask);
        color += float3(.31, .83, 1.) * glow(d - radius * (.78 + .16 * beat), .006) * beat;
    }
    for (int j = 0; j < 18; j++)
    {
        float k = float(j);
        float phase = frac(t * .16 + k / 18.);
        float2 q = p - float2(.05 + .87 * phase, .22 * sin(phase * 5. + t * .7) + .03);
        float radius = .007 + .014 * beat + .009 * sin(k * .62 + t);
        color = lerp(color, .57 + .43 * cos(float3(0., 2., 4.) + k * .27),
                     stroke(length(q) - radius, .003) * sin(PI * phase));
    }
    return color;
}
