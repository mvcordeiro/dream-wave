#include "../study.hlsli"

float3 paint(float2 p, float2 uv, float t)
{
    float3 c = 0;

    float2 q = p - float2(.22, .025);
    float bend = q.y - .32 * sin(q.x * 2.8);
    float shell = fb(q * 4.1 + float2(t * .045, 0.) + fb(q * 6.) * 1.8);
    float body = exp(-pow(abs(bend) * 4.8, 2.) - q.x * q.x * 2.4);
    float dust = exp(-pow(abs(bend + .04 + (shell - .5) * .17) * 15., 2.)) * .82;
    float cloud = body * pow(abs(shell), 1.55) * (1. - dust);
    c = float3(.018, .020, .042) + cloud * float3(.76, .39, .66);
    c += cloud * smoothstep(-.02, .16, bend) * float3(.65, .36, .08);
    c += float3(.54, .68, .91) *
         (stars(p + float2(t * .008, 0.), 74., .40) + .45 * stars(p + float2(t * .003, 0.), 111., .39)) *
         (1. - .45 * body);
    return c;
}
