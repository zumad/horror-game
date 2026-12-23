layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec4 aTint;
layout(location = 3) in float aMaterial;
uniform mat4 uViewProj, uModel;
out vec3 vWorld, vLocal, vNormal;
out vec4 vTint;
flat out int vMaterial;
void main() {
    vec4 w = uModel * vec4(aPos, 1.0);
    vWorld = w.xyz;
    vLocal = aPos;
    vNormal = aNormal;
    vTint = aTint;
    vMaterial = int(aMaterial + 0.5);
    gl_Position = uViewProj * w;
}
