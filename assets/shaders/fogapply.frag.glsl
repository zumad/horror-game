// Mirrors in standing water, then the fog in front of everything.
#include "common.glsl"
#include "frame.glsl"
in vec2 vUv;
uniform sampler2D uScene, uFog, uDepth, uAlbedo, uNormal;
uniform float uLevel;  // the risen water, or far below when there is none
layout(location = 0) out vec4 oColor;

vec3 mirror(vec3 p, vec3 r) {
    const int N = 26;
    float dither = ign(gl_FragCoord.xy, uFrame), reach = 16.0, before = 0.0;
    for (int i = 0; i < N; ++i) {
        float f = (float(i) + dither) / float(N), t = 0.05 + reach * f * f;
        vec4 c = uViewProj * vec4(p + r * t, 1.0);
        if (c.w <= 0.0) break;
        vec2 uv = c.xy / c.w * 0.5 + 0.5;
        if (any(lessThan(uv, vec2(0.0))) || any(greaterThan(uv, vec2(1.0)))) break;
        float seen = textureLod(uDepth, uv, 0.0).r;
        if (seen < 1.0) {
            float gap = c.w - (uViewProj * vec4(worldAt(uv, seen), 1.0)).w;
            if (gap > 0.0 && gap < 0.25 + 1.6 * (t - before)) {
                float edge = smoothstep(0.0, 0.08, uv.x) * smoothstep(1.0, 0.92, uv.x) * smoothstep(1.0, 0.9, uv.y);
                float clear = exp(-t * 0.075) * edge;
                return textureLod(uScene, uv, 0.0).rgb * clear + nightFog(r) * 2.0 * (1.0 - clear);
            }
        }
        before = t;
    }
    return nightFog(r) * 2.0 * smoothstep(-0.05, 0.10, r.y);
}
void main() {
    vec3 col = texture(uScene, vUv).rgb;
    float d = texture(uDepth, vUv).r;
    vec3 p = worldAt(vUv, min(d, 0.99999)), ray = normalize(p - uEye);
    vec3 n = vec3(0.0);
    float smoothness = 0.0;
    if (d < 1.0 && inHouse(p) < 0.5) {
        vec4 g = texture(uNormal, vUv);
        n = g.xyz;
        smoothness = g.a < -0.5 ? 0.0 : 1.0 - smoothstep(0.05, 0.17, texture(uAlbedo, vUv).a);
        if (n.y < 0.9) smoothness = 0.0;
        else {
            // Rings and shivers, so small that only the reflection shows them.
            n = normalize(n + vec3(noise(vec3(p.xz * 9.0, uTime * 0.7)) - 0.5, 0.0, noise(vec3(p.zx * 9.0, uTime * 0.7)) - 0.5) * 0.02);
        }
    }
    if (uLevel > -5.0 && ray.y < -1e-4) {
        float t = (uLevel - uEye.y) / ray.y;
        vec3 q = uEye + ray * t;
        if (t > 0.0 && t < distance(p, uEye) && inHouse(q) <= 0.0) {
            smoothness = smoothstep(0.0, 0.03, distance(p, uEye) - t);
            p = q;
            n = normalize(mix(vec3(0.0, 1.0, 0.0), waterNormal(q.xz), 0.45 / (1.0 + 0.08 * t)));
        }
    }
    if (smoothness > 0.01) {
        float fres = 0.02 + 0.98 * pow(1.0 - max(dot(n, -ray), 0.0), 5.0);
        vec3 r = reflect(ray, n);
        r.y = max(r.y, 0.004);
        col = mix(col, mirror(p + vec3(0.0, 0.01, 0.0), normalize(r)), fres * smoothness);
    }
    vec4 f = texture(uFog, vUv);
    oColor = vec4(col * f.a + f.rgb, 1.0);
}
