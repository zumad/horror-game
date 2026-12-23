#include "common.glsl"
in vec2 vUv;
in vec3 vNormal;
uniform sampler2D uAtlas;
uniform vec3 uColor;
layout(location = 0) out vec4 oAlbedo;
layout(location = 1) out vec4 oNormal;
void main() {
    float ink = texture(uAtlas, vUv).r * smoothstep(0.15, 0.4, noise(gl_FragCoord.xy * 0.21) + 0.25);
    if (ink < 0.45) discard;
    oAlbedo = vec4(sqrt(uColor), 0.7);
    oNormal = vec4(vNormal, 0.0);
}
