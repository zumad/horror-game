#include "diner_people.h"

#include <algorithm>
#include <cmath>
#include <future>

#include <glm/gtc/matrix_transform.hpp>

#include "furniture.h"
#include "util.h"

using glm::mat4;
using glm::vec2;
using glm::vec3;
using glm::vec4;

namespace {
constexpr float PI = 3.14159265f;

float bell(float x) { return std::exp(-x * x); }
float lump(vec3 p, vec3 c, vec3 r) { return sdEllipsoid(p - c, r); }
vec3 mixed(vec3 a, vec3 b, float t) { return a + (b - a) * glm::clamp(t, 0.0f, 1.0f); }

// Reads a curve given as points: x, y, x, y...
float curve(float x, std::initializer_list<vec2> points) {
    const vec2* last = points.begin();
    for (const vec2& p : points) {
        if (x < p.x) return glm::mix(last->y, p.y, p.x > last->x ? ss(0, 1, (x - last->x) / (p.x - last->x)) : 0.0f);
        last = &p;
    }
    return last->y;
}
float around(vec3 p) { return std::atan2(std::abs(p.x), p.z + 0.012f); }  // 0 at the forehead, pi at the nape

// A short haircut: how thick, and where it stops.
Mesh cut(const Features& f, std::initializer_list<vec2> edge, float top, float side, vec3 color, vec3 temples, float balding, float cell = 0.0024f) {
    std::vector<vec2> e(edge);
    const auto parting = [=](vec3 p) {
        // Combed back over the top, and down at the sides.
        const float up = ss(0.150f, 0.195f, p.y), a = std::atan2(p.x - 0.022f, p.y - 0.10f);
        const float back = noise3(vec3(a * 26, p.z * 9, 1)), down = noise3(vec3((p.z + 0.35f * p.y) * 190, p.y * 14, 4));
        return glm::clamp(0.5f + 0.9f * glm::mix(down, back, up), 0.0f, 1.0f);
    };
    const auto shape = [=](vec3 p) {
        const float az = around(p);
        float at = e.back().y;
        for (size_t k = 1; k < e.size(); ++k)
            if (az < e[k].x) {
                at = glm::mix(e[k - 1].y, e[k].y, ss(0, 1, (az - e[k - 1].x) / (e[k].x - e[k - 1].x)));
                break;
            }
        float in = p.y - at + 0.0045f * noise3(vec3(p.x * 260, p.y * 40, p.z * 260));
        if (balding > 0) in = std::min(in, balding - p.y + 0.004f * noise3(p * 180.0f));
        const float thick = glm::mix(side, top, ss(0.145f, 0.200f, p.y)) * (1 + 0.18f * noise3(p * 38.0f));
        return skull(f, p) - (thick * ss(-0.001f, 0.016f, in) - 0.0045f * ss(0.002f, -0.004f, in));
    };
    Mesh m = hair(shape, parting, color, cell);
    for (Vertex& v : m.v) v.tint = vec4(vec3(v.tint) / color * mixed(color, temples, ss(0.165f, 0.120f, v.p.y) * (0.75f + 0.5f * noise3(v.p * 200.0f))), 0.15f);
    return m;
}

// Folds in cloth: long ones that fall, and small ones where it gives.
float folds(vec3 p, float seed) {
    return 0.55f * noise3(vec3(p.x * 13 + seed, p.y * 4.0f, p.z * 13)) + 0.30f * noise3(vec3(p.x * 26, p.y * 9 + seed, p.z * 26)) + 0.15f * noise3(vec3(p.x * 30 + p.y * 40, p.y * 30, p.z * 40 + seed));
}

// The top half of anybody, hung from the height of the chin.
struct Trunk {
    float shoulder = 0.170f, chest = 0.112f, belly = 0.110f, waist = 0.145f, hip = 0.165f, neck = 0.060f, hunch = 0;
    float operator()(vec3 p) const {
        p.z += hunch * sqrt(std::max(0.0f, -p.y)) * 0.25f;
        const vec3 q(std::abs(p.x), p.y, p.z);
        float d = lump(q, {0, -0.300f, -0.030f}, {shoulder * 0.98f, 0.205f, chest});
        d = smin(d, sdCapsule(q, {0, -0.135f, -0.045f}, {shoulder - 0.022f, -0.142f, -0.040f}, 0.062f, 0.050f), 0.06f);
        d = smin(d, sdCapsule(q, {0.030f, -0.055f, -0.046f}, {shoulder - 0.055f, -0.118f, -0.046f}, neck - 0.018f, 0.030f), 0.05f);
        d = smin(d, lump(q, {0, -0.500f, -0.020f + 0.4f * (belly - 0.11f)}, {waist, 0.150f, belly}), 0.08f);
        d = smin(d, lump(q, {0, -0.640f, -0.030f}, {hip, 0.120f, 0.125f}), 0.08f);
        return d;
    }
};

vec3 slope(const std::function<float(vec3)>& d, vec3 p) {
    const float h = 0.002f;
    const vec3 s(d(p + vec3(h, 0, 0)) - d(p - vec3(h, 0, 0)), d(p + vec3(0, h, 0)) - d(p - vec3(0, h, 0)), d(p + vec3(0, 0, h)) - d(p - vec3(0, 0, h)));
    const float l = glm::length(s);
    return l > 1e-6f ? s / l : vec3(0, 1, 0);
}
// Lays a point on a body, or a little above it.
vec3 onto(const std::function<float(vec3)>& d, vec3 p, float above) {
    for (int k = 0; k < 14; ++k) p -= slope(d, p) * (d(p) - above) * 0.8f;
    return p;
}
// A collar: a band round the neck that folds over and lies on what is under it.
struct Collar { float r, tall, fall, point, open; };  // the neck, the band, the leaf at the back, how much longer it is in front, the gap
Mesh collar(const Collar& k, const mat4& at, const std::function<float(vec3)>& under, float above, Material m, vec3 tint) {
    constexpr int kAround = 56, kDown = 12;
    Mesh c = sheet(kAround, kDown, [&](float u, float v) {
        const float a = (u - 0.5f) * 2 * (PI - k.open), front = std::pow(std::abs(2 * u - 1), 4.0f);  // a = 0 is the nape
        const vec3 out(std::sin(a), 0, -std::cos(a) * 1.05f);
        const float drop = 0.017f * std::pow(std::abs(2 * u - 1), 2.0f);  // it sits lower in front
        const vec3 top = out * k.r + vec3(0, k.tall * (1 - 0.7f * front) - drop, 0), foot = out * (k.r + 0.004f) - vec3(0, drop + 0.004f, 0);
        if (v < 0.3f) return vec3(at * vec4(glm::mix(foot, top, v / 0.3f), 1));
        const float t = (v - 0.3f) / 0.7f, leaf = (k.fall + k.point * front) * t;
        // Past the front edge the points swing apart.
        const vec3 flat = out + vec3(0.5f * glm::sign(a) * front, 0, 0);
        const vec3 loose = vec3(at * vec4(top + flat * (0.004f + 0.45f * leaf) - vec3(0, leaf, 0), 1));
        return glm::mix(loose, onto(under, loose, above), ss(0.10f, 0.75f, t));
    });
    Mesh two = c;  // two skins, so it has an edge
    for (Vertex& v : two.v) v.p -= v.n * 0.0020f;
    c.add(two).paint(m, tint);
    for (size_t j = 0; j < c.v.size(); ++j)  // a line of stitching, and the shade under the fold
        if (j % (kDown + 1) == kDown - 1) c.v[j].tint *= vec4(vec3(0.72f), 1);
    return c;
}
void button(Mesh& m, vec3 at, float r, vec3 tint, vec3 out = {0, 0, 1}) {
    const float yaw = std::atan2(out.x, out.z), pitch = std::asin(glm::clamp(out.y, -1.0f, 1.0f));
    m.add(lathe({{0.0f, 0.0010f}, {r * 0.55f, 0.0010f}, {r * 0.70f, 0.0024f}, {r, 0.0016f}, {r, -0.002f}}, 14).paint(M_ENAMEL, tint), place(at, yaw, vec3(1), PI / 2 - pitch));
}
// The front of a body at x, y.
float frontOf(const std::function<float(vec3)>& d, float x, float y, float from = 0.4f) {
    float z = from;
    for (int k = 0; k < 80; ++k) {
        const float s = d({x, y, z});
        if (s < 0.0004f) break;
        z -= s * 0.7f;
    }
    return z;
}
// A baked arm: sleeve or skin, from shoulder to wrist.
void arm(Mesh& m, vec3 shoulder, vec3 wrist, vec3 pole, float upper, float lower, const Mesh& a, const Mesh& b, const Mesh& palm, const mat4& hand) {
    const Reach r = reach(shoulder, wrist, upper, lower, pole);
    m.add(a, r.upper);
    m.add(b, r.lower);
    m.add(palm, hand);
}
}  // namespace

// ---------------------------------------------------------------- Dot

Person dot() {
    Person d;
    Features f;
    f.wide = 0.99f, f.jaw = 0.88f, f.chin = 0.88f, f.shorter = 1.16f, f.fat = 0.65f, f.brow = 0.35f, f.cheek = 1.05f;
    f.nose = 0.90f, f.noseWide = 0.95f, f.lips = 1.05f, f.mouth = 0.94f, f.smile = 0.50f;
    f.eyes = 1.06f, f.droop = 0.20f, f.age = 0.40f, f.neck = 0.88f, f.blush = 0.8f, f.lash = 1.3f, f.bushy = 0.55f;
    f.iris = {0.10f, 0.16f, 0.20f}, f.lip = {0.38f, 0.045f, 0.045f}, f.skin = {0.60f, 0.41f, 0.325f}, f.browHair = {0.085f, 0.045f, 0.028f};
    d.head = head(f);
    d.headAt = {0, 1.415f, 0.012f};

    // Set on Saturday and slept on carefully since.
    struct Curl { vec3 at; float r, turn; };
    std::vector<Curl> curls;
    Rng rng(41);
    for (int row = 0; row < 3; ++row)
        for (int k = 0; k < 11 + row; ++k) {
            const float a = 0.98f + (2 * PI - 1.96f) * (k + 0.5f * (row % 2)) / (10.0f + row), y = 0.062f + 0.030f * row, out = 0.082f + 0.004f * row;
            curls.push_back({{out * std::sin(a) + rng.range(-0.003f, 0.003f), y + rng.range(-0.005f, 0.005f) + 0.014f * std::cos(a), out * 1.10f * std::cos(a) - 0.014f}, rng.range(0.0165f, 0.0205f), rng.range(0, 6)});
        }
    for (int k = 0; k < 7; ++k) {  // the front, rolled back off the forehead
        const float x = -0.054f + 0.018f * k;
        curls.push_back({{x, 0.2010f - 6.5f * x * x, 0.0715f - 9.0f * x * x}, 0.0185f, 0.3f * k});
    }
    const auto spiral = [&](vec3 p) {
        float best = 1e9f, depth = 0.4f + 0.35f * noise3(vec3(std::atan2(p.x, p.y - 0.12f) * 30, p.z * 14, 2));
        for (const Curl& c : curls) {
            const vec3 e = p - c.at;
            const float r = glm::length(e);
            if (r / c.r >= best || r > c.r * 1.5f) continue;
            best = r / c.r;
            const vec3 n = glm::normalize(vec3(c.at.x, 0.02f, c.at.z + 0.014f)), s = glm::normalize(glm::cross(vec3(0, 1, 0), n));
            const float a = std::atan2(glm::dot(e, s), e.y);
            depth = 0.5f + 0.5f * std::sin(a + glm::length(e - n * glm::dot(e, n)) * 620 + c.turn);
        }
        return glm::clamp(depth, 0.0f, 1.0f);
    };
    const vec3 brown(0.155f, 0.070f, 0.034f);
    d.head.skin.add(hair([&](vec3 p) {
        const float az = around(p), at = curve(az, {{0, 0.186f}, {0.7f, 0.182f}, {1.0f, 0.150f}, {1.2f, 0.090f}, {1.5f, 0.070f}, {3.2f, 0.045f}});
        const float in = p.y - at, wave = 0.0035f * std::sin(p.y * 150 + 2.0f * std::cos(az * 2) + p.x * 20);
        float s = skull(f, p) - ((0.019f + wave) * ss(-0.002f, 0.022f, in) - 0.005f * ss(0.002f, -0.005f, in));
        for (const Curl& c : curls) s = smin(s, glm::length(p - c.at) - c.r, 0.007f);
        return s;
    }, spiral, brown, 0.0025f));
    // The cap: a stiff white band, standing up at the front.
    Mesh cap = sheet(40, 6, [](float u, float v) {
        const float a = (u - 0.5f) * 2.5f, tall = 0.044f * std::pow(std::max(0.0f, std::cos(a * 1.20f)), 0.7f) + 0.004f;
        const float scallop = 0.0035f * std::abs(std::sin(a * 11)) * v;
        return vec3(0.086f * std::sin(a), 0.2150f - 0.016f * (1 - std::cos(a)) * 2.5f + (tall + scallop) * v, 0.0400f + 0.060f * (std::cos(a) - 1) - 0.010f * v);
    }).paint(M_CLOTH, vec3(0.92f, 0.90f, 0.84f));
    Mesh lining = cap;
    for (Vertex& v : lining.v) v.p -= v.n * 0.0018f;
    d.head.skin.add(cap).add(lining);
    // A pencil she has forgotten about.
    rod(d.head.skin, {{-0.081f, 0.135f, -0.050f}, {-0.0855f, 0.143f, 0.040f}}, 0.0036f, M_ENAMEL, vec3(0.55f, 0.32f, 0.04f), 0, 6);
    d.head.skin.add(lathe({{0.0f, 0.012f}, {0.0036f, 0.0f}}, 6).paint(M_PAPER, vec3(0.5f, 0.36f, 0.22f)), place({-0.0855f, 0.143f, 0.040f}, -0.05f, vec3(1), PI / 2));

    // The uniform: green, ironed, white at the edges.
    const float c = d.headAt.y + 0.030f;
    Trunk t;
    t.shoulder = 0.158f, t.chest = 0.105f, t.belly = 0.118f, t.waist = 0.140f, t.hip = 0.178f, t.neck = 0.052f;
    const auto dress = [&](vec3 p) {
        const vec3 q = p - vec3(0, c, 0), m(std::abs(q.x), q.y, q.z);
        float s = t(q);
        s = smin(s, lump(m, {0.066f, -0.300f, 0.052f}, {0.070f, 0.075f, 0.066f}), 0.045f);
        // The skirt, to the shin.
        const float y = glm::clamp((-q.y - 0.52f) / 0.55f, 0.0f, 1.0f), flare = 1 + 0.10f * y;
        const float pleat = 0.006f * y * std::sin(std::atan2(q.x, q.z + 0.03f) * 13);
        s = smin(s, std::max(glm::length(vec2(q.x, (q.z + 0.03f) * 1.28f)) - 0.178f * flare - pleat, std::max(q.y + 0.58f, -1.06f - q.y)), 0.06f);
        s = smax(s, q.y + 0.062f + 0.38f * std::abs(q.z + 0.045f), 0.010f);  // the neck of it
        s = smin(s, sdCapsule(m, {0.150f, -0.130f, -0.035f}, {0.176f, -0.185f, -0.028f}, 0.052f, 0.053f), 0.03f);
        return s + 0.0045f * folds(q, 3) * ss(-0.08f, -0.16f, q.y) + 0.0020f * bell((q.y + 0.455f) / 0.012f);
    };
    const vec3 green(0.17f, 0.36f, 0.29f), white(0.86f, 0.85f, 0.80f);
    Mesh& b = d.body;
    b = sculpt(dress, {-0.30f, 0.33f, -0.24f}, {0.30f, 1.40f, 0.24f}, 0.0060f).paint(M_CLOTH, green);
    b.add(sculpt([&](vec3 p) {
        const vec3 q = p - vec3(0, c, 0);
        return std::max({t(q) + 0.006f, -0.20f - q.y, q.y + 0.075f, -q.z});
    }, {-0.12f, c - 0.22f, -0.01f}, {0.12f, c - 0.05f, 0.14f}, 0.0040f).paint(M_SKIN, f.skin));
    // Apron over it.
    Mesh apron = sculpt([&](vec3 p) {
        const float x = std::abs(p.x), y = p.y - c;
        const float bib = std::max({x - 0.100f - 0.10f * ss(-0.24f, -0.44f, y), y + 0.225f, -0.455f - y}), skirt = std::max({x - 0.175f, y + 0.445f, -0.93f - y});
        return std::max({dress(p) - 0.0105f, std::min(bib, skirt), -p.z + 0.01f});
    }, {-0.24f, 0.46f, 0.0f}, {0.24f, 1.25f, 0.26f}, 0.0050f).paint(M_CLOTH, white);
    b.add(apron);
    for (float s : {-1.0f, 1.0f}) {
        std::vector<vec3> strap;  // over the shoulder and down behind
        for (int k = 0; k <= 20; ++k) {
            const float a = -0.15f + k * 0.17f;
            strap.push_back(onto(dress, {s * (0.094f - 0.014f * std::sin(k * PI / 20)), c - 0.200f + 0.16f * std::sin(a), -0.03f + 0.15f * std::cos(a)}, 0.0015f));
        }
        const Mesh band = tube(strap, {0.0085f}, 8);
        b.add(Mesh(band).paint(M_CLOTH, white));
        b.add(limb(0.62f, 0.052f, 0.032f, 0.010f, M_SKIN, f.skin * vec3(0.72f, 0.60f, 0.50f), 0, 5), place({s * 0.075f, 0.64f, -0.03f}));  // in stockings
        b.add(box({0.082f, 0.060f, 0.215f}, 0.026f).paint(M_LEATHER, vec3(2.6f, 3.4f, 4.4f)), place({s * 0.078f, 0.032f, 0.015f}));
    }
    b.add(collar({0.056f, 0.016f, 0.044f, 0.020f, 0.16f}, place({0, c - 0.080f, -0.036f}, 0, vec3(1), 0.26f), dress, 0.004f, M_CLOTH, white));
    for (int k = 0; k < 3; ++k) {
        const float y = c - 0.135f - 0.030f * k;
        button(b, {0.0f, y, frontOf(dress, 0, y) + 0.0015f}, 0.0065f, vec3(0.85f, 0.83f, 0.76f));
    }
    // The tag.
    const float tx = 0.074f, ty = c - 0.246f;
    b.add(box({0.052f, 0.020f, 0.0024f}, 0.0011f).paint(M_ENAMEL, vec3(0.88f, 0.86f, 0.80f)), place({tx, ty, frontOf(dress, tx, ty) + 0.0095f}, 0.18f, vec3(1), -0.10f));
    return d;
}

DotArm dotArm() {
    DotArm a;
    const vec3 skin(0.60f, 0.41f, 0.325f), nails(0.38f, 0.045f, 0.045f);
    a.upper = limb(kDotUpper, 0.050f, 0.0375f, 0.004f, M_SKIN, skin, 0, 1);
    Mesh sleeve = lathe({{0.0f, 0.060f}, {0.030f, 0.055f}, {0.052f, 0.030f}, {0.059f, 0.0f}, {0.062f, -0.060f}, {0.063f, -0.100f}, {0.058f, -0.102f}, {0.050f, -0.090f}}, 26);
    for (Vertex& v : sleeve.v) v.p += v.n * 0.0035f * noise3(vec3(v.p.x * 40, v.p.y * 22, v.p.z * 40));
    a.upper.add(sleeve.smooth().paint(M_CLOTH, vec3(0.17f, 0.36f, 0.29f)));
    a.upper.add(lathe({{0.0635f, -0.080f}, {0.0655f, -0.082f}, {0.0660f, -0.104f}, {0.0600f, -0.106f}}, 26).paint(M_CLOTH, vec3(0.86f, 0.85f, 0.80f)));
    a.lower = limb(kDotLower, 0.0375f, 0.0245f, 0.004f, M_SKIN, skin, 0, 2);
    a.hold = hand({{1.05f, 1.20f, 0.60f}, 0.02f, 0.85f}, 0.93f, skin, nails, 0.4f);
    a.rest = hand({{0.16f, 0.30f, 0.22f}, 0.07f, 0.30f}, 0.93f, skin, nails, 0.4f);
    return a;
}

// ---------------------------------------------------------------- Earl

namespace {
const vec3 kEarlSkin(0.52f, 0.335f, 0.255f), kEarlNails(0.50f, 0.36f, 0.29f);
}

Person earl() {
    Person e;
    Features f;
    f.wide = 1.03f, f.jaw = 1.04f, f.chin = 1.05f, f.fat = 0.45f, f.brow = 1.25f, f.nose = 1.06f, f.noseWide = 1.14f;
    f.lips = 0.85f, f.mouth = 1.03f, f.smile = 0.35f, f.eyes = 0.94f, f.droop = 0.35f, f.age = 0.35f, f.neck = 1.08f;
    f.beard = 0.65f, f.blush = 0.5f, f.lash = 0.45f, f.bushy = 1.25f;
    f.iris = {0.17f, 0.12f, 0.06f}, f.skin = kEarlSkin, f.lip = {0.38f, 0.19f, 0.16f};
    e.head = head(f);
    e.headAt = {0, 1.225f, 0.105f};
    e.stoop = 0.05f;
    e.head.skin.add(cut(f, {{0, 0.186f}, {0.45f, 0.192f}, {0.80f, 0.170f}, {1.05f, 0.132f}, {1.22f, 0.092f}, {1.36f, 0.100f}, {1.50f, 0.146f}, {1.85f, 0.138f}, {2.05f, 0.085f}, {3.2f, 0.066f}}, 0.0135f, 0.0062f, vec3(0.060f, 0.038f, 0.025f), vec3(0.20f, 0.18f, 0.16f), 0));

    // A canvas jacket over a wool shirt. He sits forward, on his elbows.
    const float c = e.headAt.y + 0.030f;
    Trunk t;
    t.shoulder = 0.192f, t.chest = 0.128f, t.belly = 0.150f, t.waist = 0.165f, t.hip = 0.178f, t.neck = 0.066f;
    const float lean = 0.20f;
    const auto local = [&](vec3 p) {
        const vec3 q = p - vec3(0, c, 0.105f);
        return vec3(q.x, q.y * std::cos(lean) + (q.z + 0.03f) * std::sin(lean), (q.z + 0.03f) * std::cos(lean) - q.y * std::sin(lean) - 0.03f);
    };
    const auto shirt = [&](vec3 p) {
        const vec3 q = local(p);
        return smax(t(q) + 0.0035f * folds(q, 7), q.y + 0.058f + 0.30f * std::abs(q.z + 0.045f), 0.008f);
    };
    const auto jacket = [&](vec3 p) {
        const vec3 q = local(p);
        const float gap = 0.030f + 0.10f * ss(-0.12f, -0.62f, q.y) + 0.05f * ss(-0.18f, -0.05f, q.y);
        float s = t(q) - 0.013f + 0.0075f * folds(q, 19) + 0.003f * bell((std::abs(q.x) - gap - 0.02f) / 0.006f);
        s = std::max(s, -(t(q) - 0.002f));
        s = std::max({s, q.y + 0.085f, -0.66f - q.y});
        if (q.z > -0.02f) s = smax(s, gap - std::abs(q.x + 0.012f), 0.006f);
        return s;
    };
    const vec3 canvas(0.115f, 0.125f, 0.135f);
    Mesh& b = e.body;
    b = sculpt(shirt, {-0.30f, 0.52f, -0.30f}, {0.30f, 1.22f, 0.34f}, 0.0058f);
    for (Vertex& v : b.v) {  // red and black plaid
        const vec3 q = local(v.p);
        const auto band = [](float x) { return ss(0.10f, 0.02f, std::abs(x - std::floor(x) - 0.5f) - 0.20f); };
        const float w = band(q.x / 0.052f), h = band(q.y / 0.052f);
        v.material = M_CLOTH;
        v.tint = vec4(mixed(vec3(0.30f, 0.030f, 0.024f), vec3(0.014f, 0.012f, 0.012f), 0.5f * w + 0.5f * h), 0);
    }
    b.add(sculpt(jacket, {-0.32f, 0.54f, -0.34f}, {0.32f, 1.20f, 0.36f}, 0.0060f).paint(M_CLOTH, canvas));
    const auto there = [&](vec3 q) {  // from the body's own frame to the room's
        const float z = q.z + 0.03f;
        return vec3(q.x, q.y * std::cos(lean) - z * std::sin(lean), q.y * std::sin(lean) + z * std::cos(lean) - 0.03f) + vec3(0, c, 0.105f);
    };
    const mat4 nape = place(there({0, -0.082f, -0.036f}), 0, vec3(1), 0.30f);
    b.add(collar({0.067f, 0.020f, 0.040f, 0.030f, 0.34f}, nape, shirt, 0.005f, M_CLOTH, vec3(0.22f, 0.024f, 0.020f)));
    b.add(collar({0.080f, 0.014f, 0.066f, 0.030f, 0.62f}, nape, [&](vec3 p) { return std::min(shirt(p), t(local(p)) - 0.013f); }, 0.008f, M_CLOTH, canvas * 0.70f));
    for (int k = 0; k < 4; ++k) {
        const vec3 at = there({0, -0.15f - 0.085f * k, 0});
        button(b, {0.0f, at.y, frontOf(shirt, 0, at.y) + 0.001f}, 0.0060f, vec3(0.10f, 0.08f, 0.06f), glm::normalize(vec3(0, 0.1f, 1)));
    }
    // Legs: over the edge of the stool, boots on the rail.
    for (float s : {-1.0f, 1.0f}) {
        const vec3 hip(s * 0.085f, 0.665f, -0.055f), knee(s * 0.150f, 0.620f, 0.325f), foot(s * 0.120f, 0.250f, 0.235f);
        b.add(sculpt([&](vec3 p) {
            const vec3 q = p;
            float d = sdCapsule(q, hip, knee, 0.088f, 0.066f);
            d = smin(d, sdCapsule(q, knee, foot, 0.064f, 0.054f), 0.03f);
            return d + 0.0075f * folds(q * 1.6f, 31 + s);
        }, glm::min(hip, foot) - vec3(0.12f, 0.12f, 0.12f), glm::max(hip, knee) + vec3(0.12f, 0.12f, 0.12f), 0.0070f).paint(M_CLOTH, vec3(0.045f, 0.060f, 0.095f)));
        b.add(sculpt([&](vec3 p) {
            const vec3 q = p - foot;
            float d = sdCapsule(q, {0, 0.03f, 0}, {0, -0.05f, 0.0f}, 0.046f, 0.046f);
            d = smin(d, sdEllipsoid(q - vec3(0, -0.065f, 0.060f), {0.047f, 0.040f, 0.125f}), 0.03f);
            return smax(d, -0.092f - q.y, 0.006f);
        }, foot + vec3(-0.08f, -0.13f, -0.09f), foot + vec3(0.08f, 0.10f, 0.22f), 0.0050f).paint(M_LEATHER, vec3(0.75f, 0.70f, 0.66f)));
    }
    // One arm on the counter (its top is at 0.965), the hand lying flat, with the ring on it.
    const Mesh upper = limb(kEarlUpper, 0.068f, 0.058f, 0.004f, M_CLOTH, canvas, 0.012f, 3), lower = limb(kEarlLower - 0.030f, 0.060f, 0.046f, 0.002f, M_CLOTH, canvas, 0.012f, 4);
    const Grip lying{{0.14f, 0.24f, 0.18f}, 0.05f, 0.25f};
    const vec3 left(0.085f, 1.000f, 0.445f);
    const mat4 flat = handAt(left, {-0.72f, -0.10f, 0.62f}, {0, -1, 0.05f}) * glm::scale(mat4(1), vec3(-1, 1, 1));
    arm(b, there({0.182f, -0.150f, -0.035f}), left, {0.8f, -0.6f, -0.2f}, kEarlUpper, kEarlLower, upper, lower, hand(lying, 1.04f, kEarlSkin, kEarlNails, 0.45f), flat);
    const float bent = lying.curl[0] * 1.2f, out = lying.spread * 0.6f;  // the ring finger's first bone, as hand() lays it
    const vec3 bone(std::sin(out), -std::cos(bent) * std::cos(out), std::sin(bent));
    e.ring = vec3(flat * vec4((vec3(0.0100f, -0.088f, -0.001f) + bone * 0.017f) * 1.04f, 1));
    e.ringAxis = glm::normalize(vec3(flat * vec4(bone, 0)));
    const vec3 u = glm::normalize(glm::cross(e.ringAxis, vec3(0, 1, 0))), w = glm::cross(e.ringAxis, u);
    b.add(sheet(28, 10, [&](float s, float r) {
        const float a = s * 2 * PI, c1 = r * 2 * PI;
        const vec3 round = u * std::cos(a) + w * std::sin(a);
        return e.ring + round * (0.0098f + 0.0011f * std::cos(c1)) + e.ringAxis * (0.0024f * std::sin(c1));
    }).smooth().paint(M_LEAD, vec3(2.0f, 1.35f, 0.42f)));
    e.shoulder = there({-0.182f, -0.150f, -0.035f});
    return e;
}

EarlArm earlArm() {
    const vec3 canvas(0.115f, 0.125f, 0.135f);
    return {limb(kEarlUpper, 0.068f, 0.058f, 0.004f, M_CLOTH, canvas, 0.012f, 5), limb(kEarlLower - 0.030f, 0.060f, 0.046f, 0.002f, M_CLOTH, canvas, 0.012f, 6),
            hand({{0.62f, 0.72f, 0.45f}, 0.02f, 0.62f}, 1.04f, kEarlSkin, kEarlNails, 0.45f)};
}

// ---------------------------------------------------------------- Harry

Person harry() {
    Person h;
    Features f;
    f.wide = 0.98f, f.jaw = 0.95f, f.chin = 1.02f, f.brow = 1.1f, f.cheek = 1.05f, f.nose = 1.22f, f.noseWide = 1.14f;
    f.lips = 0.62f, f.mouth = 1.02f, f.smile = 0.90f, f.eyes = 0.95f, f.droop = 0.55f, f.age = 1, f.neck = 0.86f;
    f.blush = 0.35f, f.lash = 0.3f, f.bushy = 1.8f;
    f.iris = {0.22f, 0.28f, 0.32f}, f.skin = {0.58f, 0.40f, 0.325f}, f.browHair = {0.44f, 0.42f, 0.39f}, f.lip = {0.40f, 0.22f, 0.19f};
    h.head = head(f);
    h.headAt = {0, 1.070f, 0.075f};
    h.stoop = 0.10f;
    const vec3 snow(0.62f, 0.60f, 0.56f);
    h.head.skin.add(cut(f, {{0, 0.30f}, {1.00f, 0.30f}, {1.12f, 0.100f}, {1.30f, 0.102f}, {1.46f, 0.142f}, {1.85f, 0.136f}, {2.05f, 0.085f}, {3.2f, 0.062f}}, 0.007f, 0.0085f, snow, snow, 0.172f));
    Rng rng(9);
    for (int k = 0; k < 90; ++k) {  // what is left on top
        const float z = rng.range(-0.075f, 0.030f), from = rng.range(0.6f, 1.3f), to = -rng.range(0.2f, 1.0f);
        std::vector<vec3> way;
        for (int j = 0; j <= 7; ++j) {
            const float a = glm::mix(from, to, j / 7.0f);
            vec3 p(0.080f * std::sin(a), 0.143f + 0.095f * std::cos(a), z + 0.010f * std::sin(a * 2 + k));
            for (int i = 0; i < 6; ++i) p -= glm::normalize(p - vec3(0, 0.143f, p.z * 0.6f)) * (skull(f, p) - 0.0012f - 0.0016f * rng.f());
            way.push_back(p);
        }
        h.head.skin.add(tube(way, {0.0004f}, 3, false).paint(M_HAIR, snow));
    }
    // Steel spectacles.
    const vec3 steel(1.2f, 1.15f, 1.0f);
    for (float s : {-1.0f, 1.0f}) {
        const vec3 mid(s * 0.0330f, 0.1130f, 0.0945f);
        std::vector<vec3> ring;
        for (int k = 0; k <= 30; ++k) ring.push_back(mid + vec3(0.0215f * std::cos(k * PI / 15), 0.0190f * std::sin(k * PI / 15), -0.0045f * s * std::cos(k * PI / 15)));
        h.head.skin.add(tube(ring, {0.0009f}, 6, false).paint(M_LEAD, steel));
        rod(h.head.skin, {mid + vec3(s * 0.0215f, 0.004f, -0.0045f), {s * 0.070f, 0.1200f, 0.075f}, {s * 0.0775f, 0.1215f, 0.030f}, {s * 0.0795f, 0.1230f, -0.002f}, {s * 0.0775f, 0.112f, -0.020f}}, 0.0010f, M_LEAD, steel, 0, 6);
        rod(h.head.skin, {{0, 0.1165f, 0.1010f}, {s * 0.006f, 0.1175f, 0.1005f}, {s * 0.0122f, 0.1150f, 0.0990f}}, 0.0010f, M_LEAD, steel, 0, 6);
    }

    // A cardigan somebody knitted, a shirt that is too big for him now, a tie.
    const float c = h.headAt.y + 0.036f;
    Trunk t;
    t.shoulder = 0.158f, t.chest = 0.108f, t.belly = 0.118f, t.waist = 0.135f, t.hip = 0.155f, t.neck = 0.060f, t.hunch = 0.10f;
    const float lean = 0.13f;
    const auto local = [&](vec3 p) {
        const vec3 q = p - vec3(0, c, 0.075f);
        return vec3(q.x, q.y * std::cos(lean) + (q.z + 0.03f) * std::sin(lean), (q.z + 0.03f) * std::cos(lean) - q.y * std::sin(lean) - 0.03f);
    };
    const auto shirt = [&](vec3 p) {
        const vec3 q = local(p);
        return smax(t(q) + 0.0035f * folds(q, 57), q.y + 0.052f + 0.12f * std::abs(q.z + 0.045f), 0.008f);
    };
    const auto rib = [](vec3 q) { return 0.5f + 0.5f * std::sin(std::atan2(q.x, q.z + 0.05f) * 150 * (0.12f / 0.12f)); };
    const auto cardigan = [&](vec3 p) {
        const vec3 q = local(p);
        const float gap = 0.008f + 0.088f * ss(-0.38f, -0.06f, q.y);
        float s = t(q) - 0.0125f + 0.0070f * folds(q, 73);
        s -= 0.0040f * bell((std::abs(q.x) - gap - 0.013f) / 0.010f) * ss(0, 0.02f, q.z);
        s = std::max(s, -(t(q) - 0.002f));
        s = std::max({s, q.y + 0.080f, -0.66f - q.y});
        if (q.z > -0.02f) s = smax(s, gap - std::abs(q.x), 0.006f);
        return s;
    };
    const vec3 wool(0.170f, 0.085f, 0.060f);
    Mesh& b = h.body;
    b = sculpt(shirt, {-0.26f, 0.40f, -0.28f}, {0.26f, 1.08f, 0.30f}, 0.0058f).paint(M_CLOTH, vec3(0.70f, 0.69f, 0.64f));
    Mesh knit = sculpt(cardigan, {-0.28f, 0.42f, -0.30f}, {0.28f, 1.06f, 0.32f}, 0.0058f).paint(M_CLOTH, wool);
    for (Vertex& v : knit.v) v.tint = vec4(wool * (0.72f + 0.40f * rib(local(v.p))), 0);
    b.add(knit);
    const auto there = [&](vec3 q) {
        const float z = q.z + 0.03f;
        return vec3(q.x, q.y * std::cos(lean) - z * std::sin(lean), q.y * std::sin(lean) + z * std::cos(lean) - 0.03f) + vec3(0, c, 0.075f);
    };
    b.add(collar({0.060f, 0.022f, 0.034f, 0.026f, 0.13f}, place(there({0, -0.066f, -0.034f}), 0, vec3(1), 0.20f), shirt, 0.005f, M_CLOTH, vec3(0.74f, 0.73f, 0.68f)));
    const vec3 knot = there({0, -0.094f, 0.036f});
    b.add(sculpt([](vec3 p) { return sdRoundBox({p.x * (1 + 9 * (p.y - 0.012f)), p.y, p.z}, {0.0145f, 0.0160f, 0.0085f}, 0.007f); }, vec3(-0.03f), vec3(0.03f), 0.0022f).paint(M_CLOTH, vec3(0.060f, 0.075f, 0.130f)), place(knot, 0, vec3(1), 0.35f));
    b.add(sheet(16, 6, [&](float u, float v) {
        const float y = knot.y - 0.010f - 0.20f * u, x = (v - 0.5f) * (0.024f + 0.034f * u);
        return vec3(x, y, frontOf(shirt, x * 0.5f, y) + 0.006f - 0.004f * std::abs(v - 0.5f) * 2);
    }).paint(M_CLOTH, vec3(0.060f, 0.075f, 0.130f)));
    for (int k = 0; k < 3; ++k) {
        const vec3 at = there({0, -0.41f - 0.07f * k, 0});
        button(b, {0.0f, at.y, frontOf(cardigan, 0.012f, at.y) + 0.002f}, 0.0085f, vec3(0.12f, 0.07f, 0.04f));
    }
    for (float s : {-1.0f, 1.0f}) {  // his legs, under the table
        const vec3 hip(s * 0.075f, 0.505f, -0.03f), knee(s * 0.095f, 0.520f, 0.38f), foot(s * 0.095f, 0.10f, 0.40f);
        b.add(sculpt([&](vec3 p) { return smin(sdCapsule(p, hip, knee, 0.074f, 0.054f), sdCapsule(p, knee, foot, 0.054f, 0.044f), 0.03f) + 0.007f * folds(p * 1.6f, 90 + s); },
                     glm::min(hip, foot) - vec3(0.10f), glm::max(knee, foot) + vec3(0.10f), 0.0080f).paint(M_CLOTH, vec3(0.095f, 0.088f, 0.078f)));
        b.add(box({0.092f, 0.075f, 0.27f}, 0.035f).paint(M_LEATHER, vec3(0.25f, 0.22f, 0.20f), 0.4f), place({s * 0.095f, 0.040f, 0.44f}));
    }
    // Both hands round a mug that has been empty a while. The table's top is at 0.745.
    const Mesh upper = limb(0.275f, 0.058f, 0.049f, 0.002f, M_CLOTH, wool, 0.011f, 13), lower = limb(0.225f, 0.050f, 0.040f, 0.002f, M_CLOTH, wool, 0.011f, 14);
    const Mesh curled = hand({{0.55f, 0.62f, 0.45f}, 0.03f, 0.45f}, 0.98f, f.skin, vec3(0.55f, 0.42f, 0.34f), 1);
    const vec3 mug(0, 0.795f, 0.420f);
    for (float s : {-1.0f, 1.0f}) {
        const vec3 wrist = mug + vec3(s * 0.098f, -0.004f, -0.080f);
        const mat4 grip = handAt(wrist, {-s * 0.10f, 0.02f, 1.0f}, {-s, -0.12f, 0.1f});
        arm(b, there({s * 0.148f, -0.150f, -0.035f}), wrist, {s * 0.9f, -0.5f, -0.3f}, 0.275f, 0.250f, upper, lower, curled, s < 0 ? grip : grip * glm::scale(mat4(1), vec3(-1, 1, 1)));
    }
    return h;
}

// ---------------------------------------------------------------- the picture on the wall

Team bowlingTeam() {
    Team team;
    // Carl, Earl, Frank, Lou, Sonny.
    Features f[5];
    f[0].wide = 1.02f, f[0].jaw = 1.10f, f[0].fat = 0.75f, f[0].brow = 1.2f, f[0].nose = 1.12f, f[0].noseWide = 1.20f, f[0].smile = 0.85f, f[0].lips = 0.75f, f[0].age = 0.60f, f[0].droop = 0.3f, f[0].neck = 1.12f;
    f[1].wide = 1.03f, f[1].jaw = 1.04f, f[1].chin = 1.05f, f[1].fat = 0.40f, f[1].brow = 1.25f, f[1].nose = 1.06f, f[1].noseWide = 1.14f, f[1].lips = 0.85f, f[1].smile = 0.95f, f[1].droop = 0.25f, f[1].age = 0.28f, f[1].bushy = 1.25f, f[1].beard = 0.4f;
    f[2].wide = 0.94f, f[2].jaw = 0.90f, f[2].chin = 1.06f, f[2].cheek = 1.12f, f[2].nose = 1.20f, f[2].noseWide = 0.90f, f[2].smile = 0.70f, f[2].lips = 0.62f, f[2].age = 0.50f, f[2].neck = 1.02f;
    f[3].wide = 1.07f, f[3].jaw = 1.15f, f[3].chin = 1.0f, f[3].fat = 0.55f, f[3].brow = 1.35f, f[3].nose = 1.16f, f[3].noseWide = 1.24f, f[3].smile = 0.90f, f[3].age = 0.32f, f[3].bushy = 1.7f, f[3].beard = 0.75f, f[3].neck = 1.18f;
    f[4].wide = 0.95f, f[4].jaw = 0.92f, f[4].chin = 0.94f, f[4].nose = 0.94f, f[4].smile = 1.0f, f[4].eyes = 1.06f, f[4].age = 0.0f, f[4].neck = 1.0f, f[4].lips = 1.05f, f[4].bushy = 0.9f;
    for (Features& one : f) one.iris = vec3(0.055f, 0.032f, 0.018f);
    const vec3 hairs[5] = {{0.16f, 0.14f, 0.12f}, {0.060f, 0.038f, 0.025f}, {0.20f, 0.15f, 0.10f}, {0.020f, 0.016f, 0.014f}, {0.42f, 0.30f, 0.16f}};
    const float chin[5] = {1.525f, 1.500f, 1.545f, 1.455f, 1.535f}, across[5] = {-0.735f, -0.365f, -0.005f, 0.355f, 0.715f}, depth[5] = {0.0f, 0.05f, -0.03f, 0.06f, 0.0f}, wide[5] = {0.186f, 0.180f, 0.162f, 0.190f, 0.160f};
    const vec3 turn[5] = {{0.16f, 0.02f, -0.05f}, {0.08f, 0.04f, 0.06f}, {-0.05f, -0.02f, 0.02f}, {0.02f, 0.05f, -0.07f}, {-0.22f, 0.07f, 0.08f}};
    const float jaw[5] = {0, 0, 0, 0, 0.30f};
    std::future<Mesh> shirts[5];
    std::future<Head> heads[5];
    for (int k = 0; k < 5; ++k) {
        heads[k] = std::async(std::launch::async, [&, k] {
            Head h = head(f[k], 0.0025f);
            const float line = k == 2 ? 0.208f : k == 4 ? 0.178f : 0.190f;
            h.skin.add(cut(f[k], {{0, line}, {0.45f, line + 0.005f}, {0.80f, 0.170f}, {1.05f, 0.132f}, {1.22f, 0.092f}, {1.36f, 0.100f}, {1.50f, 0.146f}, {1.85f, 0.138f}, {2.05f, 0.085f}, {3.2f, 0.066f}}, k == 4 ? 0.022f : 0.013f, 0.0065f, hairs[k], hairs[k] * (k == 0 ? 2.4f : 1.3f), 0, 0.0042f));
            return h;
        });
        shirts[k] = std::async(std::launch::async, [&, k] {
            const float c = chin[k] + 0.030f;
            Trunk t;
            t.shoulder = wide[k], t.chest = 0.118f, t.belly = k == 0 || k == 3 ? 0.155f : 0.118f, t.waist = 0.155f, t.neck = 0.062f;
            const auto body = [&](vec3 q) {
                float d = t(q);
                for (float s : {-1.0f, 1.0f}) {  // one arm behind the next man; the last ones hang
                    const bool last = (s < 0 && k == 0) || (s > 0 && k == 4);
                    const vec3 from(s * (wide[k] - 0.018f), -0.142f, -0.040f), to = last ? vec3(s * (wide[k] + 0.045f), -0.42f, -0.01f) : vec3(s * (wide[k] + 0.10f), -0.120f, -0.21f);
                    d = smin(d, sdCapsule(q, from, to, 0.056f, 0.060f), 0.035f);
                }
                d = smin(d, lump(q, {0, -0.84f, -0.030f}, {0.172f, 0.36f, 0.128f}), 0.05f);
                return d - 0.007f + 0.0085f * folds(q, 60.0f + 9 * static_cast<float>(k));
            };
            const auto shirt = [&](vec3 p) {
                const vec3 q = p - vec3(0, c, 0);
                const float open = std::min(0.62f * (q.y + 0.172f - 1.5f * std::abs(q.x)), 0.7f * (q.z - 0.010f));  // two buttons undone
                return std::max(smax(body(q), q.y + 0.072f + 0.34f * std::abs(q.z + 0.045f), 0.008f), open);
            };
            Mesh m = sculpt(shirt, {-0.36f, c - 0.98f, -0.34f}, {0.36f, c, 0.24f}, 0.0080f);
            for (Vertex& v : m.v) {
                const float x = std::abs(v.p.x), y = v.p.y - c;
                v.material = M_CLOTH;
                v.tint = vec4(mixed(mixed(vec3(0.60f), vec3(0.11f), ss(0.062f, 0.070f, x)), vec3(0.045f), ss(-0.640f, -0.650f, y)), 0);
            }
            m.add(sculpt([&](vec3 p) { const vec3 q = p - vec3(0, c, 0); return std::max({t(q) + 0.001f, -0.24f - q.y, q.y + 0.070f + 0.10f * std::abs(q.z)}); }, {-0.14f, c - 0.25f, -0.12f}, {0.14f, c, 0.16f}, 0.0060f).paint(M_CLOTH, vec3(0.92f)));
            m.add(collar({0.070f, 0.012f, 0.050f, 0.034f, 0.52f}, place({0, c - 0.078f, -0.034f}, 0, vec3(1), 0.24f), shirt, 0.006f, M_CLOTH, vec3(0.70f)));
            for (int j = 0; j < 4; ++j) {
                const float y = c - 0.205f - 0.075f * static_cast<float>(j);
                button(m, {0.012f, y, frontOf(shirt, 0.012f, y) + 0.001f}, 0.0065f, vec3(0.9f));
            }
            for (float s : {-1.0f, 1.0f})
                if ((s < 0 && k == 0) || (s > 0 && k == 4)) m.add(limb(0.27f, 0.044f, 0.032f, 0.006f, M_SKIN, f[k].skin, 0, 3), place({s * (wide[k] + 0.050f), c - 0.40f, -0.005f})),
                    m.add(hand({}, 1.03f, f[k].skin, f[k].skin * 1.1f, 0.3f, 0.0032f), handAt({s * (wide[k] + 0.050f), c - 0.665f, -0.005f}, {0, -1, 0.1f}, {-s, 0, 0}) * glm::scale(mat4(1), vec3(-s, 1, 1)));
                else {  // somebody's hand, over this shoulder
                    const int owner = k - static_cast<int>(s);
                    if (owner < 0 || owner > 4) continue;
                    const mat4 lying = handAt({s * (wide[k] - 0.036f), c - 0.062f, -0.060f}, {s * 0.42f, -0.30f, 0.80f}, {s * -0.25f, -0.88f, -0.25f});
                    const vec3 wrist(s * (wide[k] - 0.036f), c - 0.062f, -0.060f);
                    m.add(tube({wrist + vec3(s * 0.010f, -0.006f, 0.008f), wrist + vec3(s * 0.045f, -0.012f, -0.060f), wrist + vec3(s * 0.16f, -0.050f, -0.140f)}, {0.027f, 0.032f, 0.044f}, 12, false).paint(M_SKIN, f[owner].skin));
                    m.add(hand({{0.42f, 0.50f, 0.30f}, 0.05f, 0.15f}, 1.02f, f[owner].skin, f[owner].skin * 1.15f, f[owner].age * 0.6f, 0.0032f), s < 0 ? lying : lying * glm::scale(mat4(1), vec3(-1, 1, 1)));
                }
            Mesh out;
            out.add(m, place({across[k], 0, depth[k]}));
            return out;
        });
    }
    for (int k = 0; k < 5; ++k) {
        Team::Man& man = team.men[k];
        man.head = heads[k].get();
        man.at = {across[k], chin[k], depth[k] + 0.012f};
        man.turn = turn[k];
        man.jaw = jaw[k];
        team.rest.add(shirts[k].get());
    }
    for (int k = 0; k < 14; ++k) block(team.rest, {-1.6f, 0.4f + 0.135f * k, -0.42f}, {1.6f, 0.4f + 0.135f * k + 0.131f, -0.39f}, M_VARNISH, vec3(1.7f, 1.6f, 1.5f) * (0.92f + 0.08f * noise3(vec3(k * 1.7f, 2, 5))), 0, 0.004f);
    return team;
}
