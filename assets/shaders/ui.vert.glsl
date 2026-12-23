layout(location = 0) in vec4 aPosUv;   // pixels from the top left, texture coordinates
layout(location = 1) in vec4 aColor;
uniform vec2 uSize;
out vec2 vUv, vPx;
out vec4 vColor;
void main() {
    vUv = aPosUv.zw;
    vPx = aPosUv.xy;
    vColor = aColor;
    gl_Position = vec4(aPosUv.x / uSize.x * 2.0 - 1.0, 1.0 - aPosUv.y / uSize.y * 2.0, 0.0, 1.0);
}
