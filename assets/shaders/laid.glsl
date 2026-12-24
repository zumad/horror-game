// The light a room has worked out beforehand (lightfield.h), read in the air.
uniform int uRoomLit;                    // 1: the place has it
uniform vec3 uAirLo, uAirHi, uAirCells;
uniform sampler3D uAir0, uAir1;          // red, green, blue one behind the other: the light from all sides, and the way it leans
uniform vec3 uSteady, uGreat;            // how bright the steady lamps are, and the great one

vec3 airTaken(sampler3D air, vec3 p, vec3 n, float lean) {
    vec3 t = clamp((p - uAirLo) / (uAirHi - uAirLo), 0.5 / uAirCells, 1.0 - 0.5 / uAirCells), c;
    for (int q = 0; q < 3; ++q) {
        vec4 v = texture(air, vec3(t.xy, (float(q) + t.z) / 3.0));
        float l = v.x + lean * dot(v.yzw, n);
        c[q] = max(l, 0.12 * v.x);
    }
    return c;
}
uniform vec4 uBulbAt[8];                 // the lamps themselves, for the shine they leave: where, and how big. The last is the great one
uniform vec3 uBulbColor[8];
// What a surface facing n gets.
vec3 airLight(vec3 p, vec3 n) { return airTaken(uAir0, p, n, 1.0) * uSteady + airTaken(uAir1, p, n, 1.0) * uGreat; }
// What is seen looking along r, blurred.
vec3 airSeen(vec3 p, vec3 r) { return airTaken(uAir0, p, r, 1.5) * uSteady + airTaken(uAir1, p, r, 1.5) * uGreat; }
// The lamps, as something polished shows them.
vec3 lampsSeen(vec3 p, vec3 r) {
    vec3 sum = vec3(0.0);
    for (int i = 0; i < 8; ++i) {
        if (uBulbAt[i].w <= 0.0) continue;
        vec3 to = uBulbAt[i].xyz - p;
        float along = dot(to, r);
        if (along > 0.0) sum += min(uBulbColor[i] / (uBulbAt[i].w * uBulbAt[i].w), vec3(9.0)) * smoothstep(1.25, 0.85, length(to - r * along) / uBulbAt[i].w);
    }
    return sum;
}
