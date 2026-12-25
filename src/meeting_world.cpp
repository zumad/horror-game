#include "meeting_world.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>

#include <glm/gtc/matrix_transform.hpp>

#include "barriers.h"
#include "furniture.h"
#include "household.h"
#include "ruins.h"
#include "util.h"
#include "valley.h"

using glm::mat4;
using glm::vec2;
using glm::vec3;
using glm::vec4;
using P = MeetingPlace;

namespace {
constexpr float PI = 3.14159265f, kRise = -P::kDeep / P::kSteps, kTread = (P::kStair - P::kPool1) / (P::kSteps - 1);
constexpr float kTower = 1.30f, kTowerBack = 3.40f, kBelfry = 9.05f, kCap = 11.30f, kSpire = 13.9f, kRim = 0.26f;
const vec3 kIron(0.62f, 0.56f, 0.52f), kPine(0.92f, 0.62f, 0.36f), kPaint(1.32f, 1.29f, 1.20f), kHemp(1.05f, 0.90f, 0.62f);
const vec2 kHale(3.0f, -42.0f);  // the front of it
constexpr float kWindows[] = {-4.60f, -1.10f, 2.40f}, kTies[] = {-3.80f, -1.40f, 1.00f};

float bell(float x) { return std::exp(-x * x); }
// The road comes up to the church, goes round it on the right, and on up.
float roadX(float z) { return 1.6f + 5.4f * ss(11.5f, 3.5f, z) - 4.0f * ss(-11, -31, z); }

float lie(vec2 p) {
    const float path = 1 - ss(12, 26, std::abs(p.x));
    const float hill = -0.34f - 0.088f * (p.y - 6.5f);
    float h = glm::mix(broadGround({p.x * 0.8f, p.y - 140}) - broadGround({0, -140}) - 0.34f - 0.050f * p.y * (1 - ss(18, 50, std::abs(p.x))), hill, path);
    const float off = std::max(std::abs(p.x) - P::kX, std::max(P::kBack - p.y, p.y - P::kPorch + 0.4f));
    h = glm::mix(-0.30f, h, ss(0.5f, 3.4f, off));
    const float yard = std::max(std::abs(p.x - kHale.x) - 3.6f, std::max(p.y - kHale.y - 0.6f, kHale.y - 5.6f - p.y));
    return glm::mix(-0.42f - 0.088f * (kHale.y - 6.5f), h, ss(0.0f, 3.0f, yard));
}
bool pool(vec2 p, float r = 0) { return p.x > P::kPool0 - r && p.x < P::kStair + r && p.y > P::kPoolBack - r && p.y < P::kPoolFront + r; }

// Half an ellipse, lying down: the shape of what was moved.
float grave(vec2 p) {
    float d = 0;
    for (int r = 0; r < 2; ++r)
        for (int k = 0; k < 5; ++k) {
            const vec2 q = p - vec2(-6.15f - 1.25f * r, -5.2f + 2.35f * k + 0.4f * r);
            d = std::max(d, ss(0.12f, -0.10f, std::max(std::abs(q.x) - 0.36f, std::abs(q.y) - 0.88f)));
        }
    return d;
}
}  // namespace

void MeetingPlace::look(const char* id, vec3 at, float size, float reach, bool in) { things.push_back({id, at, size, reach, {}, false, in}); }
void MeetingPlace::lean(const char* id, vec3 at, float size, float reach, vec3 eye, bool in) { things.push_back({id, at, size, reach, eye, true, in}); }

void MeetingPlace::build() {
    houseAt = {0, 2.9f, (kBack + kFront) / 2};
    houseHalf = {kX, 5.4f, (kFront - kBack) / 2};
    start = {1.4f, 0.05f, 20.6f};
    if (high_) {
        air = Air::Water;
        lamp = {0, 1e4f, 0};
        const vec3 middle(0, 0, -7);
        key = vec4(glm::normalize(vec3(-0.80f, 0.56f, 0.30f)), 0);
        keyView = glm::ortho(-27.0f, 27.0f, -20.0f, 20.0f, 1.0f, 120.0f) * glm::lookAt(middle + vec3(key) * 60.0f, middle, vec3(0, 1, 0));
    } else {
        houseOpen = 1;
        fogLevel = -1.2f;
        fogThick = 1.0f;
        const vec3 middle(0, 0, -4);
        key = vec4(glm::normalize(vec3(0.76f, 0.60f, 0.30f)), 0);
        keyView = glm::ortho(-36.0f, 36.0f, -26.0f, 26.0f, 1.0f, 200.0f) * glm::lookAt(middle + vec3(key) * 100.0f, middle, vec3(0, 1, 0));
        lamp = {-9, 36, 190};
    }
    movers = true;
    props.resize(Dust2 + 1);
    buildGround();
    buildHouse();
    buildTower();
    buildPorch();
    buildPool();
    buildPews();
    buildPulpit();
    buildRest();
    buildYard();
    buildHill();
    buildLoose();
    if (!high_) return;  // no roof, no lamps: the night lights what is left

    light.name = "meetinghouse";
    light.finest = 0.3931f;
    light.closer = 0.45f;
    light.lo = {-kX - 0.0637f, -0.0637f, kBack - 0.0637f};
    light.hi = {kX + 0.0637f, kHigh + kPeak + 0.0637f, kFront + 0.0637f};
    light.cell = 0.30f;
    for (float s : {-1.0f, 1.0f})
        for (float z : {-2.85f, 0.65f}) light.bulbs.push_back({{s * (kX - 0.21f), 2.14f, z}, 0.05f, vec3(1.0f, 0.46f, 0.15f) * 0.42f});
    light.sky = vec3(0.055f, 0.200f, 0.145f);  // the lake, through six tall windows
    grime = 0.75f;
    light.lay(*this, [](Vertex& v) {  // thirty years of lamp smoke, and then the lake
        const int m = static_cast<int>(v.material);
        const float a = noise3(v.p * 0.9f + 17.0f), b = noise3(v.p * 3.1f + 8.0f), c = noise3(v.p * 9.0f + 6.0f);
        const bool wall = std::abs(v.p.x) > kX - 0.06f || v.p.z < kBack + 0.06f || v.p.z > kFront - 0.06f;
        if (m == M_PAPER && wall) {
            const float run = noise3(vec3(v.p.x * 7, 0.4f * v.p.y, v.p.z * 7)), corner = std::min(kX - std::abs(v.p.x), std::min(v.p.z - kBack, kFront - v.p.z));
            float smoke = 0;
            for (float z : {-2.85f, 0.65f}) smoke = std::max(smoke, ss(1.3f, 0.2f, glm::length((v.p - vec3(v.p.x > 0 ? kX : -kX, 3.0f, z)) * vec3(1, 0.45f, 1)) + 0.25f * b));
            const float dark = 0.12f + 0.30f * a + 0.18f * b + 0.10f * c + 0.35f * ss(3.6f, 5.2f, v.p.y + 0.5f * run) + 0.50f * smoke;
            const float moss = ss(0.15f, 0.70f, 0.75f * ss(0.95f, 0.0f, v.p.y + 0.45f * run) + 0.45f * ss(0.5f, 0.0f, corner + 0.3f * b) + 0.35f * b + 0.20f * c);
            v.tint = vec4(vec3(v.tint) * glm::mix(vec3(0.90f), vec3(0.32f, 0.26f, 0.17f), glm::clamp(dark, 0.0f, 0.9f)) * glm::mix(vec3(1), vec3(0.20f, 0.25f, 0.13f), 0.85f * moss), -0.6f);
        } else if (v.p.y > 0.3f && v.n.y > 0.6f && m != M_GLOW && m != M_VOID) {  // it has settled on the pews too
            const float silt = ss(-0.25f, 0.45f, a + 0.6f * b + 0.3f * c);
            v.tint = vec4(glm::mix(vec3(v.tint), vec3(m == M_VARNISH ? 0.60f : 0.40f, m == M_VARNISH ? 0.66f : 0.40f, m == M_VARNISH ? 0.62f : 0.32f), 0.55f * silt), glm::mix(v.tint.a, -0.6f, silt));
        } else if (m == M_PAPER) {  // painted wood, where hands and backs have been
            v.tint = vec4(vec3(v.tint) * glm::mix(vec3(0.92f), vec3(0.45f, 0.38f, 0.27f), glm::clamp(0.15f + 0.45f * a + 0.35f * b + 0.2f * c, 0.0f, 0.8f)), -0.6f);
        }
    });
}

// ---------------------------------------------------------------- the ground

void MeetingPlace::buildGround() {
    const vec2 lo(-36, -68), size(72, 108);
    const auto open = [&](const Mesh& m, auto&& gone) {
        std::vector<uint32_t> kept;
        for (size_t k = 0; k < m.i.size(); k += 3)
            if (const vec3 c = (m.v[m.i[k]].p + m.v[m.i[k + 1]].p + m.v[m.i[k + 2]].p) / 3.0f; !gone(c)) kept.insert(kept.end(), {m.i[k], m.i[k + 1], m.i[k + 2]});
        return kept;
    };
    const auto house = [](vec3 c) { return std::abs(c.x) < kX && c.z > kBack && c.z < kFront; };
    if (high_) {
        terrain = sheet(270, 180, [&](float u, float v) {
            const vec2 p = lo + vec2(v, u) * size;
            const float road = 1 - ss(1.4f, 2.0f, std::abs(p.x - roadX(p.y)));
            return vec3(p.x, lie(p) + glm::mix(0.05f, 0.015f, road) * noise3(vec3(p, 3)) - 0.05f * road, p.y);
        });
        terrain.i = open(terrain, house);
        terrain.paint(M_SILT, vec3(0.8f), 0.4f);
        return;
    }
    ground.lo = {-9.4f, -37.6f};
    ground.hi = {11.0f, 24.8f};
    ground.w = 680;
    ground.h = 2080;
    ground.data.resize(static_cast<size_t>(ground.w) * ground.h);
    rows(ground.h, [this](int y) {
        for (int x = 0; x < ground.w; ++x) {
            const vec2 p = ground.lo + (vec2(x, y) + 0.5f) * ground.cell();
            const float road = 1 - ss(1.5f, 2.6f, std::abs(p.x - roadX(p.y))), dug = grave(p);
            const float lumps = fbm(vec3(p.x * 1.7f, 71, p.y * 1.7f), 4), fine = fbm(vec3(p.x * 9, 13, p.y * 9), 3);
            const float pools = std::max(ss(0.04f, -0.16f, lumps + 0.3f * fbm(vec3(p.x * 0.5f, 35, p.y * 0.5f), 2)) * (1 - 0.5f * road), dug * 0.9f);
            const float off = std::max(std::abs(p.x) - kX, std::max(kBack - p.y, p.y - kFront));
            float h = lie(p) + glm::mix(0.075f, 0.032f, road) * std::max(lumps, -0.09f) + 0.011f * fine * (1 - pools) - 0.24f * dug;
            h = glm::mix(std::min(h, -0.14f), h, ss(0.1f, 0.9f, off));
            ground.data[static_cast<size_t>(y) * ground.w + x] = {h, glm::clamp(0.35f + 0.65f * pools, 0.0f, 1.0f)};
        }
    });

    silt.lo = {-kX - 0.1f, kBack - 0.1f};
    silt.hi = {kX + 0.1f, kFront + 0.1f};
    silt.w = 920;
    silt.h = 1320;
    silt.data.resize(static_cast<size_t>(silt.w) * silt.h);
    rows(silt.h, [this](int y) {
        for (int x = 0; x < silt.w; ++x) {
            const vec2 p = silt.lo + (vec2(x, y) + 0.5f) * silt.cell();
            const float low = fbm(vec3(p.x * 0.8f, 52, p.y * 0.8f), 3), fine = fbm(vec3(p.x * 13, 28, p.y * 13), 3);
            const float wall = std::min(std::min(p.x + kX, kX - p.x), std::min(p.y - kBack, kFront - p.y));
            const float brink = std::max(std::max(kPool0 - p.x, p.x - kStair), std::max(kPoolBack - p.y, p.y - kPoolFront));
            float h = 0.004f + 0.036f * low + 0.0022f * fine + 0.06f * ss(0.5f, 0.0f, wall) + 0.03f * ss(0.55f, 0.95f, std::abs(p.x)) * ss(3.2f, 2.7f, p.y) * ss(-2.8f, -2.2f, p.y);  // it lies deepest under the pews
            h -= 0.024f * bell(p.x / 0.42f) * ss(-3.2f, -2.4f, p.y) + 0.02f * bell(glm::distance(p, vec2(kRope.x, kRope.z + 0.35f)) / 0.45f);  // worn thin up the aisle, and where somebody stood to pull a rope
            h = glm::mix(-0.012f, h, ss(0.10f, 0.42f, brink));
            silt.data[static_cast<size_t>(y) * silt.w + x] = {h, 0.30f + 0.65f * ss(-0.02f, -0.30f, low)};
        }
    });

    const float s = 0.25f;
    terrain = sheet(static_cast<int>(size.y / s), static_cast<int>(size.x / s), [&](float u, float v) {
        const vec2 p = lo + vec2(v, u) * size;
        const vec2 c = glm::abs(p - vec2(kHale.x, kHale.y - 2.9f));  // the cellar hole
        const float cellar = c.x < 3.05f && c.y < 2.45f ? 1.45f + 0.25f * noise3(vec3(p, 5)) - 0.5f * ss(1.5f, 3.0f, c.x) * ss(1.2f, 2.4f, c.y) : 0.0f;
        return vec3(p.x, (ground.contains(p) ? ground.height(p) : lie(p)) - cellar, p.y);
    });
    terrain.i = open(terrain, house);
    terrain.paint(M_MUD);
    tintGround(terrain, valley().shore);
    horizon = farGround(valley(), vec4(lo, lo + size));
    floor = sheet(400, 272, [&](float u, float v) {
        const vec2 p(glm::mix(-kX, kX, v), glm::mix(kBack, kFront, u));
        return vec3(p.x, silt.height(p), p.y);
    });
    floor.i = open(floor, [](vec3 c) { return pool({c.x, c.z}, 0.06f); });
    floor.paint(M_MUD, vec3(1.12f, 1.1f, 1.06f));
}

// ---------------------------------------------------------------- the box

void MeetingPlace::buildHouse() {
    Rng rng(1741);
    Framed f;
    f.w = 2 * kX, f.d = kFront - kBack, f.high = kHigh, f.peak = kPeak;
    f.gableFront = true;
    f.paint = high_ ? kPaint : kPaint * 0.95f;
    f.lost = high_ ? 0.0f : 0.13f;
    f.roofLost[0] = f.roofLost[1] = high_ ? 0.0f : 1.0f;
    f.fresh = high_;
    f.lined = true;
    f.shaft = {kX - kTower, kTowerBack - kFront, kX + kTower, 0.4f};
    f.front = {{kX - kDoorHalf, 0, kX + kDoorHalf, kDoorTop}, {kX - 3.35f, 1.15f, kX - 2.35f, 3.95f}, {kX + 2.35f, 1.15f, kX + 3.35f, 3.95f}};
    for (float z : kWindows) {
        f.left.push_back({z - 0.58f - kBack, 1.15f, z + 0.58f - kBack, 4.15f});
        f.right.push_back({kFront - z - 0.58f, 1.15f, kFront - z + 0.58f, 4.15f});
    }
    solid.add(framed(f, 41), place({-kX, 0, kFront}));

    // Boards underfoot, with the pool let into them.
    block(solid, {-kX, -0.14f, kBack}, {kX, -0.075f, kPoolBack - 0.3f}, M_VOID);
    block(solid, {-kX, -0.14f, kPoolFront + 0.3f}, {kX, -0.075f, kFront}, M_VOID);
    const int wide = 60;
    for (int k = 0; k < wide; ++k) {
        const float w = 2 * kX / wide, x = -kX + w * (k + 0.5f);
        for (float z = kBack; z < kFront - 0.01f;) {
            float len = std::min(rng.range(1.6f, 3.8f), kFront - z);
            if (x > kPool0 - kRim && x < kStair + kRim && z + len > kPoolBack - kRim && z < kPoolFront + kRim) {
                if (z < kPoolBack - kRim - 0.02f) len = kPoolBack - kRim - z;
                else {
                    z = kPoolFront + kRim;
                    continue;
                }
            }
            const float g = rng.range(0.72f, 1.05f), up = high_ ? 0.0f : 0.010f * noise3(vec3(x * 5, z, 8));
            const bool gone = !high_ && z > -2.6f && std::abs(x) > 0.8f && rng.f() < 0.05f;
            if (!gone) solid.add(box({w - (high_ ? 0.003f : 0.009f), 0.032f, len - 0.005f}).paint(high_ ? M_VARNISH : M_WOOD, (high_ ? kPine * 0.62f : kGrayWood * 0.95f) * g, 0.5f).grain(Mesh::Deep), place({x, -0.024f + up, z + len / 2}, 0, vec3(1), 0, up));
            z += len;
        }
    }
    // The beams from wall to wall. The lake took the roof they were for.
    const Material timber = M_WOOD;
    const vec3 beamed = high_ ? kGrayWood * 0.72f : kDarkWood * 1.1f;
    for (float z : kTies) {
        const bool whole = high_ || z < -3.0f;
        const float from = high_ || z < 0 ? -kX - 0.05f : -1.9f;
        beam(solid, {from, kHigh - 0.06f - (whole || from < -4 ? 0.0f : 0.9f), z}, {whole || from > -4 ? kX + 0.05f : 0.9f, kHigh - 0.06f - (whole ? 0.0f : from < -4 ? 0.35f : 0.0f), z + (whole ? 0.0f : 0.2f)}, 0.10f, timber, beamed);
        if (high_) {
            beam(solid, {0, kHigh, z}, {0, kHigh + kPeak - 0.1f, z}, 0.075f, timber, beamed);
            for (float s : {-1.0f, 1.0f}) beam(solid, {s * 0.1f, kHigh + 0.1f, z}, {s * kX * 0.5f, kHigh + kPeak * 0.5f - 0.1f, z}, 0.06f, timber, beamed);
        }
    }
    if (high_) return;
    for (int k = 0; k < 44; ++k) {
        const float s = rng.f() < 0.5f ? -1.0f : 1.0f;
        hangWeed(solid, {s * (kX - 0.03f), kHigh - rng.range(0, 0.1f), rng.range(kBack + 0.1f, kFront - 0.1f)}, rng.range(0.2f, 1.1f), rng.range(0.015f, 0.05f), rng.next());
    }
    for (int k = 0; k < 14; ++k) hangWeed(solid, {rng.range(-kX, kX), kHigh - 0.15f, kTies[0]}, rng.range(0.15f, 0.7f), rng.range(0.012f, 0.032f), rng.next());
    // What came down: along the walls, and lying over the last of the pews.
    for (int k = 0; k < 60; ++k) {
        const float s = rng.f() < 0.5f ? -1.0f : 1.0f;
        solid.add(box({rng.range(0.4f, 1.6f), 0.022f, 0.14f}).paint(M_WOOD, kGrayWood * rng.range(0.40f, 0.85f), 0.7f), place({s * rng.range(3.95f, 4.25f), rng.range(0.03f, 0.10f), rng.range(kBack + 0.5f, kFront - 0.6f)}, PI / 2 + rng.range(-0.25f, 0.25f), vec3(1), rng.range(-0.05f, 0.05f), rng.range(-0.05f, 0.05f)));
    }
    beam(solid, {-4.1f, 0.05f, 3.6f}, {-2.6f, 2.6f, 5.7f}, 0.055f, M_WOOD, kDarkWood);
    beam(solid, {4.2f, 0.05f, 5.4f}, {3.4f, 3.1f, 5.85f}, 0.055f, M_WOOD, kDarkWood);
}

// A square tower on the front of it, and in the top of that a bell.
void MeetingPlace::buildTower() {
    Rng rng(1809);
    const vec3 paint = high_ ? kPaint : glm::mix(kPaint, kGrayWood, 0.5f);
    const float front = kFront + 0.27f, middle = (front + kTowerBack) / 2, deep = (front - kTowerBack) / 2;
    const vec3 c(0, 0, middle);
    for (float x : {-kTower, kTower})
        for (float z : {-deep, deep}) block(solid, c + vec3(x, 0, z) + vec3(-0.09f, kHigh - 0.05f, -0.09f), c + vec3(x, 0, z) + vec3(0.09f, kCap, 0.09f), M_WOOD, paint * 0.95f, 0.5f, 0.006f);
    beam(solid, {-kX, kHigh - 0.06f, kTowerBack}, {kX, kHigh - 0.06f, kTowerBack}, 0.13f, M_WOOD, high_ ? kGrayWood * 0.72f : kDarkWood * 1.1f);
    const auto board = [&](float side, bool across, float y) {
        const float half = across ? kTower : deep, at = (across ? deep : kTower) + 0.05f;
        if (across && side > 0 && y < kHigh + 0.4f) return;
        const float roof = kHigh + kPeak * (1 - kTower / kX);
        for (float x = -half; x < half - 0.02f;) {
            float len = rng.range(0.9f, 2.2f);
            if (half - x - len < 0.35f) len = half - x;
            if (high_ || rng.f() > (y > roof ? 0.20f : 0.34f))
                solid.add(box({len - 0.006f, 0.147f, 0.016f}).paint(M_WOOD, paint * rng.range(0.78f, 1.12f), 0.55f), place(c + (across ? vec3(x + len / 2, y, side * at) : vec3(side * at, y, x + len / 2)), across ? (side > 0 ? 0 : PI) : side * PI / 2, vec3(1), -0.13f, high_ ? 0 : rng.range(-0.012f, 0.012f)));
            x += len;
        }
    };
    for (float y = kHigh + 0.06f; y < kBelfry; y += 0.125f)
        for (float s : {-1.0f, 1.0f}) board(s, true, y), board(s, false, y);
    for (float x = -kTower + 0.3f; x < kTower - 0.1f; x += 0.52f)  // studs you see from below
        for (float z : {-deep + 0.04f, deep - 0.04f}) block(solid, c + vec3(x - 0.03f, kHigh, z - 0.05f), c + vec3(x + 0.03f, kBelfry, z + 0.05f), M_WOOD, kDarkWood, 0.6f);
    for (float z = -deep + 0.3f; z < deep - 0.1f; z += 0.52f)
        for (float x : {-kTower + 0.04f, kTower - 0.04f}) block(solid, c + vec3(x - 0.05f, kHigh, z - 0.03f), c + vec3(x + 0.05f, kBelfry, z + 0.03f), M_WOOD, kDarkWood, 0.6f);
    // Its floor is a ledge round the edge, and there is a rail to lean on.
    for (float s : {-1.0f, 1.0f}) {
        block(solid, c + vec3(-kTower - 0.12f, kBelfry - 0.05f, s * deep - 0.20f), c + vec3(kTower + 0.12f, kBelfry + 0.05f, s * deep + 0.20f), M_WOOD, paint, 0.5f, 0.006f);
        block(solid, c + vec3(s * kTower - 0.20f, kBelfry - 0.05f, -deep), c + vec3(s * kTower + 0.20f, kBelfry + 0.05f, deep), M_WOOD, paint, 0.5f, 0.006f);
        block(solid, c + vec3(-kTower, kBelfry + 0.62f, s * deep - 0.035f), c + vec3(kTower, kBelfry + 0.70f, s * deep + 0.035f), M_WOOD, paint, 0.5f, 0.006f);
        block(solid, c + vec3(s * kTower - 0.035f, kBelfry + 0.62f, -deep), c + vec3(s * kTower + 0.035f, kBelfry + 0.70f, deep), M_WOOD, paint, 0.5f, 0.006f);
        block(solid, c + vec3(-kTower - 0.16f, kCap, s * deep - 0.14f), c + vec3(kTower + 0.16f, kCap + 0.22f, s * deep + 0.16f), M_WOOD, paint, 0.5f, 0.008f);
        block(solid, c + vec3(s * kTower - 0.14f, kCap, -deep), c + vec3(s * kTower + 0.16f, kCap + 0.22f, deep), M_WOOD, paint, 0.5f, 0.008f);
        // What the bell hangs between.
        beam(solid, {s * 1.02f, kBell.y - 0.09f, kTowerBack}, {s * 1.02f, kBell.y - 0.09f, front}, 0.075f, M_WOOD, kDarkWood);
        for (float z : {kTowerBack + 0.15f, front - 0.15f}) beam(solid, {s * 1.02f, kBelfry, z}, {s * 1.02f, kBell.y, z}, 0.06f, M_WOOD, kDarkWood);
    }
    for (int k = 0; k < 4; ++k) {
        const mat4 at = place(c + vec3(0, kCap + 0.2f, 0), k * PI / 2);
        const float half = kTower + 0.22f, up = kSpire - kCap;
        for (float y = 0; y < up - 0.05f; y += 0.19f) {
            const float w = half * (1 - y / up);
            for (float x = -w; x < w - 0.02f;) {
                const float len = std::min(rng.range(0.4f, 0.9f), w - x);
                if (high_ || rng.f() > (k == 1 ? 0.75f : 0.25f)) solid.add(box({len - 0.006f, 0.24f, 0.018f}).paint(M_WOOD, kDarkWood * rng.range(0.6f, 1.05f), 0.6f), at * place({x + len / 2, y + 0.10f, w * (half - 0.08f) / half}, 0, vec3(1), -std::atan2(half, up)));
                x += len;
            }
        }
        for (float x : {-0.99f, 0.0f}) beam(solid, vec3(at * vec4(half * x, 0, half * 0.97f, 1)), c + vec3(0, kSpire + 0.12f, 0), 0.05f, M_WOOD, kDarkWood);
    }
    rod(solid, {c + vec3(0, kSpire, 0), c + vec3(0, kSpire + 1.1f, 0)}, 0.022f, M_IRON, kIron, 0.4f);
    solid.add(ball(0.09f).paint(M_IRON, kIron, 0.4f), place(c + vec3(0, kSpire + 0.35f, 0)));
    solid.add(box({0.95f, 0.10f, 0.012f}).paint(M_IRON, kIron, 0.4f), place(c + vec3(0.08f, kSpire + 0.85f, 0), 0.7f));
    if (high_) {  // the ceiling under it, with the hole the rope comes through
        for (int k = 0; k < 19; ++k) {
            const float w = 2 * kTower / 19, x = -kTower + w * (k + 0.5f), g = rng.range(0.85f, 1.05f);
            const auto plank = [&](float a, float b) { block(solid, {x - w / 2 + 0.001f, kHigh - 0.10f, a}, {x + w / 2 - 0.001f, kHigh - 0.07f, b}, M_PAPER, vec3(0.95f, 0.92f, 0.80f) * g, 0.4f); };
            if (std::abs(x - kRope.x) < 0.20f) plank(kTowerBack, kRope.z - 0.17f), plank(kRope.z + 0.17f, kFront);
            else plank(kTowerBack, kFront);
        }
    } else
        for (int k = 0; k < 26; ++k) hangWeed(solid, c + vec3(rng.range(-kTower, kTower), k % 2 ? kBelfry : kCap, (k % 4 < 2 ? 1 : -1) * (deep + 0.1f)), rng.range(0.2f, 0.9f), rng.range(0.02f, 0.05f), rng.next());

    // The bell.
    Mesh& b = props[Bell];
    const vec3 bronze = high_ ? vec3(1.25f, 0.92f, 0.45f) : vec3(0.62f, 0.72f, 0.52f);
    b.add(lathe({{0.0f, -0.14f}, {0.10f, -0.14f}, {0.19f, -0.17f}, {0.235f, -0.24f}, {0.255f, -0.40f}, {0.285f, -0.56f}, {0.345f, -0.72f}, {0.425f, -0.83f}, {0.460f, -0.90f}, {0.440f, -0.915f}, {0.395f, -0.85f}, {0.315f, -0.70f}, {0.255f, -0.55f}, {0.225f, -0.38f}, {0.0f, -0.22f}}, 48).paint(M_LEAD, bronze, 0.4f));
    for (float y : {-0.27f, -0.745f, -0.775f}) {
        const float r = y > -0.5f ? 0.242f : 0.345f + (-0.72f - y) * 0.73f;
        std::vector<vec3> ring;
        for (int k = 0; k <= 36; ++k) ring.push_back({r * std::cos(k * PI / 18), y, r * std::sin(k * PI / 18)});
        b.add(tube(ring, {0.008f}, 6, false).paint(M_LEAD, bronze, 0.4f));
    }
    rod(b, {{0, -0.25f, 0}, {0.02f, -0.80f, 0.05f}}, 0.016f, M_IRON, kIron, 0.4f);
    b.add(ball(0.055f).paint(M_IRON, kIron, 0.4f), place({0.02f, -0.83f, 0.055f}));
    block(b, {-0.98f, -0.13f, -0.08f}, {0.98f, 0.06f, 0.08f}, M_WOOD, high_ ? kGrayWood * 0.6f : kDarkWood, 0.5f, 0.01f);
    for (float x : {-0.12f, 0.12f}) block(b, {x - 0.02f, -0.18f, -0.09f}, {x + 0.02f, 0.075f, 0.09f}, M_IRON, kIron, 0.5f);
    const float r = kBell.z - kRope.z;
    std::vector<vec3> rim;
    for (int k = 0; k <= 32; ++k) rim.push_back({kRope.x, r * std::sin(k * PI / 16), r * std::cos(k * PI / 16)});
    b.add(tube(rim, {0.022f}, 7, false).paint(M_WOOD, kDarkWood, 0.5f));
    for (int k = 0; k < 6; ++k) rod(b, {{kRope.x, 0, 0}, {kRope.x, r * std::sin(k * PI / 3), r * std::cos(k * PI / 3)}}, 0.014f, M_WOOD, kDarkWood, 0.5f, 6);
}

void MeetingPlace::buildPorch() {
    Rng rng(6);
    const Material timber = M_WOOD;
    const vec3 paint = high_ ? kPaint : glm::mix(kPaint, kGrayWood, 0.6f);
    const float wall = kFront + kWall, edge = kPorch;
    // Granite underfoot, and three steps of it.
    for (int k = 0; k < 3; ++k) solid.add(stoneBlock({2 * kPorchHalf / 3 - 0.012f, 0.42f, edge - wall + 0.06f}, 0.06f, 0.012f, 60 + static_cast<uint32_t>(k), 9).paint(M_STONE, vec3(rng.range(0.8f, 1.0f)), 0.55f), place({-kPorchHalf + 2 * kPorchHalf / 3 * (k + 0.5f), -0.215f, (wall + edge) / 2}));
    solid.add(stoneBlock({2.7f, 0.24f, 0.52f}, 0.10f, 0.016f, 71, 9).paint(M_STONE, vec3(0.95f), 0.6f), place({0, -0.27f, edge + 0.24f}));
    // The posts, and what they hold up.
    const float top = 3.62f;
    for (float x : {-kPorchHalf + 0.16f, kPorchHalf - 0.16f}) {
        block(solid, {x - 0.085f, 0, edge - 0.29f}, {x + 0.085f, top, edge - 0.12f}, timber, paint, 0.5f, 0.012f);
        block(solid, {x - 0.125f, -0.01f, edge - 0.33f}, {x + 0.125f, 0.16f, edge - 0.08f}, timber, paint, 0.5f, 0.008f);
        block(solid, {x - 0.125f, top - 0.16f, edge - 0.33f}, {x + 0.125f, top, edge - 0.08f}, timber, paint, 0.5f, 0.008f);
        pillars.push_back({x, edge - 0.20f, 0.13f});
        beam(solid, {x, top + 0.06f, wall}, {x, top + 0.06f, edge - 0.05f}, 0.07f, timber, paint);
    }
    beam(solid, {-kPorchHalf - 0.05f, top + 0.06f, edge - 0.2f}, {kPorchHalf + 0.05f, top + 0.06f, edge - 0.2f}, 0.08f, timber, paint);
    for (float s : {-1.0f, 1.0f})
        for (int k = 0; k < 9; ++k) {  // boards, eave to ridge
            const float t = (k + 0.5f) / 9;
            if (!high_ && rng.f() < 0.45f) continue;
            const float x = s * glm::mix(kPorchHalf + 0.22f, 0.0f, t), y = glm::mix(top + 0.05f, top + 0.68f, t);
            solid.add(box({0.22f, 0.02f, edge - wall + 0.2f}).paint(M_WOOD, kDarkWood * rng.range(0.6f, 1.05f), 0.6f).grain(Mesh::Deep), place({x, y + 0.03f, (wall + edge) / 2 + 0.1f}, 0, vec3(1), 0, -s * 0.325f));
        }
    // The stone over the door.
    {
        const mat4 at = place({0, 2.90f, wall + 0.055f});
        solid.add(stoneBlock({2.30f, 0.56f, 0.13f}, 0.05f, 0.006f, 1741, 12).paint(M_STONE, vec3(0.92f, 0.92f, 0.88f), 0.45f), at);
        const vec3 cut = vec3(0.012f);
        decals.push_back({"HARKEN, 1741", at * place({-0.815f, 0.035f, 0.068f}), 0.165f, cut});
        decals.push_back({"HE THAT HATH EARS TO HEAR", at * place({-1.005f, -0.170f, 0.068f}), 0.098f, cut});
        things.push_back({"stone", {0, 2.90f, wall + 0.12f}, 0.60f, 4.4f, {0.05f, 2.35f, wall + 2.35f}, true, false});
    }
    // Two doors, folded back against the wall.
    for (float s : {-1.0f, 1.0f}) {
        const mat4 at = place({s * (kDoorHalf + 0.03f), 0.02f, kFront - 0.03f}, s > 0 ? -0.10f : PI + 0.10f);
        if (high_ || s < 0) solid.add(doorLeaf(kDoorHalf, kDoorTop - 0.05f, high_ ? vec3(0.20f, 0.30f, 0.26f) : vec3(0.18f, 0.24f, 0.21f)), at);
        else solid.add(doorLeaf(kDoorHalf, kDoorTop - 0.05f, vec3(0.18f, 0.24f, 0.21f)), at * place({0, 0, 0}, 0.05f, vec3(1), 0, -0.07f));
    }
    // The telephone. Nothing comes out of it but the strap it hangs by.
    phone = {1.16f, 1.34f, wall + 0.075f};
    cradle = place(phone - vec3(0, 0.14f, 0));
    Mesh set;
    fieldTelephone(set, props[Receiver]);
    solid.add(set, cradle);
    rod(solid, {phone + vec3(0, 0.27f, -0.09f), phone + vec3(0, 0.275f, -0.03f)}, 0.007f, M_IRON, kIron, 0.4f);
    if (!high_)
        for (int k = 0; k < 14; ++k) hangWeed(solid, {rng.range(-kPorchHalf, kPorchHalf), top, edge - 0.12f}, rng.range(0.1f, 0.55f), rng.range(0.015f, 0.04f), rng.next());
}

// ---------------------------------------------------------------- the pool

void MeetingPlace::buildPool() {
    Rng rng(33);
    const auto stone = [&](vec3 size, vec3 at, float yaw, float dark = 1) { solid.add(stoneBlock(size - vec3(0.008f), 0.07f, 0.006f, rng.next(), 5).paint(M_STONE, vec3(rng.range(0.62f, 0.86f)) * dark, high_ ? 0.5f : 0.75f), place(at, yaw)); };
    const auto course = [&](vec2 a, vec2 b, float y, float tall, float thick) {  // a row of stones from a to b, behind the line
        const float len = glm::distance(a, b), yaw = std::atan2(-(b.y - a.y), b.x - a.x);
        const vec2 way = (b - a) / len, back(way.y, -way.x);
        for (float t = 0; t < len - 0.01f;) {
            float w = rng.range(0.45f, 0.85f);
            if (len - t - w < 0.3f) w = len - t;
            const vec2 p = a + way * (t + w / 2) + back * thick / 2.0f;
            stone({w, tall, thick}, {p.x, y, p.y}, yaw, y < -1.0f ? 0.8f : 1.0f);
            t += w;
        }
    };
    if (!high_) {
        for (int k = 0; k < kSteps; ++k) {
            const float y = -kRise * (k + 0.5f);
            course({kPool0, kPoolBack}, {kStair + 0.2f, kPoolBack}, y, kRise, 0.26f);
            course({kStair + 0.2f, kPoolFront}, {kPool0, kPoolFront}, y, kRise, 0.26f);
            course({kPool0, kPoolFront + 0.2f}, {kPool0, kPoolBack - 0.2f}, y, kRise, 0.26f);
        }
        for (int k = 1; k <= kSteps; ++k) {
            const float x1 = kStair - kTread * (k - 1), x0 = x1 - kTread, y = -kRise * k;
            if (k == kSteps) break;
            for (float z : {kPoolBack + 0.375f, kPoolFront - 0.375f}) stone({kTread + 0.10f, kRise, 0.75f}, {(x0 + x1) / 2 + 0.05f, y - kRise / 2, z}, 0);
        }
        stone({0.24f, kRise, kPoolFront - kPoolBack}, {kStair + 0.12f, -kRise / 2, (kPoolBack + kPoolFront) / 2}, 0);
        for (int x = 0; x < 3; ++x)
            for (int z = 0; z < 2; ++z) stone({0.70f, 0.14f, 0.75f}, {kPool0 + 0.35f + 0.70f * x, kDeep - 0.07f, kPoolBack + 0.375f + 0.75f * z}, 0, 0.75f);
        // What settled in the bottom of it.
        solid.add(sheet(40, 50, [](float u, float v) {
            const vec2 p(glm::mix(kPool0, kPool1 + 0.02f, v), glm::mix(kPoolBack, kPoolFront, u));
            return vec3(p.x, kDeep + 0.012f + 0.022f * fbm(vec3(p.x * 3, 4, p.y * 3), 3) + 0.05f * ss(0.25f, 0.0f, std::min(p.x - kPool0, std::min(p.y - kPoolBack, kPoolFront - p.y))), p.y);
        }).smooth().paint(M_SILT, vec3(0.8f), 0.8f));
        for (int k = 0; k < 16; ++k) hangWeed(solid, {rng.range(kPool0, kStair), -0.03f, k % 2 ? kPoolBack + 0.02f : kPoolFront - 0.02f}, rng.range(0.2f, 0.9f), rng.range(0.015f, 0.04f), rng.next());
        blocks.push_back({kChest.x - 0.5f * kChestW, kPoolBack - 0.1f, kChest.x + 0.5f * kChestW, kChest.z + 0.5f * kChestD});
        look("pool", {-0.2f, -1.2f, -4.0f}, 1.1f, 3.2f);
    } else {
        // Full to the brim, and it does not know it is water.
        solid.add(sheet(60, 90, [](float u, float v) {
            const vec2 p(glm::mix(kPool0 - 0.05f, kStair + 0.05f, v), glm::mix(kPoolBack - 0.05f, kPoolFront + 0.05f, u));
            return vec3(p.x, -0.055f + 0.018f * fbm(vec3(p.x * 2, 4, p.y * 2), 3), p.y);
        }).smooth().paint(M_SILT, vec3(0.16f, 0.16f, 0.15f), 0.95f));
        blocks.push_back({kPool0, kPoolBack, kStair, kPoolFront});
        look("silt", {0.5f, -0.05f, -4.1f}, 1.1f, 2.8f);
    }
    // The rim, level with the boards.
    course({kPool0 - kRim, kPoolBack}, {kStair + kRim, kPoolBack}, -0.07f, 0.16f, kRim);
    course({kStair + kRim, kPoolFront}, {kPool0 - kRim, kPoolFront}, -0.07f, 0.16f, kRim);
    course({kPool0, kPoolFront}, {kPool0, kPoolBack}, -0.07f, 0.16f, kRim);
    course({kStair, kPoolBack}, {kStair, kPoolFront}, -0.07f, 0.16f, kRim);
    // The ring, in a plate leaded into the boards.
    const vec3 rust = high_ ? vec3(0.30f) : kIron;
    block(solid, kRing + vec3(-0.11f, -0.045f, -0.08f), kRing + vec3(0.11f, -0.018f, 0.08f), M_IRON, rust, 0.4f, 0.004f);
    rod(solid, {kRing + vec3(-0.05f, -0.02f, 0), kRing + vec3(-0.045f, 0.018f, 0), kRing + vec3(0, 0.032f, 0), kRing + vec3(0.045f, 0.018f, 0), kRing + vec3(0.05f, -0.02f, 0)}, 0.012f, M_IRON, rust, 0.4f);
    std::vector<vec3> ring;
    for (int k = 0; k <= 24; ++k) ring.push_back(kRing + vec3(0.075f * std::sin(k * PI / 12), 0.026f + 0.022f * std::cos(k * PI / 12), 0.055f + 0.075f * std::cos(k * PI / 12)));
    solid.add(tube(ring, {0.0105f}, 8, false).paint(M_IRON, rust, 0.4f));
    look("ring", kRing + vec3(0, 0.02f, 0.05f), 0.30f, 1.9f);
}

// ---------------------------------------------------------------- the pews

void MeetingPlace::buildPews() {
    Rng rng(43);
    const Material timber = high_ ? M_VARNISH : M_WOOD;
    const float wet = high_ ? 0.35f : 0.6f;
    for (int r = 0; r < kRows; ++r)
        for (float s : {-1.0f, 1.0f}) {
            const float z = kLastRow - kRowStep * r, g = rng.range(0.85f, 1.05f), x0 = std::min(s * kAisle, s * kPewEnd), x1 = std::max(s * kAisle, s * kPewEnd);
            const vec3 wood = high_ ? vec3(1.15f, 1.10f, 0.98f) * g : kGrayWood * 0.66f * g, cap = high_ ? kPine * 0.55f : kGrayWood * 0.5f * g;
            const Material body = high_ ? M_PAPER : M_WOOD;
            slab(solid, {x0 + 0.03f, kSeat - 0.018f, z - 0.21f}, {x1 - x0 - 0.06f, 0, 0}, {0, -0.012f, 0.43f}, 0.034f, timber, high_ ? kPine * 0.62f : wood, wet);
            for (int k = 0; k < 4; ++k)
                if (high_ || rng.f() > 0.10f) slab(solid, {x0 + 0.03f, 0.05f + (k ? 0.36f + 0.142f * k : 0.0f), z + 0.215f + (k ? 0.022f * k : 0.0f)}, {x1 - x0 - 0.06f, 0, 0}, {0, k ? (high_ ? 0.143f : 0.138f) : 0.36f, k ? 0.020f : 0.0f}, 0.018f, body, wood * rng.range(0.92f, 1.05f), wet);
            block(solid, {x0, 0.968f, z + 0.262f}, {x1, 1.000f, z + 0.350f}, timber, cap, wet, 0.008f);
            for (float x : {x0, x1}) {
                block(solid, {x - 0.018f, 0, z - 0.25f}, {x + 0.018f, 0.62f, z + 0.29f}, body, wood, wet, 0.004f);
                block(solid, {x - 0.018f, 0.60f, z + 0.06f}, {x + 0.018f, 0.985f, z + 0.32f}, body, wood, wet, 0.004f);
                block(solid, {x - 0.030f, 0.615f, z - 0.27f}, {x + 0.030f, 0.645f, z + 0.10f}, timber, cap, wet, 0.008f);
            }
            block(solid, {x0 + 0.05f, 0.70f, z + 0.33f}, {x1 - 0.05f, 0.715f, z + 0.42f}, timber, cap, wet, 0.003f);
            boxes_.push_back({{x0, 0.0f, z + 0.19f}, {x1, 1.0f, z + 0.33f}, high_ ? vec3(0.40f, 0.38f, 0.32f) : vec3(0.15f, 0.14f, 0.12f)});
            boxes_.push_back({{x0, 0.3f, z - 0.22f}, {x1, 0.45f, z + 0.20f}, high_ ? vec3(0.20f, 0.13f, 0.08f) : vec3(0.13f, 0.12f, 0.10f)});
            if (high_) {
                // Wine-colored moreen, stuffed with hair, and sat on last week by four people.
                const float n = rng.range(0, 40);
                Mesh cushion = sheet(8, 72, [=](float u, float v) {
                    const float x = glm::mix(x0 + 0.05f, x1 - 0.05f, v), d = (u - 0.5f) * 2;
                    float up = 0.050f * std::pow(std::max(0.0f, 1 - std::pow(std::abs(d), 6.0f)), 0.5f) * std::pow(std::max(0.0f, 1 - std::pow(std::abs(2 * v - 1), 40.0f)), 0.5f);
                    for (int k = 0; k < 4; ++k) up -= 0.022f * std::exp(-std::pow((x - x0 - (x1 - x0) * (0.14f + 0.24f * static_cast<float>(k)) - 0.06f * noise3(vec3(n, k, 1))) / 0.13f, 2.0f) - d * d * 1.8f) * (noise3(vec3(n, k * 3.0f, 7)) > -0.45f ? 1.0f : 0.0f);
                    return vec3(x, kSeat + std::max(0.004f, up) + 0.003f * noise3(vec3(x * 14, d * 3, n)), z + 0.005f + 0.185f * d);
                }).smooth().paint(M_CLOTH, vec3(0.20f, 0.045f, 0.040f) * g);
                solid.add(cushion);
                for (int k = 0; k < 3; ++k) {
                    const float x = glm::mix(x0, x1, rng.range(0.12f, 0.88f));
                    solid.add(box({0.115f, 0.026f, 0.075f}, 0.003f).paint(M_LEATHER, vec3(0.28f, 0.10f, 0.08f) * rng.range(0.6f, 1.4f), 0.3f), place({x, 0.728f, z + 0.375f}, rng.range(-0.15f, 0.15f)));
                }
            } else
                for (int k = 0; k < 5; ++k) hangWeed(solid, {rng.range(x0, x1), 0.99f, z + 0.345f}, rng.range(0.1f, 0.5f), rng.range(0.012f, 0.035f), rng.next());
        }
    for (float s : {-1.0f, 1.0f}) blocks.push_back({std::min(s * kAisle, s * kPewEnd) - 0.01f, kLastRow - kRowStep * (kRows - 1) - 0.42f, std::max(s * kAisle, s * kPewEnd) + 0.01f, kLastRow + 0.32f});

    // Who comes. The last pew on the left is kept for somebody.
    const size_t man = 0, woman = 2, old = 4, child = 6;
    const auto sit = [&](int row, float s, int place, size_t kind) {
        const float x = s * (1.12f + 0.62f * place + rng.range(-0.06f, 0.06f));
        return Seat{kind, {x, 0, kLastRow - kRowStep * row - 0.012f}, rng.range(-0.10f, 0.10f), rng.range(0.17f, 0.30f), kind == child ? 1.0f : rng.range(0.96f, 1.03f)};
    };
    const char* plan[] = {"....|m.w.", "wmc.|.omw", "o.wm|wcwm", "mw.o|m.wo", ".cwm|wm.w", "m.ow|.wo."};  // from the back; each half from the aisle out
    for (int r = 0; r < kRows; ++r)
        for (int k = 0; k < 9; ++k)
            if (const char c = plan[r][k]; c != '.' && c != '|') seats.push_back(sit(r, k < 4 ? -1.0f : 1.0f, k < 4 ? k : k - 5, c == 'm' ? man : c == 'w' ? woman : c == 'o' ? old : child));
    small = sit(0, -1, 0, child);
    for (const char* who : {"pew-man", "pew-woman", "pew-old", "pew-small"})
        for (const char* far : {"", "-far"}) people.push_back(Figure::load("told-" + std::string(who) + far));
    lean("sit", {-1.15f, 0.55f, kLastRow}, 0.42f, 1.7f, {-1.12f, 1.17f, kLastRow + 0.02f});
    if (!high_) look("figures", {1.7f, 0.95f, 0.4f}, 1.2f, 3.4f), look("figures", {-1.7f, 0.95f, 0.0f}, 1.2f, 3.4f);
    else look("pews", {1.9f, 0.8f, 0.4f}, 1.2f, 3.4f), look("pews", {-1.9f, 0.8f, 0.0f}, 1.2f, 3.4f);
}

// ---------------------------------------------------------------- the pulpit, and the wall behind it

void MeetingPlace::buildPulpit() {
    Rng rng(12);
    const Material timber = high_ ? M_VARNISH : M_WOOD, body = high_ ? M_PAPER : M_WOOD;
    const vec3 wood = high_ ? kPine * 0.55f : kGrayWood * 0.55f, paint = high_ ? vec3(1.15f, 1.10f, 0.98f) : kGrayWood * 0.75f;
    const float wet = high_ ? 0.35f : 0.6f, z0 = kBack, z1 = -5.92f;
    block(solid, {-1.55f, 0, z0}, {1.55f, 0.30f, z1}, body, paint * 0.9f, wet);
    slab(solid, {-1.60f, 0.312f, z0}, {3.20f, 0, 0}, {0, 0, z1 - z0 + 0.05f}, 0.028f, timber, wood, wet);
    blocks.push_back({-1.60f, z0 - 0.2f, 1.60f, z1 + 0.04f});
    boxes_.push_back({{-1.55f, 0, z0}, {1.55f, 0.32f, z1}, vec3(0.2f)});
    // The desk, with a panel in the front of it, and the book.
    const vec3 d(0, 0.325f, -6.18f);
    block(solid, d + vec3(-0.46f, 0, -0.24f), d + vec3(0.46f, 0.92f, 0.16f), body, paint, wet, 0.006f);
    for (float y : {0.0f, 0.80f}) block(solid, d + vec3(-0.50f, y, -0.26f), d + vec3(0.50f, y + 0.11f, 0.20f), body, paint * 0.95f, wet, 0.010f);
    for (float x : {-0.46f, 0.36f}) block(solid, d + vec3(x, 0.10f, 0.15f), d + vec3(x + 0.10f, 0.81f, 0.185f), body, paint * 0.95f, wet, 0.004f);
    slab(solid, d + vec3(-0.54f, 0.925f, 0.22f), {1.08f, 0, 0}, {0, 0.09f, -0.50f}, 0.030f, timber, wood, wet);
    boxes_.push_back({d + vec3(-0.5f, 0, -0.26f), d + vec3(0.5f, 0.97f, 0.2f), high_ ? vec3(0.4f, 0.38f, 0.32f) : vec3(0.15f)});
    const mat4 top = place(d + vec3(0, 0.972f, -0.02f), 0, vec3(1), 0.178f);
    if (high_) {
        for (float s : {-1.0f, 1.0f}) {
            solid.add(sheet(6, 16, [s](float u, float v) { return vec3(s * 0.215f * v, 0.018f + 0.030f * std::sin(std::min(v * 2.6f, PI * 0.5f)) * (1 - 0.35f * v) * (v > 0 ? 1.0f : 0.0f), 0.15f - 0.30f * u); }).smooth().paint(M_PAPER, vec3(0.86f, 0.80f, 0.64f), 0.2f), top);
            solid.add(box({0.225f, 0.030f, 0.31f}, 0.003f).paint(M_PAPER, vec3(0.70f, 0.62f, 0.45f), 0.2f), top * place({s * 0.112f, 0.015f, 0}));
        }
        solid.add(box({0.48f, 0.010f, 0.335f}, 0.003f).paint(M_LEATHER, vec3(0.10f, 0.07f, 0.06f), 0.3f), top);
        lean("word", d + vec3(0, 1.0f, 0), 0.40f, 1.9f, d + vec3(0.02f, 1.62f, 0.42f));
    } else {
        // It has gone back to being mud and trees.
        solid.add(sheet(30, 30, [](float u, float v) {
            const vec2 q(2 * v - 1, 2 * u - 1);
            const float r = std::max(std::abs(q.x), std::abs(q.y));
            return vec3(q.x * 0.225f * (1 + 0.05f * noise3(vec3(q * 3.0f, 1))), 0.085f * ss(1.0f, 0.80f, r) + 0.022f * fbm(vec3(q * 2.4f, 7), 3), -q.y * 0.165f * (1 + 0.05f * noise3(vec3(q * 3.0f, 2))));
        }).smooth().paint(M_SILT, vec3(1.05f, 0.98f, 0.85f), 0.6f), top);
        look("bible", d + vec3(0, 1.0f, 0), 0.40f, 1.9f);
        for (int k = 0; k < 12; ++k) hangWeed(solid, d + vec3(rng.range(-0.5f, 0.5f), 0.92f, 0.23f), rng.range(0.1f, 0.6f), rng.range(0.012f, 0.035f), rng.next());
    }
    // KEEPERS OF THE WELL. Black, with the names in white.
    const auto panel = [&](float x0, float x1, float y0, float y1, vec3 face) {
        block(solid, {x0, y0, kBack}, {x1, y1, kBack + 0.035f}, body, face, 0.4f);
        for (float y : {y0, y1}) block(solid, {x0 - 0.05f, y - 0.04f, kBack}, {x1 + 0.05f, y + 0.04f, kBack + 0.055f}, timber, wood * 0.8f, wet, 0.006f);
        for (float x : {x0, x1}) block(solid, {x - 0.04f, y0, kBack}, {x + 0.04f, y1, kBack + 0.052f}, timber, wood * 0.8f, wet, 0.006f);
    };
    const float on = kBack + 0.0375f;
    const vec3 white = high_ ? vec3(0.86f, 0.82f, 0.68f) : vec3(0.66f, 0.64f, 0.55f);
    panel(-3.92f, -2.02f, 1.00f, 2.92f, high_ ? vec3(0.030f, 0.032f, 0.030f) : vec3(0.075f, 0.080f, 0.075f));
    decals.push_back({"KEEPERS OF THE WELL", place({-3.80f, 2.70f, on}), 0.104f, white});
    const char* const keepers[][2] = {{"J. Harken", "1741"}, {"Mercy Harken", "1763"}, {"S. Metcalf", "1788"}, {"Thankful Dow", "1802"}, {"Abel Hale", "1819"}, {"R. Hale", "1846"}, {"Submit Hale", "1861"}, {"M. Hale", "1889"}, {"E. Hale", "1915"}};
    for (int k = 0; k < 9; ++k) {
        const float y = 2.47f - 0.163f * static_cast<float>(k);
        decals.push_back({keepers[k][0], place({-3.74f, y, on}), 0.098f, white});
        decals.push_back({keepers[k][1], place({-2.44f, y, on}), 0.098f, white});
    }
    lean("keepers", {-2.97f, 1.79f, kBack + 0.04f}, 0.85f, 2.6f, {-2.93f, 1.80f, kBack + 2.09f});
    // Where the hymn numbers go: slats, and cards dropped in behind them. The marks beside them are chalk.
    panel(2.20f, 3.74f, 1.14f, 2.80f, high_ ? vec3(0.055f, 0.045f, 0.035f) : vec3(0.080f, 0.076f, 0.068f));
    const struct { const char* day; int heads; } days[] = {{"3  2  19", 4}, {"9  28  19", 9}, {"9  9  28", 27}, {"9  16  28", 31}, {"9  30  28", 38}, {"10  7  28", 43}};
    for (int r = 0; r < 6; ++r) {
        const float y = 2.545f - 0.262f * static_cast<float>(r);
        block(solid, {2.24f, y - 0.052f, kBack + 0.03f}, {3.70f, y - 0.026f, kBack + 0.058f}, timber, wood * 0.9f, wet, 0.003f);
        block(solid, {2.27f, y - 0.03f, kBack + 0.03f}, {2.86f, y + 0.135f, kBack + 0.042f}, M_PAPER, high_ ? vec3(0.80f, 0.75f, 0.60f) : vec3(0.52f, 0.48f, 0.36f), -0.5f);
        decals.push_back({days[r].day, place({2.305f, y + 0.022f, kBack + 0.0445f}), 0.074f, vec3(0.010f)});
        for (int k = 0; k < days[r].heads; ++k) {
            const int five = k / 5, one = k % 5;
            const float w = 0.0150f, x = 2.905f + 0.0885f * static_cast<float>(five), j = 0.004f * noise3(vec3(k * 1.7f, r * 3.1f, 2)), z = kBack + 0.037f;
            const vec3 a = one < 4 ? vec3(x + w * static_cast<float>(one) + j, y - 0.018f, z) : vec3(x - 0.012f, y + 0.012f + j, z), b = one < 4 ? vec3(x + w * static_cast<float>(one) - j, y + 0.112f + j, z) : vec3(x + 0.058f, y + 0.085f, z);
            rod(solid, {a, b}, 0.0036f, M_PAPER, vec3(0.95f, 0.93f, 0.86f) * (high_ ? 1.0f : 0.8f), -0.5f, 5);
        }
    }
    lean("hymns", {2.97f, 1.79f, kBack + 0.04f}, 0.80f, 2.6f, {2.95f, 1.86f, kBack + 1.84f});
}

// ---------------------------------------------------------------- what else a meetinghouse gathers in two hundred years

void MeetingPlace::buildRest() {
    Rng rng(1802);
    const auto stood = [&](const Mesh& m, const mat4& at, uint32_t seed) { solid.add(high_ ? m : drowned(m, seed), at); };
    // Every pew is somebody's: a number on the end of it, paid for by the year.
    for (int r = 0; r < kRows; ++r)
        for (float s : {-1.0f, 1.0f}) {
            const mat4 at = place({s * (kAisle - 0.0185f), 0.50f, kLastRow - kRowStep * r - 0.07f}, -s * PI / 2, vec3(1), 0, high_ || rng.f() < 0.7f ? 0.0f : 0.5f);
            if (!high_ && rng.f() < 0.15f) continue;
            solid.add(lathe({{0.0f, 0.004f}, {0.8f, 0.004f}, {1.0f, 0.0015f}, {1.0f, 0.0f}}, 26).paint(M_ENAMEL, high_ ? vec3(0.62f, 0.58f, 0.46f) : vec3(0.34f, 0.32f, 0.25f), 0.2f), at * place({}, 0, {0.046f, 1, 0.034f}, PI / 2));
            const std::string number = std::to_string(2 * (kRows - 1 - r) + (s < 0 ? 1 : 2));
            decals.push_back({number, at * place({number.size() > 1 ? -0.0225f : -0.0110f, -0.015f, 0.0056f}), 0.042f, vec3(0.018f), Face::Smith});
        }
    // The two corners at the back: a stove, and something to sing to.
    {
        const vec3 s(-2.95f, 0, 4.75f);
        solid.add(boxStove(high_ ? vec3(0.22f, 0.21f, 0.20f) : vec3(0.60f, 0.47f, 0.40f)), place(s - vec3(0, high_ ? 0.0f : 0.03f, 0), 0, vec3(1), high_ ? 0.0f : 0.05f));
        const vec3 pipe = s + vec3(0.24f, 0.67f, 0), iron = high_ ? vec3(0.20f) : vec3(0.55f, 0.42f, 0.35f);
        if (high_) solid.add(tube({pipe, {pipe.x, 3.55f, pipe.z}, {pipe.x, 3.72f, pipe.z - 0.17f}, {pipe.x, 3.72f, kFront - 0.6f}, {pipe.x, 3.72f, kFront + 0.1f}}, {0.066f}, 16, false).paint(M_IRON, iron, 0.4f));
        else {
            solid.add(tube({pipe, pipe + vec3(0.02f, 0.75f, 0.03f)}, {0.066f}, 16, false).paint(M_IRON, iron, 0.5f));
            solid.add(tube({{-3.95f, 0.10f, 3.55f}, {-2.45f, 0.09f, 3.80f}}, {0.066f}, 16, false).paint(M_IRON, iron, 0.5f));
        }
        blocks.push_back({s.x - 0.62f, s.z - 0.26f, s.x + 0.46f, s.z + 0.26f});
        boxes_.push_back({s + vec3(-0.40f, 0.22f, -0.18f), s + vec3(0.40f, 0.62f, 0.18f), vec3(0.03f)});
        for (int k = 0; k < (high_ ? 9 : 3); ++k) solid.add(tube({vec3(-0.22f, 0, 0), vec3(0.22f, 0, 0)}, {rng.range(0.035f, 0.055f)}, 9).paint(M_WOOD, (high_ ? vec3(0.55f, 0.42f, 0.30f) : kDarkWood) * rng.range(0.7f, 1.1f), 0.4f), place({-3.95f + rng.range(-0.02f, 0.02f), 0.05f + 0.085f * (k / 3), 4.42f + 0.10f * (k % 3) + 0.03f * (k / 3 % 2)}, rng.range(-0.1f, 0.1f)));
    }
    stood(reedOrgan(5), place({2.86f, high_ ? 0.0f : -0.03f, kFront - 0.03f}, PI + (high_ ? 0.0f : 0.07f), vec3(1), 0, high_ ? 0.0f : 0.03f), 31);
    solid.add(high_ ? chair(false) : drowned(chair(false), 9), high_ ? place({2.86f, 0, kFront - 0.98f}, PI) : place({2.35f, 0.24f, kFront - 1.25f}, 1.9f, vec3(1), PI / 2 - 0.12f));
    blocks.push_back({2.86f - 0.62f, kFront - 0.64f, 2.86f + 0.62f, kFront + 0.2f});
    boxes_.push_back({{2.28f, 0, kFront - 0.60f}, {3.44f, 1.0f, kFront}, vec3(0.05f, 0.035f, 0.02f)});
    // Where the elders sat to look back at everybody.
    for (float x : {-1.12f, 1.12f}) {
        if (!high_ && x > 0) solid.add(drowned(chair(false), 14), place({x + 0.1f, 0.50f, -6.50f}, 0.7f, vec3(1.12f), PI / 2 - 0.05f, 0.3f));
        else stood(chair(false), place({x, 0.326f, -6.62f}, 0.10f * -x, vec3(1.12f, 1.2f, 1.12f)), 12);
    }
    // Marble, let into the wall by the stove.
    {
        const mat4 at = place({-kX + 0.028f, 2.02f, 3.78f}, PI / 2);
        solid.add(stoneBlock({0.92f, 1.10f, 0.05f}, 0.02f, 0.0015f, 1865, 8).paint(M_STONE, high_ ? vec3(1.15f, 1.14f, 1.08f) : vec3(0.88f, 0.88f, 0.80f), 0.4f), at);
        solid.add(stoneBlock({1.04f, 0.09f, 0.10f}, 0.03f, 0.002f, 1866, 6).paint(M_STONE, vec3(1.0f), 0.4f), at * place({0, 0.585f, 0.015f}));
        solid.add(stoneBlock({1.00f, 0.07f, 0.09f}, 0.03f, 0.002f, 1867, 6).paint(M_STONE, vec3(1.0f), 0.4f), at * place({0, -0.575f, 0.010f}));
        const struct { const char* words; float x, y, tall; } cut[] = {
            {"HARKEN", -0.185f, 0.400f, 0.092f}, {"TO HER SONS", -0.190f, 0.300f, 0.056f}, {"1861 \xE2\x80\x93 1865", -0.150f, 0.205f, 0.056f},
            {"ASA HALE", -0.385f, 0.080f, 0.041f}, {"ANTIETAM", 0.020f, 0.080f, 0.041f}, {"JAS. HARKEN", -0.385f, -0.005f, 0.041f}, {"COLD HARBOR", 0.020f, -0.005f, 0.041f},
            {"WM. METCALF", -0.385f, -0.090f, 0.041f}, {"REAM'S STATION", 0.020f, -0.090f, 0.041f}, {"EBEN DOW", -0.385f, -0.175f, 0.041f}, {"ANDERSONVILLE", 0.020f, -0.175f, 0.041f},
            {"NONE WAS FORGOTTEN", -0.290f, -0.330f, 0.050f}, {"WHILE THERE WAS ONE TO TELL IT", -0.290f, -0.415f, 0.032f}};
        for (const auto& c : cut) decals.push_back({c.words, at * place({c.x, c.y, 0.0335f}), c.tall, vec3(0.010f), Face::Serif});  // clear of the bumps in the stone
        lean("marble", {-kX + 0.05f, 2.02f, 3.78f}, 0.60f, 1.9f, {-kX + 1.18f, 2.00f, 3.79f});
    }
    if (high_) {
        // They came in out of the rain, one time, and hung up their things.
        const vec3 rail(1.86f, 1.74f, kFront - 0.012f);
        solid.add(::hooks(5, 0.19f), place(rail, PI));
        solid.add(coat(Coat::Wool, vec3(0.13f, 0.12f, 0.12f), 21), place(rail + vec3(0.36f, -0.03f, -0.085f), PI + 0.05f, {0.96f, 1.02f, 0.9f}));
        solid.add(coat(Coat::Wool, vec3(0.22f, 0.13f, 0.10f), 22), place(rail + vec3(0.0f, -0.03f, -0.085f), PI - 0.04f, {0.84f, 0.94f, 0.85f}));
        solid.add(scarf(vec3(0.30f, 0.30f, 0.33f), 3), place(rail + vec3(-0.20f, -0.02f, -0.06f), PI));
        for (vec3 u : {vec3(1.52f, 0.02f, 0.10f), vec3(1.60f, -0.10f, 0.22f)}) {  // umbrellas, in the corner
            const mat4 at = place({u.x, 0.02f, kFront - 0.17f}, u.z * 5, vec3(1), -0.16f, u.y);
            solid.add(tube({{0, 0, 0}, {0, 0.12f, 0}, {0, 0.60f, 0}, {0, 0.66f, 0}}, {0.006f, 0.022f, 0.034f, 0.010f}, 12).paint(M_CLOTH, vec3(0.045f), 0.4f), at);
            solid.add(tube({{0, 0.64f, 0}, {0, 0.84f, 0}, {0.012f, 0.885f, 0}, {0.040f, 0.895f, 0}, {0.060f, 0.870f, 0}}, {0.0075f}, 9).paint(M_VARNISH, kPine * 0.45f, 0.2f), at);
        }
        blocks.push_back({1.36f, kFront - 0.24f, 2.26f, kFront + 0.2f});
        // Left on the seats: palm fans, for August, and somebody's mending.
        for (vec4 f : {vec4(-2.35f, 1.0f, 0.6f, 0), vec4(1.25f, 2.0f, -0.9f, 0), vec4(2.75f, 0.0f, 2.1f, 0), vec4(-1.35f, 4.0f, 1.5f, 0)}) {
            const mat4 at = place({f.x, kSeat + 0.050f, kLastRow - kRowStep * f.y}, f.z);
            solid.add(sheet(10, 26, [](float u, float v) { const float a = 2 * PI * v, r = 0.115f * u * (1 + 0.05f * std::sin(a * 13)); return vec3(r * std::cos(a), 0.004f + 0.004f * std::sin(a * 13) * u, r * std::sin(a) * 1.12f); }).smooth().paint(M_CANVAS, vec3(0.62f, 0.50f, 0.28f)), at);
            rod(solid, {vec3(at * vec4(0, 0.006f, 0.05f, 1)), vec3(at * vec4(0, 0.006f, 0.27f, 1))}, 0.0065f, M_WOOD, vec3(0.50f, 0.40f, 0.26f), 0, 7);
        }
        solid.add(basket(8), place({-2.95f, kSeat + 0.034f, kLastRow - kRowStep * 3}, 0.4f, vec3(0.72f)));
    }
    // ---- and on the outside of it
    const float out = kX + kWall + 0.045f, front = kFront + kWall + 0.045f;
    const vec3 green = high_ ? vec3(0.085f, 0.125f, 0.095f) : vec3(0.16f, 0.185f, 0.155f);
    uint32_t seed = 400;
    const auto pair = [&](vec3 sill, float yaw, float half, float high) {  // thrown back against the wall, either side
        for (float s : {-1.0f, 1.0f}) {
            ++seed;
            const float lost = high_ ? 1.0f : rng.f();
            if (lost < 0.26f) continue;
            const bool hangs = lost < 0.42f;
            const mat4 at = place(sill, yaw) * place({s * (half + 0.035f), 0, 0}, 0, {s, 1, 1});
            solid.add(shutter(0.50f, high, green * rng.range(0.85f, 1.1f), !high_, seed), at * place({0, hangs ? -0.10f : 0.0f, hangs ? 0.03f : 0.0f}, 0, vec3(1), 0, hangs ? -0.085f : 0.0f));
        }
    };
    for (float z : kWindows) pair({-out, 1.15f, z}, -PI / 2, 0.58f, 3.0f), pair({out, 1.15f, z}, PI / 2, 0.58f, 3.0f);
    for (float x : {-2.85f, 2.85f}) pair({x, 1.15f, front}, 0, 0.50f, 2.8f);
    // Painted boards last longer than paper: when to come.
    {
        const mat4 at = place({-1.22f, 1.62f, front + 0.012f}, 0, vec3(1), 0, high_ ? 0.0f : 0.05f);
        const vec3 white = high_ ? vec3(0.80f, 0.77f, 0.66f) : vec3(0.42f, 0.40f, 0.34f);
        solid.add(box({0.56f, 0.74f, 0.024f}, 0.004f).paint(M_WOOD, high_ ? vec3(0.055f, 0.065f, 0.060f) : vec3(0.13f, 0.14f, 0.125f), 0.4f), at);
        for (float s : {-1.0f, 1.0f}) {
            solid.add(box({0.64f, 0.045f, 0.044f}, 0.005f).paint(M_WOOD, high_ ? kPaint * 0.8f : kGrayWood * 0.6f, 0.5f), at * place({0, 0.375f * s, 0.006f}));
            solid.add(box({0.045f, 0.79f, 0.044f}, 0.005f).paint(M_WOOD, high_ ? kPaint * 0.8f : kGrayWood * 0.6f, 0.5f).grain(Mesh::Up), at * place({0.290f * s, 0, 0.006f}));
        }
        const struct { const char* words; float x, y, tall; } lines[] = {{"LORD'S DAY", -0.190f, 0.210f, 0.066f}, {"10 and 2", -0.118f, 0.105f, 0.058f}, {"WEDNESDAY", -0.195f, -0.020f, 0.062f}, {"at Lamplight", -0.170f, -0.115f, 0.056f}, {"COME AND BE HEARD", -0.235f, -0.270f, 0.046f}};
        for (const auto& l : lines) decals.push_back({l.words, at * place({l.x, l.y, 0.0135f}), l.tall, white, Face::Smith});
    }
    // For mud, and for horses.
    solid.add(box({0.30f, 0.05f, 0.010f}, 0.002f).paint(M_IRON, kIron, 0.5f), place({-1.05f, 0.115f, kPorch - 0.16f}));
    for (float s : {-1.0f, 1.0f}) rod(solid, {{-1.05f + 0.15f * s, 0.0f, kPorch - 0.16f}, {-1.05f + 0.15f * s, 0.17f, kPorch - 0.16f}, {-1.05f + 0.18f * s, 0.20f, kPorch - 0.16f}}, 0.009f, M_IRON, kIron, 0.5f, 7);
}

// ---------------------------------------------------------------- outside

Valley MeetingPlace::valley() const {
    return {[this](vec2 p) { return ground.contains(p) ? ground.height(p) : lie(p); }, {-134, -134}, {134, 134}, {-11, -48, 13, 26}, kShore - broadGround({0, -140}) - 0.34f, 82};
}

void MeetingPlace::buildYard() {
    Rng rng(1928);
    const auto on = [&](float x, float z, float sink = 0) { return vec3(x, (ground.contains({x, z}) ? groundAt({x, z}) : lie({x, z})) - sink, z); };
    const auto wall = [&](vec2 a, vec2 b, float high) {
        const float len = glm::distance(a, b), yaw = std::atan2(-(b.y - a.y), b.x - a.x);
        for (float t = 0; t < len; t += 0.43f) {
            const vec2 p = glm::mix(a, b, t / len);
            const float tall = high * (high_ ? 1.0f : 0.75f + 0.45f * noise3(vec3(p * 0.6f, 3)));
            for (int c = 0; c * 0.23f < tall; ++c) {
                const float g = rng.range(0.55f, 0.95f);
                solid.add(stoneBlock({rng.range(0.40f, 0.58f), 0.25f, rng.range(0.34f, 0.46f)}, 0.45f, 0.06f, rng.next(), high_ ? 4 : 5).paint(M_STONE, vec3(g, g, g * 0.95f), 0.65f), place(on(p.x, p.y) + vec3(rng.range(-0.04f, 0.04f), 0.02f + 0.22f * c, 0), yaw + rng.range(-0.12f, 0.12f), vec3(1), 0, rng.range(-0.06f, 0.06f)));
            }
            if (!high_)
                for (int k = 0; k < 2; ++k) hangWeed(solid, on(p.x + rng.range(-0.2f, 0.2f), p.y + rng.range(-0.2f, 0.2f)) + vec3(p.x < 0 ? 0.2f : -0.2f, tall + 0.08f, 0), rng.range(0.15f, 0.5f), rng.range(0.03f, 0.06f), rng.next());
            pillars.push_back({p.x, p.y, 0.30f});
        }
    };
    if (!high_) {
        Barriers bars(*this, 53);
        bars.farmGate({-1.45f, 22.7f}, {4.75f, 22.7f});
        bars.wall({{-1.6f, 23.0f}, {-1.4f, 14.0f}, {-8.3f, 12.5f}, {-8.3f, -10.5f}, {4.0f, -13.5f}, {0.4f, -28.5f}, {0.2f, -37.5f}}, 1.0f, true);
        bars.wall({{5.0f, 23.0f}, {5.4f, 12.8f}, {9.9f, 5.0f}, {9.9f, -12.0f}, {5.9f, -30.0f}, {5.9f, -37.5f}}, 1.0f, true);
    } else {
        Barriers(*this, 54).farmGate({-1.45f, 22.7f}, {4.75f, 22.7f});  // shut, then as now
        wall({-8.3f, 12.5f}, {-8.3f, -10.5f}, 0.80f);
        wall({-8.3f, 12.5f}, {-1.4f, 14.0f}, 0.80f);
        wall({-1.4f, 14.0f}, {-1.6f, 22.8f}, 0.80f);
        wall({5.0f, 22.8f}, {5.4f, 12.8f}, 0.75f);
        wall({5.4f, 12.8f}, {9.9f, 5.0f}, 0.75f);
        wall({9.9f, 5.0f}, {9.9f, -12.0f}, 0.80f);
        wall({9.9f, -12.0f}, {5.9f, -30.0f}, 0.75f);
        wall({5.9f, -30.0f}, {5.9f, -36.5f}, 0.75f);
        wall({-8.3f, -10.5f}, {4.0f, -13.5f}, 0.70f);
        wall({4.0f, -13.5f}, {0.4f, -28.5f}, 0.70f);
        wall({0.4f, -28.5f}, {0.2f, -36.5f}, 0.70f);
    }
    // The burying ground. Most of the stones went up to the ridge with whoever was under them.
    const vec2 left[] = {{-7.55f, -5.9f}, {-6.15f, 5.4f}, {-7.45f, 1.9f}, {-6.10f, -1.6f}};
    for (vec2 s : left) {
        Mesh m = stoneBlock({0.52f, 1.05f, 0.09f}, 0.10f, 0.010f, rng.next(), 10);
        for (Vertex& v : m.v)
            if (v.p.y > 0.2f) v.p.y -= 1.1f * v.p.x * v.p.x * ss(0.2f, 0.5f, v.p.y);
        solid.add(m.smooth().paint(M_STONE, vec3(0.42f, 0.44f, 0.47f), 0.6f), place(on(s.x, s.y - 1.05f) + vec3(0, 0.34f, 0), rng.range(-0.1f, 0.1f), vec3(1), high_ ? 0.0f : rng.range(-0.22f, 0.22f), high_ ? 0.0f : rng.range(-0.12f, 0.12f)));
        pillars.push_back({s.x, s.y - 1.05f, 0.20f});
    }
    for (vec3 h : {vec3(-3.7f, 10.6f, 0.05f), vec3(-3.95f, 13.0f, -0.06f), vec3(4.85f, 10.2f, 0.04f)}) {  // hitching posts, granite, each with its ring
        const vec3 p = on(h.x, h.y, 0.25f);
        solid.add(stoneBlock({0.17f, 1.35f, 0.17f}, 0.08f, 0.012f, rng.next(), 8).paint(M_STONE, vec3(0.86f), 0.6f), place(p + vec3(0, 0.67f, 0), h.z * 9, vec3(1), h.z, high_ ? 0.0f : h.z * 1.5f));
        std::vector<vec3> ring;
        for (int k = 0; k <= 18; ++k) ring.push_back(p + vec3(0.052f * std::sin(k * PI / 9), 1.10f + 0.052f * std::cos(k * PI / 9), 0.115f + 0.016f * std::cos(k * PI / 9)));
        solid.add(tube(ring, {0.0072f}, 7, false).paint(M_IRON, kIron, 0.5f));
        pillars.push_back({h.x, h.y, 0.14f});
    }
    if (!high_) {
        // The state numbered them, so as to put them back in the same order. Two of the diggers left their spades.
        int number = 14;
        for (int r = 0; r < 2; ++r)
            for (int k = 0; k < 5; ++k, ++number) {
                if (rng.f() < 0.18f) continue;
                const vec3 p = on(-6.15f - 1.25f * r + 0.46f, -5.2f + 2.35f * k + 0.4f * r - 0.62f, 0.12f);
                const mat4 at = place(p, 0.9f + rng.range(-0.4f, 0.4f), vec3(1), rng.range(-0.12f, 0.12f), rng.range(-0.22f, 0.22f));
                solid.add(box({0.045f, 0.62f, 0.022f}, 0.003f).paint(M_WOOD, kGrayWood * 0.7f, 0.6f).grain(Mesh::Up), at * place({0, 0.31f, 0}));
                solid.add(box({0.13f, 0.088f, 0.004f}, 0.0015f).paint(M_ENAMEL, vec3(0.44f, 0.42f, 0.35f), 0.4f), at * place({0, 0.545f, 0.0135f}));
                decals.push_back({std::to_string(number), at * place({-0.030f, 0.522f, 0.0162f}), 0.062f, vec3(0.03f), Face::Type});
            }
        solid.add(drowned(::shovel(), 3), place(on(-7.05f, -3.9f, 0.10f), 0.5f, vec3(1), 0.22f, 0.10f));
        solid.add(drowned(::shovel(), 4), place(on(-5.35f, 2.3f, -0.05f), 1.1f, vec3(1), PI / 2 - 0.08f));
    }
    if (!high_) look("graves", on(-6.8f, 0.2f), 1.6f, 3.6f, false);
    // Trees.
    for (vec3 t : {vec3(-6.9f, 9.2f, 0.42f), vec3(7.0f, 13.6f, 0.36f), vec3(-5.6f, -11.0f, 0.40f), vec3(8.6f, -16.5f, 0.36f), vec3(-0.8f, -22.5f, 0.38f), vec3(-1.6f, -38.0f, 0.44f), vec3(8.4f, -36.5f, 0.42f), vec3(12.6f, 9.5f, 0.38f)}) {
        drownedTree(solid, on(t.x, t.y, 0.3f), glm::normalize(vec3(rng.range(-0.12f, 0.12f), 1, rng.range(-0.12f, 0.12f))), t.z, t.z * 8.0f, 4, rng.next());
        pillars.push_back({t.x, t.y, t.z + 0.02f});
    }
    if (high_) {
        for (int k = 0; k < 260; ++k) {
            const float z = rng.range(-37, 20), side = rng.f() < 0.5f ? -1.0f : 1.0f, x = roadX(z) + side * rng.range(1.9f, 4.6f);
            if (std::abs(x) < kX + 0.6f && z > kBack - 0.6f && z < kPorch + 1.5f) continue;
            const vec3 p = on(x, z, 0.05f);
            const float len = rng.range(0.25f, 1.3f), lean = rng.range(0.1f, 0.4f);
            solid.add(ribbon({p, p + vec3(lean * 0.2f, len * 0.35f, 0), p + vec3(lean * 0.6f, len * 0.7f, 0.05f), p + vec3(lean * 1.2f, len, 0.1f)}, rng.range(0.03f, 0.08f), {0, 0, 1}, rng.next()).paint(M_WEED, vec3(0.7f, 0.9f, 0.7f), 0.8f));
        }
        // Somebody has put lanterns out along the road.
        for (vec2 l : {vec2(4.95f, 8.6f), vec2(4.2f, -16.0f), vec2(1.3f, -29.6f)}) {
            const vec3 p = on(l.x, l.y, 0.2f), head = p + vec3(0.26f, 2.05f, 0);
            block(solid, p + vec3(-0.05f, 0, -0.05f), p + vec3(0.05f, 2.35f, 0.05f), M_WOOD, kPaint * 0.8f, 0.5f, 0.006f);
            rod(solid, {p + vec3(0, 2.28f, 0), p + vec3(0.27f, 2.28f, 0), p + vec3(0.26f, 2.20f, 0)}, 0.010f, M_IRON, vec3(0.25f), 0.4f);
            for (float y : {-0.13f, 0.11f}) solid.add(lathe({{0.0f, 0.03f}, {0.075f, 0.02f}, {0.080f, 0.0f}, {0.0f, 0.0f}}, 14).paint(M_IRON, vec3(0.25f), 0.4f), place(head + vec3(0, y, 0)));
            for (int k = 0; k < 4; ++k) rod(solid, {head + vec3(0.068f * std::cos(k * PI / 2), -0.12f, 0.068f * std::sin(k * PI / 2)), head + vec3(0.068f * std::cos(k * PI / 2), 0.12f, 0.068f * std::sin(k * PI / 2))}, 0.005f, M_IRON, vec3(0.25f), 0.4f, 5);
            solid.add(lathe({{0.0f, 0.10f}, {0.012f, 0.055f}, {0.020f, 0.0f}, {0.012f, -0.05f}, {0.0f, -0.07f}}, 12).paint(M_GLOW, vec3(1.0f, 0.55f, 0.18f), 0.40f), place(head));
            lights.push_back(vec4(head, 0));
            pillars.push_back({l.x, l.y, 0.10f});
            if (glows.size() < 2) glows.push_back({head, vec3(0.62f, 0.32f, 0.10f), false, -1});
        }
    }
}

void MeetingPlace::buildHill() {
    Rng rng(1900);
    const auto on = [&](float x, float z, float sink = 0) { return vec3(x, (ground.contains({x, z}) ? groundAt({x, z}) : lie({x, z})) - sink, z); };
    const float sill = lie({kHale.x, kHale.y - 1}) + 0.34f;
    hale = {kHale.x, sill + 1.0f, kHale.y};
    // The doorstep is the one thing that is there both times.
    solid.add(stoneBlock({1.5f, 0.24f, 0.60f}, 0.12f, 0.018f, 91, 9).paint(M_STONE, vec3(0.95f), 0.6f), place({kHale.x, sill - 0.16f, kHale.y + 0.42f}));
    if (high_) {
        Framed f;
        f.w = 6.4f, f.d = 5.2f, f.high = 2.75f, f.peak = 2.1f;
        f.gableFront = false, f.fresh = true, f.lost = 0, f.roofLost[0] = f.roofLost[1] = 0;
        f.paint = kPaint;
        f.front = {{2.72f, 0, 3.68f, 2.1f}, {0.85f, 0.85f, 1.80f, 2.25f}, {4.60f, 0.85f, 5.55f, 2.25f}};
        const mat4 at = place({kHale.x - 3.2f, sill, kHale.y});
        solid.add(framed(f, 77), at);
        solid.add(doorLeaf(0.94f, 2.07f, vec3(0.20f, 0.30f, 0.26f)), at * place({2.73f, 0.01f, 0.06f}));
        for (float x : {0.85f, 4.60f}) solid.add(box({0.94f, 1.38f, 0.006f}).paint(M_GLOW, vec3(1.0f, 0.60f, 0.24f), x > 4 ? 0.055f : 0.014f), at * place({x + 0.475f, 1.55f, -0.02f}));
        const vec3 flame(at * vec4(5.05f, 1.25f, 0.02f, 1));
        solid.add(lathe({{0.0f, 0.14f}, {0.018f, 0.07f}, {0.028f, 0.0f}, {0.0f, -0.03f}}, 12).paint(M_GLOW, vec3(1.0f, 0.62f, 0.25f), 0.7f), place(flame));
        lights.insert(lights.begin(), vec4(flame, 0));
        glows.push_back({flame + vec3(0, 0.1f, 0.7f), vec3(1.3f, 0.72f, 0.26f), false, -1});
        solid.add(chimney(5.9f, 5, 4), at * place({3.2f, 0, -2.6f}, PI / 2));
        // Down the hill, every window in Harken.
        for (vec3 w : {vec3(-6, 1.2f, 33), vec3(-8.2f, 1.2f, 34), vec3(8, 0.8f, 38), vec3(10.5f, 0.8f, 40), vec3(-5, 2.6f, 50), vec3(-11, 0.4f, 52), vec3(4.8f, 0.2f, 60), vec3(12, -0.4f, 66), vec3(-3, -0.8f, 74)}) lights.push_back({w.x, lie({w.x, w.z}) + 1.6f + w.y * 0.3f, w.z, 0});
        return;
    }
    // A cellar hole: field stone round three sides of nothing, and a hearth.
    for (int c = 0; c < 6; ++c) {
        const float y = sill - 0.22f - 0.26f * c;
        const auto row = [&](vec2 a, vec2 b) {
            const float len = glm::distance(a, b), yaw = std::atan2(-(b.y - a.y), b.x - a.x);
            for (float t = 0; t < len;) {
                const float w = rng.range(0.4f, 0.8f), g = rng.range(0.55f, 0.9f);
                if (c > 0 || rng.f() < 0.7f) solid.add(stoneBlock({w, 0.27f, 0.45f}, 0.35f, 0.05f, rng.next(), 5).paint(M_STONE, vec3(g), 0.7f), place({glm::mix(a.x, b.x, std::min(1.0f, (t + w / 2) / len)), y, glm::mix(a.y, b.y, std::min(1.0f, (t + w / 2) / len))}, yaw));
                t += w;
            }
        };
        const float x0 = kHale.x - 3.1f, x1 = kHale.x + 3.1f, z0 = kHale.y - 5.4f, z1 = kHale.y - 0.35f;
        row({x0, z1}, {x1, z1}), row({x0, z0}, {x1, z0}), row({x0, z0}, {x0, z1}), row({x1, z0}, {x1, z1});
    }
    solid.add(chimney(4.6f, 5, 5), place({kHale.x, sill - 1.3f, kHale.y - 2.95f}, PI / 2, vec3(1), 0, 0.03f));
    for (int k = 0; k < 5; ++k) beam(solid, {kHale.x + rng.range(-2.6f, 2.6f), sill - 1.5f, kHale.y - rng.range(1.0f, 4.6f)}, {kHale.x + rng.range(-2.6f, 2.6f), sill - rng.range(0.1f, 0.9f), kHale.y - rng.range(1.0f, 4.6f)}, 0.08f, M_WOOD, kDarkWood);
    look("cellar", {kHale.x, sill, kHale.y - 0.5f}, 2.2f, 11.0f, false);

    // Down the hill: the school, and the top of the street. The lake has the rest.
    struct Spot { float x, z, yaw; House h; };
    const Spot town[] = {
        {-5.5f, 47, 0.05f, {7.6f, 9.4f, 3.3f, 2.4f, 0.15f, 0.55f, 3}},
        {13, 38, -1.45f, {6.5f, 8.5f, 3.4f, 2.6f, 0.30f, 0.55f, 3}},
        {-17, 34, 1.3f, {6.0f, 7.5f, 3.0f, 2.4f, 0.42f, 0.70f, 3}},
        {21, 20, -1.2f, {7.0f, 9.0f, 4.2f, 2.8f, 0.34f, 0.60f, 3}},
        {-20, 4, 1.4f, {6.0f, 7.0f, 3.0f, 2.6f, 0.45f, 0.60f, 3}},
        {21, -20, -1.4f, {6.5f, 8.0f, 3.2f, 2.6f, 0.40f, 0.65f, 3}},
    };
    uint32_t seed = 2700;
    for (const Spot& s : town) solid.add(house(s.h, ++seed), place(on(s.x, s.z, 0.35f), s.yaw, vec3(1), 0.015f * noise3(vec3(s.x)), 0.03f * noise3(vec3(s.z))));
    for (vec3 c : {vec3(9, 52, 5.6f), vec3(-13, 58, 5.2f), vec3(-16, -14, 5.4f), vec3(17, 4, 5.6f)}) solid.add(chimney(c.z, ++seed, 4), place(on(c.x, c.y, 0.2f), rng.range(0, 6.3f), vec3(1), 0, rng.range(-0.05f, 0.05f)));
    for (vec3 t : {vec3(-13, 18, 0.40f), vec3(15, 28, 0.36f), vec3(-15, -28, 0.42f), vec3(16, -34, 0.40f), vec3(-24, 22, 0.44f), vec3(2, 34, 0.36f)})
        drownedTree(solid, on(t.x, t.y, 0.3f), glm::normalize(vec3(rng.range(-0.14f, 0.14f), 1, rng.range(-0.14f, 0.14f))), t.z, t.z * 8.0f, 4, rng.next());
    lakeBed(solid, valley(), 1941);
    woods(solid, valley(), 4200, 1930);
    newHarken(solid, lights, valley(), 1936);
    look("downhill", {1.0f, -3.5f, 42}, 7, 60, false);
    look("steeple", {0, 9.6f, kFront}, 1.6f, 14, false);
}

// ---------------------------------------------------------------- what moves

void MeetingPlace::buildLoose() {
    const float wet = high_ ? 0.35f : 0.6f;
    const vec3 rust = kIron * (high_ ? 0.7f : 1.0f);
    const auto hook = [&](Mesh& m, const mat4& at) {  // hangs from the origin, opening toward +x
        std::vector<vec3> way{{0, 0, 0}, {0, -0.035f, 0}};
        for (int k = 0; k <= 10; ++k) way.push_back({0.022f - 0.022f * std::cos(k * PI / 11), -0.040f - 0.024f * std::sin(k * PI / 11), 0});
        way.push_back({0.046f, -0.026f, 0});
        m.add(tube(way, {0.0062f}, 8).paint(M_IRON, rust, 0.4f), at);
        m.add(lathe({{0.0f, 0.014f}, {0.013f, 0.010f}, {0.014f, -0.030f}, {0.0f, -0.034f}}, 9).paint(M_CANVAS, kHemp * 0.7f, 0.3f), at * place({0, 0.026f, 0}));
    };
    const auto rope = [&](Mesh& m, const std::vector<vec3>& way, float r = 0.0125f) { m.add(tube(way, {r}, 8).paint(M_CANVAS, kHemp, 0.3f)); };

    // The bell rope: x and z from the middle of it, y as it hangs. Dark where the hands go.
    {
        Mesh& m = props[BellRope];
        m.add(tube({{0, 1.02f, 0}, {0, 1.14f, 0}, {0, 1.62f, 0}, {0, 1.95f, 0}, {0, 4, 0}, {0, kBell.y, 0}}, {0.018f, 0.0145f, 0.0135f, 0.016f, 0.016f, 0.016f}, 10).paint(M_CANVAS, kHemp * 0.92f, 0.2f));
        for (Vertex& v : m.v) v.tint = vec4(vec3(v.tint) * (1 - 0.45f * ss(1.15f, 1.30f, v.p.y) * ss(1.85f, 1.60f, v.p.y)), 0.2f);
        m.add(ball(0.030f, 12).paint(M_CANVAS, kHemp * 0.8f, 0.2f), place({0, 1.02f, 0}, 0, {1, 1.25f, 1}));
        Mesh& s = props[SlackRope];
        std::vector<vec3> way;
        for (int k = 0; k <= 60; ++k) {
            const float t = k / 60.0f, y = glm::mix(kBell.y, 0.05f, t);
            way.push_back({0.10f * std::sin(t * 7.0f) * ss(0, 0.5f, t) + 0.05f * noise3(vec3(t * 6, 1, 2)), y, 0.08f * std::sin(t * 5.2f + 1) * ss(0, 0.4f, t)});
        }
        const vec3 end = way.back();
        for (int k = 1; k <= 26; ++k) way.push_back(end + vec3(0.13f * std::sin(k * 0.48f), -0.022f + 0.0009f * k, 0.12f * (1 - std::cos(k * 0.48f))) * vec3(1 + 0.015f * k, 1, 1));
        rope(s, way, 0.016f);
        s.add(ball(0.030f, 12).paint(M_CANVAS, kHemp * 0.8f, 0.2f), place(way.back(), 0, {1.25f, 1, 1}));
    }
    // The chest: six boards and some iron, made by somebody who made boats.
    const vec3 oak = high_ ? kPine * 0.24f : kGrayWood * 0.48f;
    const float hx = kChestW / 2, hz = kChestD / 2, t = 0.022f;
    {
        Mesh& m = props[Chest];
        block(m, {-hx, 0, -hz}, {hx, t, hz}, M_WOOD, oak * 0.8f, wet);
        for (float s : {-1.0f, 1.0f}) {
            block(m, {-hx, 0, s * hz - (s > 0 ? t : 0)}, {hx, kChestH, s * hz + (s > 0 ? 0 : t)}, M_WOOD, oak, wet, 0.004f);
            block(m, {s * hx - (s > 0 ? t : 0), 0, -hz + 0.001f}, {s * hx + (s > 0 ? 0 : t), kChestH, hz - 0.001f}, M_WOOD, oak * 0.92f, wet, 0.004f);
            const float x = 0.27f * s;  // straps
            for (float z : {-1.0f, 1.0f}) block(m, {x - 0.022f, 0, z * (hz + 0.003f) - 0.003f}, {x + 0.022f, kChestH, z * (hz + 0.003f) + 0.003f}, M_IRON, rust, 0.4f);
            for (float z : {-1.0f, 1.0f}) block(m, {s * hx - 0.03f, 0.0f, z * hz - 0.03f}, {s * hx + 0.004f * s + 0.026f * (s < 0 ? 1.0f : 0.0f), 0.05f, z * hz + 0.004f * z + (z < 0 ? 0.03f : 0.0f)}, M_IRON, rust, 0.4f);
        }
        std::vector<vec3> bail;  // an iron handle on the back of it
        for (int k = 0; k <= 12; ++k) bail.push_back(kHandle + vec3(-0.055f * std::cos(k * PI / 12), 0.012f - 0.050f * std::sin(k * PI / 12) + 0.030f, -0.010f - 0.012f * std::sin(k * PI / 12)));
        m.add(tube(bail, {0.0065f}, 8).paint(M_IRON, rust, 0.4f));
        Mesh& l = props[ChestLid];  // hinge at the origin, reaching toward +z
        block(l, {-hx - 0.008f, 0, -0.004f}, {hx + 0.008f, 0.026f, kChestD + 0.012f}, M_WOOD, oak * 1.05f, wet, 0.005f);
        for (float z : {0.05f, kChestD - 0.09f}) block(l, {-hx + 0.05f, -0.018f, z}, {hx - 0.05f, 0, z + 0.05f}, M_WOOD, oak * 0.8f, wet);
        for (float s : {-1.0f, 1.0f}) {
            const float x = 0.27f * s;
            block(l, {x - 0.022f, 0.024f, -0.012f}, {x + 0.022f, 0.031f, kChestD + 0.016f}, M_IRON, rust, 0.4f);
            block(l, {x - 0.022f, -0.05f, kChestD + 0.010f}, {x + 0.022f, 0.030f, kChestD + 0.017f}, M_IRON, rust, 0.4f);
        }
    }
    {
        Mesh& m = props[Papers];  // from the inside of the bottom of it
        block(m, {-0.15f, 0.020f, -0.11f}, {0.07f, 0.058f, 0.17f}, M_LEATHER, vec3(0.16f, 0.09f, 0.06f), 0.25f, 0.006f);
        block(m, {-0.143f, 0.026f, -0.103f}, {0.076f, 0.052f, 0.163f}, M_PAPER, vec3(0.70f, 0.60f, 0.42f), 0.2f, 0.002f);
        slab(m, {-0.13f, 0.062f, -0.02f}, {0.18f, 0, 0.01f}, {0, 0, 0.02f}, 0.003f, M_CLOTH, vec3(0.45f, 0.12f, 0.10f), 0.2f);
        for (int k = 0; k < 5; ++k) m.add(sheetOfPaper(0.20f, 0.27f, vec3(0.62f, 0.55f, 0.40f)), place({-0.24f + 0.012f * static_cast<float>(k % 3), 0.003f + 0.003f * static_cast<float>(k), 0.01f}, 0.25f * static_cast<float>(k)));
        const mat4 key = place({0.20f, 0.012f, 0.03f}, 0.6f);
        const vec3 brass = kPine * vec3(1.6f, 1.6f, 1.1f);
        rod(m, {vec3(key * vec4(-0.035f, 0, 0, 1)), vec3(key * vec4(0.035f, 0, 0, 1))}, 0.0042f, M_LEAD, brass, 0.3f, 10);
        std::vector<vec3> bow;
        for (int k = 0; k <= 16; ++k) bow.push_back(vec3(key * vec4(-0.047f + 0.013f * std::cos(k * PI / 8), 0, 0.015f * std::sin(k * PI / 8), 1)));
        m.add(tube(bow, {0.0030f}, 7, false).paint(M_LEAD, brass, 0.3f));
        for (float x : {0.022f, 0.031f}) m.add(box({0.005f, 0.005f, 0.018f}).paint(M_LEAD, brass, 0.3f), key * place({x, 0, 0.011f}));
        props[Pulp] = sheet(26, 34, [&](float u, float v) {
            const vec2 q(glm::mix(-hx + t, hx - t, v), glm::mix(-hz + t, hz - t, u));
            return vec3(q.x, 0.075f + 0.045f * fbm(vec3(q.x * 9, 3, q.y * 9), 4) + 0.02f * noise3(vec3(q.x * 4, 9, q.y * 4)), q.y);
        }).smooth().paint(M_PAPER, vec3(0.30f, 0.27f, 0.20f), 0.95f);
    }
    rod(props[Bar], {{-0.62f, 0, 0}, {0.64f, 0, 0}}, 0.016f, M_IRON, rust, 0.4f, 10);
    props[Bar].add(ball(0.030f, 10).paint(M_IRON, rust, 0.4f), place({0.65f, 0, 0}));
    if (!high_) {  // what it goes through: two staples, let into the floor of the pool either side
        for (float s : {-1.0f, 1.0f}) {
            const float x = kChest.x + s * (hx + 0.045f), top = kDeep + kChestH + 0.075f;
            std::vector<vec3> way{{x, kDeep, kChest.z - 0.045f}, {x, top - 0.04f, kChest.z - 0.045f}};
            for (int k = 0; k <= 8; ++k) way.push_back({x, top - 0.04f + 0.045f * std::sin(k * PI / 8), kChest.z - 0.045f * std::cos(k * PI / 8)});
            way.push_back({x, kDeep, kChest.z + 0.045f});
            solid.add(tube(way, {0.013f}, 8).paint(M_IRON, rust, 0.5f));
        }
    }
    // Eight feet of rope: in a coil, from the ring, from the chest, and from one to the other.
    {
        Mesh& m = props[Coil];
        std::vector<vec3> way;
        for (int k = 0; k <= 150; ++k) {
            const float a = k * 2 * PI / 25, r = 0.125f + 0.012f * std::sin(k * 0.37f) + 0.010f * static_cast<float>(k / 50);
            way.push_back({r * std::cos(a), 0.014f + 0.0125f * a / (2 * PI) + 0.004f * std::sin(k * 0.9f), 0.88f * r * std::sin(a)});
        }
        way.push_back({0.20f, 0.040f, 0.03f}), way.push_back({0.24f, 0.016f, 0.08f});
        rope(m, way);
        hook(m, place({0.245f, 0.014f, 0.085f}, 0.6f, vec3(1), PI / 2));
        hook(m, place({0.02f, 0.10f, 0.09f}, 1.9f, vec3(1), PI / 2 - 0.2f));

        const vec3 ring = kRing + vec3(0, 0.03f, 0.13f), eye = kChest + kHandle + vec3(0, 0, -0.025f), brink(kRing.x, 0.035f, kPoolBack - 0.03f);
        Mesh& o = props[Moored];
        rope(o, {ring + vec3(0, 0.02f, 0.03f), glm::mix(ring, brink, 0.5f) + vec3(0.03f, 0.012f, 0), brink + vec3(0.02f, 0, 0), brink + vec3(0.03f, -0.06f, 0.055f), {kRing.x + 0.06f, -0.8f, kPoolBack + 0.022f}, {kRing.x - 0.02f, -1.45f, kPoolBack + 0.03f}, eye + vec3(0, 0.06f, 0)});
        hook(o, place(ring + vec3(0, 0.012f, 0.012f), PI / 2, vec3(1), 0, PI / 2));
        hook(o, place(eye + vec3(0, 0.045f, 0), PI / 2));
        Mesh& a = props[FromRing];
        rope(a, {ring + vec3(0, 0.02f, 0.03f), glm::mix(ring, brink, 0.5f) + vec3(0.03f, 0.012f, 0), brink + vec3(0.02f, 0, 0), brink + vec3(0.03f, -0.06f, 0.055f), {kRing.x + 0.42f, -0.9f, kPoolBack + 0.03f}, {kRing.x + 0.62f, -1.9f, kPoolBack + 0.05f}, {kRing.x + 0.70f, kDeep + 0.05f, kPoolBack + 0.16f}, {kRing.x + 0.86f, kDeep + 0.045f, kPoolBack + 0.36f}});
        hook(a, place(ring + vec3(0, 0.012f, 0.012f), PI / 2, vec3(1), 0, PI / 2));
        hook(a, place({kRing.x + 0.88f, kDeep + 0.05f, kPoolBack + 0.38f}, 0.5f, vec3(1), PI / 2));
        Mesh& c = props[FromChest];
        const vec3 down = eye + vec3(0.55f, 0, 0.04f);
        std::vector<vec3> lies{eye + vec3(0, 0.055f, 0), eye + vec3(0.10f, 0.02f, -0.015f), eye + vec3(0.36f, -0.12f, 0.0f), {down.x, kDeep + 0.05f, down.z + 0.05f}};
        for (int k = 0; k < 22; ++k) lies.push_back({down.x + 0.18f + 0.17f * std::sin(k * 0.45f), kDeep + 0.045f + 0.001f * k, down.z + 0.24f - 0.15f * std::cos(k * 0.45f)});
        rope(c, lies);
        hook(c, place(eye + vec3(0, 0.045f, 0), PI / 2));
        hook(c, place(lies.back() + vec3(0, 0.01f, 0), 0.8f, vec3(1), PI / 2));
        props[Line] = tube({{0, 0, 0}, {0, 0.25f, 0}, {0, 0.5f, 0}, {0, 0.75f, 0}, {0, 1, 0}}, {0.0125f}, 8).paint(M_CANVAS, kHemp, 0.3f);
        std::vector<vec3> hangs;
        for (int k = 0; k <= 30; ++k) hangs.push_back({0.16f * std::sin(k * 0.21f) * k / 30.0f, -2.36f * k / 30.0f, 0.12f * std::sin(k * 0.17f + 1) * k / 30.0f});
        rope(props[Trail], hangs);
        hook(props[Trail], place({0, 0.02f, 0}, PI / 2));
        hook(props[Trail], place(hangs.back(), 0.4f));
    }
    if (!high_) return;
    for (size_t which : {static_cast<size_t>(Dust), static_cast<size_t>(Dust2)}) {
        Mesh d;
        Rng rng(static_cast<uint32_t>(700 + which));
        for (int k = 0; k < 2600; ++k) {
            const vec3 p(rng.range(-kX, kX), rng.range(0.05f, kHigh + 1.0f), rng.range(kBack, kFront));
            const float s = rng.range(0.0010f, 0.0030f) * (rng.f() < 0.05f ? 1.8f : 1.0f);
            Mesh flake;
            for (vec2 c : {vec2(-1, -0.7f), vec2(1, -0.9f), vec2(0.8f, 0.9f), vec2(-0.7f, 1)}) flake.v.push_back({vec3(c, 0), vec3(0, 0, 1)});
            flake.i = {0, 1, 2, 0, 2, 3};
            d.add(flake.paint(M_CONCRETE, vec3(1.2f, 1.25f, 1.05f), 0), place(p, rng.range(0, 6), vec3(s), rng.range(0, 6), rng.range(0, 6)));
        }
        props[which] = d;
    }
    // Four lamps on brackets, two to a side.
    for (float s : {-1.0f, 1.0f})
        for (float z : {-2.85f, 0.65f}) {
            const vec3 wall(s * (kX - 0.01f), 2.05f, z), lamp = wall - vec3(s * 0.20f, 0, 0);
            solid.add(lathe({{0.0f, 0.0f}, {0.13f, 0.02f}, {0.15f, 0.035f}, {0.0f, 0.012f}}, 28).paint(M_CHROME, vec3(0.22f, 0.20f, 0.16f), 0.2f), place(wall + vec3(0, 0.14f, 0), 0, vec3(1), 0, s * PI / 2));
            rod(solid, {wall + vec3(0, -0.10f, 0), lamp + vec3(0, -0.12f, 0), lamp + vec3(0, -0.05f, 0)}, 0.008f, M_IRON, vec3(0.25f), 0.4f);
            solid.add(lathe({{0.0f, 0.045f}, {0.018f, 0.045f}, {0.026f, 0.030f}, {0.062f, 0.015f}, {0.070f, -0.015f}, {0.040f, -0.050f}, {0.0f, -0.055f}}, 20).paint(M_LEAD, kPine * vec3(1.6f, 1.6f, 1.1f), 0.3f), place(lamp));
            solid.add(lathe({{0.0f, 0.11f}, {0.008f, 0.075f}, {0.0135f, 0.035f}, {0.008f, 0.005f}, {0.0f, 0.0f}}, 12).paint(M_GLOW, vec3(1.0f, 0.55f, 0.18f), 0.42f), place(lamp + vec3(0, 0.055f, 0)));
        }
}

// ---------------------------------------------------------------- where he can go

float MeetingPlace::groundAt(vec2 p) const {
    if (inside({p.x, 0, p.y})) {
        if (pool(p)) return high_ ? -0.05f : p.x < kPool1 ? kDeep + 0.02f : -kRise * std::ceil((kStair - p.x) / kTread - 0.001f);
        return silt.w ? std::max(silt.height(p), 0.0f) : 0.0f;
    }
    if (std::abs(p.x) < kPorchHalf && p.y > 0 && p.y < kPorch) return 0;
    if (std::abs(p.x) < 1.35f && p.y > 0 && p.y < kPorch + 0.5f) return -0.15f;
    return ground.contains(p) ? ground.height(p) : lie(p);
}

vec2 MeetingPlace::walk(vec2 from, vec2 to, float r) const {
    vec2 p = to;
    const float gap = kDoorHalf - r - 0.03f, edge = kFront + kWall + r;
    const float off = std::abs(p.x), dz = std::abs(from.y - to.y);
    if (off > gap && off < 1.15f && p.y > kFront - r - 0.5f && p.y < edge + 0.5f) p.x -= std::copysign(std::min(off - gap, dz * 1.3f), p.x);
    const vec2 lo(-kX + r, kBack + r), hi(kX - r, kFront - r);
    const auto room = [&](vec2 q) { return q.x >= lo.x - 0.001f && q.x <= hi.x + 0.001f && q.y >= lo.y - 0.001f && q.y <= hi.y + 0.001f; };
    const auto way = [&](vec2 q) { return std::abs(q.x) <= gap + 0.001f && q.y > 0 && q.y < edge + 0.001f; };
    const auto house = [&](vec2 q) { return std::abs(q.x) < kX + kWall + r && q.y > kBack - kWall - r && q.y < edge; };
    // The pool is walled on three sides, and on the fourth there are the steps.
    const vec2 in(kPool0 + r, kPoolBack + r), out(kStair, kPoolFront - r);
    const auto steps = [&](vec2 q) { return q.x >= in.x - 0.001f && q.x <= out.x && q.y >= in.y - 0.001f && q.y <= out.y + 0.001f; };
    for (int pass = 0; pass < 4; ++pass) {
        p = around(p, r);
        vec2 best = from;
        float least = 1e9f;
        const auto offer = [&](vec2 q) {
            if (const float d = glm::distance(q, p); d < least) least = d, best = q;
        };
        if (house(p) && !room(p) && !way(p)) {
            const bool within = room(from), through = way(from);
            if (within) offer(glm::clamp(p, lo, hi));
            if (through) offer({glm::clamp(p.x, -gap, gap), p.y});
            if (!within && !through) {
                offer({p.x < 0 ? -kX - kWall - r : kX + kWall + r, p.y});
                offer({p.x, p.y < 0 ? kBack - kWall - r : edge});
            }
            p = best;
        } else if (!high_ && pool(p, 0.10f) && !steps(p)) {
            if (steps(from)) offer({std::max(p.x, in.x), glm::clamp(p.y, in.y, out.y)});
            else {
                offer({kPool0 - 0.101f, p.y}), offer({p.x, kPoolBack - 0.101f}), offer({p.x, kPoolFront + 0.101f});
                if (p.x > kStair - 0.05f) offer({kStair + 0.101f, p.y});
                if (from.x > kStair - 0.02f) offer({p.x, glm::clamp(p.y, in.y, out.y)});  // lined up with the steps, or nearly
            }
            p = best;
        }
    }
    if (!house(p)) p = glm::clamp(p, vec2(kWest, kNorth), vec2(kEast, kSouth));
    return p;
}

Hit MeetingPlace::cast(vec3 o, vec3 d) const {
    Hit h{60.0f, o + d * 60.0f, -d, vec3(0.1f)};
    const auto take = [&](float t, vec3 n, vec3 albedo) {
        if (t > 0.05f && t < h.distance) h = {t, o + d * t, n, albedo};
    };
    float before = 0;
    for (float t = 0.2f; t < 60; t += 0.2f + 0.05f * t) {
        const vec3 p = o + d * t;
        if (p.y < groundAt({p.x, p.z})) {
            float a = before, b = t;
            for (int k = 0; k < 7; ++k) {
                const float m = 0.5f * (a + b);
                const vec3 q = o + d * m;
                (q.y < groundAt({q.x, q.z}) ? b : a) = m;
            }
            take(b, {0, 1, 0}, !inside(p) ? vec3(0.10f, 0.085f, 0.07f) : high_ ? (pool({p.x, p.z}) ? vec3(0.02f) : vec3(0.18f, 0.12f, 0.07f)) : vec3(0.11f, 0.10f, 0.09f));
            break;
        }
        before = t;
    }
    const auto meets = [&](vec3 lo, vec3 hi, float& enter, float& leave) {
        const vec3 inv = 1.0f / (d + vec3(1e-6f)), a = (lo - o) * inv, b = (hi - o) * inv, n = glm::min(a, b), f = glm::max(a, b);
        enter = std::max(n.x, std::max(n.y, n.z)), leave = std::min(f.x, std::min(f.y, f.z));
        return enter <= leave && leave > 0;
    };
    const auto normal = [&](vec3 p, vec3 lo, vec3 hi, float out) {
        const vec3 q = glm::abs((p - (lo + hi) * 0.5f) / ((hi - lo) * 0.5f));
        vec3 n(0);
        const int axis = q.x > q.y && q.x > q.z ? 0 : q.y > q.z ? 1 : 2;
        n[axis] = (p[axis] > (lo[axis] + hi[axis]) / 2 ? 1.0f : -1.0f) * out;
        return n;
    };
    float enter, leave;
    for (const Solid& s : boxes_)
        if (meets(s.lo, s.hi, enter, leave) && enter > 0) take(enter, normal(o + d * enter, s.lo, s.hi, 1), s.albedo);
    const vec3 lo(-kX, kDeep - 1, kBack), hi(kX, kHigh + (high_ ? 2.0f : 0.0f), kFront);
    if (meets(lo, hi, enter, leave)) {
        const bool in = enter < 0;
        const float t = in ? leave : enter;
        const vec3 p = o + d * t, n = normal(p, lo, hi, in ? -1.0f : 1.0f);
        const bool front = std::abs(p.z - kFront) < 0.02f, side = std::abs(std::abs(p.x) - kX) < 0.02f;
        bool hole = (front && std::abs(p.x) < kDoorHalf && p.y < kDoorTop) || (front && std::abs(std::abs(p.x) - 2.85f) < 0.45f && p.y > 1.2f && p.y < 3.9f) || (!high_ && std::abs(n.y) > 0.5f);
        for (float z : kWindows) hole |= side && std::abs(p.z - z) < 0.54f && p.y > 1.2f && p.y < 4.1f;
        if (!hole) take(t, n, high_ ? vec3(0.42f, 0.40f, 0.33f) : p.y > 1.05f ? vec3(0.26f, 0.25f, 0.20f) : vec3(0.12f, 0.14f, 0.11f));
    }
    return h;
}
