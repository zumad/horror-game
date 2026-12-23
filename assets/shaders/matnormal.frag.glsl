// Height to normal for one material layer. xy: normal, z: height
in vec2 vUv;
uniform sampler2D uHeight;
uniform float uStrength;
layout(location = 0) out vec4 oNormal;
void main() {
    ivec2 n = textureSize(uHeight, 0), p = ivec2(gl_FragCoord.xy);
    #define H(x, y) texelFetch(uHeight, (p + ivec2(x, y) + n) % n, 0).r
    float dx = H(1, 0) - H(-1, 0) + 0.5 * (H(1, 1) - H(-1, 1) + H(1, -1) - H(-1, -1));
    float dy = H(0, 1) - H(0, -1) + 0.5 * (H(1, 1) - H(1, -1) + H(-1, 1) - H(-1, -1));
    vec3 nrm = normalize(vec3(-dx, -dy, 1.0 / uStrength));
    oNormal = vec4(nrm.xy * 0.5 + 0.5, H(0, 0), 1.0);
}
