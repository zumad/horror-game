// What every lighting shader knows about the current frame.
uniform mat4 uViewProj, uInvViewProj, uShadowMat;
uniform vec3 uEye;
uniform vec3 uTorchPos, uTorchDir, uTorchColor;   // color is zero when it is switched off
uniform vec3 uBouncePos, uBounceNormal, uBounceColor;
uniform vec3 uLamp;                               // the gatehouse lamp, far up in the fog
uniform vec3 uHouseAt, uHouseHalf;                // the one building with an inside: its middle, half its size
uniform vec3 uMoonAt, uMoon;                      // toward the moon, and how much of it comes through
uniform float uHouseOpen;                         // how much of its roof has gone
uniform float uFogThick, uFogLevel;               // how thick it is, and the height it lies at
uniform float uTime, uFrame, uIndoors;
uniform sampler2DShadow uShadow;
uniform float uTorchWide;                         // 1: a flashlight, more: a lamp with a shade
uniform int uRoom;                                // 0: the valley, 1: a room with a window
uniform vec4 uKeyAt;                              // the moon (w 0: toward it), a sign across the street (w 1: there), a lamp close by (w 2)
uniform vec3 uKey;
uniform mat4 uKeyMat;
uniform sampler2DShadow uKeyShadow;
uniform float uKeySoft;                           // how wide the lamp is, meters
uniform int uSpill;                               // 1: outside the house another lamp rules, the one that shines out of its windows
uniform vec4 uSpillAt;
uniform vec3 uSpillKey;
uniform mat4 uSpillMat;
uniform sampler2DShadow uSpillShadow;
uniform vec3 uGlowAt[6], uGlowColor[6];           // soft light that throws no shadow
uniform float uGlowSide[6];                       // 1: only in the house, -1: only outside it
uniform vec4 uWindow;                             // x0, y0, x1, y1 of the pane at z = uWindowZ
uniform float uWindowZ;

vec3 worldAt(vec2 uv, float depth) {
    vec4 p = uInvViewProj * vec4(vec3(uv, depth) * 2.0 - 1.0, 1.0);
    return p.xyz / p.w;
}
// 1 inside the house, 0 outside, soft at the door.
float inHouse(vec3 p) {
    if (uRoom == 1) return 1.0;
    vec3 d = abs(p - uHouseAt) - uHouseHalf;
    return 1.0 - smoothstep(-0.25, 0.35, max(d.x, max(d.y, d.z)));
}
bool spilled(vec3 p) { return uSpill == 1 && inHouse(p) < 0.5; }
vec3 toKey(vec3 p) { return spilled(p) ? normalize(uSpillAt.xyz - p) : uKeyAt.w > 0.5 ? normalize(uKeyAt.xyz - p) : uKeyAt.xyz; }
// The great light where it falls, before anything stands in its way.
vec3 keyLight(vec3 p) {
    bool out_ = spilled(p);
    vec3 d = (out_ ? uSpillAt.xyz : uKeyAt.xyz) - p;
    return (out_ ? uSpillKey : uKey) * (uKeyAt.w > 1.5 ? 1.0 / (dot(d, d) + 0.15) : 1.0);
}
// 1 under a roof, 0 under the sky.
float covered(vec3 p) { return inHouse(p) * (1.0 - uHouseOpen); }
float fogDensity(vec3 p) {
    if (uRoom == 1) {  // cigarettes inside, rain outside
        if (p.z < uWindowZ) return 0.045;
        float smoke = noise(p * vec3(1.3, 2.6, 1.3) + vec3(uTime * 0.05, -uTime * 0.09, uTime * 0.03));
        return 0.030 * (0.35 + 1.3 * smoke);
    }
    float high = p.y - uFogLevel, low = exp(-max(high + 0.3, 0.0) * 0.45);
    float drift = noise(p * vec3(0.32, 0.55, 0.32) + vec3(uTime * 0.10, -uTime * 0.02, uTime * 0.06));
    drift = 0.55 * drift + 0.45 * noise(p * vec3(1.1, 1.5, 1.1) + vec3(-uTime * 0.13, 0.0, uTime * 0.17));
    // Thin at the height of the eye, thick around the ankles.
    float mist = exp(-max(high + 0.35, 0.0) * 1.5);
    float outside = 0.0085 + 0.011 * low * (0.3 + 1.4 * drift) + 0.10 * mist * smoothstep(0.30, 0.85, drift);
    float inside = 0.020 * (0.3 + 1.4 * drift);
    return mix(outside * uFogThick, inside, inHouse(p));
}
// The flashlight's lens: a hot middle, a faint ring, a soft edge, a scratch of unevenness.
float torchCone(vec3 toPoint) {
    vec3 d = normalize(toPoint);
    float c = dot(d, uTorchDir);
    float a = acos(clamp(c, -1.0, 1.0)) / uTorchWide;
    float spot = exp(-pow(a / 0.125, 2.0)) * 1.5;
    float body = 0.55 * (1.0 - smoothstep(0.27, 0.54, a));
    float ring = 0.16 * exp(-pow((a - 0.285) / 0.022, 2.0)) - 0.10 * exp(-pow((a - 0.16) / 0.03, 2.0));
    return max(spot + body + ring, 0.0) * step(0.0, c);
}
float torchFalloff(float d) { return 1.0 / (d * d + 0.55); }
float shadowTap(vec3 p) {
    vec4 s = uShadowMat * vec4(p, 1.0);
    if (s.w <= 0.0) return 0.0;
    vec3 c = s.xyz / s.w * 0.5 + 0.5;
    if (any(lessThan(c.xy, vec2(0.0))) || any(greaterThan(c.xy, vec2(1.0)))) return 0.0;
    return texture(uShadow, c);
}
// The surface of the risen water.
float waves(vec2 p) {
    return 0.55 * noise(vec3(p * 1.7, uTime * 0.5)) + 0.3 * noise(vec3(p * 4.3 + 7.0, uTime * 0.9)) + 0.15 * noise(vec3(p * 11.0, uTime * 1.6));
}
vec3 waterNormal(vec2 p) {
    vec2 e = vec2(0.03, 0.0);
    float h = waves(p);
    return normalize(vec3(h - waves(p + e.xy), 0.35, h - waves(p + e.yx)));
}
// The gray the fog has at night, looking along a ray: brighter toward the moon and low down.
vec3 nightFog(vec3 ray) {
    float m = max(dot(ray, uMoonAt), 0.0);
    return vec3(0.0150, 0.0188, 0.0232) * (0.85 + 0.5 * (1.0 - smoothstep(-0.05, 0.55, ray.y)))
         + uMoon * (0.085 * pow(m, 3.0) + 0.17 * pow(m, 14.0));
}
// Thin cloud, with the moon somewhere behind it.
vec3 nightSky(vec3 ray) {
    float m = max(dot(ray, uMoonAt), 0.0);
    vec2 p = ray.xz / (0.16 + max(ray.y, 0.0)) * 1.1;
    float cloud = 0.55 * noise(vec3(p, uTime * 0.012)) + 0.30 * noise(vec3(p * 2.3 + 4.0, uTime * 0.02)) + 0.15 * noise(vec3(p * 5.1, uTime * 0.03));
    float gap = 1.0 - smoothstep(0.30, 0.68, cloud);
    vec3 c = vec3(0.0090, 0.0115, 0.0150) * (0.7 + 0.8 * cloud);
    c += uMoon * (0.16 * pow(m, 6.0) + 0.9 * pow(m, 90.0)) * (0.35 + 0.9 * gap);
    // Half of it, in its last quarter: lit from below the horizon, where the sun is on its way.
    vec3 side = normalize(cross(vec3(0.0, 1.0, 0.0), uMoonAt));
    vec2 disk = vec2(dot(ray, side), dot(ray, cross(uMoonAt, side))) / 0.021;
    float r2 = dot(disk, disk), half_ = dot(vec3(disk, sqrt(max(1.0 - r2, 0.0))), normalize(vec3(-0.80, -0.55, 0.16)));
    if (m > 0.9) c += uMoon * 9.0 * smoothstep(1.0, 0.86, r2) * (0.03 + smoothstep(-0.05, 0.45, half_)) * (0.35 + gap);
    return c;
}
float keyTap(vec3 p) {
    bool out_ = spilled(p);
    vec4 s = (out_ ? uSpillMat : uKeyMat) * vec4(p, 1.0);
    if (s.w <= 0.0) return 0.0;
    vec3 c = s.xyz / s.w * 0.5 + 0.5;
    if (any(lessThan(c, vec3(0.0))) || any(greaterThan(c, vec3(1.0)))) return uKeyAt.w > 0.5 ? 0.0 : 1.0;
    return out_ ? texture(uSpillShadow, c) : texture(uKeyShadow, c);
}
