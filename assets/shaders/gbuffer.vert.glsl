layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec4 aTint;
layout(location = 3) in float aMaterial;
layout(location = 4) in float aBend;
layout(location = 5) in vec4 aBones;
layout(location = 6) in vec4 aWeights;
layout(location = 7) in vec2 aUv;
layout(location = 8) in vec3 aBlink;
layout(location = 9) in vec3 aOpen;
uniform vec4 uJaw;  // the hinge, and how far it is open, radians
uniform mat4 uViewProj, uModel;
// People made in Blender (figure.h) hang on bones, blink and open their mouths.
uniform int uFigure;
uniform mat4 uBones[48];
uniform vec2 uFace;  // how far the eyes are shut and the mouth is open, times the reach of both
out vec3 vWorld, vLocal, vNormal;
out vec4 vTint;
out vec2 vUv;
flat out int vMaterial, vGrain;  // grain: along x, y or z
void main() {
    float a = uJaw.w * max(aBend, 0.0), c = cos(a), s = sin(a);
    mat3 open = mat3(1.0, 0.0, 0.0, 0.0, c, s, 0.0, -s, c);
    vec4 w = uModel * vec4(uJaw.xyz + open * (aPos - uJaw.xyz), 1.0);
    vNormal = open * aNormal;
    vTint = aTint;
    vUv = aUv;
    if (uFigure == 1) {
        ivec4 b = ivec4(aBones + 0.5);
        mat4 bone = uBones[b.x] * aWeights.x + uBones[b.y] * aWeights.y + uBones[b.z] * aWeights.z + uBones[b.w] * aWeights.w;
        w = uModel * vec4((bone * vec4(aPos + aBlink * uFace.x + aOpen * uFace.y, 1.0)).xyz, 1.0);
        vNormal = mat3(bone) * aNormal;
        vTint.rgb *= vTint.rgb;
    }
    vWorld = w.xyz;
    vLocal = aPos;
    vMaterial = int(aMaterial + 0.5);
    vGrain = int(max(-aBend, 0.0) + 0.5);
    gl_Position = uViewProj * w;
}
