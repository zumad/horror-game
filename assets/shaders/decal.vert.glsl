layout(location = 0) in vec4 aPosUv;
uniform mat4 uViewProj, uModel;
out vec2 vUv;
out vec3 vNormal;
void main() {
    vUv = aPosUv.zw;
    vNormal = normalize(mat3(uModel) * vec3(0.0, 0.0, 1.0));
    gl_Position = uViewProj * uModel * vec4(aPosUv.xy, 0.0, 1.0);
}
