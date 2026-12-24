layout(location = 0) in vec3 aPos;
layout(location = 2) in vec4 aTint;
layout(location = 3) in float aMaterial;
layout(location = 5) in vec4 aBones;
layout(location = 6) in vec4 aWeights;
layout(location = 8) in vec3 aBlink;
layout(location = 9) in vec3 aOpen;
layout(location = 10) in vec3 aMood;
uniform mat4 uViewProj, uModel;
// People made in Blender (figure.h) hang on bones, blink, open their mouths and change their faces.
uniform int uFigure;
uniform mat4 uBones[48];
uniform vec4 uFace;  // how far the eyes are shut, the mouth is open, the face has changed and the hair floats, times the reach of them all
uniform float uSway;
void main() {
    vec4 p = vec4(aPos, 1.0);
    if (uFigure == 1) {
        ivec4 b = ivec4(aBones + 0.5);
        p.xyz += aBlink * uFace.x + aOpen * uFace.y + aMood * (abs(aMaterial - 27.0) < 0.5 ? uFace.w * (0.85 + 0.15 * sin(uSway + 6.28 * aTint.a)) : uFace.z);
        p = (uBones[b.x] * aWeights.x + uBones[b.y] * aWeights.y + uBones[b.z] * aWeights.z + uBones[b.w] * aWeights.w) * p;
    }
    gl_Position = uViewProj * uModel * vec4(p.xyz, 1.0);
}
