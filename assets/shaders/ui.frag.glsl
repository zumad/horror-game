#include "common.glsl"
in vec2 vUv, vPx;
in vec4 vColor;
uniform sampler2D uAtlas;
uniform int uMode;      // 0 flat, 1 text, 2 ink on paper, 3 smeared text, 4 paper, 5 cloth, 6 lead, 7 school photograph, from uAtlas, 8 crayon drawing, 9 pencil, 10 map, 12 a photograph, from uAtlas
uniform float uFadeInk; // 0 whole, 1 gone
uniform float uTime;
uniform float uScale;    // real pixels per layout pixel
uniform vec4 uRect;     // the panel being drawn: x, y, w, h in pixels
out vec4 oColor;

float seg(vec2 p, vec2 a, vec2 b) {
    vec2 d = b - a;
    return length(p - a - d * clamp(dot(p - a, d) / dot(d, d), 0.0, 1.0));
}
float blob(vec2 p, vec2 at, vec2 r) { return length((p - at) / r); }

// A girl of seven or eight, for the school. Everything is sharp but the face: there is light on it, and that is all.
// The picture comes from tools/people/album.py, and is smeared there already. Here the eye slides off to one side.
vec3 wallet(vec2 p) {  // 470 by 640
    vec2 f = p - vec2(235.0, 278.0);
    float d = length(f / vec2(76.0, 102.0)), lost = smoothstep(1.12, 0.60, d) * (1.0 - uFadeInk);
    float slide = 34.0 * (noise(vec2(f.y * 0.021, uTime * 0.16)) - 0.5) * lost;
    float grey = 0.0, sum = 0.0;
    for (int k = -5; k <= 5; ++k) {
        float w = exp(-float(k * k) / 12.0), drag = float(k) * 5.0 * lost * (0.6 + 0.8 * noise(vec2(f.y * 0.05, uTime * 0.05 + 4.0)));
        grey += w * texture(uAtlas, (p + vec2(slide + drag, 0.0)) / vec2(470.0, 640.0)).g;
        sum += w;
    }
    grey /= sum;
    vec3 c = mix(vec3(0.10, 0.065, 0.04), vec3(0.93, 0.83, 0.66), grey);
    c *= 1.0 - 0.35 * smoothstep(0.5, 1.3, length((p - vec2(235.0, 320.0)) / vec2(300.0, 400.0)));
    float in_ = min(min(p.x, 470.0 - p.x), min(p.y, 640.0 - p.y)) - 24.0;
    vec3 card = vec3(0.70, 0.66, 0.56) * (0.92 + 0.1 * noise(p * 0.05));
    c = mix(card, c, smoothstep(-0.8, 0.8, in_));
    float fold = abs(p.x * 0.9 + p.y * 0.35 - 118.0);  // carried in a wallet
    c = mix(c, vec3(0.72, 0.68, 0.58), 0.45 * smoothstep(1.6, 0.0, fold) * step(0.35, noise(p * 0.08)));
    return c * 0.86;
}

// Wax on paper: heavy where the hand pressed, and it skips the hollows.
vec3 crayon(vec3 paper, vec3 wax, float d, float width, vec2 p) {
    float tooth = 0.55 * noise(p * 0.55) + 0.45 * noise(p * vec2(0.23, 0.9));
    float press = smoothstep(width, width * 0.35, d + 1.6 * (noise(p * 0.06) - 0.5));
    return mix(paper, wax, 0.92 * smoothstep(0.62, 0.40, tooth + 0.55 * (1.0 - press)) * step(0.001, press));
}
float scribble(vec2 p, float every, float lean) {  // back and forth, not lifting the hand
    float x = p.x + p.y * lean + 5.0 * noise(p * 0.02);
    return abs(mod(x, every) - 0.5 * every);
}
vec3 drawing(vec2 p) {  // 940 by 690
    vec3 c = vec3(0.80, 0.76, 0.65) * (0.90 + 0.08 * noise(p * 0.02) + 0.05 * noise(p * 0.7));
    vec2 q = p + 4.0 * vec2(noise(p * 0.018) - 0.5, noise(p * 0.018 + 7.0) - 0.5);
    const vec3 blue = vec3(0.10, 0.22, 0.52), green = vec3(0.16, 0.36, 0.13), brown = vec3(0.28, 0.13, 0.06), yellow = vec3(0.80, 0.56, 0.08), red = vec3(0.62, 0.09, 0.06), black = vec3(0.07);
    // The sun, in its corner.
    float sun = abs(length(q - vec2(835.0, 105.0)) - 46.0);
    for (int k = 0; k < 9; ++k) {
        float a = 0.7 * float(k);
        vec2 r = vec2(cos(a), sin(a));
        sun = min(sun, seg(q, vec2(835.0, 105.0) + r * 62.0, vec2(835.0, 105.0) + r * (88.0 + 9.0 * sin(a * 5.0))));
    }
    c = crayon(c, yellow, sun, 6.5, p);
    // A house with a door too big for it.
    float house = min(min(seg(q, vec2(120.0, 270.0), vec2(116.0, 500.0)), seg(q, vec2(350.0, 262.0), vec2(356.0, 498.0))), min(seg(q, vec2(100.0, 276.0), vec2(236.0, 130.0)), seg(q, vec2(236.0, 130.0), vec2(378.0, 268.0))));
    house = min(house, min(seg(q, vec2(104.0, 274.0), vec2(374.0, 266.0)), min(seg(q, vec2(206.0, 500.0), vec2(204.0, 372.0)), min(seg(q, vec2(204.0, 372.0), vec2(270.0, 368.0)), seg(q, vec2(270.0, 368.0), vec2(274.0, 498.0))))));
    c = crayon(c, brown, house, 7.0, p);
    float roof = max(abs(q.x - 238.0) * 1.02 + 140.0 - q.y, q.y - 262.0);
    if (roof < 0.0) c = crayon(c, red, scribble(p, 15.0, 0.55), 5.5, p);
    float panes = min(abs(max(abs(q.x - 160.0), abs(q.y - 330.0)) - 22.0), min(abs(q.x - 160.0) + max(0.0, abs(q.y - 330.0) - 22.0), abs(q.y - 330.0) + max(0.0, abs(q.x - 160.0) - 22.0)));
    c = crayon(c, blue, panes, 5.0, p);
    // Grass, and then the water comes up to it.
    if (p.y > 492.0 + 14.0 * noise(vec2(p.x * 0.02, 1.0)) && p.y < 545.0 + 12.0 * noise(vec2(p.x * 0.03, 5.0)) && p.x > 40.0 && p.x < 900.0) c = crayon(c, green, scribble(p, 12.0, 0.25), 5.0, p);
    float wave = 566.0 + 10.0 * sin(p.x * 0.045) + 8.0 * noise(vec2(p.x * 0.02, 9.0));
    if (p.y > wave && p.y < 648.0 + 10.0 * noise(vec2(p.x * 0.04, 3.0)) && p.x > 34.0 && p.x < 912.0) c = crayon(c, blue, abs(mod(p.y + 7.0 * sin(p.x * 0.045) + 4.0 * noise(p * 0.03), 13.0) - 6.5), 5.5, p);
    // Three people. He knows there are three. That is all he knows, until he knows the rest.
    float known = uFadeInk;
    for (int k = 0; k < 3; ++k) {
        float size = k == 0 ? 1.0 : k == 1 ? 0.90 : 0.55;
        vec2 foot = vec2(k == 0 ? 520.0 : k == 1 ? 716.0 : 622.0, 506.0);
        vec2 u = (p - foot) / size;
        float drag = noise(vec2(u.y * 0.022 + float(k) * 9.0, uTime * 0.10)) - 0.5, slip = noise(vec2(u.y * 0.05, uTime * 0.13 + float(k) * 4.0)) - 0.5;
        u.x += (120.0 * drag * smoothstep(0.0, -90.0, u.y) + 34.0 * slip) * (1.0 - known);
        float head = abs(length((u - vec2(0.0, -236.0)) / vec2(mix(1.7, 1.0, known), 1.0)) - 28.0);
        float body = min(seg(u, vec2(0.0, -206.0), vec2(0.0, -96.0)), min(seg(u, vec2(0.0, -96.0), vec2(-30.0, 0.0)), seg(u, vec2(0.0, -96.0), vec2(30.0, 0.0))));
        body = min(body, seg(u, vec2(-58.0, -150.0), vec2(58.0, -156.0)));
        float mark = min(head, body) * size;
        vec3 wax = k == 0 ? black : k == 1 ? red : blue;
        vec3 smudged = c;
        smudged = mix(smudged, wax, 0.55 * smoothstep(30.0, 2.0, mark) * (0.55 + 0.45 * noise(vec2(p.x * 0.012, p.y * 0.35))));
        smudged = mix(smudged, vec3(0.74, 0.69, 0.60), 0.35 * smoothstep(36.0, 8.0, mark) * smoothstep(0.45, 0.8, noise(vec2(p.x * 0.02 + uTime * 0.05, p.y * 0.16))));
        if (known <= 0.0) { c = smudged; continue; }
        vec2 w = u + 5.0 * vec2(noise(u * 0.03 + float(k) * 5.0) - 0.5, noise(u * 0.03 + 9.0 + float(k)) - 0.5);
        vec3 drawn = c;
        float eyes = min(length(w - vec2(-10.0, -242.0)), length(w - vec2(10.0, -242.0))) - 1.5;
        float smile = max(abs(length(w - vec2(0.0, -238.0)) - 15.0), (-226.0 - w.y) * 2.0);
        if (k == 0) {  // his hat
            drawn = crayon(drawn, black, seg(w, vec2(-46.0, -262.0), vec2(46.0, -264.0)) * size, 7.0, p);
            if (max(abs(w.x) - 26.0, abs(w.y + 280.0) - 17.0) < 0.0) drawn = crayon(drawn, black, scribble(p, 11.0, 0.4), 5.0, p);
        }
        if (k > 0) {  // skirts, and hair
            float skirt = max(abs(w.x) - 18.0 - 0.45 * (w.y + 150.0), max(-150.0 - w.y, w.y + 62.0));
            if (skirt < 0.0) drawn = crayon(drawn, wax, scribble(p, 11.0, k == 1 ? 0.3 : -0.5), 5.0, p);
            float hair = min(seg(w, vec2(-30.0, -248.0), vec2(-35.0, k == 1 ? -190.0 : -215.0)), seg(w, vec2(30.0, -248.0), vec2(35.0, k == 1 ? -190.0 : -215.0)));
            drawn = crayon(drawn, brown, min(hair, max(abs(length(w - vec2(0.0, -238.0)) - 33.0), w.y + 246.0)) * size, 7.0, p);
        }
        drawn = crayon(drawn, wax, min(min(head, body), min(eyes, smile)) * size, 5.5, p);
        c = mix(smudged, drawn, known);
    }
    if (known > 0.0) {  // and a dog
        vec2 u = q - vec2(818.0, 498.0);
        float dog = min(seg(u, vec2(-48.0, -46.0), vec2(34.0, -46.0)), min(seg(u, vec2(-48.0, -28.0), vec2(34.0, -28.0)), min(seg(u, vec2(34.0, -46.0), vec2(34.0, -28.0)), seg(u, vec2(-48.0, -46.0), vec2(-48.0, -28.0)))));
        for (int k = 0; k < 4; ++k) dog = min(dog, seg(u, vec2(-44.0 + 25.0 * float(k), -28.0), vec2(-46.0 + 26.0 * float(k), 4.0)));
        dog = min(dog, min(abs(length(u - vec2(-62.0, -62.0)) - 17.0), min(seg(u, vec2(-50.0, -76.0), vec2(-42.0, -92.0)), seg(u, vec2(-72.0, -76.0), vec2(-80.0, -92.0)))));
        dog = min(dog, min(seg(u, vec2(34.0, -46.0), vec2(56.0, -74.0)), length(u - vec2(-67.0, -65.0)) - 1.5));
        c = mix(c, crayon(c, brown, dog, 6.0, p), known);
    }
    return c;
}

// The pencil, and the shadow of the hand that holds it. 460 by 460, the point at (20, 380).
vec4 pencil(vec2 p) {
    const vec2 tip = vec2(20.0, 380.0), along = vec2(0.5524, -0.8336);
    vec2 u = p - tip;
    float shade = 0.42 * smoothstep(1.0, 0.1, blob(u, vec2(150.0, -58.0), vec2(150.0, 96.0)));
    vec2 v = u - vec2(9.0, 7.0);
    float st = dot(v, along), so = abs(dot(v, vec2(-along.y, along.x)));
    shade = max(shade, 0.40 * smoothstep(13.0 + st * 0.05, 1.0, so) * smoothstep(-4.0, 16.0, st) * smoothstep(350.0, 280.0, st));
    float t = dot(u, along), o = dot(u, vec2(-along.y, along.x)), r = t < 40.0 ? mix(0.6, 9.0, t / 40.0) : 9.0;
    float solid = smoothstep(0.7, -0.7, abs(o) - r) * step(0.0, t) * smoothstep(352.0, 350.6, t);
    float n = o / r;
    vec3 c;
    if (t < 11.0) c = vec3(0.05);
    else if (t < 34.0 + 5.0 * cos(n * 6.0)) c = vec3(0.62, 0.45, 0.27) * (0.85 + 0.2 * noise(vec2(t * 0.1, o * 1.4)));
    else if (t < 306.0) c = (abs(n + 0.05) < 0.42 ? vec3(0.42, 0.30, 0.05) : n < 0.0 ? vec3(0.20, 0.135, 0.02) : vec3(0.52, 0.385, 0.08));
    else if (t < 328.0) c = vec3(0.45, 0.36, 0.18) * (0.65 + 0.5 * abs(sin(t * 0.75)));
    else c = vec3(0.42, 0.17, 0.13) * (0.8 + 0.3 * noise(p * 0.2));
    c *= 0.62 + 0.55 * smoothstep(-1.0, 0.45, n) - 0.30 * smoothstep(0.5, 1.0, n);
    if (t > 60.0 && t < 66.0) c = mix(c, vec3(0.55, 0.42, 0.25), 0.55);  // he bites them
    return vec4(mix(vec3(0.0), c, solid), max(solid, shade));
}

// The valley, surveyed before they filled it. Follow any contour far enough and it goes to the same place.
vec3 surveyed(vec2 p) {  // 1000 by 740
    vec3 c = vec3(0.77, 0.72, 0.58) * (0.90 + 0.08 * noise(p * 0.015) + 0.05 * noise(p * 0.6));
    const vec3 brown = vec3(0.34, 0.17, 0.07), black = vec3(0.09, 0.08, 0.07), blue = vec3(0.16, 0.27, 0.40);
    vec2 u = (p - vec2(478.0, 372.0)) / vec2(1.42, 1.0);
    float a = atan(u.y, u.x), r = length(u) / (1.0 + 0.30 * (noise(vec2(cos(a), sin(a)) * 1.7 + 4.0) - 0.5) * smoothstep(20.0, 160.0, length(u)));
    float turn = pow(r / 13.0, 0.80) - a / (2.0 * PI) * 3.0;  // three arms, so that it passes for contours
    float line = abs(fract(turn) - 0.5), wide = fwidth(pow(r / 13.0, 0.80)) + 1e-4;
    float arm = mod(floor(turn), 3.0);
    c = mix(c, brown, (arm < 0.5 ? 0.85 : 0.55) * smoothstep(arm < 0.5 ? 1.9 : 1.2, 0.3, (0.5 - line) / wide) * smoothstep(5.0, 12.0, r));
    // The river, before anybody asked it to stop.
    float river = abs(p.y - 420.0 - 46.0 * sin(p.x * 0.011) - 20.0 * sin(p.x * 0.031 + 1.0));
    c = mix(c, blue, 0.55 * smoothstep(4.5, 3.0, river) * step(110.0, p.x));
    // Main Street, and the houses on it.
    float road = seg(p, vec2(500.0, 385.0), vec2(700.0, 520.0));
    road = min(road, seg(p, vec2(700.0, 520.0), vec2(905.0, 560.0)));
    c = mix(c, vec3(0.80, 0.76, 0.64), smoothstep(5.0, 3.5, road));
    c = mix(c, black, 0.8 * smoothstep(1.4, 0.4, abs(road - 5.0)));
    for (int k = 0; k < 16; ++k) {
        if (k == 4 || k == 6) continue;  // room for the school, and for a name under the meetinghouse
        float along = float(k) / 15.0, side = k % 2 == 0 ? 1.0 : -1.0;
        vec2 at = along < 0.55 ? mix(vec2(540.0, 412.0), vec2(700.0, 520.0), along / 0.55) : mix(vec2(700.0, 520.0), vec2(890.0, 557.0), (along - 0.55) / 0.45);
        vec2 q = p - at - side * vec2(-10.0, 17.0);
        q = mat2(0.83, -0.56, 0.56, 0.83) * q;
        if (abs(q.x) < 5.5 + 2.0 * hash12(vec2(float(k), 3.0)) && abs(q.y) < 4.5) c = black;
    }
    // The dam, the school, the meetinghouse, the well house.
    c = mix(c, black, smoothstep(2.0, 1.0, abs(seg(p, vec2(84.0, 330.0), vec2(116.0, 560.0)) - 4.0)));
    vec2 s = mat2(0.83, -0.56, 0.56, 0.83) * (p - vec2(607.0, 482.0));
    if (max(abs(s.x) - 9.0, abs(s.y) - 6.0) < 0.0) c = black;
    vec2 m = abs(p - vec2(652.0, 484.0));
    if (max(m.x - 7.0, m.y - 7.0) < 0.0 || max(min(m.x, m.y) - 1.0, max(m.x, m.y + 8.0) - 14.0) < 0.0) c = black;
    c = mix(c, black, smoothstep(6.0, 5.0, length(p - vec2(478.0, 372.0))));
    float title = max(abs(p.x - 790.0) - 164.0, abs(p.y - 672.0) - 36.0);
    if (title < 0.0) c = vec3(0.77, 0.72, 0.58) * (0.90 + 0.08 * noise(p * 0.015) + 0.05 * noise(p * 0.6));
    c = mix(c, black, smoothstep(1.2, 0.5, abs(title)));
    float frame = max(abs(p.x - 500.0) - 470.0, abs(p.y - 370.0) - 340.0);
    if (frame > -1.0) c = vec3(0.77, 0.72, 0.58) * (0.90 + 0.08 * noise(p * 0.015) + 0.05 * noise(p * 0.6));
    c = mix(c, black, smoothstep(1.4, 0.6, abs(frame)));
    for (int k = 1; k < 3; ++k) {  // it was folded in somebody's coat
        float f = min(abs(p.x - 333.0 * float(k)), abs(p.y - 370.0));
        c *= 1.0 - 0.13 * smoothstep(5.0, 0.0, f);
    }
    return c;
}

// A print that has hung on a wall. The pictures themselves come from tools/people.
vec3 printed(vec2 p) { return mix(vec3(0.055, 0.045, 0.038), vec3(0.93, 0.89, 0.79), texture(uAtlas, p).g); }

void main() {
    if (uMode == 0) { oColor = vColor; return; }
    if (uMode == 1) { oColor = vec4(vColor.rgb, vColor.a * texture(uAtlas, vUv).r); return; }
    vec2 q = vPx;
    if (uMode == 2) {
        float a = texture(uAtlas, vUv).r;
        float grain = 0.65 * noise(q * 0.09) + 0.35 * noise(q * 0.7);
        float keep = uFadeInk <= 0.0 ? 1.0 : 1.0 - smoothstep(grain * 0.8 - 0.05, grain * 0.8 + 0.2, uFadeInk);
        a *= (0.80 + 0.2 * noise(q * 0.5)) * keep;
        oColor = vec4(vColor.rgb, vColor.a * a);
        return;
    }
    if (uMode == 3) {
        // The eye slides off it: the letters are there, and they will not hold still.
        vec2 t = 1.0 / vec2(textureSize(uAtlas, 0));
        float sum = 0.0, w = 0.0;
        vec2 swim = vec2(noise(q * 0.03 + uTime * 0.35) - 0.5, noise(q * 0.03 - uTime * 0.3 + 9.0) - 0.5) * 9.0 * uScale;
        for (int y = -3; y <= 3; ++y)
            for (int x = -9; x <= 9; ++x) {
                float k = exp(-float(x * x) / 30.0 - float(y * y) / 7.0);
                sum += k * texture(uAtlas, vUv + (vec2(x, y) * vec2(1.9, 1.2) * uScale + swim) * t).r;
                w += k;
            }
        oColor = vec4(vColor.rgb, vColor.a * smoothstep(0.05, 0.75, sum / w) * 0.95);
        return;
    }
    vec2 p = (vPx - uRect.xy) / uRect.zw, s = uRect.zw;
    vec2 e = min(p, 1.0 - p) * s;
    float edge = min(e.x, e.y);
    vec3 c = vColor.rgb;
    float a = vColor.a;
    if (uMode == 4) {
        float fib = noise(q * vec2(0.9, 0.12)) * 0.5 + noise(q * 0.45) * 0.5, blotch = noise(q * 0.011 + 3.0) * 0.6 + noise(q * 0.035) * 0.4;
        c *= 0.86 + 0.10 * fib + 0.12 * blotch;
        c *= mix(vec3(0.70, 0.62, 0.48), vec3(1.0), smoothstep(-6.0, 46.0, edge + 22.0 * noise(q * 0.03)));
        c = mix(c, c * vec3(0.72, 0.70, 0.62), 0.30 * smoothstep(0.52, 0.86, blotch));
        a *= smoothstep(0.0, 1.5, edge + 2.5 * (noise(q * 0.12) - 0.35));
    } else if (uMode == 5) {
        const mat2 turn = mat2(0.80, 0.60, -0.60, 0.80);
        float worn = 0.50 * noise(turn * q * 0.011 + 3.0) + 0.30 * noise(turn * q * 0.031 + 11.0) + 0.20 * noise(q * 0.09), fuzz = noise(q * 0.9) * 0.5 + noise(turn * q * 0.45) * 0.5;
        if (dot(vColor.rgb, vec3(1.0)) < 1.5) {  // knit: every stitch a pair of strands that lean together
            vec2 g = q / vec2(15.0, 11.5) + 0.10 * (vec2(noise(q * 0.02), noise(q * 0.02 + 9.0)) - 0.5);
            float x = abs(fract(g.x) - 0.5), row = fract(g.y - x * 1.35), leg = 1.0 - pow(abs(x - 0.25) / 0.25, 2.0);
            float ply = 0.5 + 0.5 * sin((g.y * 2.6 + x * 9.0) * 2.0 * PI);
            float up = clamp(leg, 0.0, 1.0) * (0.45 + 0.55 * sin(row * PI));
            c *= (0.30 + 0.85 * sqrt(up)) * (0.86 + 0.14 * ply) * (0.80 + 0.40 * fuzz);
            c = mix(c, c * vec3(0.66, 0.64, 0.56), smoothstep(0.38, 0.80, worn));
            c *= 0.70 + 0.30 * smoothstep(0.0, 26.0, edge);
            a *= smoothstep(0.0, 1.4, edge + 2.6 * (noise(q * 0.22) - 0.4));
        } else {  // a woven label, and the thread that holds it
            vec2 g = q * 0.33;
            float over = sin(g.x * PI) * sin(g.y * PI) > 0.0 ? abs(sin(g.x * PI)) : abs(sin(g.y * PI));
            c *= (0.72 + 0.26 * over) * (0.90 + 0.20 * fuzz) * mix(1.04, 0.86, smoothstep(0.30, 0.85, worn));
            float along = min(p.x * uRect.z, (1.0 - p.x) * uRect.z) < min(p.y * uRect.w, (1.0 - p.y) * uRect.w) ? q.y : q.x;
            float stitch = smoothstep(2.6, 1.2, abs(edge - 9.0)) * smoothstep(0.30, 0.42, abs(fract(along / 17.0) - 0.5));
            c = mix(c * (1.0 - 0.35 * smoothstep(5.0, 0.0, abs(edge - 9.0))), vec3(0.055, 0.075, 0.115), 0.9 * stitch);
            c *= 0.72 + 0.28 * smoothstep(0.0, 7.0, edge);
            a *= smoothstep(0.0, 1.2, edge + 1.4 * (noise(q * 0.35) - 0.4));
        }
    } else if (uMode == 7) {
        c *= wallet(p * vec2(470.0, 640.0));
        a *= smoothstep(0.0, 1.5, edge);
    } else if (uMode == 8) {
        c *= drawing(p * vec2(940.0, 690.0));
        c *= 0.75 + 0.25 * smoothstep(0.0, 30.0, edge);
        a *= smoothstep(0.0, 1.5, edge + 1.5 * (noise(q * 0.2) - 0.4));
    } else if (uMode == 9) {
        vec4 k = pencil(p * vec2(460.0));
        c *= k.rgb;
        a *= k.a;
    } else if (uMode == 10) {
        c *= surveyed(p * vec2(1000.0, 740.0));
        a *= smoothstep(0.0, 1.5, edge + 1.5 * (noise(q * 0.2) - 0.4));
    } else if (uMode == 12) {
        c *= printed(p);
        a *= smoothstep(0.0, 1.5, edge);
    } else if (uMode == 13) {  // the thing itself, close up, and dark all round
        c *= texture(uAtlas, p).rgb;
        a *= smoothstep(0.0, 120.0, edge);
    } else {
        float dent = noise(q * 0.02) * 0.6 + noise(q * 0.09) * 0.4, scratch = smoothstep(0.80, 0.98, noise(vec2(q.x * 0.02 + q.y * 0.03, q.y * 0.9)));
        c *= 0.62 + 0.55 * dent + 0.25 * scratch;
        c *= 0.55 + 0.45 * smoothstep(0.0, 10.0, edge);
        a *= smoothstep(0.0, 1.5, edge + 5.0 * (noise(q * 0.06) - 0.4));
    }
    oColor = vec4(c, a);
}
