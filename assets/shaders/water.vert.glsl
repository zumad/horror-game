layout(location = 0) in vec4 aPosUv;
uniform mat4 uViewProj;
uniform float uLevel;
out vec3 vWorld;
void main() {
    vWorld = vec3(aPosUv.x * 36.0, uLevel, aPosUv.y * 42.0 + 4.0);
    gl_Position = uViewProj * vec4(vWorld, 1.0);
}
