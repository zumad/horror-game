in vec2 vUv;
uniform sampler2D uSource;
uniform vec2 uTexel;
layout(location = 0) out vec4 oColor;
float luma(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }
void main() {
    vec3 m = texture(uSource, vUv).rgb;
    float nw = luma(texture(uSource, vUv + vec2(-1, -1) * uTexel).rgb), ne = luma(texture(uSource, vUv + vec2(1, -1) * uTexel).rgb);
    float sw = luma(texture(uSource, vUv + vec2(-1, 1) * uTexel).rgb), se = luma(texture(uSource, vUv + vec2(1, 1) * uTexel).rgb), c = luma(m);
    float lo = min(c, min(min(nw, ne), min(sw, se))), hi = max(c, max(max(nw, ne), max(sw, se)));
    if (hi - lo < max(0.045, hi * 0.13)) { oColor = vec4(m, 1.0); return; }
    vec2 dir = vec2(-((nw + ne) - (sw + se)), (nw + sw) - (ne + se));
    float red = max((nw + ne + sw + se) * 0.03125, 0.0078125);
    dir = clamp(dir / (min(abs(dir.x), abs(dir.y)) + red), -8.0, 8.0) * uTexel;
    vec3 a = 0.5 * (texture(uSource, vUv + dir * (1.0 / 3.0 - 0.5)).rgb + texture(uSource, vUv + dir * (2.0 / 3.0 - 0.5)).rgb);
    vec3 b = a * 0.5 + 0.25 * (texture(uSource, vUv - dir * 0.5).rgb + texture(uSource, vUv + dir * 0.5).rgb);
    float lb = luma(b);
    oColor = vec4(lb < lo || lb > hi ? a : b, 1.0);
}
