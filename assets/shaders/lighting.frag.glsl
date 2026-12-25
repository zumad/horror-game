#include "common.glsl"
#include "frame.glsl"
#include "laid.glsl"
uniform sampler2D uLaid;
in vec2 vUv;
uniform sampler2D uDepth, uAlbedo, uNormal, uAo;
layout(location = 0) out vec4 oColor;

const vec2 DISK[16] = vec2[16](vec2(-0.942, -0.399), vec2(0.946, -0.769), vec2(-0.094, -0.929), vec2(0.345, 0.294), vec2(-0.916, 0.458),
    vec2(-0.815, -0.879), vec2(-0.383, 0.277), vec2(0.975, 0.756), vec2(0.443, -0.975), vec2(0.537, -0.474), vec2(-0.265, -0.419),
    vec2(0.792, 0.191), vec2(-0.242, 0.997), vec2(-0.814, 0.914), vec2(0.200, 0.786), vec2(0.144, -0.141));

float torchShadow(vec3 p, vec3 n) {
    vec3 q = p + n * (0.006 + 0.0025 * length(p - uTorchPos));
    vec4 s = uShadowMat * vec4(q, 1.0);
    if (s.w <= 0.0) return 0.0;
    vec3 c = s.xyz / s.w * 0.5 + 0.5;
    c.z -= 0.00004;
    float a = ign(gl_FragCoord.xy, uFrame) * 2.0 * PI;
    mat2 rot = mat2(cos(a), sin(a), -sin(a), cos(a));
    float sum = 0.0;
    for (int i = 0; i < 16; ++i) sum += texture(uShadow, vec3(c.xy + rot * DISK[i] * 0.0016, c.z));
    return sum / 16.0;
}
vec3 brdf(vec3 albedo, float rough, float metal, vec3 n, vec3 v, vec3 l) {
    vec3 h = normalize(v + l);
    float nl = max(dot(n, l), 0.0), nv = max(dot(n, v), 1e-3), nh = max(dot(n, h), 0.0), vh = max(dot(v, h), 0.0);
    float a = rough * rough, a2 = a * a;
    float dd = nh * nh * (a2 - 1.0) + 1.0;
    float D = a2 / (PI * dd * dd);
    float k = (rough + 1.0) * (rough + 1.0) / 8.0;
    float G = 1.0 / ((nl * (1.0 - k) + k) * (nv * (1.0 - k) + k) * 4.0);
    vec3 F0 = mix(vec3(0.04), albedo, metal);
    vec3 F = F0 + (1.0 - F0) * pow(1.0 - vh, 5.0);
    return (albedo * (1.0 - metal) / PI + min(D * G, 9.0) * F) * nl;
}
// Light goes a little way into skin and comes out redder, so shadows on a face are never quite hard.
vec3 skinLit(vec3 albedo, float rough, vec3 n, vec3 v, vec3 l, float lit) {
    const vec3 deep = vec3(0.34, 0.15, 0.09);
    float nl = dot(n, l);
    vec3 soft = clamp((vec3(nl) + deep) / ((1.0 + deep) * (1.0 + deep)), 0.0, 1.0);
    vec3 shade = mix(vec3(lit), sqrt(vec3(lit)) * vec3(1.0, 0.72, 0.60), 0.5 * (1.0 - lit));
    vec3 shine = brdf(vec3(0.0), rough, 0.0, n, v, l) * 0.75 + brdf(vec3(0.0), rough * 0.62, 0.0, n, v, l) * 0.18;
    return albedo / PI * soft * shade + shine * lit;
}
void main() {
    float d = texture(uDepth, vUv).r;
    if (d >= 1.0) { oColor = vec4(0.0, 0.0, 0.0, 1.0); return; }
    vec4 g0 = texture(uAlbedo, vUv), g1 = texture(uNormal, vUv);
    if (g1.a < -1.5) {  // gives light: roughness says how much, and whether the sign's flicker rules it
        oColor = vec4(g0.rgb * g0.rgb * (g0.a > 0.5 ? uKey * 7.0 : vec3(g0.a * 2.0)), 1.0);
        return;
    }
    if (g1.a < -0.5) { oColor = vec4(0.0, 0.0, 0.0, 1.0); return; }
    vec3 albedo = g0.rgb * g0.rgb, n = normalize(g1.xyz);
    vec3 p = worldAt(vUv, d), v = normalize(uEye - p);
    float ao = texture(uAo, vUv).r, house = inHouse(p), roof = covered(p);
    vec3 sum = vec3(0.0);
    bool skin = g1.a < -0.1;
    g1.a = max(g1.a, 0.0);

    // The flashlight.
    vec3 q = p - uTorchPos;
    float td = length(q), cone = torchCone(q);
    if (cone > 0.001 && uTorchColor.r > 0.0) {
        float lit = torchShadow(p, n);
        sum += (skin ? skinLit(albedo, g0.a, n, v, -q / td, lit) : brdf(albedo, g0.a, g1.a, n, v, -q / td) * lit) * uTorchColor * cone * torchFalloff(td) * torchTaken(td, under(p)) * PI * mix(1.0, ao, 0.35);
    }

    // What the lit patch throws back into the room.
    vec3 b = uBouncePos - p;
    float bd2 = dot(b, b);
    vec3 bl = b / sqrt(bd2 + 1e-4);
    float facing = max(dot(uBounceNormal, -bl), 0.0) * 0.75 + 0.25;
    float wrap = max(dot(n, bl) * 0.7 + 0.3, 0.0);
    sum += albedo * uBounceColor * facing * wrap / (bd2 + 0.55) * ao;
    // Light spilling around the edge of the lens.
    if (uTorchWide < 1.9) sum += albedo * uTorchColor * 0.007 / (td * td + 0.4) * max(dot(n, -q / td), 0.0) * ao;

    // The night: gray from above outside, next to nothing inside.
    float up = n.y * 0.5 + 0.5, open = uRoom > 0 || uKeyAt.w > 1.5 ? 1.0 : 1.0 - roof, wet = under(p);
    vec3 sky = mix(vec3(0.0075, 0.0088, 0.0106), vec3(0.021, 0.0255, 0.031), up) * (1.0 + 5.5 * uDawn);
    vec3 dark = vec3(0.0021, 0.0023, 0.0027);
    vec3 deep = mix(vec3(0.0030, 0.0125, 0.0092), vec3(0.0125, 0.0480, 0.0350), up) * mix(1.0, 0.30, house) * mix(1.0, passing(p), 0.6);
    vec3 indoors = p - uHouseAt;
    float doorway = house * smoothstep(-2.5, 4.0, indoors.z) * smoothstep(1.9, 0.3, abs(indoors.x)) * max(dot(n, vec3(0.0, 0.25, 0.97)), 0.0) * float(uRoom == 0) * (1.0 - uHouseOpen);
    float lit = uRoomLit == 1 && all(greaterThan(p, uAirLo - 0.03)) && all(lessThan(p, uAirHi + 0.03)) ? 1.0 : 0.0;
    sum += (1.0 - lit) * albedo * mix(mix(sky, dark, mix(house, roof, 0.85)) + vec3(0.008, 0.010, 0.013) * doorway, deep, wet) * ao * PI;
    if (lit > 0.0) {
        vec3 laid = texture(uLaid, vUv).rgb, full = vec3(1e-4);
        // Light does come out of a corner, once it has taken the color of its walls.
        vec3 shut = pow(vec3(ao), 1.0 - 0.45 * albedo);
        if (skin) laid *= vec3(1.03, 0.99, 0.97);
        sum += lit * albedo * (1.0 - g1.a) * laid * shut;
        vec3 shine = vec3(0.0);
        for (int i = 0; i < 7; ++i) {
            if (uBulbAt[i].w <= 0.0) continue;
            vec3 to = uBulbAt[i].xyz - p;
            float d2 = dot(to, to), dist = sqrt(d2);
            vec3 l = to / dist, c = uBulbColor[i] / d2;
            full += c * max(dot(n, l), 0.0);
            // A lamp as wide as this never leaves a sharp point.
            float wide = clamp(g0.a + 0.35 * uBulbAt[i].w / dist, 0.05, 1.0);
            shine += brdf(vec3(0.0), wide, 0.0, n, v, l) * (g1.a > 0.5 ? albedo / 0.04 : vec3(1.0)) * c * PI * (g0.a * g0.a) / (wide * wide);
        }
        vec3 bright = laid / full;
        sum += lit * shine * clamp(max(bright.r, bright.g), 0.0, 1.0) * mix(1.0, ao, 0.5) * smoothstep(0.10, 0.30, g0.a);
        vec3 r = reflect(-v, n);
        if (skin && g0.a < 0.14) sum += lit * 0.05 * lampsSeen(p, r) * ao;  // an eye has every lamp of the room in it
        // The room as a rough surface mirrors it.
        vec3 f0 = mix(vec3(0.04), albedo, g1.a);
        vec3 fr = f0 + (max(vec3(1.0 - g0.a), f0) - f0) * pow(1.0 - max(dot(n, v), 0.0), 5.0);
        sum += lit * fr * airSeen(p + n * 0.08, r) * (skin && g0.a < 0.14 ? 0.9 : smoothstep(0.12, 0.50, g0.a)) * (1.0 - 0.6 * g0.a * (1.0 - g1.a)) * ao;
    }
    for (int i = 0; i < 10; ++i) {
        vec3 to = uGlowAt[i] - p;
        float d2 = dot(to, to);
        float here = uGlowSide[i] > 0.5 ? smoothstep(0.45, 0.55, house) * (1.0 - lit) : uGlowSide[i] < -0.5 ? smoothstep(0.55, 0.45, house) : 1.0 - lit;
        sum += here * albedo * uGlowColor[i] * max(dot(n, to / sqrt(d2 + 1e-4)) * 0.6 + 0.4, 0.0) / (d2 + 0.25) * ao;
    }
    if (open > 0.0) {
        vec3 l = toKey(p);
        float soft = uKeyAt.w > 0.5 ? uKeySoft : 0.10;
        if (uRoom == 1) soft *= clamp((p.z - uWindowZ) / 5.0, 0.15, 1.3);  // it comes a long way, through blinds
        float a = ign(gl_FragCoord.xy, uFrame) * 2.0 * PI, clear = 0.0;
        mat2 rot = mat2(cos(a), sin(a), -sin(a), cos(a));
        vec3 side = normalize(cross(l, vec3(0.0, 1.0, 0.0))), high = cross(side, l);
        for (int i = 0; i < 8; ++i) {
            vec2 o = rot * DISK[i * 2] * soft;
            clear += keyTap(p + n * soft * 0.5 + side * o.x + high * o.y);
        }
        clear /= 8.0;
        sum += open * (skin ? skinLit(albedo, max(g0.a, 0.2), n, v, l, clear) : brdf(albedo, max(g0.a, 0.2), g1.a, n, v, l) * clear) * keyLight(p) * PI * mix(1.0, ao, 0.5);
    }
    vec3 toLamp = uLamp - p;
    float ld2 = dot(toLamp, toLamp);
    vec3 ll = toLamp / sqrt(ld2);
    sum += (1.0 - house) * brdf(albedo, max(g0.a, 0.12), g1.a, n, v, ll) * vec3(1.0, 0.62, 0.30) * 190.0 / ld2 * exp(-sqrt(ld2) * 0.018);
    // Wet ground holds a little of the gray sky. Standing water gets a true reflection later.
    float fres = 0.02 + 0.98 * pow(1.0 - max(dot(n, v), 0.0), 5.0);
    sum += (1.0 - wet) * (1.0 - house) * fres * pow(1.0 - g0.a, 2.0) * smoothstep(0.12, 0.25, g0.a) * vec3(0.012, 0.015, 0.018) * ao;
    if (any(isnan(sum)) || any(isinf(sum))) sum = vec3(0.0);
    oColor = vec4(sum, 1.0);
}
