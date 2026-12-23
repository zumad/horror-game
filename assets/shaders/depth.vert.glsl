layout(location = 0) in vec3 aPos;
layout(location = 5) in vec4 aBones;
layout(location = 6) in vec4 aWeights;
layout(location = 8) in vec3 aBlink;
layout(location = 9) in vec3 aOpen;
uniform mat4 uViewProj, uModel;
// People made in Blender (figure.h) hang on bones, blink and open their mouths.
uniform int uFigure;
uniform mat4 uBones[48];
uniform vec2 uFace;  // how far the eyes are shut and the mouth is open, times the reach of both
void main() {
    vec4 p = vec4(aPos, 1.0);
    if (uFigure == 1) {
        ivec4 b = ivec4(aBones + 0.5);
        p.xyz += aBlink * uFace.x + aOpen * uFace.y;
        p = (uBones[b.x] * aWeights.x + uBones[b.y] * aWeights.y + uBones[b.z] * aWeights.z + uBones[b.w] * aWeights.w) * p;
    }
    gl_Position = uViewProj * uModel * vec4(p.xyz, 1.0);
}
