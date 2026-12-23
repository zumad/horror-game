#include "common.glsl"
#include "frame.glsl"
in vec3 vWorld;
uniform sampler2D uDepth;
layout(location = 0) out vec4 oColor;
void main() {
    if (inHouse(vWorld) > 0.0) discard;
    vec2 uv = gl_FragCoord.xy / vec2(textureSize(uDepth, 0));
    vec3 bed = worldAt(uv, texture(uDepth, uv).r);
    if (distance(bed, uEye) < distance(vWorld, uEye)) discard;
    float deep = distance(bed, vWorld);
    vec3 n = waterNormal(vWorld.xz);
    vec3 v = normalize(uEye - vWorld);
    float fres = 0.02 + 0.98 * pow(1.0 - max(dot(n, v), 0.0), 5.0);
    vec3 r = reflect(-v, n);
    vec3 c = vec3(0.0006, 0.0007, 0.0006);  // what it mirrors is added with the fog
    vec3 toLamp = normalize(uLamp - vWorld);
    c += vec3(1.0, 0.62, 0.30) * 0.35 * pow(max(dot(r, toLamp), 0.0), 260.0);
    vec3 q = vWorld - uTorchPos;
    float td = length(q);
    float lit = torchCone(q) * torchFalloff(td) * shadowTap(vWorld);
    c += uTorchColor * lit * (0.6 * pow(max(dot(r, -q / td), 0.0), 220.0) + 0.0035);
    float a = 1.0 - exp(-deep * 5.5);
    a = max(a * 0.92, fres);
    a *= smoothstep(0.0, 0.025, deep);
    oColor = vec4(c, a);
}
