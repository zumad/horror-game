in vec2 vUv;
uniform sampler2D uSource;
uniform vec2 uTexel;
uniform float uFirst;
layout(location = 0) out vec4 oColor;
void main() {
    if (uFirst > 0.5) {  // weigh bright specks down, or one wet pebble blooms like a lamp
        vec3 sum = vec3(0.0);
        float w = 0.0;
        for (int x = -1; x <= 1; ++x)
            for (int y = -1; y <= 1; ++y) {
                vec3 s = texture(uSource, vUv + vec2(x, y) * uTexel).rgb;
                float k = 1.0 / (1.0 + 4.0 * max(s.r, max(s.g, s.b)));
                sum += s * k;
                w += k;
            }
        oColor = vec4(min(sum / w, vec3(8.0)), 1.0);
        return;
    }
    vec3 c = texture(uSource, vUv).rgb * 4.0;
    for (int x = -1; x <= 1; x += 2)
        for (int y = -1; y <= 1; y += 2) c += texture(uSource, vUv + vec2(x, y) * uTexel).rgb * 2.0;
    c += texture(uSource, vUv + vec2(uTexel.x * 2.0, 0)).rgb + texture(uSource, vUv - vec2(uTexel.x * 2.0, 0)).rgb;
    c += texture(uSource, vUv + vec2(0, uTexel.y * 2.0)).rgb + texture(uSource, vUv - vec2(0, uTexel.y * 2.0)).rgb;
    c /= 16.0;
    oColor = vec4(c, 1.0);
}
