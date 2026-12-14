#include "../study.hlsli"

float3 paint(float2 p, float2 uv, float t)
{
    float3 c = 0;

    float horizon = -.19;
    float h = p.y - horizon;
    float haze = exp(-abs(h) * 9.);
    c = lerp(float3(.24, .095, .20), float3(.029, .028, .086), smoothstep(-.16, .58, h));
    c += float3(.44, .20, .24) * haze * .45;
    float2 q = p - float2(0., .104);
    float sun = (1. - smoothstep(.205, .208, length(q)));
    float bands = lerp(smoothstep(.20, .35, frac((q.y + .21) * 40.)), 1., smoothstep(-.13, .03, q.y));
    float3 sunColor = lerp(float3(.85, .20, .39), float3(1., .67, .34), smoothstep(-.21, .17, q.y));
    c = lerp(c, sunColor, sun * bands);
    float mountains = .012 + .11 * fb(float2(p.x * 7., 4.)) + .034 * sin(p.x * 7. + .9);
    float front = .003 + .041 * fb(float2(p.x * 10., 6.));
    c = lerp(float3(.103, .056, .151), c, smoothstep(mountains, mountains + .004, h));
    c = lerp(float3(.049, .033, .095), c, smoothstep(front, front + .004, h));
    if (h < 0.)
    {
        float depth = .30 / max(.005, -h);
        float x = p.x * depth * 9.;
        float z = depth * 1.7 + t * .31;
        float grid = max(exp(-30. * abs(frac(x + .5) - .5)), exp(-30. * abs(frac(z + .5) - .5)));
        c = float3(.041, .027, .092) + float3(.52, .25, .66) * grid * smoothstep(.029, .26, -h) * .77;
        c += float3(.20, .07, .19) * haze;
    }
    return c;
}
