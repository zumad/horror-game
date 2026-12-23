// Paints one layer of the material array at start-up: color and roughness, then height.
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
float stain(vec2 uv, float seed, float lo, float hi) { return smoothstep(lo, hi, tfbm(uv, 3.0, 5, seed)); }

void main() {
    vec2 uv = vUv;
    vec3 c = vec3(0.5);
    float r = 0.8, h = 0.5;
    if (uLayer == 0) {  // field stone, with lake growth in the hollows
        float big = tfbm(uv, 4.0, 6, 1.0), fine = tfbm(uv, 32.0, 4, 2.0);
        float pits = smoothstep(0.32, 0.05, cells(uv, 26.0, 3.0).x) * smoothstep(0.45, 0.7, tfbm(uv, 6.0, 3, 4.0));
        float seam = 1.0 - smoothstep(0.0, 0.05, abs(tfbm(uv, 3.0, 5, 5.0) - 0.5));
        h = 0.55 * big + 0.35 * fine - 0.25 * pits - 0.10 * seam + 0.1;
        c = mix(vec3(0.15, 0.145, 0.135), vec3(0.34, 0.32, 0.285), smoothstep(0.3, 0.7, big * 0.6 + fine * 0.4));
        c = mix(c, vec3(0.30, 0.24, 0.17), 0.5 * stain(uv, 7.0, 0.52, 0.7));
        float scum = smoothstep(0.62, 0.38, h + 0.25 * (tfbm(uv, 8.0, 4, 9.0) - 0.5));
        c = mix(c, vec3(0.060, 0.066, 0.040), 0.8 * scum);
        r = mix(0.72, 0.9, fine) - 0.12 * scum;
    } else if (uLayer == 1) {  // lake mud
        float big = tfbm(uv, 3.0, 6, 11.0), fine = tfbm(uv, 40.0, 4, 12.0);
        float grit = smoothstep(0.22, 0.08, cells(uv, 48.0, 13.0).x) * step(0.72, tnoise(uv, 48.0, 14.0));
        h = 0.5 * big + 0.28 * fine + 0.3 * grit;
        c = mix(vec3(0.075, 0.060, 0.045), vec3(0.165, 0.135, 0.10), smoothstep(0.3, 0.72, big));
        c = mix(c, vec3(0.055, 0.060, 0.038), 0.55 * stain(uv, 15.0, 0.5, 0.68));
        c = mix(c, vec3(0.24, 0.22, 0.19), 0.6 * grit);
        r = 0.62 + 0.3 * fine;
    } else if (uLayer == 2) {  // iron, long under water
        float big = tfbm(uv, 5.0, 6, 21.0), fine = tfbm(uv, 50.0, 3, 22.0);
        float flake = smoothstep(0.34, 0.72, 0.55 * tfbm(uv, 9.0, 5, 23.0) + 0.45 * fine);
        h = 0.35 * big + 0.3 * fine + 0.35 * flake;
        c = mix(vec3(0.045, 0.036, 0.032), vec3(0.095, 0.054, 0.034), flake);
        c = mix(c, vec3(0.17, 0.092, 0.044), 0.6 * smoothstep(0.55, 0.8, fine) * flake);
        c = mix(c, vec3(0.055, 0.058, 0.045), 0.5 * stain(uv, 24.0, 0.55, 0.7));
        r = mix(0.5, 0.92, flake);
    } else if (uLayer == 3) {  // waterlogged wood, grain along x
        vec2 g = vec2(uv.x, uv.y + 0.02 * (tnoise(uv, 4.0, 31.0) - 0.5));
        float grain = tnoise(vec2(g.x * 8.0, g.y * 64.0), vec2(8.0, 64.0), 32.0) * 0.5 + 0.3 * tnoise(vec2(g.x * 8.0, g.y * 128.0), vec2(8.0, 128.0), 33.0) + 0.2 * tnoise(uv, 64.0, 34.0);
        float split = smoothstep(0.72, 0.85, tnoise(vec2(g.x * 2.0, g.y * 32.0), vec2(2.0, 32.0), 35.0));
        h = 0.75 * grain + 0.2 - 0.4 * split;
        c = mix(vec3(0.050, 0.038, 0.028), vec3(0.20, 0.155, 0.11), grain);
        c = mix(c, vec3(0.05, 0.055, 0.035), 0.5 * stain(uv, 36.0, 0.5, 0.7));
        c *= 1.0 - 0.7 * split;
        r = 0.8;
    } else if (uLayer == 4) {  // canvas sheet
        vec2 w = uv * 128.0;
        float weave = 0.5 + 0.25 * (sin(w.x * 2.0 * PI) * sign(sin(w.y * PI)) + sin(w.y * 2.0 * PI) * sign(sin(w.x * PI)));
        float damp = stain(uv, 41.0, 0.42, 0.62);
        h = 0.55 * weave + 0.45 * tfbm(uv, 6.0, 5, 42.0);
        c = mix(vec3(0.30, 0.285, 0.225), vec3(0.17, 0.15, 0.11), damp) * (0.8 + 0.2 * weave);
        r = 0.92 - 0.15 * damp;
    } else if (uLayer == 5) {  // herringbone overcoat
        vec2 w = uv * 32.0;
        float col = floor(w.x);
        float zig = fract(w.y * 2.0 + (mod(col, 2.0) < 1.0 ? fract(w.x) : 1.0 - fract(w.x)) * 2.0);
        float fuzz = tfbm(uv, 64.0, 4, 51.0);
        h = 0.4 * smoothstep(0.2, 0.5, abs(zig - 0.5)) + 0.6 * fuzz;
        c = mix(vec3(0.050, 0.046, 0.043), vec3(0.135, 0.125, 0.112), smoothstep(0.18, 0.32, abs(zig - 0.5)));
        c *= 0.6 + 0.8 * fuzz;
        r = 0.97;
    } else if (uLayer == 6) {  // blue knit
        vec2 w = uv * vec2(36.0, 48.0);
        float side = abs(fract(w.x) - 0.5) * 2.0;
        float loop = fract(w.y + side * 0.9);
        float yarn = smoothstep(0.0, 0.35, loop) * smoothstep(1.0, 0.6, loop) * smoothstep(1.0, 0.75, side) * smoothstep(0.0, 0.18, side);
        float fuzz = tfbm(uv, 64.0, 4, 61.0);
        h = 0.8 * yarn + 0.2 * fuzz;
        c = mix(vec3(0.020, 0.045, 0.095), vec3(0.085, 0.175, 0.33), yarn) * (0.7 + 0.6 * fuzz);
        c = mix(c, vec3(0.12, 0.11, 0.08), 0.35 * stain(uv, 62.0, 0.55, 0.72));
        r = 0.95;
    } else if (uLayer == 7) {  // poured concrete, board marked
        float board = fract(uv.y * 8.0);
        float line = smoothstep(0.03, 0.0, min(board, 1.0 - board));
        float fine = tfbm(uv, 48.0, 4, 71.0), big = tfbm(uv, 4.0, 5, 72.0);
        float hole = smoothstep(0.12, 0.05, cells(uv, 18.0, 73.0).x) * step(0.6, tnoise(uv, 18.0, 74.0));
        float streak = tnoise(vec2(uv.x * 64.0, uv.y * 4.0), vec2(64.0, 4.0), 75.0) * smoothstep(0.35, 0.7, tnoise(uv, 4.0, 76.0));
        h = 0.5 + 0.25 * (fine - 0.5) - 0.3 * line - 0.4 * hole;
        c = mix(vec3(0.20, 0.195, 0.18), vec3(0.33, 0.32, 0.295), big) * (0.85 + 0.3 * fine) * (1.0 - 0.35 * line) * (1.0 - 0.6 * streak);
        r = 0.85;
    } else if (uLayer == 8) {  // dried silt: runs, cracks, a skin
        float run = tnoise(vec2(uv.x * 32.0, uv.y * 8.0), vec2(32.0, 8.0), 81.0) * 0.5 + tfbm(uv, 8.0, 5, 82.0) * 0.5;
        vec2 cr = cells(uv + 0.012 * tfbm(uv, 16.0, 3, 86.0), 9.0, 83.0);
        float crack = smoothstep(0.07, 0.0, cr.y - cr.x) * smoothstep(0.4, 0.62, tfbm(uv, 4.0, 3, 84.0));
        float fine = tfbm(uv, 64.0, 3, 85.0);
        h = 0.6 * run + 0.25 * fine - 0.5 * crack + 0.15;
        c = mix(vec3(0.105, 0.092, 0.072), vec3(0.235, 0.205, 0.16), run) * (0.8 + 0.4 * fine) * (1.0 - 0.7 * crack);
        c = mix(c, vec3(0.075, 0.082, 0.050), 0.5 * stain(uv, 87.0, 0.5, 0.66));
        r = 0.86;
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
        vec2 cr = cells(uv, 48.0, 111.0);
        float grain = smoothstep(0.0, 0.25, cr.y - cr.x), big = tfbm(uv, 5.0, 5, 112.0);
        h = 0.5 * grain + 0.4 * big;
        c = mix(vec3(0.070, 0.034, 0.018), vec3(0.21, 0.115, 0.062), big) * (0.7 + 0.3 * grain);
        r = 0.55 + 0.25 * (1.0 - grain);
    } else if (uLayer == 12) {  // lead
        float dent = tfbm(uv, 8.0, 5, 121.0), scratch = smoothstep(0.75, 0.95, tnoise(vec2(uv.x * 4.0 + uv.y * 128.0, uv.y * 64.0), vec2(4.0, 64.0), 122.0));
        h = 0.7 * dent - 0.2 * scratch + 0.2;
        c = mix(vec3(0.15, 0.155, 0.165), vec3(0.33, 0.335, 0.35), dent) + 0.15 * scratch;
        r = 0.48 + 0.25 * tfbm(uv, 32.0, 3, 123.0);
    } else if (uLayer == 13) {  // paint on steel, chipped. White: the mesh tints it.
        float chip = smoothstep(0.60, 0.66, tfbm(uv, 12.0, 6, 131.0)), dirt = tfbm(uv, 6.0, 5, 132.0);
        h = 0.6 - 0.35 * chip + 0.06 * tfbm(uv, 64.0, 2, 133.0);
        c = mix(vec3(0.75) * (0.6 + 0.6 * dirt), vec3(0.30, 0.13, 0.06), chip);
        r = 0.42 + 0.4 * chip + 0.15 * dirt;
    } else if (uLayer == 14) {  // dirty glass
        float dirt = tfbm(uv, 6.0, 5, 141.0);
        h = 0.5;
        c = mix(vec3(0.03, 0.035, 0.035), vec3(0.16, 0.14, 0.11), smoothstep(0.4, 0.7, dirt));
        r = 0.08 + 0.5 * smoothstep(0.4, 0.7, dirt);
    } else if (uLayer == 16) {  // plaster, painted twice, smoked in for years
        float big = tfbm(uv, 3.0, 5, 161.0), fine = tfbm(uv, 40.0, 4, 162.0);
        vec2 cr = cells(uv + 0.03 * tfbm(uv, 8.0, 4, 163.0), 3.0, 164.0);
        float crack = smoothstep(0.012, 0.0, cr.y - cr.x) * smoothstep(0.5, 0.65, tfbm(uv, 3.0, 3, 165.0));
        h = 0.6 + 0.10 * fine + 0.10 * tnoise(uv, 12.0, 166.0) - 0.5 * crack;
        c = mix(vec3(0.40, 0.385, 0.33), vec3(0.54, 0.52, 0.45), big) * (0.92 + 0.12 * fine) * (1.0 - 0.6 * crack);
        c = mix(c, vec3(0.30, 0.25, 0.17), 0.45 * stain(uv, 167.0, 0.56, 0.74));
        r = 0.78;
    } else if (uLayer == 17) {  // varnished wood, grain along x
        vec2 g = vec2(uv.x, uv.y + 0.03 * (tnoise(uv, 3.0, 171.0) - 0.5));
        float grain = 0.55 * tnoise(vec2(g.x * 3.0, g.y * 48.0), vec2(3.0, 48.0), 172.0) + 0.3 * tnoise(vec2(g.x * 8.0, g.y * 128.0), vec2(8.0, 128.0), 173.0) + 0.15 * tnoise(vec2(g.x * 16.0, g.y * 64.0), vec2(16.0, 64.0), 174.0);
        float scratch = smoothstep(0.86, 0.97, tnoise(vec2(uv.x * 8.0 + uv.y * 192.0, uv.y * 64.0), vec2(8.0, 64.0), 175.0));
        h = 0.5 + 0.12 * grain - 0.15 * scratch;
        c = mix(vec3(0.060, 0.030, 0.015), vec3(0.185, 0.100, 0.052), grain) + 0.05 * scratch;
        r = 0.30 + 0.18 * tfbm(uv, 6.0, 5, 176.0) + 0.2 * scratch;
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
    } else if (uLayer == 22) {  // cotton twill
        vec2 w = uv * 96.0;
        float twill = 0.5 + 0.5 * sin((w.x + w.y) * 2.0 * PI), thread = 0.5 + 0.5 * sin((w.x - w.y) * 2.0 * PI);
        float fuzz = tfbm(uv, 64.0, 3, 221.0), worn = tfbm(uv, 4.0, 5, 222.0);
        h = 0.45 * twill + 0.2 * thread + 0.35 * fuzz;
        c = vec3(0.86 + 0.12 * worn) * (0.80 + 0.14 * twill + 0.12 * fuzz);
        r = 0.94;
    } else if (uLayer == 23) {  // chrome, wiped every night for years
        float wipe = tfbm(uv, 4.0, 5, 231.0), scratch = smoothstep(0.80, 0.97, tnoise(vec2(uv.x * 8.0 + uv.y * 256.0, uv.y * 128.0), vec2(8.0, 128.0), 232.0));
        h = 0.5 + 0.04 * tfbm(uv, 5.0, 3, 233.0);
        c = vec3(0.66, 0.67, 0.69) * (0.92 + 0.08 * wipe);
        r = 0.09 + 0.12 * smoothstep(0.45, 0.8, wipe) + 0.18 * scratch;
    } else if (uLayer == 24) {  // checked linoleum, four squares to a repeat
        vec2 g = uv * 2.0, edge = min(fract(g), 1.0 - fract(g));
        float dark = mod(floor(g.x) + floor(g.y), 2.0), gap = smoothstep(0.006, 0.001, min(edge.x, edge.y));
        float marble = tfbm(uv + 0.05 * tfbm(uv, 8.0, 3, 241.0), 12.0, 5, 242.0), dirt = tfbm(uv, 5.0, 5, 243.0);
        float scuff = smoothstep(0.80, 0.97, tnoise(vec2(uv.x * 16.0 + uv.y * 64.0, uv.y * 32.0), vec2(16.0, 32.0), 244.0));
        h = 0.6 - 0.4 * gap;
        c = mix(mix(vec3(0.44, 0.42, 0.35), vec3(0.58, 0.56, 0.48), marble), mix(vec3(0.018, 0.022, 0.020), vec3(0.055, 0.062, 0.058), marble), dark);
        c = mix(c, vec3(0.20, 0.17, 0.13), 0.30 * smoothstep(0.45, 0.75, dirt) + 0.15 * scuff) * (1.0 - 0.6 * gap);
        r = 0.20 + 0.25 * smoothstep(0.4, 0.75, dirt) + 0.25 * scuff;
    } else {
        c = vec3(0.0);
        r = 1.0;
    }
    oColor = vec4(sqrt(clamp(c, 0.0, 1.0)), clamp(r, 0.04, 1.0));
    oHeight = clamp(h, 0.0, 1.0);
}
