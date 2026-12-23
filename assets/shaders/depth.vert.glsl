layout(location = 0) in vec3 aPos;
uniform mat4 uViewProj, uModel;
void main() { gl_Position = uViewProj * uModel * vec4(aPos, 1.0); }
