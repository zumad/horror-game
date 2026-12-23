// A small blur that does not cross edges in depth. For the fog and the ambient shadow.
in vec2 vUv;
uniform sampler2D uSource, uDepth;
uniform vec2 uStep;
uniform float uNear;
layout(location = 0) out vec4 oColor;
float lin(float d) { return uNear / max(1.0 - d, 1e-6); }
void main() {
    float z = lin(texture(uDepth, vUv).r), total = 0.0;
    vec4 sum = vec4(0.0);
    for (int i = -4; i <= 4; ++i) {
        vec2 uv = vUv + uStep * float(i);
        float w = exp(-float(i * i) / 9.0) / (1.0 + 14.0 * abs(lin(texture(uDepth, uv).r) - z) / z);
        sum += texture(uSource, uv) * w;
        total += w;
    }
    oColor = sum / total;
}
