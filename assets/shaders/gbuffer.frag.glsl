#include "common.glsl"
in vec3 vWorld, vLocal, vNormal;
in vec4 vTint;
in vec2 vUv;
flat in int vMaterial, vGrain;
uniform mat4 uModel;
uniform vec3 uEye;
uniform sampler2DArray uColors, uNormals;
uniform sampler2D uSkin, uRelief;     // a painted face: sqrt color; bend of the surface and roughness
uniform int uGround;               // 1: the lake bed or the room's floor, with a heightmap
uniform sampler2D uHeightmap;      // r: height, g: wet
uniform vec4 uHeightmapRect;       // x0, z0, 1 / width, 1 / depth
layout(location = 0) out vec4 oAlbedo;  // sqrt albedo, roughness
layout(location = 1) out vec4 oNormal;  // world normal, metal (-0.25: skin, -1: gives no light back at all, -2: gives light)

// Repeats per meter, one for each layer of the material array.
const float SCALE[25] = float[25](0.8, 0.55, 1.4, 1.0, 1.6, 2.4, 5.0, 0.35, 1.3, 3.0, 5.0, 4.0, 3.0, 2.2, 5.0, 1.0, 0.5, 0.8, 3.0, 4.0, 11.0, 9.0, 5.0, 2.0, 1.6667);

void main() {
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
    vec3 n = dot(vNormal, vNormal) > 1e-8 ? normalize(vNormal) : vec3(0.0, 1.0, 0.0);
    vec3 view = normalize(uEye - vWorld);
    if (dot(mat3(uModel) * n, view) < 0.0) n = -n;  // thin things are seen from both sides
    float wet = max(vTint.a, 0.0), chalk = max(-vTint.a, 0.0);  // below nothing: flat paint
    vec4 color;
    vec3 bent;
    float layer = float(vMaterial);

    if (vMaterial == 28) {  // an eye: always wet, and it lets a little light through, like skin
        color = vec4(sqrt(vTint.rgb), 0.10);
        bent = n;
        wet = 0.0;
    } else if (vMaterial >= 26) {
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
            bent = face + (t * m.x + s * m.y) * fit;
        } else {
            // A lock of hair: strands that end one by one toward the tip.
            float id = vTint.a * 97.0, x = vUv.x * 9.0 + id, strand = noise(vec3(x, vUv.y * 1.5, id)), fine = noise(vec3(x * 2.7, vUv.y * 2.5, id + 7.0));
            float edge = 1.0 - abs(vUv.x * 2.0 - 1.0), width = max(fwidth(vUv.x) * 9.0, 0.0);
            if (width < 1.2 && strand * 0.75 + 0.35 * edge < 0.12 + 0.55 * vUv.y * vUv.y) discard;
            color = vec4(sqrt(vTint.rgb * mix(0.45, 1.35, mix(0.5 * (strand + fine), 0.5, clamp(width - 0.6, 0.0, 1.0)))), mix(0.40 + 0.18 * fine, 0.72, clamp(width - 0.3, 0.0, 1.0)));
            // Seen across, a strand is a cylinder: light runs along it.
            vec3 along = normalize(s + 1e-9), round = normalize(view - along * dot(view, along) + 1e-6);
            bent = normalize(mix(face, round, 0.35) + along * 0.35 * (strand - 0.5));
        }
        bent = transpose(mat3(uModel)) * normalize(bent);
        wet = 0.0;
    } else if (uGround == 1) {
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
        a.rgb = mix(a.rgb, textureLod(uColors, vec3(p, 1.0), 7.0).rgb, 0.9 * smoothstep(6.0, 28.0, away));
        b.rgb = mix(b.rgb, textureLod(uColors, vec3(p2, 1.0), 7.0).rgb, 0.8 * smoothstep(14.0, 60.0, away));
        color = vec4(a.rgb * mix(vec3(1.0), b.rgb / 0.33, 0.6), a.a);
        vec2 da = mix(texture(uNormals, vec3(p, 1.0)).xy * 2.0 - 1.0, transpose(turnA) * (texture(uNormals, vec3(p3, 1.0)).xy * 2.0 - 1.0), turn);
        vec2 db = transpose(turnB) * (texture(uNormals, vec3(p2, 1.0)).xy * 2.0 - 1.0);
        da *= 1.0 - 0.8 * smoothstep(10.0, 40.0, away), db *= 1.0 - 0.7 * smoothstep(25.0, 80.0, away);
        // No two stretches of a lake bed settle alike: pale silt, black peat, mats of dead weed.
        // Each size of patch is turned its own way: seen along a slope, squares would show.
        vec2 q1 = mat2(0.80, 0.60, -0.60, 0.80) * vWorld.xz, q2 = mat2(0.36, 0.93, -0.93, 0.36) * vWorld.xz;
        q1 += 1.6 * vec2(noise(vec3(q2 * 0.31, 3.0)), noise(vec3(q2 * 0.31, 17.0)));
        float broad = noise(vec3(q2 * 0.13, 1.0)), patchy = noise(vec3(q1 * 0.45, 5.0)) * 0.7 + noise(vec3(q2 * 1.7, 9.0)) * 0.3;
        color.rgb *= mix(0.72, 1.30, smoothstep(0.30, 0.72, broad));
        color.rgb = mix(color.rgb, color.rgb * vec3(0.50, 0.62, 0.42), smoothstep(0.55, 0.70, patchy) * 0.8);
        color.rgb = mix(color.rgb, vec3(dot(color.rgb, vec3(0.35))) * vec3(1.55, 1.50, 1.40), smoothstep(0.56, 0.72, noise(vec3(q1 * 0.31, 13.0))) * 0.6 * (1.0 - wet));
        // On the banks, every level the water ever stood at has left its line.
        float bank = smoothstep(0.6, 2.2, vWorld.y);
        if (bank > 0.0) {
            float level = vWorld.y * 0.55 + 1.3 * noise(vec3(vWorld.xz * 0.09, 2.0)) + 0.25 * noise(vec3(vWorld.xz * 0.6, 4.0)), line = fract(level);
            bank *= (1.0 - smoothstep(0.15, 0.6, fwidth(level))) * mix(0.25, 1.0, noise(vec3(vWorld.xz * 0.07, floor(level) * 3.7)));
            color.rgb *= mix(1.0, mix(0.70, 1.40, smoothstep(0.10, 0.55, line) * (1.0 - smoothstep(0.80, 0.98, line))), bank * 0.40);
            n = normalize(n + vec3(0.0, 0.6 * (smoothstep(0.55, 0.8, line) - 0.5), 0.0) * bank);
        }
        float pool = smoothstep(0.72, 0.98, wet + 0.10 * (a.a - 0.5));
        vec2 d = (da + 0.7 * db) * (1.0 - pool) * 0.8;
        bent = normalize(vec3(n.x * (1.0 - 0.9 * pool) + d.x, n.y, n.z * (1.0 - 0.9 * pool) + d.y));
        color.a = mix(color.a, 0.42, smoothstep(0.3, 0.8, wet));
        color.a = mix(color.a, 0.045, pool);
        color.rgb *= mix(1.0, 0.72, wet) * mix(1.0, 0.62, pool);
        color.rgb *= sqrt(vTint.rgb);
        wet = 0.0;
    } else {
        vec3 p = vLocal * SCALE[vMaterial];
        vec3 w = pow(abs(n), vec3(5.0));
        w /= w.x + w.y + w.z;
        color = vec4(0.0);
        vec3 nx = vec3(0.0), ny = vec3(0.0), nz = vec3(0.0);
        bool up = vGrain == 1, deep = vGrain == 2;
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
        // Weather: broad stains, and a tide mark of dried mud.
        color.rgb *= mix(0.78, 1.14, noise(vWorld * vec3(0.55, 0.28, 0.55)));
        if (vMaterial == 7) color.rgb *= mix(0.62, 1.10, noise(vec3(vWorld.x * 0.42, vWorld.y * 0.05, 3.0))) * mix(0.70, 1.0, smoothstep(1.0, 6.0, vWorld.y));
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
    oNormal = vec4(world, vMaterial == 12 ? 0.9 : vMaterial == 23 ? 1.0 : vMaterial == 20 || vMaterial == 26 || vMaterial == 28 ? -0.25 : 0.0);
}
