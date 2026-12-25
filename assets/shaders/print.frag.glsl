#include "common.glsl"
in vec2 vUv;
in vec3 vNormal;
uniform sampler2D uPicture;
uniform vec2 uSize;
uniform float uCurl, uShine, uDim;
uniform int uUnder;
layout(location = 0) out vec4 oAlbedo;
layout(location = 1) out vec4 oNormal;
void main() {
    oNormal = vec4(vNormal, 0.0);
    if (uUnder == 1) {
        vec2 out_ = max(abs(vUv) - uSize * 0.5, 0.0);
        float dark = 0.42 * exp(-length(out_) / (0.004 + 0.35 * uCurl));
        oAlbedo = vec4(vec3(1.0 - dark), 1.0);
        return;
    }
    vec3 c = pow(texture(uPicture, vec2(vUv.x, 1.0 - vUv.y)).rgb, vec3(2.2));
    float rust = smoothstep(0.35, 0.65, (c.r - c.b) / max(c.r, 1e-3)) * smoothstep(0.30, 0.10, c.r) * step(0.02, c.g);
    float rough = mix(0.90, 0.30 + 0.12 * noise(vUv * uSize * 60.0), uShine * (1.0 - rust));
    oAlbedo = vec4(sqrt(c * 0.88 * uDim), rough);
}
