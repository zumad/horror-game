// What every lighting shader knows about the current frame.
uniform mat4 uViewProj, uInvViewProj, uShadowMat;
uniform vec3 uEye;
uniform vec3 uTorchPos, uTorchDir, uTorchColor;   // color is zero when it is switched off
uniform vec3 uBouncePos, uBounceNormal, uBounceColor;
uniform vec3 uLamp;                               // the gatehouse lamp, far up in the fog
uniform float uTime, uFrame, uIndoors;
uniform sampler2DShadow uShadow;

vec3 worldAt(vec2 uv, float depth) {
    vec4 p = uInvViewProj * vec4(vec3(uv, depth) * 2.0 - 1.0, 1.0);
    return p.xyz / p.w;
}
// 1 inside the well house, 0 outside, soft at the door.
float inHouse(vec3 p) {
    vec3 d = abs(p) - vec3(3.75, 2.75, 3.75);
    return 1.0 - smoothstep(-0.25, 0.35, max(d.x, max(d.y, d.z)));
}
float fogDensity(vec3 p) {
    float low = exp(-max(p.y + 0.3, 0.0) * 0.45);
    float drift = noise(p * vec3(0.32, 0.55, 0.32) + vec3(uTime * 0.10, -uTime * 0.02, uTime * 0.06));
    drift = 0.55 * drift + 0.45 * noise(p * vec3(1.1, 1.5, 1.1) + vec3(-uTime * 0.13, 0.0, uTime * 0.17));
    float outside = (0.045 + 0.075 * low) * (0.35 + 1.3 * drift);
    float inside = 0.020 * (0.3 + 1.4 * drift);
    return mix(outside, inside, inHouse(p));
}
// The flashlight's lens: a hot middle, a faint ring, a soft edge, a scratch of unevenness.
float torchCone(vec3 toPoint) {
    vec3 d = normalize(toPoint);
    float c = dot(d, uTorchDir);
    float a = acos(clamp(c, -1.0, 1.0));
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
// The gray the fog has at night, looking along a ray.
vec3 nightFog(vec3 ray) { return vec3(0.0150, 0.0185, 0.0225) * (0.75 + 0.5 * clamp(ray.y + 0.3, 0.0, 1.0)); }
