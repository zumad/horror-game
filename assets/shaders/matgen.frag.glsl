// Paints the layers of the material array that are not photographs (src/renderer.cpp, kLayer) at start-up: color and roughness, then height.
#include "common.glsl"
in vec2 vUv;
uniform int uLayer;
layout(location = 0) out vec4 oColor;   // rgb: sqrt of the albedo, a: roughness
layout(location = 1) out float oHeight; // 0..1

// Everything repeats over the unit square, whatever the frequency.
float tnoise(vec2 p, vec2 freq, float seed) {  // p in cells, freq of them to the square each way
    vec2 i = floor(p), f = fract(p);
    f = f * f * f * (f * (f * 6.0 - 15.0) + 10.0);
    vec2 a = mod(i, freq), b = mod(i + 1.0, freq);
    vec2 s = vec2(seed * 17.3, seed * 9.1);
    return mix(mix(hash12(a + s), hash12(vec2(b.x, a.y) + s), f.x), mix(hash12(vec2(a.x, b.y) + s), hash12(b + s), f.x), f.y);
}
float tnoise(vec2 uv, float freq, float seed) { return tnoise(uv * freq, vec2(freq), seed); }
float tfbm(vec2 uv, float freq, int oct, float seed) {
    float sum = 0.0, amp = 0.5, norm = 0.0;
    for (int o = 0; o < oct; ++o) {
        sum += amp * tnoise(uv, freq, seed + float(o));
        norm += amp;
        freq *= 2.0;
        amp *= 0.5;
    }
    return sum / norm;
}
// Distance to the nearest and second nearest cell point.
vec2 cells(vec2 uv, float freq, float seed) {
    vec2 p = uv * freq, i = floor(p), f = fract(p);
    vec2 best = vec2(9.0);
    for (int y = -1; y <= 1; ++y)
        for (int x = -1; x <= 1; ++x) {
            vec2 g = vec2(x, y);
            vec2 o = hash22(mod(i + g, freq) + seed * 13.7);
            float d = length(g + o - f);
            if (d < best.x) best = vec2(d, best.x);
            else if (d < best.y) best.y = d;
        }
    return best;
}

void main() {
    vec2 uv = vUv;
    vec3 c = vec3(0.5);
    float r = 0.8, h = 0.5;
    if (uLayer == 5) {  // herringbone overcoat
        vec2 w = uv * 32.0;
        float col = floor(w.x);
        float zig = fract(w.y * 2.0 + (mod(col, 2.0) < 1.0 ? fract(w.x) : 1.0 - fract(w.x)) * 2.0);
        float fuzz = tfbm(uv, 64.0, 4, 51.0);
        h = 0.4 * smoothstep(0.2, 0.5, abs(zig - 0.5)) + 0.6 * fuzz;
        c = mix(vec3(0.050, 0.046, 0.043), vec3(0.135, 0.125, 0.112), smoothstep(0.18, 0.32, abs(zig - 0.5)));
        c *= 0.6 + 0.8 * fuzz;
        r = 0.97;
    } else if (uLayer == 9) {  // pondweed
        float vein = tnoise(vec2(uv.y * 8.0, uv.x * 64.0), vec2(8.0, 64.0), 91.0), big = tfbm(uv, 6.0, 4, 92.0);
        h = 0.5 * vein + 0.5 * big;
        c = mix(vec3(0.018, 0.024, 0.010), vec3(0.075, 0.085, 0.030), vein * 0.5 + big * 0.5);
        r = 0.80;
    } else if (uLayer == 10) {  // mussel shell
        float band = 0.5 + 0.5 * sin((uv.y + 0.03 * tnoise(uv, 6.0, 101.0)) * 2.0 * PI * 24.0);
        float wear = smoothstep(0.5, 0.75, tfbm(uv, 10.0, 5, 102.0));
        h = 0.5 * band + 0.3 * wear;
        c = mix(vec3(0.030, 0.026, 0.030), vec3(0.085, 0.070, 0.060), band);
        c = mix(c, vec3(0.42, 0.40, 0.42), 0.7 * wear);
        r = 0.32;
    } else if (uLayer == 11) {  // leather
        vec2 cr = cells(uv, 104.0, 111.0);
        float grain = smoothstep(0.0, 0.25, cr.y - cr.x), big = tfbm(uv, 5.0, 5, 112.0);
        h = 0.5 * grain + 0.4 * big;
        c = mix(vec3(0.070, 0.034, 0.018), vec3(0.21, 0.115, 0.062), big) * (0.7 + 0.3 * grain);
        r = 0.55 + 0.25 * (1.0 - grain);
    } else if (uLayer == 14) {  // dirty glass
        float dirt = tfbm(uv, 6.0, 5, 141.0);
        h = 0.5;
        c = mix(vec3(0.03, 0.035, 0.035), vec3(0.16, 0.14, 0.11), smoothstep(0.4, 0.7, dirt));
        r = 0.08 + 0.5 * smoothstep(0.4, 0.7, dirt);
    } else if (uLayer == 18) {  // paper and card. White: the mesh tints it.
        float fiber = tfbm(uv, 48.0, 4, 181.0), age = tfbm(uv, 4.0, 5, 182.0);
        h = 0.5 + 0.10 * fiber;
        c = mix(vec3(0.78, 0.74, 0.64), vec3(0.88, 0.86, 0.80), age) * (0.93 + 0.1 * fiber);
        r = 0.88;
    } else if (uLayer == 19) {  // bakelite and enamel. White: the mesh tints it.
        float wipe = tfbm(uv, 5.0, 5, 191.0);
        h = 0.5;
        c = vec3(0.90 + 0.10 * wipe);
        r = 0.17 + 0.05 * smoothstep(0.40, 0.80, wipe);
    } else if (uLayer == 20) {  // skin: pores, and blood that is never the same everywhere. Tinted by the mesh.
        vec2 pore = cells(uv, 64.0, 201.0), wide = cells(uv + 0.01 * tfbm(uv, 16.0, 3, 202.0), 40.0, 203.0);
        float blood = tfbm(uv, 5.0, 5, 204.0), fine = tfbm(uv, 48.0, 3, 205.0);
        float line = smoothstep(0.10, 0.0, wide.y - wide.x);
        h = 0.6 - 0.35 * smoothstep(0.26, 0.06, pore.x) - 0.22 * line + 0.15 * fine;
        c = mix(vec3(0.98, 0.93, 0.90), vec3(0.98, 0.80, 0.74), smoothstep(0.35, 0.7, blood)) * (0.90 + 0.14 * fine);
        c *= 1.0 - 0.10 * smoothstep(0.26, 0.06, pore.x);
        r = 0.46 + 0.16 * fine + 0.10 * tfbm(uv, 7.0, 3, 206.0);
    } else if (uLayer == 21) {  // hair, running along y
        float strand = 0.5 * tnoise(vec2(uv.x * 128.0, uv.y * 4.0), vec2(128.0, 4.0), 211.0) + 0.35 * tnoise(vec2(uv.x * 256.0, uv.y * 4.0), vec2(256.0, 4.0), 212.0) + 0.15 * tnoise(vec2(uv.x * 64.0, uv.y * 8.0), vec2(64.0, 8.0), 213.0);
        h = strand;
        c = vec3(1.0) * mix(0.35, 1.0, smoothstep(0.25, 0.75, strand));
        r = 0.42 + 0.2 * strand;
    } else if (uLayer == 23) {  // chrome, wiped every night for years
        float wipe = tfbm(uv, 4.0, 5, 231.0), scratch = smoothstep(0.80, 0.97, tnoise(vec2(uv.x * 8.0 + uv.y * 256.0, uv.y * 128.0), vec2(8.0, 128.0), 232.0));
        h = 0.5 + 0.04 * tfbm(uv, 5.0, 3, 233.0);
        c = vec3(0.66, 0.67, 0.69) * (0.92 + 0.08 * wipe);
        r = 0.09 + 0.12 * smoothstep(0.45, 0.8, wipe) + 0.18 * scratch;
    } else if (uLayer == 25) {  // glazed tile, four inches square, sixteen to a repeat. White: the mesh tints it.
        vec2 g = uv * 4.0, i = floor(g), f = fract(g), edge = min(f, 1.0 - f);
        vec2 off = (hash22(i + 3.7) - 0.5) * 0.010;  // nobody ever laid them quite straight
        float d = min(edge.x + off.x, edge.y + off.y), grout = smoothstep(0.026, 0.012, d + 0.006 * (tfbm(uv, 48.0, 3, 251.0) - 0.5)), tone = hash12(i + 9.1);
        vec2 craze = cells(uv + 0.004 * tfbm(uv, 32.0, 2, 252.0), 38.0, 253.0);
        float hair = smoothstep(0.030, 0.0, craze.y - craze.x) * smoothstep(0.35, 0.6, tfbm(uv, 4.0, 3, 254.0) + 0.25 * (tone - 0.5));
        float corner = smoothstep(0.075, 0.03, min(edge.x + edge.y, 1.0)) * step(0.80, hash12(i * 1.7 + 21.0)), glaze = tfbm(uv, 9.0, 4, 255.0);
        h = 0.72 + 0.10 * smoothstep(0.02, 0.09, d) + 0.05 * glaze - 0.45 * grout - 0.25 * corner - 0.02 * hair;
        c = vec3(0.70, 0.71, 0.69) * (0.80 + 0.26 * tone) * (0.93 + 0.12 * glaze) * (1.0 - 0.30 * hair);
        c = mix(c, vec3(0.62, 0.52, 0.42), 0.8 * corner);
        c = mix(c, vec3(0.20, 0.18, 0.145) * (0.7 + 0.5 * tfbm(uv, 24.0, 3, 256.0)), grout);
        r = mix(0.13 + 0.10 * smoothstep(0.45, 0.75, glaze) + 0.12 * hair, 0.92, max(grout, 0.8 * corner));
    } else {
        c = vec3(0.0);
        r = 1.0;
    }
    oColor = vec4(sqrt(clamp(c, 0.0, 1.0)), clamp(r, 0.04, 1.0));
    oHeight = clamp(h, 0.0, 1.0);
}
