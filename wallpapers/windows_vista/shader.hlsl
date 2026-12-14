#include "../study.hlsli"

float3 paint(float2 p, float2 uv, float t)
{
    float3 color = imageAt(uv);

    float y = uv.y - .17;
    float h = max(0., y) / .83;
    float phase = t * .105 + uv.x * 4.;
    float bend = h * h * .052 * sin(phase) + .037 * sin(PI * h) * sin(phase * .74 + h * 2.);
    color = imageAt(float2(clamp(uv.x + bend, 0., 1.), uv.y));
    for (int i = 0; i < 5; i++)
    {
        float n = float(i);
        float axis = .22 + .145 * n + .065 * h * sin(n * 3.) + .032 * h * h * sin(t * .09 + n);
        float d = uv.x + bend - axis;
        color += float3(.48, .93, .74) * (.064 * glow(d, .042) + .045 * glow(d, .004)) * smoothstep(0., .43, h);
    }
    return color;
}
