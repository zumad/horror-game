// What a room's walls have had to put up with, laid over them after they are drawn. Kinds 0 to 2 only
// darken what is there; kind 3 is a hole in the paint, and kind 4 the shadows and cracks round that hole. Kind 5 is coffee.
#include "common.glsl"
in vec2 vAt;
uniform mat4 uModel;
uniform vec2 uSize;     // meters
uniform vec3 uTint;
uniform float uSeed;
uniform int uKind;
uniform sampler2DArray uColors, uNormals;
layout(location = 0) out vec4 oAlbedo;
layout(location = 1) out vec4 oNormal;

float cloud(vec2 p) { return 0.55 * noise(p + uSeed) + 0.28 * noise(p * 2.3 + uSeed + 7.0) + 0.17 * noise(p * 5.1 + uSeed + 3.0); }

// Old paint breaks along its cracks, so it comes away a piece at a time.
const float PIECE = 0.034;
vec2 middle(vec2 cell) { return cell + 0.5 + 0.82 * (hash22(cell + uSeed) - 0.5); }
float loose(vec2 c) {  // over 0: gone
    vec2 u = c * PIECE / (uSize * 0.5);
    if (max(abs(u.x), abs(u.y)) > 0.93) return -1.0;
    return 0.62 - length(u) + 1.15 * (cloud(c * 0.19) - 0.5) + 0.12 * (hash12(floor(c) + 9.0) - 0.5);
}

void main() {
    vec2 m = vAt * uSize * 0.5;
    oNormal = vec4(0.0);
    if (uKind == 0) {  // ran down and dried
        float x = m.x, y = uSize.y * 0.5 - m.y;
        x += 0.016 * (noise(vec2(x * 9.0 + uSeed, y * 2.5)) - 0.5) + 0.005 * (noise(vec2(x * 40.0, y * 9.0 + uSeed)) - 0.5);
        float thread = smoothstep(0.46, 0.86, noise(vec2(x * 52.0 + uSeed, uSeed))) * (0.45 + 0.75 * noise(vec2(x * 170.0, y * 1.6 + uSeed)));
        float broad = smoothstep(0.35, 0.80, noise(vec2(x * 7.0 + uSeed, y * 0.7 + 4.0)));
        float len = uSize.y * (0.30 + 0.85 * noise(vec2(x * 30.0 + uSeed, 11.0)));
        float a = (0.62 * thread * smoothstep(len, len * 0.25, y) + 0.34 * broad * smoothstep(uSize.y * 0.8, 0.0, y)) * smoothstep(1.0, 0.65, abs(vAt.x)) * smoothstep(0.0, 0.02, y);
        oAlbedo = vec4(sqrt(mix(vec3(1.0), uTint, clamp(a, 0.0, 1.0))), 1.0);
        return;
    }
    if (uKind == 1) {  // came through the ceiling more than once, and each time left its edge
        float a = 0.0;
        for (int k = 0; k < 3; ++k) {
            float f = float(k), wide = 0.86 - 0.21 * f;
            vec2 off = (hash22(vec2(uSeed, f)) - 0.5) * 0.30 * f;
            float r = length(vAt - off) + 0.55 * (cloud(vAt * 1.7 + f * 13.0) - 0.5) + 0.05 * (noise(m * 90.0) - 0.5);
            float in_ = smoothstep(wide, wide - 0.03, r);
            a = max(a, in_ * (0.16 + 0.10 * f + (0.62 - 0.12 * f) * exp(-(wide - r) * 13.0)));
        }
        a *= 0.75 + 0.5 * noise(m * 14.0 + uSeed);
        oAlbedo = vec4(sqrt(mix(vec3(1.0), uTint, clamp(a, 0.0, 1.0))), 1.0);
        return;
    }
    if (uKind == 2) {  // hands, smoke, and backs of chairs
        float a = smoothstep(1.0, 0.15, length(vAt) + 0.7 * (cloud(m * 9.0) - 0.5)) * (0.55 + 0.75 * noise(m * 37.0 + uSeed));
        oAlbedo = vec4(sqrt(mix(vec3(1.0), uTint, clamp(a, 0.0, 1.0))), 1.0);
        return;
    }
    if (uKind == 5) {  // a cup stood here, more than once, and was too full
        float turn = atan(vAt.y, vAt.x), r = length(vAt) + 0.018 * (noise(vec2(turn * 2.0 + uSeed, uSeed)) - 0.5);
        float ring = exp(-pow((r - 0.70) / 0.022, 2.0)) + 0.45 * smoothstep(0.76, 0.70, r) * smoothstep(0.55, 0.70, r) + 0.12 * smoothstep(0.70, 0.40, r) * noise(m * 210.0);
        float a = ring * smoothstep(0.25, 0.62, noise(vec2(cos(turn), sin(turn)) * 1.6 + uSeed)) * (0.6 + 0.6 * noise(m * 330.0)) + 0.5 * smoothstep(0.05, 0.02, length(vAt - (hash22(vec2(uSeed, 2.0)) - 0.5) * 1.7));
        oAlbedo = vec4(sqrt(mix(vec3(1.0), uTint, clamp(a, 0.0, 1.0))), 1.0);
        return;
    }
    vec2 q = m / PIECE;
    q += 0.90 * (vec2(noise(q * 0.8 + uSeed), noise(q * 0.8 + uSeed + 31.0)) - 0.5) + 0.12 * (vec2(noise(q * 5.7), noise(q * 5.7 + 17.0)) - 0.5);
    vec2 home = floor(q), mine = vec2(0.0);
    float near = 1e9;
    for (int j = -1; j <= 1; ++j)
        for (int i = -1; i <= 1; ++i) {
            vec2 c = middle(home + vec2(i, j));
            float d = dot(c - q, c - q);
            if (d < near) near = d, mine = c;
        }
    float here = loose(mine), line = 9.0, lip = 9.0;
    vec2 lean = vec2(0.0);
    for (int j = -2; j <= 2; ++j)
        for (int i = -2; i <= 2; ++i) {
            vec2 c = middle(home + vec2(i, j)), to = c - mine;
            if (dot(to, to) < 1e-6) continue;
            vec2 way = normalize(to);
            float d = dot(0.5 * (c + mine) - q, way);
            line = min(line, d);
            if ((loose(c) > 0.0) != (here > 0.0)) {
                float e = d / (1.0 + 1.3 * max(way.y, 0.0));  // what hangs over the hole from above throws the longer shadow
                if (e < lip) lip = e, lean = way;
            }
        }
    if (uKind == 4) {
        float shut = here > 0.0 ? 0.80 * exp(-max(lip, 0.0) * 6.0) : 0.55 * smoothstep(0.07, 0.0, line) * smoothstep(-0.34, -0.02, here) + 0.22 * smoothstep(-0.25, 0.0, here) * smoothstep(0.5, 0.0, lip);
        if (max(abs(vAt.x), abs(vAt.y)) > 0.97) shut = 0.0;
        oAlbedo = vec4(vec3(1.0 - shut * 0.62), 1.0);
        return;
    }
    if (here <= 0.0) discard;
    vec3 at = vec3(m * 1.9 + uSeed, 7.0);
    vec3 under = texture(uColors, at).rgb * 1.75 * sqrt(uTint) * (0.72 + 0.50 * cloud(m * 6.0));
    vec2 t = texture(uNormals, at).xy * 2.0 - 1.0;
    t = t * 0.9 - lean * 0.55 * smoothstep(0.16, 0.0, lip);
    oAlbedo = vec4(min(under, 1.0), 0.93);
    oNormal = vec4(normalize(mat3(uModel) * vec3(t, 1.0)), 0.0);
}
