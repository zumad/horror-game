layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec4 aTint;
layout(location = 3) in float aMaterial;
layout(location = 4) in float aBend;
uniform vec4 uJaw;  // the hinge, and how far it is open, radians
uniform mat4 uViewProj, uModel;
out vec3 vWorld, vLocal, vNormal;
out vec4 vTint;
flat out int vMaterial, vGrain;  // grain: along x, y or z
void main() {
    float a = uJaw.w * max(aBend, 0.0), c = cos(a), s = sin(a);
    mat3 open = mat3(1.0, 0.0, 0.0, 0.0, c, s, 0.0, -s, c);
    vec4 w = uModel * vec4(uJaw.xyz + open * (aPos - uJaw.xyz), 1.0);
    vWorld = w.xyz;
    vLocal = aPos;
    vNormal = open * aNormal;
    vTint = aTint;
    vMaterial = int(aMaterial + 0.5);
    vGrain = int(max(-aBend, 0.0) + 0.5);
    gl_Position = uViewProj * w;
}
