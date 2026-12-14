#include "../study.hlsli"

float3 paint(float2 p, float2 uv, float t)
{
    float3 c = 0;

    float2 q = mul(p - float2(.22, -.02), float2x2(.92, .39, -.39, .92));
    float h = 1.2 * exp(-dot(q * float2(1., 2.4), q * float2(1., 2.4))) +
              .42 * exp(-10. * length(q - float2(-.45, -.16))) + .16 * fb(q * 3. + float2(t * .06, 0.));
    float band = abs(frac(h * 19.) - .5);
    float strength = smoothstep(.23, .78, h) * (.74 + .26 * sin(h * 9. + t * .25));
    c = float3(.027, .037, .047) + float3(.11, .059, .041) * h;
    c += float3(.64, .36, .20) * strength * (.67 * exp(-band * 27.) + .16 * exp(-band * 5.));
    return c;
}
