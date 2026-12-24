#include "common.glsl"
in vec2 vUv;
uniform sampler2D uScene, uBloom;
uniform float uWet;  // under water nothing stands quite still
uniform float uTime, uExposure, uFade, uGrain, uDread, uGamma;
uniform vec2 uSize;
layout(location = 0) out vec4 oColor;
vec3 aces(vec3 x) { return clamp(x * (2.51 * x + 0.03) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0); }
void main() {
    vec2 c = vUv - 0.5;
    float r2 = dot(c, c);
    vec2 uv = 0.5 + c * (1.0 - 0.018 * r2);
    uv += uWet * 0.0024 * vec2(sin(uv.y * 11.0 + uTime * 0.9) + 0.5 * sin(uv.y * 23.0 - uTime * 1.3), sin(uv.x * 9.0 + uTime * 0.7)) * (1.0 - 3.0 * r2);
    vec2 fringe = c * r2 * (0.004 + 0.008 * uDread);
    vec3 col = vec3(texture(uScene, uv + fringe).r, texture(uScene, uv).g, texture(uScene, uv - fringe).b);
    col = mix(col, texture(uBloom, uv).rgb, 0.075);
    col *= uExposure;
    col = aces(col);
    // The case starts nearly black and white. Shadows go cold, light stays warm.
    float l = dot(col, vec3(0.2126, 0.7152, 0.0722));
    col = mix(vec3(l), col, 0.80 - 0.35 * uDread + 0.12 * uWet);
    col *= mix(vec3(0.93, 1.0, 1.07), vec3(1.03, 1.0, 0.95), smoothstep(0.0, 0.5, l));
    float aspect = uSize.x / uSize.y;
    float vig = 1.0 - smoothstep(0.22, 1.05 - 0.25 * uDread, length(c * vec2(mix(1.0, aspect, 0.4), 1.0)) * 1.25);
    col *= mix(0.30, 1.0, vig);
    col = pow(col, vec3(1.0 / (2.2 * uGamma)));
    float g = hash12(gl_FragCoord.xy + fract(uTime * 7.13) * 613.0) + hash12(gl_FragCoord.xy + fract(uTime * 5.71) * 911.0) - 1.0;
    col += g * uGrain * mix(1.0, 0.45, sqrt(l));
    oColor = vec4(col * uFade, 1.0);
}
