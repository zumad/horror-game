#include "common.glsl"
#include "laid.glsl"
in vec3 vWorld, vLocal, vNormal;
in vec4 vTint;
in vec2 vUv;
in vec4 vLaid0;
in vec3 vLaid1;
flat in int vMaterial, vGrain;
uniform mat4 uModel;
uniform vec3 uEye;
uniform float uTime;
uniform sampler2DArray uColors, uNormals;
uniform sampler2D uSkin, uRelief;     // a painted face: sqrt color; bend of the surface and roughness
uniform int uGround;               // with a heightmap. 1: the lake bed, 2: a floor under silt that nothing has stirred
uniform sampler2D uHeightmap;      // r: height, g: wet
uniform vec4 uHeightmapRect;       // x0, z0, 1 / width, 1 / depth
uniform int uLaid;                 // the room's light: 0 none, 1 in the vertices, 2 in the air
uniform vec2 uMost;                // the brightest of each layer
uniform float uGrime;              // how long since anybody scrubbed
layout(location = 0) out vec4 oAlbedo;  // sqrt albedo, roughness
layout(location = 1) out vec4 oNormal;  // world normal, metal (-0.25: skin, -1: gives no light back at all, -2: gives light)
layout(location = 2) out vec3 oLaid;    // what the room lays on it

// Repeats per meter, one for each layer of the material array.
const float SCALE[32] = float[32](0.8, 0.55, 1.4, 1.0, 1.6, 2.4, 5.0, 0.35, 1.3, 3.0, 5.0, 4.0, 3.0, 2.2, 5.0, 1.0, 0.5, 0.8, 3.0, 4.0, 11.0, 9.0, 5.0, 2.0, 1.6667, 2.314815, 1.7, 1.0, 1.0, 1.1, 0.62, 0.45);

// Cloth that is worn has been sat in, slept in and wrung out. On people only.
uniform int uFigure;
float creased(vec3 p) {
    vec3 q = p + 0.012 * vec3(noise(p * 21.0), noise(p * 21.0 + 5.0), noise(p * 21.0 + 9.0));
    return 0.65 * abs(noise(q * vec3(36.0, 15.0, 36.0)) - 0.5) + 0.35 * abs(noise(q * vec3(83.0, 47.0, 83.0) + 3.0) - 0.5);
}

void main() {
    oLaid = vec3(0.0);
    if (vMaterial == 15) {
        oAlbedo = vec4(0.0, 0.0, 0.0, 1.0);
        oNormal = vec4(0.0, 1.0, 0.0, -1.0);
        return;
    }
    if (vMaterial == 25) {  // a tube of neon, a pane with a lamp behind it
        oAlbedo = vec4(sqrt(vTint.rgb), vTint.a);
        oNormal = vec4(0.0, 1.0, 0.0, -2.0);
        return;
    }
    if (vMaterial == 36) {  // a wood fire: tongues that part from it as they rise
        vec2 p = vLocal.xy;
        float id = vTint.x * 17.0 + vLocal.z * 40.0, wide = vTint.y, tall = vTint.z, t = uTime;
        p.x += (noise(vec3(p.x * 5.0, p.y * 5.5 - t * 1.9, id)) - 0.5) * 0.42 * p.y;
        float off = p.x / wide, top = tall * (1.0 - off * off) * (0.35 + 0.95 * noise(vec2(p.x * 9.0 + id, t * 1.1)));
        float rise = p.y / max(top, 0.01), big = noise(vec3(p.x * 13.0, p.y * 4.6 - t * 3.0, id + t * 0.35)), small = noise(vec3(p.x * 34.0, p.y * 12.0 - t * 5.2, id + 7.0));
        float heat = 1.12 - rise + (1.35 * (big - 0.5) + 0.5 * (small - 0.5)) * (0.35 + rise);
        heat *= smoothstep(1.0, 0.75, abs(off));
        if (heat < 0.20 + 0.16 * ign(gl_FragCoord.xy, floor(uTime * 24.0))) discard;
        float hot = smoothstep(0.20, 1.05, heat);
        vec3 c = mix(vec3(1.0, 0.13, 0.012), vec3(1.0, 0.50, 0.13), smoothstep(0.0, 0.6, hot));
        c = mix(c, vec3(1.0, 0.74, 0.34), smoothstep(0.55, 1.0, hot));
        oAlbedo = vec4(sqrt(c), 0.02 + 0.34 * hot * hot * mix(0.55, 1.0, smoothstep(0.0, 0.10, p.y)));
        oNormal = vec4(0.0, 1.0, 0.0, -2.0);
        return;
    }
    vec3 n = dot(vNormal, vNormal) > 1e-8 ? normalize(vNormal) : vec3(0.0, 1.0, 0.0);
    vec3 view = normalize(uEye - vWorld);
    if (dot(mat3(uModel) * n, view) < 0.0) n = -n;  // thin things are seen from both sides
    float wet = max(vTint.a, 0.0), chalk = max(-vTint.a, 0.0);  // below nothing: flat paint
    vec4 color;
    vec3 bent;
    int kind = vMaterial > 28 ? vMaterial - 4 : vMaterial;
    float layer = float(kind);
    float openness = uLaid == 1 ? vLaid0.a : 0.8;

    if (vMaterial == 28) {  // an eye: always wet, and it lets a little light through, like skin
        color = vec4(sqrt(vTint.rgb), 0.10);
        bent = n;
        wet = 0.0;
    } else if (vMaterial == 26 || vMaterial == 27) {
        // Along the texture's two directions, on the surface as it is now.
        vec3 face = normalize(mat3(uModel) * n), dx = dFdx(vWorld), dy = dFdy(vWorld);
        vec2 ux = dFdx(vUv), uy = dFdy(vUv);
        vec3 a = cross(dy, face), b = cross(face, dx), t = a * ux.x + b * uy.x, s = a * ux.y + b * uy.y;
        float fit = inversesqrt(max(max(dot(t, t), dot(s, s)), 1e-20));
        if (vMaterial == 26) {
            vec2 uv = vec2(vUv.x, 1.0 - vUv.y);
            vec3 relief = texture(uRelief, uv).rgb;
            vec2 m = (relief.xy * 2.0 - 1.0) * 1.25;
            color = vec4(texture(uSkin, uv).rgb, relief.b);
            vec3 across = normalize(t + 1e-12), up = s - face * dot(s, face);
            bent = face + across * m.x + normalize(up - across * dot(up, across) + 1e-12) * m.y;
        } else {
            // A lock of hair: strands that end one by one toward the tip, and what is finer than a pixel only as an average.
            float id = vTint.a * 97.0, wide = fwidth(vUv.x);
            float some = noise(vec3(vUv.x * 6.0 + id, vUv.y * 1.3, id)), strand = mix(noise(vec3(vUv.x * 22.0 + id, vUv.y * 1.2, id + 3.0)), 0.5, smoothstep(0.4, 1.1, wide * 22.0));
            float fine = mix(noise(vec3(vUv.x * 64.0, vUv.y * 2.0, id + 7.0)), 0.5, smoothstep(0.4, 1.1, wide * 64.0)), edge = 1.0 - abs(vUv.x * 2.0 - 1.0);
            // A strand finer than a pixel would only be a speck in the air: there the lock stays whole.
            if (0.45 * some + 0.40 * strand + 0.30 * edge < (0.20 + 0.42 * vUv.y * vUv.y) * (1.0 - smoothstep(0.10, 0.36, wide))) discard;
            if (wide > mix(4.0, 0.50, smoothstep(0.30, 0.75, vUv.y))) discard;  // and its tip ends where it stops being wider than two
            // No two hairs of a lock are the same color, and least of all when they have begun to go gray.
            float hue = 0.22 * some + 0.38 * strand + 0.40 * fine;
            color = vec4(sqrt(vTint.rgb * mix(0.30, 1.62, smoothstep(0.18, 0.86, hue)) * mix(0.45, 1.08, smoothstep(0.0, 0.55, vUv.y))), 0.50 + 0.22 * fine + 0.12 * smoothstep(0.02, 0.3, wide));
            // Seen across, a strand is a cylinder: light runs along it.
            vec3 along = normalize(s + 1e-9), round = normalize(view - along * dot(view, along) + 1e-6);
            bent = normalize(mix(face, round, 0.35) + along * 0.35 * (strand - 0.5));
        }
        bent = transpose(mat3(uModel)) * normalize(bent);
        wet = 0.0;
    } else if (uGround > 0) {
        vec2 uv = (vWorld.xz - uHeightmapRect.xy) * uHeightmapRect.zw;
        vec2 texel = 1.0 / vec2(textureSize(uHeightmap, 0));
        bool on = all(greaterThan(uv, texel)) && all(lessThan(uv, 1.0 - texel));
        if (on) {
            vec2 h = texture(uHeightmap, uv).rg;
            vec2 meters = 2.0 * texel / uHeightmapRect.zw;
            float dx = texture(uHeightmap, uv + vec2(texel.x, 0)).r - texture(uHeightmap, uv - vec2(texel.x, 0)).r;
            float dz = texture(uHeightmap, uv + vec2(0, texel.y)).r - texture(uHeightmap, uv - vec2(0, texel.y)).r;
            n = normalize(vec3(-dx / meters.x, 1.0, -dz / meters.y));
            wet = h.g;
        } else {
            wet = 0.35;
        }
        vec2 p = vWorld.xz * SCALE[1];
        // The same mud at two sizes, and the smaller in patches turned two ways, so the repeat never shows.
        const mat2 turnA = mat2(0.60, 0.80, -0.80, 0.60), turnB = mat2(0.82, 0.57, -0.57, 0.82);
        vec2 p2 = turnB * p * 0.37 + 0.31, p3 = turnA * p * 0.83 + 0.57;
        float turn = smoothstep(0.38, 0.62, noise(vec3(vWorld.xz * 0.83, 23.0))), away = distance(vWorld, uEye);
        vec4 a = mix(texture(uColors, vec3(p, 1.0)), texture(uColors, vec3(p3, 1.0)), turn), b = texture(uColors, vec3(p2, 1.0));
        // Silt that nothing has stirred is as smooth as a skin on milk, or a print in it would not be seen.
        float still = uGround == 2 ? 1.0 : 0.0;
        a.rgb = mix(a.rgb, textureLod(uColors, vec3(p, 1.0), 7.0).rgb, max(0.68 * still, 0.9 * smoothstep(6.0, 28.0, away)));
        b.rgb = mix(b.rgb, textureLod(uColors, vec3(p2, 1.0), 7.0).rgb, max(0.50 * still, 0.8 * smoothstep(14.0, 60.0, away)));
        color = vec4(a.rgb * mix(vec3(1.0), b.rgb / 0.33, 0.6), a.a);
        vec2 da = mix(texture(uNormals, vec3(p, 1.0)).xy * 2.0 - 1.0, transpose(turnA) * (texture(uNormals, vec3(p3, 1.0)).xy * 2.0 - 1.0), turn);
        vec2 db = transpose(turnB) * (texture(uNormals, vec3(p2, 1.0)).xy * 2.0 - 1.0);
        da *= 1.0 - 0.8 * smoothstep(10.0, 40.0, away), db *= 1.0 - 0.7 * smoothstep(25.0, 80.0, away);
        // No two stretches of a lake bed settle alike: pale silt, black peat, mats of dead weed, stones where the current ran.
        // Each size of patch is turned its own way: seen along a slope, squares would show.
        vec2 q1 = mat2(0.80, 0.60, -0.60, 0.80) * vWorld.xz, q2 = mat2(0.36, 0.93, -0.93, 0.36) * vWorld.xz;
        q1 += 1.6 * vec2(noise(vec3(q2 * 0.31, 3.0)), noise(vec3(q2 * 0.31, 17.0)));
        float broad = noise(vec3(q2 * 0.13, 1.0)), patchy = noise(vec3(q1 * 0.45, 5.0)) * 0.7 + noise(vec3(q2 * 1.7, 9.0)) * 0.3;
        vec2 pl = turnA * vWorld.xz * SCALE[30] + 0.13, ps = turnB * vWorld.xz * SCALE[31] + 0.71;
        vec4 weed = texture(uColors, vec3(pl, 30.0)), stones = texture(uColors, vec3(ps, 31.0));
        // What sticks up shows first at the edge of a patch, so the edge is made of twigs and stones.
        float far = smoothstep(8.0, 45.0, away);
        float mat_ = smoothstep(0.49, 0.57, patchy + 0.22 * (weed.g - 0.27) * (1.0 - far)) * smoothstep(1.0, 0.7, wet);
        float bare = smoothstep(0.55, 0.62, noise(vec3(q2 * 0.27, 31.0)) * 0.75 + noise(vec3(q1 * 1.1, 37.0)) * 0.25 + 0.45 * (stones.g - 0.33) * (1.0 - far) + 0.35 * (1.0 - smoothstep(0.75, 0.93, n.y)));
        if (uGround == 2) mat_ = bare = 0.0;
        weed.rgb = mix(weed.rgb, textureLod(uColors, vec3(pl, 30.0), 7.0).rgb, 0.85 * far);
        stones.rgb = mix(stones.rgb, textureLod(uColors, vec3(ps, 31.0), 7.0).rgb, 0.8 * far);
        color = mix(mix(color, stones, bare), weed, mat_);
        vec2 dl = transpose(turnA) * (texture(uNormals, vec3(pl, 30.0)).xy * 2.0 - 1.0), ds = transpose(turnB) * (texture(uNormals, vec3(ps, 31.0)).xy * 2.0 - 1.0);
        da = mix(mix(da, ds * 1.25 * (1.0 - 0.8 * far), bare), dl * 1.25 * (1.0 - 0.8 * far), mat_);
        color.rgb *= mix(0.76, 1.24, smoothstep(0.30, 0.72, broad)) * mix(1.0, 0.86, still);
        color.rgb = mix(color.rgb, vec3(dot(color.rgb, vec3(0.35))) * vec3(1.55, 1.50, 1.40), smoothstep(0.56, 0.72, noise(vec3(q1 * 0.31, 13.0))) * 0.6 * (1.0 - wet) * (1.0 - mat_));
        // On the banks, every level the water ever stood at has left its line.
        float bank = smoothstep(0.6, 2.2, vWorld.y);
        if (bank > 0.0) {
            float level = vWorld.y * 0.55 + 1.3 * noise(vec3(vWorld.xz * 0.09, 2.0)) + 0.25 * noise(vec3(vWorld.xz * 0.6, 4.0)), line = fract(level);
            bank *= (1.0 - smoothstep(0.15, 0.6, fwidth(level))) * mix(0.25, 1.0, noise(vec3(vWorld.xz * 0.07, floor(level) * 3.7)));
            color.rgb *= mix(1.0, mix(0.70, 1.40, smoothstep(0.10, 0.55, line) * (1.0 - smoothstep(0.80, 0.98, line))), bank * 0.40);
            n = normalize(n + vec3(0.0, 0.6 * (smoothstep(0.55, 0.8, line) - 0.5), 0.0) * bank);
        }
        float pool = smoothstep(0.72, 0.98, wet + 0.10 * (a.a - 0.5));
        vec2 d = (da + 0.7 * db) * (1.0 - pool) * mix(0.8, 0.14, still);
        bent = normalize(vec3(n.x * (1.0 - 0.9 * pool) + d.x, n.y, n.z * (1.0 - 0.9 * pool) + d.y));
        color.a = mix(color.a, 0.42, smoothstep(0.3, 0.8, wet));
        color.a = mix(color.a, 0.045, pool);
        color.rgb *= mix(1.0, 0.72, wet) * mix(1.0, 0.62, pool);
        color.rgb *= sqrt(vTint.rgb);
        wet = 0.0;
    } else {
        vec3 p = vLocal * SCALE[kind];
        vec3 w = pow(abs(n), vec3(5.0));
        w /= w.x + w.y + w.z;
        color = vec4(0.0);
        vec3 nx = vec3(0.0), ny = vec3(0.0), nz = vec3(0.0);
        // Boards were photographed lying down, and bark on the tree.
        bool bark = vMaterial == 33, up = (vGrain == 1) != bark, deep = bark ? vGrain == 0 : vGrain == 2;
        if (w.x > 0.02) {
            vec3 at = vec3(up ? p.yz : p.zy, layer);
            color += w.x * texture(uColors, at);
            vec2 t = texture(uNormals, at).xy * 2.0 - 1.0;
            nx.xy = up ? t.yx : t;
        }
        if (w.y > 0.02) {
            vec3 at = vec3(deep ? p.zx : p.xz, layer);
            color += w.y * texture(uColors, at);
            vec2 t = texture(uNormals, at).xy * 2.0 - 1.0;
            ny.xy = deep ? t.yx : t;
        }
        if (w.z > 0.02) {
            vec3 at = vec3(up ? p.yx : p.xy, layer);
            color += w.z * texture(uColors, at);
            vec2 t = texture(uNormals, at).xy * 2.0 - 1.0;
            nz.xy = up ? t.yx : t;
        }
        if (vMaterial == 7) {  // a wall too big for one texture: far off, a second size of it breaks up the repeat
            float away = smoothstep(9.0, 26.0, distance(vWorld, uEye)) * w.z;
            if (away > 0.0) color.rgb = mix(color.rgb, 0.5 * (texture(uColors, vec3(p.xy * 0.217 + 0.31, layer)).rgb + texture(uColors, vec3(p.yx * 0.091 + 0.17, layer)).rgb), 0.8 * away);
        }
        bent = normalize(n + w.x * vec3(0.0, nx.y, nx.x) + w.y * vec3(ny.x, 0.0, ny.y) + w.z * vec3(nz.x, nz.y, 0.0));
        color.rgb *= sqrt(vTint.rgb);
        if (uFigure == 1 && (vMaterial == 22 || vMaterial == 5 || vMaterial == 6)) {
            float here = creased(vLocal), e = 0.0016;
            vec3 slope = vec3(creased(vLocal + vec3(e, 0.0, 0.0)), creased(vLocal + vec3(0.0, e, 0.0)), creased(vLocal + vec3(0.0, 0.0, e))) - here;
            slope *= 0.0024 / e;
            bent = normalize(bent - (slope - n * dot(slope, n)));
            float used = noise(vLocal * 3.1 + 2.0);
            color.rgb *= mix(0.88, 1.04, used) * mix(0.93, 1.02, smoothstep(0.02, 0.16, here));
        }
        if (vMaterial == 8 && (uFigure == 1 || uGrime == 0.0)) {
            // Lake mud that has been a person: black where it runs, cracked where it has dried, and full of what was in the lake.
            vec3 q = vLocal * vec3(34.0, 2.6, 34.0) + 2.0 * noise(vLocal * 7.0);
            float a = noise(vLocal * 6.5 + 4.0), b = noise(vLocal * 23.0 + 8.0), runs = noise(q) * 0.62 + noise(q * vec3(2.7, 1.9, 2.7) + 5.0) * 0.38;
            float caught = smoothstep(0.50, 0.60, 0.65 * a + 0.35 * b), dry = smoothstep(0.50, 0.72, noise(vLocal * 4.1 + 17.0)) * (1.0 - caught);
            vec3 g = vLocal * 2.3;
            vec4 bits = w.x * texture(uColors, vec3(g.zy, 30.0)) + w.y * texture(uColors, vec3(g.xz, 31.0)) + w.z * texture(uColors, vec3(g.xy, 30.0));
            vec3 lean = w.x * vec3(0.0, texture(uNormals, vec3(g.zy, 30.0)).yx * 2.0 - 1.0) + w.z * vec3(texture(uNormals, vec3(g.xy, 30.0)).xy * 2.0 - 1.0, 0.0);
            color.rgb = mix(color.rgb * mix(0.62, 0.96, dry), bits.rgb * 1.05 * sqrt(vTint.rgb), 0.85 * caught);
            bent = normalize(bent + lean * 0.9 * caught + (bent - n) * (0.5 + 0.9 * dry));
            float run = smoothstep(0.50, 0.70, runs) * (1.0 - 0.75 * dry);
            color.rgb *= mix(1.0, 0.42, run);
            color.a = mix(mix(color.a, 0.92, dry), 0.24, 0.85 * run);
            wet = max(wet * (1.0 - 0.7 * dry), 0.6 * run);
        }
        // Weather: broad stains, and a tide mark of dried mud.
        color.rgb *= mix(0.78, 1.14, noise(vWorld * vec3(0.55, 0.28, 0.55)));
        if (vMaterial == 7) color.rgb *= mix(0.62, 1.10, noise(vec3(vWorld.x * 0.42, vWorld.y * 0.05, 3.0))) * mix(0.70, 1.0, smoothstep(1.0, 6.0, vWorld.y));
    }
    if (uGrime > 0.0 && uGround == 0 && vMaterial < 26 || uGrime > 0.0 && vMaterial > 28) {
        // Nobody gets a cloth into the corners. What runs down a wall dries there, and what is wiped is only smeared.
        float wall = 1.0 - smoothstep(0.35, 0.8, abs(n.y));
        float a = noise(vWorld * 2.3 + 11.0), b = noise(vWorld * 7.9 + 3.0), c = noise(vWorld * 31.0), blot = 0.5 * a + 0.32 * b + 0.18 * c;
        float crack = smoothstep(0.74, 0.26, openness + 0.45 * (blot - 0.5));
        float run = noise(vec3(vWorld.x * 17.0, vWorld.y * 0.9, vWorld.z * 17.0)) * 0.65 + noise(vec3(vWorld.x * 47.0, vWorld.y * 2.1, vWorld.z * 47.0)) * 0.35;
        run = smoothstep(0.56, 0.86, run) * smoothstep(0.35, 0.7, a) * wall;
        float low = wall * smoothstep(0.32, 0.0, vWorld.y + 0.22 * (b - 0.5)) * step(-0.3, vWorld.y);
        float spots = smoothstep(0.70, 0.80, noise(vWorld * 13.0 + 7.0)) * smoothstep(0.45, 0.75, a);
        float dirt = clamp((0.95 * crack + 0.55 * run + 0.60 * low + 0.35 * spots + 0.30 * smoothstep(0.45, 0.8, blot)) * uGrime, 0.0, 1.0);
        vec3 soil = vec3(0.30, 0.245, 0.17) * (0.7 + 0.5 * c);
        color.rgb = mix(color.rgb, min(color.rgb, color.rgb * 0.45 + soil * 0.5), dirt * (vMaterial == 23 || vMaterial == 32 ? 0.55 : 0.85));
        color.a = mix(color.a, 0.78, dirt * 0.8);
        color.a = clamp(color.a + uGrime * 0.22 * (smoothstep(0.35, 0.75, noise(vWorld * vec3(5.0, 3.0, 5.0) + 0.6 * b)) - 0.25) * (1.0 - color.a), 0.04, 1.0);
    }
    // Wet things are darker and shinier.
    color.rgb *= mix(1.0, 0.80, wet);
    color.a = mix(color.a, max(color.a * 0.45, 0.16), wet * 0.8);
    color.a = mix(color.a, 0.72, chalk);

    // Detail too fine for the pixel turns into roughness instead of sparkle.
    if (!(dot(bent, bent) > 0.01)) bent = n;
    vec3 world = normalize(mat3(uModel) * bent);
    vec3 ddxN = dFdx(world), ddyN = dFdy(world);
    float spread = min(dot(ddxN, ddxN) + dot(ddyN, ddyN), 0.35);
    color.a = sqrt(clamp(color.a * color.a + 0.45 * spread, 0.0, 1.0));

    oAlbedo = vec4(min(color.rgb, 1.0), color.a);
    if (uLaid > 0) {
        vec3 flat_ = normalize(mat3(uModel) * n), at = vWorld + flat_ * 0.06;
        oLaid = airLight(at, world);
        // Red light travels farther under the skin than blue, and does not see the small dents.
        if (vMaterial == 26) {
            vec3 smooth_ = airLight(at, normalize(mix(flat_, world, 0.25)));
            oLaid = vec3(smooth_.r, mix(smooth_.g, oLaid.g, 0.6), oLaid.b);
        }
        // On the walls themselves it is known to the inch; the air only says how it changes when the surface tilts.
        if (uLaid == 1) oLaid = (vLaid0.rgb * uMost.x * uSteady + vLaid1 * uMost.y * uGreat) * clamp(oLaid / max(airLight(at, flat_), vec3(1e-5)), 0.45, 1.8);
    }
    oNormal = vec4(world, vMaterial == 12 ? 0.9 : vMaterial == 23 || vMaterial == 32 ? 1.0 : vMaterial == 20 || vMaterial == 26 || vMaterial == 28 ? -0.25 : vMaterial == 19 && vTint.a > 0.45 ? 0.02 : 0.0);  // 0.02: wet paint, which shows the night
}
