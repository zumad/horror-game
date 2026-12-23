#include "common.glsl"
in vec2 vUv, vPx;
in vec4 vColor;
uniform sampler2D uAtlas;
uniform int uMode;      // 0 flat, 1 text, 2 ink on paper, 3 smeared text, 4 paper, 5 cloth, 6 lead
uniform float uFadeInk; // 0 whole, 1 gone
uniform float uTime;
uniform float uScale;    // real pixels per layout pixel
uniform vec4 uRect;     // the panel being drawn: x, y, w, h in pixels
out vec4 oColor;
void main() {
    if (uMode == 0) { oColor = vColor; return; }
    if (uMode == 1) { oColor = vec4(vColor.rgb, vColor.a * texture(uAtlas, vUv).r); return; }
    vec2 q = vPx;
    if (uMode == 2) {
        float a = texture(uAtlas, vUv).r;
        float grain = 0.65 * noise(q * 0.09) + 0.35 * noise(q * 0.7);
        float keep = uFadeInk <= 0.0 ? 1.0 : 1.0 - smoothstep(grain * 0.8 - 0.05, grain * 0.8 + 0.2, uFadeInk);
        a *= (0.80 + 0.2 * noise(q * 0.5)) * keep;
        oColor = vec4(vColor.rgb, vColor.a * a);
        return;
    }
    if (uMode == 3) {
        // The eye slides off it: the letters are there, and they will not hold still.
        vec2 t = 1.0 / vec2(textureSize(uAtlas, 0));
        float sum = 0.0, w = 0.0;
        vec2 swim = vec2(noise(q * 0.03 + uTime * 0.35) - 0.5, noise(q * 0.03 - uTime * 0.3 + 9.0) - 0.5) * 9.0 * uScale;
        for (int y = -3; y <= 3; ++y)
            for (int x = -9; x <= 9; ++x) {
                float k = exp(-float(x * x) / 30.0 - float(y * y) / 7.0);
                sum += k * texture(uAtlas, vUv + (vec2(x, y) * vec2(1.9, 1.2) * uScale + swim) * t).r;
                w += k;
            }
        oColor = vec4(vColor.rgb, vColor.a * smoothstep(0.05, 0.75, sum / w) * 0.95);
        return;
    }
    vec2 p = (vPx - uRect.xy) / uRect.zw, s = uRect.zw;
    vec2 e = min(p, 1.0 - p) * s;
    float edge = min(e.x, e.y);
    vec3 c = vColor.rgb;
    float a = vColor.a;
    if (uMode == 4) {
        float fib = noise(q * vec2(0.9, 0.12)) * 0.5 + noise(q * 0.45) * 0.5, blotch = noise(q * 0.011 + 3.0) * 0.6 + noise(q * 0.035) * 0.4;
        c *= 0.86 + 0.10 * fib + 0.12 * blotch;
        c *= mix(vec3(0.70, 0.62, 0.48), vec3(1.0), smoothstep(-6.0, 46.0, edge + 22.0 * noise(q * 0.03)));
        c = mix(c, c * vec3(0.72, 0.70, 0.62), 0.30 * smoothstep(0.52, 0.86, blotch));
        a *= smoothstep(0.0, 1.5, edge + 2.5 * (noise(q * 0.12) - 0.35));
    } else if (uMode == 5) {
        vec2 g = q * 0.42;
        float weave = 0.5 + 0.5 * sin(g.x * 2.0 * PI) * sin(g.y * 2.0 * PI);
        c *= 0.62 + 0.28 * weave + 0.25 * noise(q * 0.05);
        c *= 0.6 + 0.4 * smoothstep(0.0, 14.0, edge);
        a *= smoothstep(0.0, 1.2, edge + 1.8 * (noise(q * 0.35) - 0.4));
    } else {
        float dent = noise(q * 0.02) * 0.6 + noise(q * 0.09) * 0.4, scratch = smoothstep(0.80, 0.98, noise(vec2(q.x * 0.02 + q.y * 0.03, q.y * 0.9)));
        c *= 0.62 + 0.55 * dent + 0.25 * scratch;
        c *= 0.55 + 0.45 * smoothstep(0.0, 10.0, edge);
        a *= smoothstep(0.0, 1.5, edge + 5.0 * (noise(q * 0.06) - 0.4));
    }
    oColor = vec4(c, a);
}
