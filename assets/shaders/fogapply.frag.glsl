// Mirrors in standing water, then the fog in front of everything.
#include "common.glsl"
#include "frame.glsl"
#include "laid.glsl"
in vec2 vUv;
uniform sampler2D uScene, uFog, uDepth, uAlbedo, uNormal;
uniform float uLevel;  // the risen water, or far below when there is none
uniform vec4 uLights[16];  // windows on the ridge: where, and how red
uniform int uLightCount;
uniform vec2 uSize;
uniform float uRain;  // how hard it is raining out of doors
uniform vec3 uRoomTop, uRoomSide, uRoomFloor;  // what polished things in the house have around them; black: nothing in it is polished
uniform vec4 uRoomLamps;                       // the first lamp's x, y, z, and how far it is to the next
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
vec3 mirror(vec3 p, vec3 r, vec3 miss) {
    const int N = 26;
    bool indoors = inHouse(p) > 0.5;
    float dither = ign(gl_FragCoord.xy, uFrame), reach = indoors ? 9.0 : 30.0, before = 0.0;
    for (int i = 0; i < N; ++i) {
        float f = (float(i) + dither) / float(N), t = 0.05 + reach * f * f;
        vec4 c = uViewProj * vec4(p + r * t, 1.0);
        if (c.w <= 0.0) break;
        vec2 uv = c.xy / c.w * 0.5 + 0.5;
        if (any(lessThan(uv, vec2(0.0))) || any(greaterThan(uv, vec2(1.0)))) break;
        float seen = textureLod(uDepth, uv, 0.0).r;
        if (seen < 1.0) {
            float gap = c.w - (uViewProj * vec4(worldAt(uv, seen), 1.0)).w;
            bool hit = gap > 0.0 && gap < 0.25 + 1.6 * (t - before);
            if (hit && indoors) {  // small things close by: find the very spot, or it was only behind them
                float lo = before, hi = t;
                for (int k = 0; k < 5; ++k) {
                    t = 0.5 * (lo + hi);
                    c = uViewProj * vec4(p + r * t, 1.0);
                    uv = c.xy / c.w * 0.5 + 0.5;
                    gap = c.w - (uViewProj * vec4(worldAt(uv, min(textureLod(uDepth, uv, 0.0).r, 0.99999)), 1.0)).w;
                    if (gap > 0.0) hi = t; else lo = t;
                }
                hit = abs(gap) < 0.025 + 0.02 * t;
                t = 0.05 + reach * f * f;
            }
            if (hit) {
                float edge = smoothstep(0.0, 0.08, uv.x) * smoothstep(1.0, 0.92, uv.x) * smoothstep(1.0, 0.9, uv.y);
                float clear = exp(-t * 0.075) * edge;
                return mix(miss, textureLod(uScene, uv, 0.0).rgb, clear);
            }
        }
        before = t;
    }
    return miss;
}
vec3 night(vec3 r) { return (nightFog(r) * 1.4 + nightSky(r)) * smoothstep(-0.05, 0.10, r.y); }
// Rain in the air, on a few round curtains about him. It is only there where something lights it.
vec3 falling(vec3 ray, float far) {
    float flat_ = length(ray.xz);
    vec3 sum = vec3(0.0);
    for (int i = 0; i < 5; ++i) {
        float r = 1.1 * pow(1.70, float(i)), t = r / max(flat_, 0.05);
        if (t > far) break;
        vec3 q = uEye + ray * t;
        float around = floor(6.2832 * r / 0.030), lean_ = 0.05 * sin(uTime * 0.21 + float(i));
        float u = (atan(ray.x, ray.z) / 6.2832 + 0.5) * around + (q.y - uEye.y) * lean_ / 0.030, col = floor(u), h = hash12(vec2(col, float(i) * 7.3));
        float v = (q.y + uTime * (7.2 + 1.6 * h)) / 1.9 + h * 17.0, cell = floor(v), here = hash12(vec2(col + 0.5, cell + float(i) * 31.0));
        if (here > 0.62 * uRain) continue;
        float width = max(0.0008, 0.55 * t / uSize.y) / 0.030, thin = 0.0008 / 0.030 / width;
        float across = smoothstep(width, 0.0, abs(fract(u) - 0.2 - 0.6 * fract(here * 91.7))), along = fract(v), streak = smoothstep(0.0, 0.03, along) * smoothstep(0.13, 0.05, along);
        vec3 toHere = q - uTorchPos;
        vec3 lit = uTorchColor * torchCone(toHere) * torchFalloff(length(toHere)) * 0.09 + uKey * 0.030 + vec3(0.0030, 0.0034, 0.0040);
        sum += lit * across * streak * thin;
    }
    return sum * smoothstep(0.10, 0.45, flat_);
}
// The room as a thing of chrome would see it: a box with a row of round lamps.
vec3 room(vec3 p, vec3 r) {
    if (uRoomLit == 1) {
        return airSeen(p, r) + lampsSeen(p, r);
    }
    vec3 t = (sign(r) * uHouseHalf - (p - uHouseAt)) / (r + vec3(1e-5) * step(abs(r), vec3(1e-5)));
    vec3 q = p + r * min(t.x, min(t.y, t.z));
    vec3 c = t.y < min(t.x, t.z) ? (r.y > 0.0 ? uRoomTop : uRoomFloor) : uRoomSide * mix(0.25, 1.0, smoothstep(0.0, 1.2, q.y));
    float along = (uRoomLamps.y - p.y) / max(r.y, 1e-3);
    vec3 at = p + r * along;
    vec2 off = vec2((fract((at.x - uRoomLamps.x) / uRoomLamps.w + 0.5) - 0.5) * uRoomLamps.w, at.z - uRoomLamps.z);
    if (r.y > 0.0) c += uKey * 0.9 * smoothstep(0.17, 0.10, length(off));
    return c;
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
    if (d < 1.0 && (uRoomTop.r > 0.0 || uRoomLit == 1) && (inHouse(p) > 0.5 || texture(uNormal, vUv).a > 0.5)) {
        vec4 g = texture(uNormal, vUv), a = texture(uAlbedo, vUv);
        if (g.a > -0.1) {
            float clear = 1.0 - smoothstep(0.12, 0.50, a.a), face = max(dot(g.xyz, -ray), 0.0);
            vec3 f0 = mix(vec3(0.04), a.rgb * a.rgb, max(g.a, 0.0)), fres = f0 + (1.0 - f0) * pow(1.0 - face, 5.0) * (1.0 - a.a);
            vec3 r = reflect(ray, g.xyz);
            if (clear > 0.01) col += fres * clear * mirror(p + g.xyz * 0.015, r, inHouse(p) > 0.5 && (uRoom != 1 || p.z > uWindowZ) ? room(p, r) : night(r));
        }
    } else if (d < 1.0 && uRoom != 2 && inHouse(p) < 0.5) {
        vec4 g = texture(uNormal, vUv);
        n = g.xyz;
        smoothness = g.a < -0.5 ? 0.0 : 1.0 - smoothstep(0.05, 0.17, texture(uAlbedo, vUv).a);
        if (g.a > 0.01 && g.a < 0.1) smoothness = 1.0 - smoothstep(0.16, 0.48, texture(uAlbedo, vUv).a);  // a car in the rain
        else if (n.y < 0.9) smoothness = 0.0;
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
        r = normalize(r);
        col = mix(col, mirror(p + vec3(0.0, 0.01, 0.0), r, night(r)), fres * smoothness);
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
    if (d >= 1.0) col = uRoom == 2 ? vec3(0.0) : nightSky(ray);
    vec4 f = fogAt(vUv, d);
    float t = (uWindowZ - uEye.z) / (abs(ray.z) < 1e-4 ? 1e-4 : ray.z);
    vec3 q = uEye + ray * t;
    if (uWindow.z > uWindow.x && t > 0.0 && t < distance(p, uEye) && q.x > uWindow.x && q.x < uWindow.z && q.y > uWindow.y && q.y < uWindow.w) {
        // A long window at night: rain on the outside of it, and from indoors mostly a picture of the room.
        bool within = uEye.z < uWindowZ;
        vec2 slip = (beads(q.xy, 0.023, 1.0) + 0.7 * beads(q.xy, 0.012, 5.0)) * 0.016 / max(t, 0.5), at = vUv + slip;
        float other = textureLod(uDepth, at, 0.0).r;
        if ((other >= 1.0 || (worldAt(at, other).z - uWindowZ) * (within ? 1.0 : -1.0) > 0.0) && length(slip) > 0.0) {
            col = other >= 1.0 ? nightSky(ray) : textureLod(uScene, at, 0.0).rgb;
            f = fogAt(at, other);
        }
        col = col * f.a + f.rgb;
        float face = abs(ray.z), fres = 0.11 + 0.89 * pow(1.0 - face, 5.0);
        if (within) col = mix(col, room(q, vec3(ray.xy, -ray.z)), min(fres, 0.8)) + uKey * 0.04 * max(-slip.y, 0.0) * t * 20.0;
        else col = mix(col, night(vec3(ray.xy, -ray.z)), min(fres, 0.8));
    } else {
        col = col * f.a + f.rgb;
    }
    if (uRain > 0.0 && covered(uEye) < 0.5) col += falling(ray, d >= 1.0 ? 60.0 : distance(p, uEye));
    for (int i = 0; i < uLightCount; ++i) {
        vec4 c = uViewProj * vec4(uLights[i].xyz, 1.0);
        if (c.w <= 0.0) continue;
        vec2 at = c.xy / c.w * 0.5 + 0.5;
        if (any(lessThan(at, vec2(0.0))) || any(greaterThan(at, vec2(1.0)))) continue;
        float r = length((vUv - at) * uSize) * 1080.0 / uSize.y;
        if (r > 40.0) continue;
        vec3 thing = worldAt(at, min(textureLod(uDepth, at, 0.0).r, 0.999999));
        if (distance(thing, uEye) < distance(uLights[i].xyz, uEye) - 2.5) continue;
        vec3 tone = mix(vec3(1.0, 0.62, 0.28), vec3(1.0, 0.10, 0.06), uLights[i].w);
        col += tone * (0.30 * exp(-r * r / 2.2) + 0.014 * exp(-r / 7.0));
    }
    oColor = vec4(col, 1.0);
}
