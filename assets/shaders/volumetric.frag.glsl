// Marches from the eye through the fog. rgb: light scattered in, a: how much gets through.
#include "common.glsl"
#include "frame.glsl"
in vec2 vUv;
uniform sampler2D uDepth;
layout(location = 0) out vec4 oFog;

float phase(float c, float g) {
    float k = 1.0 + g * g - 2.0 * g * c;
    return (1.0 - g * g) / (4.0 * PI * k * sqrt(k));
}
void main() {
    float d = texture(uDepth, vUv).r;
    vec3 end = worldAt(vUv, min(d, 0.99999));
    vec3 ray = end - uEye;
    float dist = min(length(ray), 170.0);
    ray = normalize(ray);
    const int N = 44;
    float dither = ign(gl_FragCoord.xy, uFrame);
    vec3 sum = vec3(0.0);
    float through = 1.0, last = 0.0;
    for (int i = 0; i < N; ++i) {
        float f = (float(i) + dither) / float(N);
        float t = dist * f * f * (0.35 + 0.65 * f);  // short steps near the eye, where the beam is
        vec3 p = uEye + ray * t;
        float stepLen = max(t - last, 0.0);
        last = t;
        float dens = fogDensity(p);
        float house = inHouse(p), roof = covered(p);
        // Night in fog: a little gray from everywhere, more from above.
        vec3 light;
        if (uRoom == 1) {
            light = p.z < uWindowZ ? vec3(0.016, 0.013, 0.014) + uKey * 0.010 : vec3(0.0016, 0.0016, 0.0019);
            light += uKey * (0.04 + 0.60 * phase(dot(ray, toKey(p)), 0.45)) * keyTap(p);
        } else if (uRoom == 2) {
            light = deepLight(p, ray, house);
            if (uKeyAt.w > 1.5) light += keyLight(p) * (0.03 + 0.40 * phase(dot(ray, toKey(p)), 0.35)) * keyTap(p);
            else light += uKey * net(p) * passing(p) * (0.05 + 0.62 * phase(dot(ray, uKeyAt.xyz), 0.50)) * keyTap(p);
        } else {
            light = mix(nightFog(ray), vec3(0.00030, 0.00034, 0.0004), mix(house, roof, 0.55));
            // Moonlight comes down between things. A lamp stands in its own fog.
            if (uKeyAt.w < 0.5) light += (1.0 - roof) * uKey * (0.05 + 0.50 * phase(dot(ray, uKeyAt.xyz), 0.55)) * (keyTap(p) - 0.55);
            else light += keyLight(p) * (0.03 + 0.45 * phase(dot(ray, toKey(p)), 0.45)) * keyTap(p);
            if (uFill < 99.0) light = mix(light, deepLight(p, ray, 0.55) * 1.6, under(p));
        }
        light = max(light, vec3(0.0));
        vec3 toLamp = uLamp - p;
        float ld = length(toLamp);
        light += (1.0 - house) * vec3(1.0, 0.66, 0.33) * 60.0 / (ld * ld + 5.0) * exp(-ld * 0.05) * (0.25 + 1.4 * phase(dot(ray, toLamp / ld), 0.72));
        vec3 q = p - uTorchPos;
        float td = length(q);
        float cone = torchCone(q);
        if (cone > 0.002 && dot(uTorchColor, vec3(1.0)) > 0.0)
            light += uTorchColor * cone * torchFalloff(td) * shadowTap(p) * (uRoom == 2 ? torchTaken(td, 1.0) : vec3(exp(-td * 0.06))) * (0.020 + 0.17 * phase(dot(ray, q / td), 0.30)) * (uTorchWide > 1.9 ? 0.6 : smoothstep(0.25, 2.2, td)) * (uRoom == 2 ? 0.9 : mix(1.0, 0.55, house));
        float seen = exp(-dens * stepLen);
        sum += through * light * (1.0 - seen);
        through *= seen;
    }
    oFog = vec4(sum, through);
}
