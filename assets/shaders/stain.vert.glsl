layout(location = 0) in vec4 aPosUv;
uniform mat4 uViewProj, uModel;
uniform vec2 uSize;
out vec2 vAt;  // -1..1 across it
void main() {
    vAt = aPosUv.xy;
    gl_Position = uViewProj * uModel * vec4(aPosUv.xy * uSize * 0.5, 0.0, 1.0);
}
