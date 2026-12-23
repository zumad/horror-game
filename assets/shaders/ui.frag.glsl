#include "common.glsl"
in vec2 vUv, vPx;
in vec4 vColor;
uniform sampler2D uAtlas;
uniform int uMode;      // 0 flat, 1 text, 2 ink on paper, 3 smeared text, 4 paper, 5 cloth, 6 lead, 7 school photograph, 8 crayon drawing, 9 pencil, 10 map, 11 the last day, 12 a photograph, from uAtlas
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

// A girl of seven or eight, for the school. Everything is sharp but the face.
vec3 photograph(vec2 p) {  // 470 by 640
    vec2 u = p - vec2(235.0, 300.0);
    float grey = 0.47 - 0.0007 * length(u - vec2(-70.0, -90.0)) + 0.06 * noise(p * 0.010);
    // Hair behind, to the shoulders.
    float strand = 0.6 * noise(vec2(u.x * 0.16 + 6.0 * noise(u * 0.012), u.y * 0.012)) + 0.4 * noise(vec2(u.x * 0.5, u.y * 0.02 + 5.0));
    float back = min(blob(u, vec2(0.0, -22.0), vec2(98.0, 112.0)), max(blob(u, vec2(0.0, 40.0), vec2(106.0, 128.0)), (u.y - 118.0 - 12.0 * noise(vec2(u.x * 0.06, 2.0))) * 0.03 + 1.0));
    float shine = exp(-pow((u.y + 72.0 + 0.0022 * u.x * u.x) / 20.0, 2.0));
    vec3 hair = vec3(0.09 + 0.13 * strand + 0.20 * shine * strand);
    grey = mix(grey, hair.r, smoothstep(1.03, 0.95, back));
    // A sweater, and the neck coming out of it.
    float knit = 0.5 + 0.5 * sin(p.x * 1.1) * sin(p.y * 0.8);
    float body = max(blob(u, vec2(0.0, 372.0), vec2(178.0, 232.0)), blob(u, vec2(0.0, 420.0), vec2(158.0, 330.0)));
    grey = mix(grey, 0.62 - 0.0012 * (u.x + 60.0) - 0.0006 * (u.y - 150.0), smoothstep(1.06, 0.94, blob(u, vec2(0.0, 118.0), vec2(33.0, 62.0))));
    grey = mix(grey, 0.29 + 0.05 * knit - 0.0004 * u.x + 0.05 * noise(p * 0.03), smoothstep(1.02, 0.985, body));
    for (float side = -1.0; side < 2.0; side += 2.0) {  // a white collar with round ends
        vec2 c = vec2(u.x * side, u.y);
        float flap = min(blob(c, vec2(38.0, 178.0), vec2(40.0, 21.0)), blob(c, vec2(60.0, 166.0), vec2(24.0, 18.0)));
        grey = mix(grey, 0.20, 0.6 * smoothstep(1.35, 0.95, flap) * step(blob(u, vec2(0.0, 118.0), vec2(33.0, 62.0)), 4.0));
        grey = mix(grey, 0.79 - 0.0020 * (c.y - 158.0), smoothstep(1.04, 0.97, flap));
    }
    // A ribbon, on the left where somebody tied it that morning.
    vec2 r = mat2(0.94, 0.34, -0.34, 0.94) * (u - vec2(66.0, -92.0));
    float ribbon = min(max(abs(r.y) - 5.0 - 0.42 * abs(r.x), abs(r.x) - 33.0), length(r) - 9.0);
    grey = mix(grey, 0.74 - 0.010 * abs(r.y) - 0.10 * noise(r * 0.2), smoothstep(1.5, -1.5, ribbon));
    // The face. There is light on it, and that is all. The eye slides off to one side.
    vec2 f = u - vec2(0.0, 22.0);
    float d = length(f / vec2(70.0, 92.0));
    float slide = 26.0 * (noise(vec2(f.y * 0.021, uTime * 0.16)) - 0.5) * (1.0 - smoothstep(0.6, 1.1, d));
    float drag = noise(vec2((f.x + slide) * 0.018 + 3.0, f.y * 0.055 + 0.05 * uTime));
    float shade = 0.66 - 0.0013 * (f.x + slide) - 0.10 * smoothstep(0.35, 0.8, drag) - 0.10 * exp(-pow((f.y + 14.0) / 15.0, 2.0)) * smoothstep(64.0, 10.0, abs(f.x)) - 0.05 * exp(-pow((f.y - 46.0) / 10.0, 2.0)) * smoothstep(40.0, 5.0, abs(f.x));
    float fringe = smoothstep(-44.0, -62.0, f.y + 7.0 * strand);
    grey = mix(grey, mix(shade, hair.r * 1.15, fringe), smoothstep(1.06, 0.82, d + 0.07 * (drag - 0.5)));
    grey *= 0.94 + 0.10 * hash12(floor(p));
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
    // Three people. He knows there are three. That is all he knows.
    for (int k = 0; k < 3; ++k) {
        float size = k == 0 ? 1.0 : k == 1 ? 0.90 : 0.55;
        vec2 foot = vec2(k == 0 ? 520.0 : k == 1 ? 716.0 : 622.0, 506.0);
        vec2 u = (p - foot) / size;
        float drag = noise(vec2(u.y * 0.022 + float(k) * 9.0, uTime * 0.10)) - 0.5, slip = noise(vec2(u.y * 0.05, uTime * 0.13 + float(k) * 4.0)) - 0.5;
        u.x += 120.0 * drag * smoothstep(0.0, -90.0, u.y) + 34.0 * slip;
        float head = abs(length((u - vec2(0.0, -236.0)) / vec2(1.7, 1.0)) - 28.0);
        float body = min(seg(u, vec2(0.0, -206.0), vec2(0.0, -96.0)), min(seg(u, vec2(0.0, -96.0), vec2(-30.0, 0.0)), seg(u, vec2(0.0, -96.0), vec2(30.0, 0.0))));
        body = min(body, seg(u, vec2(-58.0, -150.0), vec2(58.0, -156.0)));
        float mark = min(head, body) * size;
        vec3 wax = k == 0 ? black : k == 1 ? red : blue;
        c = mix(c, wax, 0.55 * smoothstep(30.0, 2.0, mark) * (0.55 + 0.45 * noise(vec2(p.x * 0.012, p.y * 0.35))));
        c = mix(c, vec3(0.74, 0.69, 0.60), 0.35 * smoothstep(36.0, 8.0, mark) * smoothstep(0.45, 0.8, noise(vec2(p.x * 0.02 + uTime * 0.05, p.y * 0.16))));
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
        float along = float(k) / 15.0, side = k % 2 == 0 ? 1.0 : -1.0;
        vec2 at = along < 0.55 ? mix(vec2(540.0, 412.0), vec2(700.0, 520.0), along / 0.55) : mix(vec2(700.0, 520.0), vec2(890.0, 557.0), (along - 0.55) / 0.45);
        vec2 q = p - at - side * vec2(-10.0, 17.0);
        q = mat2(0.83, -0.56, 0.56, 0.83) * q;
        if (abs(q.x) < 5.5 + 2.0 * hash12(vec2(float(k), 3.0)) && abs(q.y) < 4.5) c = black;
    }
    // The dam, the school, the meetinghouse, the well house.
    c = mix(c, black, smoothstep(2.0, 1.0, abs(seg(p, vec2(84.0, 330.0), vec2(116.0, 560.0)) - 4.0)));
    if (max(abs(p.x - 330.0) - 9.0, abs(p.y - 494.0) - 6.0) < 0.0) c = black;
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

// Everybody who lived there, outside the meetinghouse, on a day with no shadows in it.
float person(vec2 u, vec2 id, inout float grey, bool child) {  // the chin at the origin, a head 30 high
    float a = hash12(id + 0.7), b = hash12(id * 1.7 + 3.1), d = hash12(id * 2.3 + 8.0);
    bool woman = b > 0.5;
    float coat = mix(0.10, 0.42, a * a), skin = 0.62 + 0.08 * d;
    float shoulders = child ? 21.0 : woman ? 25.0 : 31.0;
    float body = max(abs(u.x) - (shoulders - 5.0) * sqrt(clamp((u.y - 4.0) / 17.0, 0.0, 1.0)) - 5.0, 4.0 - u.y);
    if (body < 0.0) {
        grey = coat * (0.80 + 0.30 * noise(u * vec2(0.16, 0.04) + id)) + 0.05 * exp(-pow((u.x + 14.0) / 9.0, 2.0)) - 0.0016 * u.x;
        grey *= 1.0 - 0.45 * smoothstep(shoulders - 9.0, shoulders + 1.0, abs(u.x));  // round, not cut out of card
        if (u.y > 30.0) grey *= 1.0 - 0.35 * smoothstep(2.0, 0.6, abs(abs(u.x) - shoulders + 9.0));  // sleeves
        if (abs(u.x) < 7.0 - 0.17 * u.y) grey = woman ? coat * 1.5 : 0.68;      // a collar, a shirt
        if (!woman && abs(u.x) < 1.8 && u.y > 6.0) grey = 0.10;                 // and a tie
        if (!child && abs(abs(u.x) - 9.0 - 0.12 * u.y) < 1.0) grey *= 0.6;      // lapels
    }
    if (max(abs(u.x) - 6.0, abs(u.y - 2.0) - 8.0) < 0.0) grey = skin * 0.72;  // neck
    vec2 f = u + vec2(0.0, 13.0);
    float head = length(f / vec2(12.0, 16.5));
    if (woman && length((f + vec2(0.0, 3.0)) / vec2(16.0, 18.0)) < 1.0 && f.y < 11.0) grey = 0.12 + 0.12 * noise(f * 0.3 + id);  // hair
    if (head < 1.0) {
        grey = skin - 0.007 * f.x - 0.10 * smoothstep(0.6, 1.0, head);
        float eyes = length((vec2(abs(f.x) - 4.8, f.y + 2.0)) / vec2(2.5, 1.5));
        grey -= 0.12 * smoothstep(3.4, 0.5, eyes) + 0.30 * smoothstep(1.4, 0.4, eyes);                              // the same eyes, all of them
        grey -= 0.13 * smoothstep(2.2, 0.0, length(vec2(f.x - 0.8, (f.y - 3.0) * 0.6)));
        grey -= 0.24 * smoothstep(1.5, 0.3, abs(f.y - 8.4)) * smoothstep(4.8, 2.6, abs(f.x));  // a mouth, level
        if (f.y < -11.0 + 1.5 * noise(f * 0.4 + id)) grey = 0.14;
        if (!woman && !child && d > 0.72) grey = mix(grey, 0.16, smoothstep(9.0, 11.0, f.y + abs(f.x) * 0.3));  // a beard
    }
    if (!child && a > 0.35) {  // a hat, for the photographer
        float brim = max(abs(f.y + 10.0 + 0.012 * f.x * f.x) - 1.6, abs(f.x) - (woman ? 14.0 : 19.0));
        float crown = max(abs(f.x) - 11.0 + 0.12 * (-10.0 - f.y), abs(f.y + 17.0) - (woman ? 6.0 : 8.0));
        if (min(brim, crown) < 0.0) grey = mix(0.09, 0.34, d) * (crown < 0.0 && f.y > -14.0 ? 0.6 : 1.0);
        else if (head < 1.0 && f.y < -5.0) grey *= 0.75;
    }
    return grey;
}
vec3 lastDay(vec2 p) {  // 980 by 600
    float grey = 0.72 - 0.00025 * p.y + 0.05 * noise(p * 0.006);  // a white sky
    // Bare elms.
    for (int k = 0; k < 2; ++k) {
        vec2 t = p - vec2(k == 0 ? 92.0 : 905.0, 420.0);
        float trunk = abs(t.x - 9.0 * sin(t.y * 0.012)) - 11.0 - 0.012 * t.y;
        trunk = max(trunk, max(-150.0 - t.y, t.y - 60.0));
        vec2 b = t - vec2(-8.8, -148.0);
        float reach = 92.0, thick = 8.6, size = 1.0;
        for (int i = 0; i < 6; ++i) {  // every branch is two smaller ones
            trunk = min(trunk, (seg(b, vec2(0.0), vec2(0.0, -reach)) - thick) * size);
            b.y += reach;
            float way = b.x < 0.0 ? -1.0 : 1.0, lean = 0.34 + 0.16 * way * (i % 2 == 0 ? 1.0 : -1.0) + 0.05 * float(i + k);
            float s = sin(lean * way), c = cos(lean * way);
            b = mat2(c, -s, s, c) * b / 0.72;
            thick *= 0.86;
            size *= 0.72;
        }
        grey = mix(grey, 0.24 + 0.06 * noise(p * vec2(0.4, 0.06)), smoothstep(0.8, -0.6, trunk));
    }
    // The meetinghouse: clapboard, tall windows, two doors, and a steeple the camera could not fit in.
    vec2 h = p - vec2(490.0, 0.0);
    float gable = max(abs(h.x) - 262.0, max(150.0 + 0.36 * abs(h.x) - p.y, p.y - 470.0));
    float steeple = max(abs(h.x) - 62.0, p.y - 200.0);
    if (min(gable, steeple) < 0.0) {
        grey = 0.60 - 0.05 * smoothstep(0.72, 1.0, fract(p.y / 9.0)) - 0.00018 * h.x;
        if (steeple < 0.0 && max(abs(h.x) - 24.0, abs(p.y - 66.0) - 46.0) < 0.0) grey = 0.20 + 0.10 * step(0.5, fract(p.y / 8.0));  // louvers
        vec2 w = vec2(abs(abs(h.x) - 172.0), p.y - 300.0);
        if (max(w.x - 27.0, abs(w.y) - 66.0) < 0.0) grey = 0.13 + 0.10 * noise(p * 0.02) + 0.45 * step(min(abs(mod(w.x, 18.0) - 9.0), abs(mod(w.y, 26.0) - 13.0)), 1.2);
        if (max(abs(abs(h.x) - 44.0) - 34.0, abs(p.y - 330.0) - 92.0) < 0.0) grey = 0.10;  // the doors are open, and it is dark in there
    }
    if (p.y > 440.0) grey = 0.40 + 0.09 * noise(p * vec2(0.05, 0.3)) - 0.0005 * (p.y - 440.0);
    // Four rows. The back row stands on the steps, the children sit in front.
    for (int row = 0; row < 4; ++row) {
        float scale = 1.0 + 0.10 * float(row), wide = 66.0 * scale, base = 318.0 + 58.0 * float(row) + (row == 3 ? 16.0 : 0.0);
        float shift = row % 2 == 0 ? 0.0 : 0.5, cell = floor((p.x - 490.0) / wide - shift);
        for (int k = 0; k < 3; ++k) {  // the neighbors first, then the one in front
            float n = cell + (k == 0 ? -1.0 : k == 1 ? 1.0 : 0.0);
            if (abs(n + 0.5 + shift) > (row == 3 ? 3.6 : 5.6)) continue;
            vec2 id = vec2(n, float(row) * 7.0 + 1.0);
            vec2 at = vec2(490.0 + (n + 0.5 + shift) * wide + 9.0 * (hash12(id) - 0.5), base + 16.0 * (hash12(id + 4.0) - 0.5));
            person((p - at) / scale, id, grey, row == 3);
        }
    }
    grey += 0.05 * (hash12(floor(p)) - 0.5) + 0.05 * (noise(p * 0.4) - 0.5);
    grey = mix(grey, 0.72, 0.22 * smoothstep(0.35, 0.8, length((p - vec2(490.0, 300.0)) / vec2(980.0, 600.0))));  // the edges have gone
    vec3 c = mix(vec3(0.12, 0.08, 0.05), vec3(0.93, 0.84, 0.68), grey);
    return c * 0.80;
}

// A flashbulb, a cheap lens and two years on a wall over a grill. The picture itself is in uAtlas, upside up.
vec3 printed(vec2 p) {
    vec2 uv = vec2(p.x, 1.0 - p.y), px = 1.0 / vec2(textureSize(uAtlas, 0));
    vec3 sum = texture(uAtlas, uv).rgb * 2.0;
    for (int i = 0; i < 4; ++i) sum += texture(uAtlas, uv + px * 0.9 * vec2(i < 2 ? 1.0 : -1.0, (i & 1) == 0 ? 1.0 : -1.0)).rgb;
    float grey = dot(sum / 6.0, vec3(0.24, 0.55, 0.21));
    grey = pow(grey, 1.40) * 1.60;
    grey = grey / (1.0 + 0.28 * grey);
    vec2 q = p * vec2(980.0, 600.0);
    grey *= 1.0 - 0.42 * smoothstep(0.32, 0.85, length((p - vec2(0.48, 0.42)) * vec2(1.0, 0.8)));
    grey += 0.045 * (hash12(floor(q * 1.3)) - 0.5) + 0.05 * (noise(q * 0.55) - 0.5);
    grey = mix(grey, 0.80, 0.8 * smoothstep(0.0016, 0.0, abs(q.x - 806.0 - 0.06 * q.y - 3.0 * noise(vec2(q.y * 0.02, 1.0))) / 980.0) * smoothstep(470.0, 520.0, q.y));  // a crease
    return mix(vec3(0.055, 0.045, 0.038), vec3(0.93, 0.89, 0.79), clamp(grey, 0.0, 1.0));
}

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
        vec2 g = q * 0.42;
        float weave = 0.5 + 0.5 * sin(g.x * 2.0 * PI) * sin(g.y * 2.0 * PI);
        c *= 0.62 + 0.28 * weave + 0.25 * noise(q * 0.05);
        c *= 0.6 + 0.4 * smoothstep(0.0, 14.0, edge);
        a *= smoothstep(0.0, 1.2, edge + 1.8 * (noise(q * 0.35) - 0.4));
    } else if (uMode == 7) {
        c *= photograph(p * vec2(470.0, 640.0));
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
    } else if (uMode == 11) {
        c *= lastDay(p * vec2(980.0, 600.0));
    } else if (uMode == 12) {
        c *= printed(p);
        a *= smoothstep(0.0, 1.5, edge);
    } else {
        float dent = noise(q * 0.02) * 0.6 + noise(q * 0.09) * 0.4, scratch = smoothstep(0.80, 0.98, noise(vec2(q.x * 0.02 + q.y * 0.03, q.y * 0.9)));
        c *= 0.62 + 0.55 * dent + 0.25 * scratch;
        c *= 0.55 + 0.45 * smoothstep(0.0, 10.0, edge);
        a *= smoothstep(0.0, 1.5, edge + 5.0 * (noise(q * 0.06) - 0.4));
    }
    oColor = vec4(c, a);
}
