// Mirrors in standing water, then the fog in front of everything.
#include "common.glsl"
#include "frame.glsl"
in vec2 vUv;
uniform sampler2D uScene, uFog, uDepth, uAlbedo, uNormal;
uniform float uLevel;  // the risen water, or far below when there is none
uniform vec4 uLights[16];  // windows on the ridge: where, and how red
uniform int uLightCount;
uniform vec2 uSize;
layout(location = 0) out vec4 oColor;

// Rain on the outside of a pane: beads that sit, and drops that run and leave a trail.
vec2 beads(vec2 p, float size, float seed) {
    vec2 g = p / size, i = floor(g), f = fract(g) - 0.5, o = (hash22(i + seed) - 0.5) * 0.55;
    float live = fract(hash12(i + seed * 3.1) + uTime * 0.05), r = mix(0.10, 0.34, hash12(i.yx + seed)) * smoothstep(0.0, 0.25, live) * smoothstep(1.0, 0.85, live);
    vec2 d = f - o;
    return d * smoothstep(r, r * 0.55, length(d)) / max(r, 0.01);
}
vec2 runs(vec2 p, float wide, float seed) {
    float col = floor(p.x / wide), h = hash12(vec2(col, seed));
    float x = (fract(p.x / wide) - 0.5) + 0.22 * sin(p.y * 9.0 + h * 40.0) + 0.10 * sin(p.y * 23.0 + h * 9.0);
    float fall = p.y * 0.55 + uTime * mix(0.05, 0.16, h) + h * 7.0, head = fract(fall);
    float r = 0.16, drop = smoothstep(r, r * 0.4, length(vec2(x, (head - 0.06) * 0.55 / wide * 0.6)));
    float trail = smoothstep(0.10, 0.03, abs(x)) * smoothstep(0.02, 0.10, head) * smoothstep(0.8, 0.2, head);
    return vec2(x / r, (head - 0.06) * 2.0) * drop * 1.3 + vec2(x * 7.0, 0.0) * trail * 0.55;
}
vec3 mirror(vec3 p, vec3 r) {
    const int N = 26;
    float dither = ign(gl_FragCoord.xy, uFrame), reach = 30.0, before = 0.0;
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
    return (nightFog(r) * 1.4 + nightSky(r)) * smoothstep(-0.05, 0.10, r.y);
}
// The fog is marched at half size. Near an edge, take it only from pixels at the same distance.
vec4 fogAt(vec2 uv, float depth) {
    vec2 size = vec2(textureSize(uFog, 0)), at = uv * size - 0.5, base = floor(at), part = at - base;
    float mine = distance(worldAt(uv, min(depth, 0.99999)), uEye);
    vec4 sum = vec4(0.0);
    float total = 0.0;
    for (int i = 0; i < 4; ++i) {
        vec2 o = vec2(i & 1, i >> 1), q = (base + o + 0.5) / size;
        float other = distance(worldAt(q, min(textureLod(uDepth, q, 0.0).r, 0.99999)), uEye);
        vec2 b = mix(1.0 - part, part, o);
        float w = (b.x * b.y + 0.001) / (0.02 + abs(1.0 / other - 1.0 / mine) * mine);
        sum += w * textureLod(uFog, q, 0.0);
        total += w;
    }
    return sum / total;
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
    if (uRoom == 1) {
        if (d >= 1.0) col = vec3(0.0075, 0.0065, 0.0075);
        vec4 f = fogAt(vUv, d);
        float t = (uWindowZ - uEye.z) / min(ray.z, -1e-4);
        vec3 q = uEye + ray * t;
        bool pane = ray.z < 0.0 && t > 0.0 && p.z < uWindowZ && q.x > uWindow.x && q.x < uWindow.z && q.y > uWindow.y && q.y < uWindow.w;
        if (pane) {
            // Falling rain, then the pane it runs down.
            vec2 at = vUv, slip = (beads(q.xy, 0.021, 1.0) + 0.7 * beads(q.xy, 0.011, 5.0) + runs(q.xy, 0.075, 2.0)) * 0.030 / max(t, 0.4);
            at += slip;
            float other = textureLod(uDepth, at, 0.0).r;
            if (other >= 1.0 || worldAt(at, other).z < uWindowZ) {
                vec3 seen = other >= 1.0 ? vec3(0.0075, 0.0065, 0.0075) : texture(uScene, at).rgb;
                for (int i = 1; i <= 2; ++i) seen += textureLod(uScene, at + vec2(0.0035, 0.002) * float(i) / max(t, 0.4), 0.0).rgb + textureLod(uScene, at - vec2(0.003, 0.0035) * float(i) / max(t, 0.4), 0.0).rgb;
                f = fogAt(at, other);
                col = seen / 5.0;
            }
            vec2 s = vec2(q.x + ray.x / -ray.z * 1.5, q.y + ray.y / -ray.z * 1.5);
            float streak = noise(vec2(s.x * 46.0 + s.y * 3.0, s.y * 1.6 + uTime * 13.0)) * noise(vec2(s.x * 90.0 + s.y * 6.0, s.y * 2.4 + uTime * 17.0));
            col += (uKey * 0.030 + vec3(0.010, 0.011, 0.013)) * smoothstep(0.42, 0.80, streak);
            col = col * f.a + f.rgb + max(slip.y - 0.3 * slip.x, 0.0) * (uKey * 1.1 + vec3(0.10));
        } else {
            col = col * f.a + f.rgb;
        }
        oColor = vec4(col, 1.0);
        return;
    }
    if (d >= 1.0) col = nightSky(ray);
    vec4 f = fogAt(vUv, d);
    col = col * f.a + f.rgb;
    for (int i = 0; i < uLightCount; ++i) {
        vec4 c = uViewProj * vec4(uLights[i].xyz, 1.0);
        if (c.w <= 0.0) continue;
        vec2 at = c.xy / c.w * 0.5 + 0.5;
        if (any(lessThan(at, vec2(0.0))) || any(greaterThan(at, vec2(1.0)))) continue;
        float r = length((vUv - at) * uSize) * 1080.0 / uSize.y;
        if (r > 40.0) continue;
        vec3 thing = worldAt(at, min(textureLod(uDepth, at, 0.0).r, 0.999999));
        if (distance(thing, uEye) < distance(uLights[i].xyz, uEye) - 12.0) continue;
        vec3 tone = mix(vec3(1.0, 0.62, 0.28), vec3(1.0, 0.10, 0.06), uLights[i].w);
        col += tone * (0.30 * exp(-r * r / 2.2) + 0.014 * exp(-r / 7.0));
    }
    oColor = vec4(col, 1.0);
}
