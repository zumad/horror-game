#include "common.glsl"
#include "frame.glsl"
in vec2 vUv;
uniform sampler2D uDepth, uNormal;
layout(location = 0) out float oAo;
void main() {
    float d = texture(uDepth, vUv).r;
    if (d >= 1.0) { oAo = 1.0; return; }
    vec3 p = worldAt(vUv, d), n = normalize(texture(uNormal, vUv).xyz);
    float dist = length(p - uEye);
    float radius = clamp(0.08 * dist, 0.10, 0.55);
    float rot = ign(gl_FragCoord.xy, uFrame) * 2.0 * PI;
    vec3 t = normalize(cross(n, abs(n.y) < 0.9 ? vec3(0, 1, 0) : vec3(1, 0, 0))), b = cross(n, t);
    float occ = 0.0;
    const int N = 12;
    for (int i = 0; i < N; ++i) {
        float f = (float(i) + 0.5) / float(N), a = rot + float(i) * 2.399963;
        float r = sqrt(f);
        vec3 dir = t * cos(a) * r + b * sin(a) * r + n * sqrt(max(1.0 - r * r, 0.05));
        vec3 s = p + n * 0.012 + dir * radius * mix(0.15, 1.0, fract(f * 7.13 + 0.21));
        vec4 c = uViewProj * vec4(s, 1.0);
        vec2 uv = c.xy / c.w * 0.5 + 0.5;
        float sd = texture(uDepth, uv).r;
        vec3 q = worldAt(uv, sd);
        float behind = length(s - uEye) - length(q - uEye);
        occ += step(0.008, behind) * (1.0 - smoothstep(radius * 0.8, radius * 2.0, behind));
    }
    oAo = pow(1.0 - occ / float(N), 1.6);
}
