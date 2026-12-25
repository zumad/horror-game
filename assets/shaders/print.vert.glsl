// A sheet of paper, twelve squares by twelve, coming away from the wall at its foot. The shadow under it is one flat square.
uniform mat4 uViewProj, uModel;
uniform vec2 uSize;   // meters
uniform float uCurl, uSeed;
uniform int uUnder;
out vec2 vUv;
out vec3 vNormal;

float lift(vec2 p) {  // p from -1 to 1
    float side = fract(uSeed * 0.618) > 0.5 ? p.x : -p.x;
    float foot = clamp(-p.y * 0.62 + 0.30 * side - 0.02, 0.0, 1.0), top = clamp(p.y - 0.62 - 0.35 * side, 0.0, 1.0);
    return uCurl * (foot * foot * 1.3 + 0.5 * top * top + 0.10 * (1.0 + sin(p.x * 2.3 + uSeed) * sin(p.y * 2.9 + 2.0 * uSeed)));
}

void main() {
    const vec2 corners[6] = vec2[6](vec2(0, 0), vec2(1, 0), vec2(1, 1), vec2(0, 0), vec2(1, 1), vec2(0, 1));
    vec2 corner = corners[gl_VertexID % 6];
    if (uUnder == 1) {
        vec2 p = corner * 2.0 - 1.0, wide = uSize * 0.5 + 0.016 + uCurl * 0.8;
        vUv = p * wide;
        vNormal = vec3(0.0);
        gl_Position = uViewProj * uModel * vec4(p * wide - vec2(0.0, uCurl * 0.35), -0.0006, 1.0);
        return;
    }
    int cell = gl_VertexID / 6;
    vec2 p = (vec2(cell % 12, cell / 12) + corner) / 6.0 - 1.0;
    const float e = 0.02;
    float h = lift(p);
    vec2 slope = vec2(lift(p + vec2(e, 0)) - h, lift(p + vec2(0, e)) - h) / (e * uSize * 0.5);
    vUv = p * 0.5 + 0.5;
    vNormal = normalize(mat3(uModel) * vec3(-slope, 1.0));
    gl_Position = uViewProj * uModel * vec4(p * uSize * 0.5, h, 1.0);
}
