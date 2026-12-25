#include "street_world.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include <glm/gtc/matrix_transform.hpp>

#include "barriers.h"
#include "clutter.h"
#include "furniture.h"
#include "household.h"
#include "ruins.h"
#include "told.h"
#include "util.h"
#include "wellhouse_world.h"

using glm::mat4;
using glm::vec2;
using glm::vec3;
using glm::vec4;
using P = StreetPlace;

namespace {
constexpr float PI = 3.14159265f;
const vec3 kCream(1.18f, 1.10f, 0.92f), kGreen(0.30f, 0.40f, 0.32f), kWhite(1.45f, 1.42f, 1.34f), kBrass(1.55f, 1.12f, 0.48f);

const vec4 kPit(7.0f, 17.4f, 11.2f, 22.6f);  // x0, z0, x1, z1

float bell(float x) { return std::exp(-x * x); }
float slopeAt(float z) { return -0.14f - 0.088f * (z + 14.0f); }

// The lie of the land. Off the street it is the same valley the well house stands in.
float lie(vec2 p) {
    const float street = (1 - ss(7, 15, std::abs(p.x))) * (1 - ss(31, 46, p.y)) * (1 - ss(-46, -66, p.y));
    float h = broadGround({p.x, p.y - P::kWellHouse}) + P::kDown;
    if (street <= 0) return h;
    const float ax = std::abs(p.x), stoop = bell((p.y - P::kDoorZ) / 1.3f) * (p.x < 0 ? 1.0f : 0.0f);
    float s = slopeAt(p.y) - 0.05f * std::min(ax * ax / 9.0f, 1.0f);
    s -= 0.15f * bell((ax - 3.85f) / 0.34f) * (1 - stoop);
    s += 0.24f * ss(4.3f, 5.6f, ax);
    s += 0.05f * fbm(vec3(p.x * 0.5f, 3, p.y * 0.5f), 2);
    return glm::mix(h, s, street);
}

// Where a house stands: its front on the street, its floor at y. Local +x runs along the front.
mat4 lot(float side, float front, float y, float first) { return place({side * front, y, first}, -side * PI / 2); }

// A figure as a sign painter makes it, in a box 0.6 wide and 1 high.
std::vector<std::vector<vec2>> digit(int d) {
    const auto arc = [](vec2 c, vec2 r, float from, float to) {
        std::vector<vec2> out;
        for (int k = 0; k <= 14; ++k) {
            const float a = glm::radians(glm::mix(from, to, k / 14.0f));
            out.push_back(c + r * vec2(std::cos(a), std::sin(a)));
        }
        return out;
    };
    switch (d) {
        case 0: return {arc({0.3f, 0.5f}, {0.27f, 0.5f}, 0, 360)};
        case 1: return {{{0.12f, 0.80f}, {0.34f, 1.0f}, {0.34f, 0.0f}}};
        case 2: {
            auto a = arc({0.3f, 0.73f}, {0.26f, 0.27f}, 170, -35);
            a.push_back({0.04f, 0.0f}), a.push_back({0.58f, 0.0f});
            return {a};
        }
        case 3: return {arc({0.28f, 0.75f}, {0.25f, 0.25f}, 150, -90), arc({0.28f, 0.27f}, {0.29f, 0.27f}, 90, -150)};
        case 4: return {{{0.44f, 0.0f}, {0.44f, 1.0f}, {0.03f, 0.30f}, {0.60f, 0.30f}}};
        case 5: {
            auto a = arc({0.27f, 0.32f}, {0.30f, 0.32f}, 118, -145);
            a.insert(a.begin(), {vec2(0.52f, 1.0f), vec2(0.14f, 1.0f)});
            return {a};
        }
        case 6: {
            auto a = arc({0.3f, 0.30f}, {0.27f, 0.30f}, 170, -190);
            a.insert(a.begin(), {vec2(0.46f, 1.0f), vec2(0.18f, 0.70f)});
            return {a};
        }
        case 7: return {{{0.03f, 1.0f}, {0.57f, 1.0f}, {0.22f, 0.0f}}};
        case 8: return {arc({0.3f, 0.76f}, {0.22f, 0.24f}, 0, 360), arc({0.3f, 0.27f}, {0.28f, 0.27f}, 0, 360)};
        default: {
            auto a = arc({0.3f, 0.70f}, {0.27f, 0.30f}, -10, 350);
            a.push_back({0.42f, 0.30f}), a.push_back({0.14f, 0.0f});
            return {a};
        }
    }
}

// One brass wheel of the lock. Turns about x; turned by k tenths of a circle it shows k toward +z.
Mesh dial() {
    constexpr float R = 0.0245f, W = 0.027f;
    Mesh m = lathe({{0.0f, -W / 2}, {R - 0.0012f, -W / 2}, {R, -W / 2 + 0.0012f}, {R, W / 2 - 0.0012f}, {R - 0.0012f, W / 2}, {0.0f, W / 2}}, 60).paint(M_LEAD, kBrass, 0.35f);
    m = Mesh().add(m, glm::rotate(mat4(1), PI / 2, vec3(0, 0, 1)));
    for (int k = 0; k < 10; ++k) {
        const mat4 face = glm::rotate(mat4(1), -k * PI / 5, vec3(1, 0, 0));
        for (const auto& stroke : digit(k)) {
            std::vector<vec3> way;
            for (vec2 q : stroke) {
                const float a = (q.y - 0.5f) * 0.0125f / R;  // laid round the wheel
                way.push_back(vec3((q.x - 0.3f) * 0.0125f, R * std::sin(a), R * std::cos(a)));
            }
            m.add(tube(way, {0.0012f}, 6).paint(M_ENAMEL, vec3(0.02f, 0.018f, 0.015f), 0.7f), face);
        }
        // A groove between one number and the next, for a thumbnail.
        const mat4 between = glm::rotate(mat4(1), -(k + 0.5f) * PI / 5, vec3(1, 0, 0));
        m.add(tube({{-W * 0.42f, 0, R}, {W * 0.42f, 0, R}}, {0.0007f}, 5).paint(M_LEAD, kBrass * 0.35f, 0.2f), between);
    }
    return m;
}

Mesh table_(float w, float d) {
    Mesh m;
    const vec3 wood(0.62f, 0.52f, 0.42f);
    block(m, {-w / 2, 0.725f, -d / 2}, {w / 2, 0.755f, d / 2}, M_WOOD, wood, 0.4f, 0.006f);
    for (float s : {-1.0f, 1.0f}) {
        block(m, {-w / 2 + 0.07f, 0.63f, s * (d / 2 - 0.08f) - 0.012f}, {w / 2 - 0.07f, 0.725f, s * (d / 2 - 0.08f) + 0.012f}, M_WOOD, wood * 0.8f, 0.4f);
        for (float x : {-w / 2 + 0.08f, w / 2 - 0.08f}) m.add(lathe({{0.0f, 0.725f}, {0.034f, 0.725f}, {0.034f, 0.60f}, {0.022f, 0.57f}, {0.036f, 0.42f}, {0.020f, 0.12f}, {0.028f, 0.07f}, {0.022f, 0.0f}, {0.0f, 0.0f}}, 12).paint(M_WOOD, wood * 0.8f, 0.4f), place({x, 0, s * (d / 2 - 0.08f)}));
    }
    return m;
}
}  // namespace

void StreetPlace::look(const char* id, vec3 at, float size, float reach, bool in) { things.push_back({id, at, size, reach, {}, false, in}); }
void StreetPlace::lean(const char* id, vec3 at, float size, float reach, vec3 eye, bool in) { things.push_back({id, at, size, reach, eye, true, in}); }

// ---------------------------------------------------------------- the ground

void StreetPlace::buildGround() {
    ground.lo = {-12, -44};
    ground.hi = {12, 36};
    ground.w = 960;
    ground.h = 3200;
    ground.data.resize(static_cast<size_t>(ground.w) * ground.h);
    rows(ground.h, [this](int y) {
        for (int x = 0; x < ground.w; ++x) {
            const vec2 p = ground.lo + (vec2(x, y) + 0.5f) * ground.cell();
            const float ax = std::abs(p.x), road = 1 - ss(3.0f, 3.9f, ax);
            const float lumps = fbm(vec3(p.x * 1.7f, 31, p.y * 1.7f), 4), fine = fbm(vec3(p.x * 9, 43, p.y * 9), 3);
            // Two ruts, from a time when the wheels all went the same way.
            const float wander = 0.10f * noise3(vec3(p.y * 0.21f, 5, 1));
            const float rut = bell((std::abs(p.x - wander) - 0.80f) / 0.13f) * (0.55f + 0.45f * noise3(vec3(p.x > 0 ? 9 : 2, p.y * 0.5f, 3)));
            const float ditch = bell((ax - 3.85f) / 0.30f);
            float pool = ss(0.05f, -0.15f, lumps + 0.3f * fbm(vec3(p.x * 0.5f, 15, p.y * 0.5f), 2));
            pool = std::max(pool * (1 - 0.6f * road), std::max(ss(0.62f, 0.95f, rut + 0.55f * noise3(vec3(p.y * 0.55f, 1, p.x > 0 ? 5 : 8)) - 2.2f * lumps - 0.5f * fine), ss(0.35f, 0.8f, ditch - 1.6f * lumps)));
            float h = lie(p) + glm::mix(0.070f, 0.030f, road) * std::max(lumps, -0.09f) - 0.045f * rut + 0.011f * fine * (1 - pool);
            // It stops short of the post office floor.
            const float wall = std::max(std::max(kX0 - p.x, p.x - kX1), std::max(kZ0 - p.y, p.y - kZ1));
            h = glm::mix(std::min(h, -0.10f), h, ss(0.1f, 0.9f, wall));
            if (p.x > kPit.x && p.x < kPit.z && p.y > kPit.y && p.y < kPit.w) h = slopeAt(20) - 1.55f;  // the cellar with no house on it
            ground.data[static_cast<size_t>(y) * ground.w + x] = {h, glm::clamp(0.35f + 0.65f * pool, 0.0f, 1.0f)};
        }
    });
    // Howard Pask, up the middle, and in at the post office to hang his telephone.
    const auto track = [this](Heightmap& map, std::vector<vec2> way, float depth, float water) {
        bool left = false;
        for (size_t k = 0; k + 1 < way.size(); ++k) {
            const vec2 d = way[k + 1] - way[k];
            const int steps = std::max(1, static_cast<int>(glm::length(d) / 0.62f));
            for (int s = 0; s < steps; ++s, left = !left) map.boot(way[k] + d * (static_cast<float>(s) / steps), std::atan2(-d.x, -d.y) + 0.06f * noise3(vec3(s, k, 0)), left, depth, water);
        }
    };
    track(ground, {{0.3f, 35}, {0.2f, 20}, {-0.2f, 6}, {-0.6f, -7}, {-1.8f, -12.5f}, {-3.6f, -14}}, 0.026f, 0.95f);
    track(ground, {{-3.6f, -14.2f}, {-1.2f, -16}, {0.2f, -22}, {0.3f, -43}}, 0.026f, 0.95f);

    silt.lo = {-11, -17.75f};
    silt.hi = {-4, -10.25f};
    silt.w = 896;
    silt.h = 960;
    silt.data.resize(static_cast<size_t>(silt.w) * silt.h);
    rows(silt.h, [this](int y) {
        for (int x = 0; x < silt.w; ++x) {
            const vec2 p = silt.lo + (vec2(x, y) + 0.5f) * silt.cell();
            const float low = fbm(vec3(p.x * 0.9f, 52, p.y * 0.9f), 3), fine = fbm(vec3(p.x * 13, 8, p.y * 13), 3);
            float h = -0.002f + 0.028f * low + 0.0020f * fine;
            const float wall = std::min(std::min(p.x - kX0, kX1 - p.x), std::min(p.y - kZ0, kZ1 - p.y));
            h += 0.05f * ss(0.45f, 0.0f, wall) + 0.05f * ss(1.8f, 0.0f, kZ1 - p.y);  // washed up against the low end
            h -= 0.02f * bell((p.y - kDoorZ) / 0.5f) * ss(-7, -5, p.x);
            silt.data[static_cast<size_t>(y) * silt.w + x] = {h, 0.32f + 0.3f * ss(0.0f, -0.25f, low)};
        }
    });
    track(silt, {{-4.7f, -14.0f}, {-6.0f, -13.2f}, {-6.7f, -12.4f}}, 0.013f, 0);

    const float s = 0.25f;
    const vec2 lo(-34, -58), size(68, 104);
    terrain = sheet(static_cast<int>(size.y / s), static_cast<int>(size.x / s), [&](float u, float v) {
        const vec2 p = lo + vec2(v, u) * size;
        return vec3(p.x, ground.contains(p) ? ground.height(p) : lie(p), p.y);
    });
    std::vector<uint32_t> kept;
    for (size_t k = 0; k < terrain.i.size(); k += 3) {
        const vec3 c = (terrain.v[terrain.i[k]].p + terrain.v[terrain.i[k + 1]].p + terrain.v[terrain.i[k + 2]].p) / 3.0f;
        if (c.x < kX0 || c.x > kX1 || c.z < kZ0 || c.z > kZ1) kept.insert(kept.end(), {terrain.i[k], terrain.i[k + 1], terrain.i[k + 2]});
    }
    terrain.i = kept;
    terrain.paint(M_MUD);
    tintGround(terrain, kShore + kDown);
    horizon = farGround(valley(), vec4(lo, lo + size));
    floor = sheet(280, 250, [&](float u, float v) {
        const vec2 p(glm::mix(kX0, kX1, v), glm::mix(kZ0, kZ1, u));
        return vec3(p.x, silt.height(p), p.y);
    });
    floor.paint(M_MUD, vec3(1.12f, 1.1f, 1.06f));
}

glm::ivec4 StreetPlace::drag(vec2 a, vec2 b, float width) {
    const vec2 lo = glm::min(a, b) - width - 0.1f, hi = glm::max(a, b) + width + 0.1f;
    glm::ivec4 box(glm::floor((lo - ground.lo) / ground.cell()), glm::ceil((hi - ground.lo) / ground.cell()));
    box = glm::clamp(box, glm::ivec4(0), glm::ivec4(ground.w, ground.h, ground.w, ground.h));
    const vec2 way = b - a;
    const float len2 = std::max(glm::dot(way, way), 1e-6f);
    for (int y = box.y; y < box.w; ++y)
        for (int x = box.x; x < box.z; ++x) {
            const vec2 p = ground.lo + (vec2(x, y) + 0.5f) * ground.cell();
            const float t = glm::clamp(glm::dot(p - a, way) / len2, 0.0f, 1.0f), d = glm::distance(p, a + way * t) + 0.03f * noise3(vec3(p * 5.0f, 2));
            const float in = 1 - ss(width * 0.75f, width, d), rim = bell((d - width * 1.12f) / 0.05f);
            vec2& c = ground.data[static_cast<size_t>(y) * ground.w + x];
            c.x += -0.030f * in + 0.022f * rim + 0.004f * in * std::sin(glm::dot(vec2(-way.y, way.x), p) / std::sqrt(len2) * 90.0f);
            c.y = std::max(c.y, 0.80f * in);
        }
    return box;
}

// ---------------------------------------------------------------- the post office

void StreetPlace::buildPostOffice() {
    Rng rng(1901);
    Framed f;
    f.w = kZ1 - kZ0, f.d = kX1 - kX0, f.high = 2.95f, f.peak = 1.75f;
    f.gableFront = true;
    f.paint = kCream;
    f.lost = 0.13f, f.roofLost[0] = 0.30f, f.roofLost[1] = 0.93f;
    f.front = {{3.0f, 0.0f, 4.0f, kDoorTop}, {0.65f, 0.85f, 2.15f, 2.15f}};
    f.left = {{4.05f, 0.95f, 5.35f, 2.05f}};   // the side toward the well house
    f.right = {};
    f.lined = true;
    solid.add(framed(f, 14), lot(-1, -kX1, 0, kZ1));
    walls_.push_back({{kX0, 0, kZ0}, {kX1, 3.2f, kZ1}, vec3(0.2f, 0.19f, 0.16f)});

    // Floor, stoop, and the door off its top hinge, folded back against the wall.
    for (int k = 0; k < 46; ++k) {
        const float z = kZ0 + 0.076f + k * 0.1522f, g = rng.range(0.6f, 0.95f);
        for (float x = kX0; x < kX1 - 0.01f;) {
            const float len = std::min(rng.range(1.6f, 3.4f), kX1 - x);
            solid.add(box({len - 0.005f, 0.03f, 0.147f}, 0.003f).paint(M_WOOD, vec3(0.86f, 0.80f, 0.70f) * g, 0.55f), place({x + len / 2, -0.0152f + 0.0025f * noise3(vec3(k, x, 3)), z}));
            x += len;
        }
    }
    solid.add(stoneBlock({1.15f, 0.22f, 2.0f}, 0.12f, 0.016f, 71, 9).paint(M_STONE, vec3(0.95f), 0.6f), place({kX1 + kWall + 0.52f, -0.135f, kDoorZ}));
    solid.add(doorLeaf(0.96f, 2.02f, kGreen), place({kX1 - 0.02f, 0.02f, kDoorZ - 0.50f}, PI - 0.16f + PI / 2 + PI, vec3(1), 0, -0.02f));
    pillars.push_back({kX1 - 0.12f, kDoorZ - 0.95f, 0.06f});

    // Over the door, and a board that hangs out over the street.
    {
        const mat4 at = place({kX1 + kWall + 0.05f, 2.55f, kDoorZ}, PI / 2, vec3(1), 0, 0.012f);
        solid.add(box({3.3f, 0.50f, 0.045f}, 0.008f).paint(M_WOOD, kGreen * 0.8f, 0.4f), at);
        for (float y : {-0.25f, 0.25f}) solid.add(box({3.4f, 0.05f, 0.075f}, 0.006f).paint(M_WOOD, kCream * 0.8f, 0.4f), at * place({0, y, 0}));
        decals.push_back({"UNITED STATES POST OFFICE", at * place({-1.52f, -0.005f, 0.026f}), 0.17f, vec3(0.78f, 0.70f, 0.50f)});
        decals.push_back({"HARKEN, MASS.", at * place({-0.60f, -0.19f, 0.026f}), 0.115f, vec3(0.78f, 0.70f, 0.50f)});
        const vec3 arm(kX1 + kWall, 2.92f, kZ1 + 0.05f);
        rod(solid, {arm, arm + vec3(1.25f, 0.03f, 0)}, 0.018f, M_IRON, vec3(0.7f), 0.5f);
        rod(solid, {arm - vec3(0, 0.45f, 0), arm + vec3(0.95f, 0.02f, 0)}, 0.010f, M_IRON, vec3(0.7f), 0.5f);
        const mat4 hung = place(arm + vec3(0.72f, -0.34f, 0), 0, vec3(1), 0.05f, -0.055f);
        solid.add(box({0.98f, 0.46f, 0.03f}, 0.006f).paint(M_WOOD, kGreen * 0.8f, 0.4f), hung);
        for (float x : {-0.4f, 0.4f}) rod(solid, {vec3(hung * vec4(x, 0.23f, 0, 1)), arm + vec3(0.72f + x, 0.015f, 0)}, 0.004f, M_IRON, vec3(0.7f), 0.5f);
        for (int side = 0; side < 2; ++side) {
            const mat4 face = hung * place({0, 0, side ? -0.017f : 0.017f}, side ? PI : 0);
            decals.push_back({"POST", face * place({-0.20f, 0.035f, 0}), 0.125f, vec3(0.78f, 0.70f, 0.50f)});
            decals.push_back({"OFFICE", face * place({-0.29f, -0.145f, 0}), 0.125f, vec3(0.78f, 0.70f, 0.50f)});
        }
        for (int k = 0; k < 5; ++k) hangWeed(solid, arm + vec3(0.3f + 0.18f * k, -0.1f - 0.45f * (k % 2), 0.01f), rng.range(0.15f, 0.5f), 0.03f, rng.next());
    }
    // Tie beams, and one rafter that came down inside.
    for (float x : {-9.6f, -8.3f, -7.0f, -5.7f}) beam(solid, {x, 2.93f, kZ0 + 0.1f}, {x, 2.93f, kZ1 - 0.1f}, 0.07f, M_WOOD, kDarkWood);
    beam(solid, {-5.35f, 0.02f, kZ0 + 0.55f}, {-6.1f, 2.98f, kZ0 + 0.05f}, 0.06f, M_WOOD, kDarkWood);
    for (int k = 0; k < 34; ++k) {
        const int b = k % 4;
        const vec3 p(-9.6f + 1.3f * b + rng.range(-0.05f, 0.05f), 2.88f, rng.range(kZ0 + 0.2f, kZ1 - 0.2f));
        hangWeed(solid, p, rng.range(0.1f, 0.55f), rng.range(0.012f, 0.035f), rng.next());
    }

    // ---- the counter
    const float cx = (kCounter0 + kCounter1) / 2, len = kGap - kZ0;
    const vec3 oak(0.92f, 0.62f, 0.36f), dark = oak * 0.72f;
    solid.add(stoneBlock({kCounter1 - kCounter0 + 0.10f, 0.045f, len + 0.04f}, 0.12f, 0.003f, 72, 14).paint(M_WOOD, oak, 0.35f).grain(Mesh::Deep), place({cx, kCounterTop - 0.0225f, kZ0 + len / 2}));
    block(solid, {kCounter1 - 0.03f, 0, kZ0}, {kCounter1, kCounterTop - 0.05f, kGap - 0.03f}, M_WOOD, dark, 0.45f);
    for (float z = kZ0 + 0.2f; z < kGap - 0.5f; z += 0.86f) {  // raised panels on the public side
        block(solid, {kCounter1, 0.18f, z}, {kCounter1 + 0.018f, 0.86f, z + 0.68f}, M_WOOD, oak * 0.85f, 0.45f, 0.008f);
        block(solid, {kCounter1, 0.26f, z + 0.08f}, {kCounter1 + 0.026f, 0.78f, z + 0.60f}, M_WOOD, oak * 0.95f, 0.45f, 0.008f);
    }
    block(solid, {kCounter1, 0, kZ0}, {kCounter1 + 0.03f, 0.13f, kGap}, M_WOOD, dark * 0.8f, 0.6f, 0.004f);
    block(solid, {kCounter0, 0, kGap - 0.04f}, {kCounter1, kCounterTop - 0.05f, kGap}, M_WOOD, dark, 0.45f);
    block(solid, {kCounter0 + 0.02f, 0.42f, kZ0}, {kCounter1 - 0.03f, 0.45f, kGap - 0.04f}, M_WOOD, dark, 0.5f);  // a shelf inside
    for (float z : {-16.5f, -15.45f, -13.55f, -12.75f}) block(solid, {kCounter0, 0, z - 0.02f}, {kCounter1 - 0.03f, kCounterTop - 0.05f, z + 0.02f}, M_WOOD, dark, 0.5f);
    blocks.push_back({kCounter0 - 0.02f, kZ0 - 0.2f, kCounter1 + 0.04f, kGap});
    walls_.push_back({{kCounter0, 0, kZ0}, {kCounter1, kCounterTop, kGap}, vec3(0.16f, 0.10f, 0.06f)});

    // The wicket: a frame on the counter, and brass bars you spoke through.
    {
        const float z0 = -15.9f, z1 = -13.6f, x = cx + 0.10f, top = 2.28f;
        for (float z : {z0, -15.0f, z1}) block(solid, {x - 0.035f, kCounterTop, z - 0.035f}, {x + 0.035f, top, z + 0.035f}, M_WOOD, oak, 0.35f, 0.004f);
        block(solid, {x - 0.05f, top - 0.24f, z0 - 0.06f}, {x + 0.05f, top, z1 + 0.06f}, M_WOOD, oak, 0.35f, 0.006f);
        block(solid, {x - 0.075f, top, z0 - 0.10f}, {x + 0.075f, top + 0.05f, z1 + 0.10f}, M_WOOD, oak * 0.9f, 0.35f, 0.008f);
        for (int k = 0; k < 11; ++k) {
            const float z = -15.0f + 0.10f + k * 0.12f;
            if (k == 7) continue;
            rod(solid, {{x, kCounterTop + (k > 1 && k < 9 ? 0.24f : 0.0f), z}, {x + (k == 3 ? 0.03f : 0), 1.6f, z}, {x, top - 0.24f, z}}, 0.0065f, M_LEAD, kBrass * 0.8f, 0.3f, 8);
        }
        rod(solid, {{x, kCounterTop + 0.24f, -14.92f}, {x, kCounterTop + 0.24f, -13.7f}}, 0.008f, M_LEAD, kBrass * 0.8f, 0.3f, 8);
        slab(solid, {x, kCounterTop, z0}, {0, 0, 0.9f}, {0, top - 0.24f - kCounterTop, 0}, 0.018f, M_WOOD, dark, 0.45f);
        decals.push_back({"STAMPS  MONEY ORDERS", place({x + 0.052f, top - 0.165f, -13.86f}, PI / 2), 0.105f, vec3(0.80f, 0.64f, 0.30f)});
    }
    // On it: a letter scale, an inkwell and its pen, a hand stamp on a dead pad.
    {
        const mat4 at = place({cx - 0.02f, kCounterTop, -13.05f}, 0.9f);
        Mesh s = lathe({{0.0f, 0.03f}, {0.05f, 0.03f}, {0.075f, 0.018f}, {0.08f, 0.0f}, {0.0f, 0.0f}}, 24).paint(M_IRON, vec3(0.6f), 0.4f);
        rod(s, {{0, 0.02f, 0}, {0, 0.17f, 0}}, 0.007f, M_LEAD, kBrass, 0.3f);
        rod(s, {{-0.12f, 0.145f, 0}, {0.12f, 0.175f, 0}}, 0.005f, M_LEAD, kBrass, 0.3f);
        for (float x : {-0.12f, 0.12f}) {
            const float y = x < 0 ? 0.145f : 0.175f;
            s.add(lathe({{0.0f, 0.0f}, {0.045f, 0.004f}, {0.055f, 0.012f}, {0.052f, 0.012f}, {0.0f, 0.004f}}, 24).paint(M_LEAD, kBrass, 0.3f), place({x, y - 0.075f, 0}));
            for (float a : {0.5f, 2.6f, 4.7f}) rod(s, {{x, y, 0}, {x + 0.05f * std::cos(a), y - 0.066f, 0.05f * std::sin(a)}}, 0.0012f, M_LEAD, kBrass * 0.8f, 0.3f, 5);
        }
        solid.add(s, at);
        solid.add(lathe({{0.0f, 0.045f}, {0.014f, 0.045f}, {0.018f, 0.038f}, {0.030f, 0.028f}, {0.034f, 0.0f}, {0.0f, 0.0f}}, 18).paint(M_GLASS, vec3(0.16f, 0.2f, 0.2f), 0.6f), place({cx + 0.16f, kCounterTop, -13.42f}));
        rod(solid, {{cx + 0.16f, kCounterTop + 0.03f, -13.42f}, {cx + 0.24f, kCounterTop + 0.17f, -13.36f}}, 0.004f, M_WOOD, vec3(0.4f), 0.3f, 7);
        block(solid, {cx - 0.20f, kCounterTop, -14.75f}, {cx - 0.08f, kCounterTop + 0.02f, -14.60f}, M_IRON, vec3(0.4f), 0.4f, 0.004f);
        solid.add(lathe({{0.0f, 0.095f}, {0.010f, 0.092f}, {0.016f, 0.075f}, {0.008f, 0.055f}, {0.012f, 0.025f}, {0.018f, 0.018f}, {0.018f, 0.0f}, {0.0f, 0.0f}}, 16).paint(M_WOOD, vec3(0.35f, 0.2f, 0.12f), 0.3f), place({cx - 0.14f, kCounterTop + 0.02f, -14.66f}));
    }
    // Howard's field telephone, on the public's side, with its wire going out at the window.
    {
        const mat4 at = place({cx + 0.12f, kCounterTop, -12.42f}, PI / 2 + 0.12f);
        Mesh set, receiver;
        fieldTelephone(set, receiver);
        solid.add(set, at);
        props[Receiver] = receiver;
        cradle = at;
        phone = vec3(at * vec4(0, 0.18f, 0.05f, 1));
        rod(solid, {vec3(at * vec4(-0.1f, 0.05f, -0.02f, 1)), {cx + 0.20f, kCounterTop + 0.012f, -12.15f}, {cx + 0.42f, 0.9f, -12.02f}, {cx + 0.55f, 0.10f, -11.95f}, {-6.0f, 0.045f, -11.6f}, {-5.0f, 0.05f, -11.55f}, {-4.62f, 0.5f, -11.65f}, {-4.58f, 0.92f, -11.7f}, {-4.2f, 0.98f, -11.72f}, {-3.9f, 1.5f, -11.4f}}, 0.004f, M_LEATHER, vec3(0.25f), 0.3f, 6);
    }

    // ---- the drawer under the wicket, and its lock
    {
        drawer = place({kCounter0 + 0.005f, 0.865f, -14.2f}, -PI / 2);
        const float W = 0.27f, H = 0.085f, D = 0.46f;
        // The case it runs in.
        for (float s : {-1.0f, 1.0f}) block(solid, {kCounter0 + 0.01f, 0.76f, -14.2f + s * (W + 0.022f) - 0.02f}, {kCounter1 - 0.05f, 0.985f, -14.2f + s * (W + 0.022f) + 0.02f}, M_WOOD, dark, 0.45f);
        block(solid, {kCounter0 + 0.01f, 0.745f, -14.2f - W - 0.04f}, {kCounter1 - 0.05f, 0.772f, -14.2f + W + 0.04f}, M_WOOD, dark, 0.45f);
        block(solid, {kCounter0 + 0.01f, 0.957f, -14.2f - W - 0.04f}, {kCounter1 - 0.05f, 0.985f, -14.2f + W + 0.04f}, M_WOOD, dark, 0.45f);
        Mesh d;
        block(d, {-W, -H, -0.022f}, {W, H, 0}, M_WOOD, oak, 0.35f, 0.004f);
        block(d, {-W + 0.012f, -H + 0.006f, -D}, {W - 0.012f, -H + 0.016f, -0.02f}, M_WOOD, oak * 0.7f, 0.4f);
        for (float s : {-1.0f, 1.0f}) block(d, {s * (W - 0.018f) - 0.006f, -H + 0.006f, -D}, {s * (W - 0.018f) + 0.006f, H - 0.03f, -0.02f}, M_WOOD, oak * 0.7f, 0.4f);
        block(d, {-W + 0.012f, -H + 0.006f, -D - 0.006f}, {W - 0.012f, H - 0.03f, -D + 0.006f}, M_WOOD, oak * 0.7f, 0.4f);
        block(d, {-0.03f, -H + 0.016f, -D}, {-0.022f, H - 0.04f, -0.16f}, M_WOOD, oak * 0.7f, 0.4f);
        // A brass plate with five slots in it.
        const float px = 0.125f, y0 = -0.018f, y1 = 0.066f, pitch = 0.040f, mid = 0.024f, slotW = 0.0148f, slotH = 0.0165f;
        block(d, {-px, y0, 0}, {px, mid - slotH, 0.0055f}, M_LEAD, kBrass * 0.8f, 0.35f, 0.0012f);
        block(d, {-px, mid + slotH, 0}, {px, y1, 0.0055f}, M_LEAD, kBrass * 0.8f, 0.35f, 0.0012f);
        for (int k = 0; k <= 5; ++k) {
            const float a = k == 0 ? -px : (k - 3) * pitch + slotW, b = k == 5 ? px : (k - 2) * pitch - slotW;
            block(d, {a, mid - slotH - 0.001f, 0}, {b, mid + slotH + 0.001f, 0.0053f}, M_LEAD, kBrass * 0.8f, 0.35f);
        }
        block(d, {-0.10f, mid - slotH, 0.0002f}, {0.10f, mid + slotH, 0.0006f}, M_VOID);
        for (int k = 0; k < 5; ++k) wheel[k] = {(k - 2) * pitch, mid, -0.0125f};
        for (vec2 s : {vec2(-px + 0.008f, y0 + 0.008f), vec2(px - 0.008f, y0 + 0.008f), vec2(-px + 0.008f, y1 - 0.008f), vec2(px - 0.008f, y1 - 0.008f)})
            d.add(lathe({{0.0f, 0.0022f}, {0.0030f, 0.0016f}, {0.0040f, 0.0f}}, 12).paint(M_LEAD, kBrass * 0.6f, 0.3f), place({s.x, s.y, 0.0055f}, 0, vec3(1), PI / 2));
        // The pull: half a cup.
        d.add(sheet(18, 8, [](float u, float v) {
            const float a = PI * u, b = PI / 2 * v;
            return vec3(0.042f * std::cos(a), -0.052f + 0.022f * std::sin(a) * std::cos(b), 0.003f + 0.024f * std::sin(b) * std::sin(a));
        }).paint(M_LEAD, kBrass * 0.7f, 0.3f));
        // Small change nobody came back for.
        for (int k = 0; k < 9; ++k) d.add(lathe({{0.0f, 0.0016f}, {0.0095f, 0.0016f}, {0.0095f, 0.0f}, {0.0f, 0.0f}}, 18).paint(M_LEAD, k % 3 ? kBrass * 0.45f : vec3(1.3f), 0.4f), place({0.06f + 0.022f * (k % 5), -H + 0.017f + 0.0017f * (k / 5), -0.11f - 0.025f * (k / 3) - 0.004f * (k % 2)}, 0, vec3(1), 0.03f * (k % 3)));
        props[Drawer] = d;
        props[Dial] = dial();
        Mesh book;
        block(book, {-0.105f, 0, -0.15f}, {0.105f, 0.004f, 0.15f}, M_LEATHER, vec3(0.34f, 0.20f, 0.15f), 0.4f, 0.0015f);
        block(book, {-0.100f, 0.004f, -0.146f}, {0.103f, 0.026f, 0.146f}, M_PAPER, vec3(0.75f, 0.70f, 0.56f), 0.2f, 0.002f);
        block(book, {-0.105f, 0.026f, -0.15f}, {0.105f, 0.030f, 0.15f}, M_LEATHER, vec3(0.34f, 0.20f, 0.15f), 0.4f, 0.0015f);
        block(book, {-0.055f, 0.030f, -0.085f}, {0.055f, 0.0308f, -0.025f}, M_PAPER, vec3(0.8f, 0.76f, 0.64f), 0.2f);
        props[Register] = book;
        Mesh key;
        std::vector<vec3> bow;
        for (int k = 0; k <= 20; ++k) bow.push_back({0.016f * std::cos(k * PI / 10), 0.004f, 0.016f * std::sin(k * PI / 10)});
        key.add(tube(bow, {0.0030f}, 7, false).paint(M_IRON, vec3(1.2f), 0.3f));
        rod(key, {{0, 0.004f, 0.016f}, {0, 0.004f, 0.095f}}, 0.0036f, M_IRON, vec3(1.2f), 0.3f);
        block(key, {0, 0.002f, 0.075f}, {0.018f, 0.0055f, 0.081f}, M_IRON, vec3(1.2f), 0.3f);
        block(key, {0, 0.002f, 0.086f}, {0.018f, 0.0055f, 0.094f}, M_IRON, vec3(1.2f), 0.3f);
        key.add(box({0.040f, 0.0012f, 0.070f}).paint(M_PAPER, vec3(0.75f, 0.66f, 0.46f), 0.2f), place({-0.030f, 0.0025f, -0.045f}, 0.5f));
        props[SchoolKey] = key;
    }
    // Peg's note, tacked up where only the clerk would see it.
    {
        const vec3 at(kCounter0 - 0.004f, 0.83f, -15.0f);
        block(solid, {kCounter0, 0.62f, -15.35f}, {kCounter0 + 0.02f, 0.985f, -14.64f}, M_WOOD, dark, 0.45f);
        solid.add(sheet(8, 8, [](float u, float v) { return vec3((u - 0.5f) * 0.15f, (v - 0.5f) * 0.105f, 0.003f + 0.010f * std::pow(std::max(0.0f, 0.4f - v), 2.0f) * 8 * u); }).paint(M_PAPER, vec3(0.88f, 0.82f, 0.66f), 0.1f), place(at, -PI / 2, vec3(1), 0, 0.04f));
        solid.add(ball(0.0035f, 8).paint(M_LEAD, kBrass, 0.3f), place(at + vec3(-0.004f, 0.045f, 0)));
        lean("note", at, 0.13f, 1.7f, at + vec3(-0.52f, 0.36f, 0.05f), true);
    }

    // ---- the sorting case on the back wall
    {
        const float x0 = kX0 + 0.02f, x1 = x0 + 0.34f, z0 = -15.7f, z1 = -12.9f;
        block(solid, {x0, 0, z0}, {x1 + 0.08f, 0.86f, z1}, M_WOOD, dark, 0.5f, 0.004f);
        block(solid, {x0, 0.86f, z0 - 0.03f}, {x1 + 0.16f, 0.90f, z1 + 0.03f}, M_WOOD, oak, 0.4f, 0.006f);
        for (int k = 0; k < 4; ++k)
            for (int j = 0; j < 2; ++j) {
                const float z = z0 + 0.06f + k * 0.69f, y = 0.10f + j * 0.37f;
                block(solid, {x1 + 0.08f, y, z}, {x1 + 0.095f, y + 0.33f, z + 0.63f}, M_WOOD, oak * 0.85f, 0.45f, 0.004f);
                rod(solid, {{x1 + 0.095f, y + 0.18f, z + 0.27f}, {x1 + 0.12f, y + 0.175f, z + 0.28f}, {x1 + 0.12f, y + 0.175f, z + 0.35f}, {x1 + 0.095f, y + 0.18f, z + 0.36f}}, 0.005f, M_LEAD, kBrass * 0.6f, 0.3f);
            }
        const float y0 = 0.90f, y1 = 2.22f;
        slab(solid, {x0 + 0.01f, y0, z1}, {0, 0, z0 - z1}, {0, y1 - y0, 0}, 0.012f, M_WOOD, dark * 0.7f, 0.5f);
        block(solid, {x0, y1, z0 - 0.05f}, {x1 + 0.05f, y1 + 0.05f, z1 + 0.05f}, M_WOOD, oak, 0.4f, 0.008f);
        // Six wide holes with names, and rows of small ones over them.
        const float big = 0.30f;
        for (int k = 0; k <= 6; ++k) {
            const float z = glm::mix(z1, z0, k / 6.0f);
            block(solid, {x0, y0, z - 0.008f}, {x1, y0 + big, z + 0.008f}, M_WOOD, oak * 0.9f, 0.45f);
        }
        for (int r = 0; r <= 6; ++r) {
            const float y = y0 + big + r * (y1 - y0 - big) / 6;
            if (r < 6) block(solid, {x0, y - 0.007f, z0}, {x1, y + 0.007f, z1}, M_WOOD, oak * 0.9f, 0.45f);
        }
        for (int c = 0; c <= 14; ++c) block(solid, {x0, y0 + big, glm::mix(z0, z1, c / 14.0f) - 0.006f}, {x1, y1, glm::mix(z0, z1, c / 14.0f) + 0.006f}, M_WOOD, oak * 0.85f, 0.45f);
        const auto letters = [&](vec3 at, float wide, float deep, float tall, int n) {  // a bundle, swollen and slumped
            for (int k = 0; k < n; ++k) {
                const float g = rng.range(0.45f, 0.9f), w = wide * rng.range(0.75f, 0.98f), h = tall / n;
                solid.add(sheet(6, 4, [&, seed = rng.next() % 999](float u, float v) {
                    return vec3((v - 0.5f) * deep, 0.010f * noise3(vec3(u * 3, v * 2, seed)) + h * 0.3f, (u - 0.5f) * w);
                }).paint(M_PAPER, vec3(0.84f, 0.78f, 0.62f) * g, 0.4f), place(at + vec3(rng.range(-0.03f, 0.03f), h * k, 0), rng.range(-0.08f, 0.08f)));
            }
        };
        const char* names[] = {"PARSONAGE", "METCALF, J.", "METCALF, H.", "SCHOOLHOUSE", "FORGE", "HALE"};
        const float cell = (z1 - z0) / 6;
        for (int k = 0; k < 6; ++k) {  // left to right for someone facing it
            const float z = z1 - (k + 0.5f) * cell;
            block(solid, {x1, y0 + big - 0.055f, z - 0.14f}, {x1 + 0.004f, y0 + big - 0.012f, z + 0.14f}, M_PAPER, vec3(0.80f, 0.74f, 0.58f), 0.2f);
            const float wide = 0.0080f * static_cast<float>(std::string(names[k]).size());
            decals.push_back({names[k], place({x1 + 0.0052f, y0 + big - 0.045f, z + wide}, PI / 2), 0.026f, vec3(0.05f, 0.045f, 0.04f)});
            if (k == 5) continue;
            letters({x0 + 0.20f, y0 + 0.004f, z}, cell * 0.72f, 0.24f, 0.05f + 0.03f * static_cast<float>(k % 3), 7);
        }
        for (int k = 0; k < 30; ++k) {
            const int c = rng.next() % 14, r = rng.next() % 6;
            letters({x0 + 0.18f, y0 + big + 0.012f + r * (y1 - y0 - big) / 6, glm::mix(z0, z1, (c + 0.5f) / 14.0f)}, 0.16f, 0.24f, 0.05f, 3);
        }
        // One of them is still an envelope, and was never slit.
        const vec3 at(x1 - 0.01f, y0 + 0.115f, z1 - 2.5f * cell);
        solid.add(box({0.165f, 0.0025f, 0.095f}).paint(M_PAPER, vec3(1.0f, 0.95f, 0.80f), 0.1f), place(at, PI / 2 - 0.25f, vec3(1), 0.08f, 0.0f));
        lean("letter", at, 0.15f, 1.7f, at + vec3(0.42f, 0.42f, 0.03f), true);
        const vec3 hale(x1, y0 + 0.16f, z1 - 5.5f * cell);
        lean("hale", hale, 0.17f, 1.8f, hale + vec3(0.62f, 0.30f, 0.10f), true);
        // The seed packet, propped on the ledge.
        const vec3 packet(x1 + 0.075f, y0 + 0.048f, z1 - 4.0f * cell);
        solid.add(box({0.080f, 0.002f, 0.115f}, 0.0005f).paint(M_PAPER, vec3(0.95f, 0.86f, 0.62f), 0.1f), place(packet, PI / 2 + 0.12f, vec3(1), 0.95f));
        lean("route", packet, 0.11f, 1.7f, packet + vec3(0.36f, 0.36f, 0.02f), true);
        blocks.push_back({kX0 - 0.2f, z0 - 0.03f, x1 + 0.17f, z1 + 0.03f});
        walls_.push_back({{kX0, 0, z0}, {x1, y1, z1}, vec3(0.18f, 0.12f, 0.08f)});
    }

    // ---- one wall of shelves
    {
        const float x0 = kX0 + 0.05f, x1 = -7.80f, z = kZ0 + 0.02f, d = 0.36f;
        for (float y : {0.10f, 0.55f, 0.98f, 1.40f, 1.80f, 2.18f}) {
            if (y == 1.40f) {  // one end has let go
                slab(solid, {x0, y, z}, {(x1 - x0) * 0.62f, 0, 0}, {0, 0, d}, 0.026f, M_WOOD, oak * 0.8f, 0.45f);
                slab(solid, {x0 + (x1 - x0) * 0.62f, y, z}, {(x1 - x0) * 0.36f, -0.38f, 0}, {0, 0, d}, 0.026f, M_WOOD, oak * 0.8f, 0.45f);
            } else {
                slab(solid, {x0, y, z}, {x1 - x0, 0, 0}, {0, 0, d}, 0.026f, M_WOOD, oak * 0.8f, 0.45f);
            }
        }
        for (float x : {x0, (x0 + x1) / 2, x1}) block(solid, {x - 0.015f, 0, z}, {x + 0.015f, 2.25f, z + d}, M_WOOD, oak * 0.75f, 0.45f);
        const auto parcel = [&](vec3 at, vec3 size, float yaw) {
            // Brown paper that has been wet for years: sunk in on top, creased, tight where the string is, and stained from below.
            const float seed = rng.range(0, 90);
            const vec3 brown = vec3(0.175f, 0.105f, 0.048f) * rng.range(0.75f, 1.2f), h = size * 0.5f;
            Mesh m = stoneBlock(size, 0.07f, 0.002f, rng.next(), 22).paint(M_PAPER, brown, 0.55f);
            for (Vertex& v : m.v) {
                const vec3 q = v.p / h;
                const float fold = 1 - std::abs(2 * noise3(v.p * 21.0f + seed) - 1), fine = 1 - std::abs(2 * noise3(v.p * 47.0f + seed + 30.0f) - 1);
                const float tied = std::exp(-std::pow(v.p.x / 0.012f, 2.0f)) + std::exp(-std::pow(v.p.z / 0.012f, 2.0f));
                v.p += v.n * (0.0036f * (fold * fold * fold - 0.6f) + 0.0020f * (fine * fine * fine - 0.6f) - 0.002f * std::min(tied, 1.0f));
                if (q.y > 0.5f) v.p.y -= 0.05f * size.y * (1 - q.x * q.x) * (1 - q.z * q.z);
                v.p.y = std::max(v.p.y, -h.y);
                const float wet = glm::smoothstep(0.35f, 0.75f, noise3(v.p * 9.0f + seed + 50.0f) + 0.35f * (0.2f - q.y)), silt = glm::smoothstep(0.45f, 0.8f, noise3(v.p * 16.0f + seed + 70.0f)) * glm::smoothstep(0.0f, 0.8f, v.n.y);
                v.tint = vec4(glm::mix(glm::mix(brown, brown * vec3(0.42f, 0.38f, 0.36f), wet), vec3(0.13f, 0.11f, 0.08f), 0.7f * silt), v.tint.a);
            }
            const mat4 there = place(at + vec3(0, size.y / 2, 0), yaw);
            solid.add(m.smooth(), there);
            for (int s = 0; s < 2; ++s) {
                const vec3 side = s ? vec3(h.x, 0, 0) : vec3(0, 0, h.z), up(0, h.y, 0);
                std::vector<vec3> round;
                for (int k = 0; k <= 28; ++k) {
                    const float a = 2 * PI * static_cast<float>(k) / 28, c = std::cos(a), n = std::sin(a), r = 1 / std::max(std::abs(c), std::abs(n));
                    vec3 on = side * std::clamp(c * r, -1.0f, 1.0f) + up * std::clamp(n * r, -1.0f, 1.0f);
                    if (n > 0.6f) on.y -= 0.05f * size.y * (1 - c * c * r * r);
                    round.push_back(vec3(there * vec4(on, 1)));
                }
                rod(solid, round, 0.0024f, M_CANVAS, vec3(0.30f, 0.25f, 0.17f), 0.5f, 6);
            }
        };
        for (float y : {0.115f, 0.565f, 0.995f, 1.815f})
            for (float x = x0 + 0.18f; x < x1 - 0.15f;) {
                const float w = rng.range(0.14f, 0.36f), h = rng.range(0.09f, 0.27f);
                if (rng.f() < 0.72f) parcel({x + w / 2 - 0.1f, y, z + 0.18f}, {w, h, rng.range(0.16f, 0.27f)}, rng.range(-0.15f, 0.15f));
                x += w + rng.range(0.03f, 0.22f);
            }
        for (int k = 0; k < 7; ++k) {  // ledgers, leaning on each other
            const float h = rng.range(0.24f, 0.31f), t = rng.range(0.022f, 0.045f);
            solid.add(box({t, h, 0.22f}, 0.004f).paint(M_LEATHER, glm::mix(vec3(0.32f, 0.12f, 0.10f), vec3(0.15f, 0.2f, 0.18f), rng.f()), 0.4f), place({x0 + 0.10f + 0.055f * k, 1.415f + h / 2, z + 0.16f}, 0, vec3(1), 0, -0.10f - 0.02f * k));
        }
        for (int k = 0; k < 3; ++k) solid.add(lathe({{0.0f, 0.16f}, {0.055f, 0.16f}, {0.057f, 0.15f}, {0.053f, 0.145f}, {0.053f, 0.0f}, {0.0f, 0.0f}}, 20).paint(M_IRON, vec3(0.75f, 0.6f, 0.5f), 0.4f), place({x0 + 0.75f + 0.15f * k, 1.413f, z + 0.17f}));
        look("shelves", {(x0 + x1) / 2, 1.25f, z + 0.2f}, 0.55f, 1.9f, true);
        blocks.push_back({kX0 - 0.2f, kZ0 - 0.2f, kCounter0, z + d + 0.03f});
        walls_.push_back({{kX0, 0, kZ0}, {x1, 2.25f, z + d}, vec3(0.18f, 0.12f, 0.08f)});
    }

    // ---- the public side: notices, a clock, a bench, a stove
    {
        const float x = kX1 - 0.012f;
        const auto notice = [&](float z, float y, float w, float h, vec3 tint, float roll) {
            solid.add(sheet(6, 8, [&](float u, float v) { return vec3((u - 0.5f) * w, (v - 0.5f) * h, 0.004f + 0.05f * std::pow(std::max(0.0f, 0.30f - v), 2.0f) * (1 + u) + 0.002f * noise3(vec3(u * 4, v * 4, z))); }).paint(M_PAPER, tint, 0.15f), place({x - 0.012f, y, z}, -PI / 2, vec3(1), 0, roll));
        };
        // Facing the street wall, +z is to the right.
        const vec3 tally(x - 0.01f, 1.50f, -15.55f);
        solid.add(box({0.74f, 0.78f, 0.022f}, 0.004f).paint(M_WOOD, dark, 0.4f), place({x + 0.004f, 1.52f, -15.72f}, -PI / 2));
        notice(tally.z, tally.y, 0.24f, 0.36f, vec3(0.60f, 0.53f, 0.38f), 0.02f);
        for (int k = 0; k < 11; ++k) block(solid, {x - 0.0195f, 1.625f - 0.022f * k, tally.z - 0.085f}, {x - 0.0180f, 1.628f - 0.022f * k, tally.z + (k % 3 ? 0.045f : 0.07f)}, M_ENAMEL, vec3(0.03f), 0.1f);
        // Beside it, what the Commission had to say, and a man the postmaster was told to look out for.
        print("vacate", place({x - 0.0085f, 1.655f, -15.90f}, -PI / 2, vec3(1), 0, -0.02f), 0.265f, 0.014f, 0, 0.72f);
        print("wanted", place({x - 0.0085f, 1.315f, -15.905f}, -PI / 2, vec3(1), 0, 0.05f), 0.185f, 0.016f, 0, 0.72f);
        lean("vacate", {x - 0.01f, 1.655f, -15.90f}, 0.15f, 1.7f, {x - 0.44f, 1.66f, -15.88f}, true);
        lean("tally", tally, 0.20f, 1.9f, tally + vec3(-0.62f, 0.06f, 0.04f), true);

        const vec3 clock(x - 0.03f, 2.36f, kDoorZ);
        solid.add(lathe({{0.0f, 0.02f}, {0.15f, 0.02f}, {0.155f, 0.03f}, {0.175f, 0.05f}, {0.19f, 0.03f}, {0.195f, 0.0f}, {0.0f, 0.0f}}, 40).paint(M_WOOD, dark, 0.35f), place(clock, 0, vec3(1), 0, PI / 2));
        solid.add(lathe({{0.0f, 0.0235f}, {0.148f, 0.0235f}}, 40).paint(M_ENAMEL, vec3(0.80f, 0.76f, 0.64f), 0.3f), place(clock, 0, vec3(1), 0, PI / 2));
        for (int k = 0; k < 12; ++k) solid.add(box({0.006f, k % 3 ? 0.018f : 0.030f, 0.002f}).paint(M_ENAMEL, vec3(0.03f)), place(clock - vec3(0.0245f, 0, 0), -PI / 2) * glm::rotate(mat4(1), k * PI / 6, vec3(0, 0, 1)) * place({0, 0.125f, 0}));
        for (vec2 h : {vec2(-1.876f, 0.072f), vec2(-3.665f, 0.115f)})  // twenty-five to four
            solid.add(box({0.008f, h.y, 0.002f}).paint(M_ENAMEL, vec3(0.03f)), place(clock - vec3(0.026f, 0, 0), -PI / 2) * glm::rotate(mat4(1), h.x, vec3(0, 0, 1)) * place({0, h.y / 2, 0}));
        look("clock", clock, 0.24f, 2.6f, true);

        // The bench, along the uphill wall.
        const float bx0 = -6.75f, bx1 = -5.75f;
        slab(solid, {bx0, 0.44f, kZ0 + 0.08f}, {bx1 - bx0, 0, 0}, {0, 0, 0.36f}, 0.035f, M_WOOD, oak * 0.85f, 0.45f);
        slab(solid, {bx0, 0.55f, kZ0 + 0.05f}, {bx1 - bx0, 0, 0}, {0, 0.34f, -0.02f}, 0.028f, M_WOOD, oak * 0.85f, 0.45f);
        for (float bx : {bx0 + 0.06f, bx1 - 0.06f}) block(solid, {bx - 0.02f, 0, kZ0 + 0.06f}, {bx + 0.02f, 0.86f, kZ0 + 0.42f}, M_WOOD, oak * 0.75f, 0.5f, 0.004f);
        blocks.push_back({bx0, kZ0 - 0.2f, bx1, kZ0 + 0.46f});
        solid.add(stoneBlock({0.42f, 0.26f, 0.34f}, 0.8f, 0.05f, 91, 9).paint(M_CANVAS, vec3(0.45f, 0.42f, 0.34f), 0.7f), place({bx0 + 0.45f, 0.58f, kZ0 + 0.26f}, 0.3f));  // a mail sack that has lain down

        // A pot-bellied stove in the low corner.
        const vec3 s(-5.15f, 0, -16.75f);
        const vec3 iron(0.55f, 0.52f, 0.5f);
        solid.add(lathe({{0.0f, 1.02f}, {0.05f, 1.02f}, {0.17f, 0.96f}, {0.185f, 0.92f}, {0.15f, 0.90f}, {0.17f, 0.80f}, {0.215f, 0.62f}, {0.20f, 0.44f}, {0.15f, 0.34f}, {0.20f, 0.30f}, {0.205f, 0.24f}, {0.0f, 0.24f}}, 28).paint(M_IRON, iron, 0.4f), place(s));
        for (int k = 0; k < 4; ++k) {
            const float a = k * PI / 2 + PI / 4;
            rod(solid, {s + vec3(0.14f * std::cos(a), 0.26f, 0.14f * std::sin(a)), s + vec3(0.22f * std::cos(a), 0.12f, 0.22f * std::sin(a)), s + vec3(0.21f * std::cos(a), -0.02f, 0.21f * std::sin(a))}, 0.018f, M_IRON, iron, 0.5f);
        }
        solid.add(tube({s + vec3(0, 0.95f, 0), s + vec3(0, 2.1f, 0), s + vec3(0.02f, 2.35f, -0.05f), s + vec3(0.06f, 3.3f, -0.12f)}, {0.062f}, 16).paint(M_IRON, iron * 0.9f, 0.5f));
        pillars.push_back({s.x, s.z, 0.26f});
    }
    print("postage", place({cx + 0.1215f, 1.66f, -15.45f}, PI / 2, vec3(1), 0, 0.012f), 0.33f, 0.012f, 0, 0.72f);
    tin("tin-tea", place({kX1 + kWall + 0.03f, 1.62f, -15.95f}, PI / 2, vec3(1), 0, -0.03f), 0.78f, 0.8f);
    look("counter", {cx, 1.25f, -15.4f}, 0.30f, 2.0f, true);
    lean("phone", phone, 0.20f, 1.7f, phone + vec3(0.55f, 0.35f, 0.05f), true);
}

// ---------------------------------------------------------------- up and down the street

void StreetPlace::buildLots() {
    Rng rng(29);
    const auto on = [&](float x, float z, float sink = 0) { return vec3(x, groundAt({x, z}) - sink, z); };
    Barriers bars(*this, 31);
    const auto stoop = [&](float side, float front, float z, float y) {
        solid.add(stoneBlock({1.05f, 0.24f, 1.5f}, 0.14f, 0.02f, rng.next(), 8).paint(M_STONE, vec3(0.9f), 0.6f), place({side * (front - 0.45f), y - 0.13f, z}));
        solid.add(stoneBlock({0.42f, 0.20f, 1.3f}, 0.14f, 0.02f, rng.next(), 7).paint(M_STONE, vec3(0.8f), 0.7f), place({side * (front - 1.12f), y - 0.30f, z}));
        const auto deck = [&](float from, float to, float half, float top) { decks_.push_back({side > 0 ? vec4(front - to, z - half, front - from, z + half) : vec4(-front + from, z - half, -front + to, z + half), top}); };
        deck(-0.2f, 0.97f, 0.75f, y - 0.01f), deck(0.97f, 1.33f, 0.65f, y - 0.20f);
    };
    const auto stands_ = [&](const Framed& f, float side, float front, float y, float first) {
        const float z0 = side < 0 ? first - f.w : first, z1 = z0 + f.w;
        blocks.push_back(side > 0 ? vec4(front - 0.1f, z0, front + f.d, z1) : vec4(-front - f.d, z0, -front + 0.1f, z1));
        walls_.push_back({{side > 0 ? front : -front - f.d, y - 0.6f, z0}, {side > 0 ? front + f.d : -front, y + f.high, z1}, vec3(0.2f)});
    };

    // ---- on the right going up: J. Metcalf
    {
        const float first = 6.2f, front = 6.6f, y = slopeAt(9.6f) + 0.42f;
        Framed f;
        f.w = 7.0f, f.d = 6.0f, f.high = 2.7f, f.peak = 2.3f, f.gableFront = false;
        f.paint = vec3(0.82f, 0.86f, 0.90f), f.lost = 0.22f, f.roofLost[0] = 0.42f, f.roofLost[1] = 0.62f;
        f.front = {{3.0f, 0.0f, 3.95f, 2.05f}, {0.9f, 0.8f, 1.9f, 2.05f}, {5.05f, 0.8f, 6.05f, 2.05f}};
        f.left = {{2.4f, 0.8f, 3.4f, 2.0f}}, f.right = {{1.2f, 0.8f, 2.2f, 2.0f}}, f.back = {{2.0f, 0.8f, 3.0f, 2.0f}};
        const mat4 at = lot(1, front, y, first);
        solid.add(framed(f, 9), at);
        solid.add(doorLeaf(0.9f, 2.0f, vec3(0.34f, 0.15f, 0.12f)), at * place({3.03f, 0.02f, 0.02f}, 1.25f));
        block(solid, {front, y - 0.05f, first}, {front + f.d, y, first + f.w}, M_WOOD, kDarkWood * 0.8f, 0.7f);
        solid.add(chimney(5.8f, 910, 5), at * place({6.2f, -0.2f, -3.2f}, PI / 2));
        stoop(1, front, first + 3.48f, y);
        stands_(f, 1, front, y, first);
        const mat4 board = at * place({4.55f, 1.45f, 0.205f}, 0, vec3(1), 0, -0.05f);
        solid.add(box({0.76f, 0.17f, 0.022f}, 0.004f).paint(M_WOOD, kWhite * 0.7f, 0.4f), board);
        decals.push_back({"J. METCALF", board * place({-0.325f, -0.034f, 0.0125f}), 0.082f, vec3(0.03f)});
        look("joss", vec3(board * vec4(0, 0, 0, 1)), 0.45f, 3.0f);
        solid.add(chair(false), place({front - 0.45f, y, first + 1.6f}, -PI / 2 + 0.4f, vec3(1), 0, 0.0f));
        tin("tin-condemned", at * place({2.55f, 1.50f, 0.215f}, 0, vec3(1), 0, -0.07f), 0.42f, 0.8f);
        // What they could not lift. Through the windows and the gaps it is all still where it stood.
        solid.add(drowned(sofa(vec3(0.17f, 0.045f, 0.035f)), 1), at * place({1.35f, 0, -4.1f}, 0.22f));
        solid.add(drowned(table_(1.30f, 0.80f), 2), at * place({5.35f, 0, -2.35f}, 0.12f));
        solid.add(drowned(crockery(5, 3), 3), at * place({5.15f, 0.76f, -2.30f}, 0.4f)).add(drowned(crockery(1, 9), 4), at * place({5.68f, 0.76f, -2.52f}, 2.0f));
        solid.add(drowned(chair(false), 5), at * place({5.10f, 0, -1.62f}, 2.9f)).add(drowned(chair(false), 6), at * place({4.35f, 0.20f, -2.9f}, 1.1f, vec3(1), 0.1f, 1.45f));
        solid.add(drowned(chestOf(1.05f, 1.02f, 0.46f, 4, vec3(0.5f, 0.42f, 0.34f), vec3(0.5f)), 7), at * place({1.7f, 0, -5.72f}));
        solid.add(drowned(mirror(0.52f, 0.70f), 8), at * place({1.7f, 1.55f, -5.78f}, 0, vec3(1), 0, 0.06f));
        solid.add(drowned(clock(0.15f, 3.58f), 9), at * place({4.1f, 1.82f, -5.79f}));
        solid.add(drowned(bookcase(0.9f, 1.75f, 5, 12), 10), at * place({5.55f, 0, -5.78f}, 0, vec3(1), 0, 0.0f));
        for (int k = 0; k < 9; ++k) hangWeed(solid, vec3(at * vec4(rng.range(0.6f, 6.4f), rng.range(1.6f, 2.6f), rng.range(-5.4f, -0.8f), 1)), rng.range(0.3f, 1.0f), 0.035f, rng.next());
    }
    // ---- and a wall between him and his brother
    bars.wall({{6.55f, 6.1f}, {5.95f, 5.8f}, {5.9f, 2.4f}, {6.5f, 2.1f}}, 1.20f, true);
    for (float x = 6.3f; x < 12; x += 0.43f)
        for (int c = 0; c < 6; ++c) {
            const float g = rng.range(0.55f, 0.95f);
            solid.add(stoneBlock({0.5f, 0.25f, 0.46f}, 0.45f, 0.06f, rng.next(), 5).paint(M_STONE, vec3(g), 0.65f), place(on(x, 4.2f) + vec3(0, 0.02f + 0.225f * c, 0), rng.range(-0.1f, 0.1f)));
        }
    // ---- H. Metcalf: the roof is down inside it, and the front leans
    {
        const float first = -5.4f, front = 6.5f, y = slopeAt(-1.8f) + 0.40f;
        Framed f;
        f.w = 7.4f, f.d = 5.5f, f.high = 2.6f, f.peak = 0.4f, f.gableFront = false;
        f.paint = vec3(1.20f, 1.05f, 0.62f), f.lost = 0.46f, f.roofLost[0] = 0.96f, f.roofLost[1] = 0.98f;
        f.front = {{3.3f, 0.0f, 4.2f, 2.05f}, {1.0f, 0.8f, 2.0f, 2.05f}, {5.4f, 0.8f, 6.4f, 2.05f}};
        f.right = {{2.0f, 0.8f, 3.0f, 2.0f}};
        const mat4 at = lot(1, front, y, first) * glm::rotate(mat4(1), -0.035f, vec3(1, 0, 0));
        solid.add(framed(f, 23), at);
        block(solid, {front, y - 0.08f, first}, {front + f.d, y - 0.03f, first + f.w}, M_WOOD, kDarkWood * 0.8f, 0.7f);
        for (int k = 0; k < 40; ++k) solid.add(box({rng.range(0.8f, 2.6f), 0.03f, 0.14f}).paint(M_WOOD, kGrayWood * rng.range(0.5f, 1.0f), 0.7f), place({front + rng.range(0.5f, 5), y + rng.range(0.0f, 0.55f), first + rng.range(0.6f, 6.8f)}, rng.range(0, 6), vec3(1), rng.range(-0.3f, 0.3f), rng.range(-0.3f, 0.3f)));
        solid.add(chimney(6.0f, 911, 5), at * place({3.7f, -0.2f, -4.6f}));
        stoop(1, front, first + 3.75f, y);
        stands_(f, 1, front, y, first);
        const mat4 board = at * place({2.65f, 1.45f, 0.205f}, 0, vec3(1), 0, 0.09f);
        solid.add(box({0.76f, 0.17f, 0.022f}, 0.004f).paint(M_WOOD, kWhite * 0.7f, 0.4f), board);
        decals.push_back({"H. METCALF", board * place({-0.325f, -0.034f, 0.0125f}), 0.082f, vec3(0.03f)});
        look("harry", vec3(board * vec4(0, 0, 0, 1)), 0.45f, 3.0f);
        tin("tin-condemned", at * place({4.86f, 1.42f, 0.215f}, 0, vec3(1), 0, 0.12f), 0.42f, 0.8f);
        solid.add(drowned(washstand(5), 11), at * place({6.2f, 0.02f, -2.2f}, -0.7f, vec3(1), 0.03f, 0.05f));
        solid.add(bedstead(), at * place({1.6f, 0.05f, -2.7f}, 0.25f, vec3(1), 0.06f, 0.08f));
    }
    // ---- the forge, open to the street
    {
        const float first = -19.0f, front = 6.7f, w = 7.2f, d = 5.5f, y = slopeAt(-15.4f) + 0.12f;
        Framed f;
        f.w = w, f.d = d, f.high = 3.0f, f.peak = 1.9f, f.gableFront = true;
        f.paint = vec3(0.55f, 0.24f, 0.18f), f.lost = 0.30f, f.roofLost[0] = 0.45f, f.roofLost[1] = 0.38f;
        f.front = {{1.3f, 0.0f, 5.9f, 2.65f}};
        f.right = {{2.0f, 1.0f, 3.2f, 2.0f}};
        const mat4 at = lot(1, front, y, first);
        solid.add(framed(f, 31), at);
        solid.add(box({6.8f, 0.16f, 5.4f}).paint(M_MUD, vec3(0.6f), 0.5f), at * place({w / 2, -0.10f, -d / 2}));
        // The hearth, its hood, and the bellows that fed it.
        for (int c = 0; c < 4; ++c)
            for (int k = 0; k < 5; ++k)
                for (int s = 0; s < 3; ++s) solid.add(stoneBlock({0.36f, 0.22f, 0.40f}, 0.2f, 0.02f, rng.next(), 4).paint(M_STONE, vec3(0.42f, 0.36f, 0.33f) * rng.range(0.7f, 1.1f), 0.4f), at * place({2.0f + 0.37f * k + (c % 2 ? 0.08f : 0), 0.10f + 0.22f * c, -d + 0.9f + 0.41f * s}));
        for (int k = 0; k < 4; ++k) {
            const float a = k * PI / 2;
            const vec3 c(2.8f, 0, -d + 1.2f);
            const vec3 u(std::cos(a), 0, std::sin(a)), v(-std::sin(a), 0, std::cos(a));
            Mesh q = sheet(4, 6, [&](float s, float t) {
                const float r = glm::mix(0.72f, 0.20f, std::pow(t, 0.6f));
                return c + u * r + v * (r * (2 * s - 1)) + vec3(0, 1.75f + 1.3f * t, 0);
            });
            solid.add(q.paint(M_IRON, vec3(0.6f, 0.5f, 0.45f), 0.4f), at);
        }
        for (float s : {-1.0f, 1.0f}) solid.add(sheet(10, 6, [s](float u, float v) { return vec3((v - 0.5f) * 0.72f * std::sin(PI * (0.12f + 0.80f * u)), s * 0.20f * (1 - 0.6f * u) + 0.02f, -0.6f + 1.2f * u); }).paint(M_WOOD, kDarkWood, 0.5f), at * place({4.6f, 1.05f, -d + 1.3f}, -PI / 2 + 0.2f));
        solid.add(tube({{-0.02f, 0, -0.55f}, {0, 0, 0.1f}, {0, 0, 0.62f}}, {0.30f, 0.24f, 0.05f}, 14).paint(M_LEATHER, vec3(0.45f, 0.32f, 0.22f), 0.5f), at * place({4.6f, 1.05f, -d + 1.3f}, -PI / 2 + 0.2f, vec3(1, 0.62f, 1)));
        // The anvil on its stump.
        const vec3 a(3.5f, 0, -1.35f);
        solid.add(stoneBlock({0.44f, 0.62f, 0.44f}, 0.6f, 0.02f, 77, 9).paint(M_WOOD, kDarkWood * 1.2f, 0.5f), at * place(a + vec3(0, 0.28f, 0)));
        Mesh anvil = surface([](vec3 p) {
            float q = sdRoundBox(p - vec3(0, 0.02f, 0), {0.13f, 0.035f, 0.10f}, 0.012f);
            q = smin(q, sdRoundBox(p - vec3(0, 0.10f, 0), {0.055f, 0.07f, 0.045f}, 0.02f), 0.05f);
            q = smin(q, sdRoundBox(p - vec3(-0.02f, 0.215f, 0), {0.17f, 0.045f, 0.055f}, 0.008f), 0.03f);
            return smin(q, sdCapsule(p, {0.14f, 0.225f, 0}, {0.33f, 0.245f, 0}, 0.045f, 0.008f), 0.03f);
        }, {-0.25f, -0.03f, -0.15f}, {0.38f, 0.30f, 0.15f}, 0.009f);
        solid.add(anvil.paint(M_IRON, vec3(0.95f), 0.4f), at * place(a + vec3(0, 0.60f, 0), 0.35f));
        rod(solid, {vec3(at * vec4(a + vec3(-0.06f, 0.88f, 0.02f), 1)), vec3(at * vec4(a + vec3(0.20f, 0.885f, 0.10f), 1))}, 0.014f, M_WOOD, kGrayWood, 0.4f);
        solid.add(box({0.05f, 0.05f, 0.13f}, 0.006f).paint(M_IRON, vec3(0.8f), 0.4f), at * place(a + vec3(-0.07f, 0.892f, 0.02f), 0.3f));
        // Shoes on a rail, tires against the wall.
        rod(solid, {vec3(at * vec4(0.35f, 2.05f, -0.10f, 1)), vec3(at * vec4(1.15f, 2.05f, -0.10f, 1))}, 0.012f, M_IRON, vec3(0.7f), 0.5f);
        for (int k = 0; k < 6; ++k) {
            std::vector<vec3> shoe;
            for (int j = 0; j <= 12; ++j) {
                const float t = -0.55f + (PI + 1.1f) * j / 12;
                shoe.push_back({0.058f * std::cos(t), -0.065f + 0.066f * std::sin(t), 0.0f});
            }
            solid.add(tube(shoe, {0.009f}, 6).paint(M_IRON, vec3(0.9f, 0.7f, 0.6f), 0.5f), at * place({0.42f + 0.13f * k, 2.05f, 0.21f}, 0, vec3(1), 0, rng.range(-0.1f, 0.1f)));
        }
        for (int k = 0; k < 3; ++k) solid.add(::wheel(0.50f + 0.06f * k, 0, M_IRON, vec3(0.8f, 0.65f, 0.55f)), at * place({6.45f + 0.10f * k, 0.56f, 0.32f + 0.06f * k}, 0, vec3(1), -0.24f));
        solid.add(barrel(rng), at * place({1.75f, 0.0f, -2.6f}));
        // His tools on the wall where he could find them in the dark, a pail to quench in, and a sign he took in trade.
        solid.add(drowned(bucket(vec3(0.4f)), 12), at * place({2.75f, 0, -1.65f}, 0.5f)).add(drowned(shovel(), 13), at * place({1.0f, 0.02f, -d + 0.34f}, 0.1f, vec3(1), -0.13f)).add(drowned(coil(0.18f, 4, 0.012f, 5), 14), at * place({0.75f, 0, -3.3f}));
        for (int k = 0; k < 8; ++k) {
            const vec3 h(w - 0.24f, 1.85f + 0.02f * std::sin(k * 3.0f), -1.0f - 0.24f * static_cast<float>(k));
            const float len = 0.46f + 0.10f * std::sin(k * 2.2f);
            for (float s : {-1.0f, 1.0f}) rod(solid, {vec3(at * vec4(h + vec3(0, 0, s * 0.022f), 1)), vec3(at * vec4(h + vec3(-0.01f, -len * 0.72f, s * 0.008f), 1)), vec3(at * vec4(h + vec3(0, -len, -s * 0.03f * (k % 3)), 1))}, 0.0085f, M_IRON, vec3(0.85f, 0.68f, 0.56f), 0.5f, 6);
            solid.add(ball(0.012f, 8).paint(M_IRON, vec3(0.8f)), at * place(h + vec3(0.02f, 0.012f, 0)));
        }
        tin("tin-soap", at * place({6.55f, 1.88f, 0.215f}, 0, vec3(1), 0, 0.05f), 0.50f, 0.6f);
        const mat4 board = at * place({w / 2, 2.95f, 0.21f});
        solid.add(box({2.7f, 0.42f, 0.03f}, 0.006f).paint(M_WOOD, vec3(0.16f, 0.13f, 0.11f), 0.4f), board);
        decals.push_back({"SMITH & FARRIER", board * place({-1.17f, -0.08f, 0.017f}), 0.20f, vec3(0.70f, 0.64f, 0.50f)});
        look("forge", vec3(at * vec4(a + vec3(0, 0.75f, 0), 1)), 0.8f, 4.4f);
        // He can go in: the front of it was never more than two doors, and they are gone.
        const float z1 = first + w, back = front + d;
        for (vec4 b : {vec4(front - 0.1f, first - 0.1f, front + 0.22f, first + 1.3f), vec4(front - 0.1f, first + 5.9f, front + 0.22f, z1 + 0.1f), vec4(front, first - 0.1f, back, first + 0.2f), vec4(front, z1 - 0.2f, back, z1 + 0.1f), vec4(back - 0.2f, first, back + 0.1f, z1),
                       vec4(back - 1.45f, first + 1.8f, back, first + 3.75f), vec4(back - 1.95f, first + 4.15f, back, first + 5.1f), vec4(front - 0.62f, first + 5.95f, front, first + 7.1f)})
            blocks.push_back(b);
        pillars.push_back({front + 1.35f, first + 3.5f, 0.30f}), pillars.push_back({front + 2.6f, first + 1.75f, 0.36f});
        for (vec4 b : {vec4(front, first, front + 0.2f, first + 1.3f), vec4(front, first + 5.9f, front + 0.2f, z1), vec4(front, first, back, first + 0.2f), vec4(front, z1 - 0.2f, back, z1), vec4(back - 0.2f, first, back, z1)})
            walls_.push_back({{b.x, y - 0.6f, b.y}, {b.z, y + f.high, b.w}, vec3(0.2f)});
    }

    // ---- on the left: a step, a chimney, and a front door in its frame with no house behind it
    {
        const float front = 6.3f, z = 9.0f, y = slopeAt(z) + 0.40f;
        const mat4 at = lot(-1, front, y, z + 3.2f);
        const vec3 trim = kWhite * 0.8f;
        solid.add(stoneBlock({0.5f, 0.6f, 6.4f}, 0.12f, 0.04f, 78, 12).paint(M_STONE, vec3(0.8f), 0.7f), place({-front - 0.2f, y - 0.36f, z}));
        for (float x : {2.68f, 3.72f}) block(solid, vec3(at * vec4(x, 1.05f, 0, 1)) - vec3(0.10f, 1.1f, 0.055f), vec3(at * vec4(x, 1.05f, 0, 1)) + vec3(0.10f, 1.1f, 0.055f), M_WOOD, trim, 0.5f, 0.006f);
        solid.add(box({1.42f, 0.14f, 0.26f}, 0.008f).paint(M_WOOD, trim, 0.5f), at * place({3.2f, 2.22f, 0}, 0, vec3(1), 0, 0.012f));
        solid.add(box({1.60f, 0.05f, 0.36f}, 0.008f).paint(M_WOOD, trim, 0.5f), at * place({3.2f, 2.31f, 0.02f}, 0, vec3(1), 0, 0.012f));
        solid.add(doorLeaf(0.94f, 2.06f, vec3(0.18f, 0.28f, 0.42f)), at * place({2.73f, 0.06f, 0.02f}));
        for (int k = 0; k < 7; ++k) hangWeed(solid, vec3(at * vec4(2.6f + 0.19f * k, 2.17f, 0.14f, 1)), rng.range(0.1f, 0.5f), 0.03f, rng.next());
        solid.add(chimney(5.6f, 912, 6), place(on(-10.6f, 10.6f, 0.15f), PI / 2 - 0.1f));
        solid.add(stove(), place(on(-9.6f, 8.0f, 0.12f), PI / 2 + 0.5f, vec3(1), 0.03f, 0.05f));
        const vec3 bed = on(-9.2f, 6.3f, 0.10f);
        solid.add(bedstead(), place(bed, 0.4f, vec3(1), 0.05f, -0.06f));
        for (int k = 0; k < 26; ++k) solid.add(box({rng.range(0.8f, 2.8f), 0.03f, 0.14f}).paint(M_WOOD, kGrayWood * rng.range(0.5f, 1.0f), 0.7f), place(on(-rng.range(7.2f, 11.5f), rng.range(5.4f, 12.2f)) + vec3(0, 0.03f, 0), rng.range(0, 6), vec3(1), rng.range(-0.1f, 0.1f), rng.range(-0.1f, 0.1f)));
        stoop(-1, front, z, y);
        // The door is locked, and stops him like one. Round the frame is the way into the yard; what was the house lies along
        // the back of it.
        bars.stop({-front, z - 0.52f}, {-front, z + 0.52f}, 0.12f);
        pillars.push_back({-9.6f, 8.0f, 0.55f});
        for (float t : {-0.6f, 0.0f, 0.6f}) pillars.push_back({-9.2f + 0.4f * t, 6.3f + t, 0.40f});
        bars.heap({-11.9f, 9.0f}, {1.1f, 3.9f}, 1.25f);
        bars.pickets({{-6.6f, 12.7f}, {-12.0f, 12.7f}}, kCream * 0.7f, 0.12f);
        walls_.push_back({vec3(-front - 0.1f, y, z - 0.6f), vec3(-front + 0.1f, y + 2.3f, z + 0.6f), vec3(0.2f)});
        look("nohouse", {-front + 0.05f, y + 1.1f, z}, 0.7f, 2.6f);
    }
    // ---- a cellar hole, and what somebody put up for the winter
    {
        const float x0 = kPit.x, x1 = kPit.z, z0 = kPit.y, z1 = kPit.w, top = slopeAt(20) + 0.30f, deep = top - 1.75f;
        const auto line = [&](vec2 a, vec2 b, int courses = 9) {
            const float len = glm::distance(a, b), yaw = std::atan2(-(b.y - a.y), b.x - a.x);
            for (int c = 0; c < courses; ++c)
                for (float t = 0; t < len;) {
                    const float w = rng.range(0.35f, 0.75f), g = rng.range(0.5f, 0.9f);
                    const vec2 p = glm::mix(a, b, std::min((t + w / 2) / len, 1.0f));
                    if (c < 8 || rng.f() < 0.5f) solid.add(stoneBlock({w, 0.24f, 0.45f}, 0.35f, 0.045f, rng.next(), 5).paint(M_STONE, vec3(g), 0.75f), place({p.x, deep + 0.10f + 0.225f * c, p.y}, yaw));
                    t += w;
                }
        };
        line({x0, z0}, {x1, z0}), line({x0, z1}, {x1, z1}), line({x0, z0}, {x0, z1}, 7), line({x1, z0}, {x1, z1});  // low toward the road, so the shelves can be seen
        solid.add(box({x1 - x0, 0.1f, z1 - z0}).paint(M_SILT, vec3(0.5f), 1.0f), place({(x0 + x1) / 2, deep - 0.05f, (z0 + z1) / 2}));
        // Shelves on the far wall.
        for (int s = 0; s < 3; ++s) {
            const float y = deep + 0.40f + 0.44f * s;
            slab(solid, {x1 - 0.55f, y, z0 + 1.3f}, {0, 0, 2.6f}, {0.30f, 0, 0}, 0.03f, M_WOOD, kDarkWood * 1.3f, 0.6f);
            for (int k = 0; k < 13; ++k) {
                if (rng.f() < 0.25f) continue;
                const vec3 p(x1 - 0.40f + rng.range(-0.04f, 0.04f), y + 0.015f, z0 + 1.42f + 0.195f * k);
                // Peaches, and a few of beans. The silt has settled on the shoulders and not on the sides.
                const vec3 fruit = glm::mix(vec3(1.35f, 0.62f, 0.16f), vec3(0.62f, 0.66f, 0.28f), rng.f() * rng.f()) * rng.range(0.75f, 1.1f);
                solid.add(lathe({{0.056f, 0.170f}, {0.062f, 0.150f}, {0.063f, 0.012f}, {0.054f, 0.0f}, {0.0f, 0.0f}}, 14).paint(M_ENAMEL, fruit, 0.35f), place(p));
                solid.add(lathe({{0.040f, 0.200f}, {0.042f, 0.188f}, {0.056f, 0.170f}}, 14).paint(M_SILT, vec3(0.75f), 0.6f), place(p));
                solid.add(lathe({{0.0f, 0.222f}, {0.041f, 0.222f}, {0.043f, 0.196f}}, 14).paint(M_LEAD, vec3(1.3f), 0.6f), place(p));
            }
        }
        for (float z : {z0 + 1.25f, z0 + 3.95f}) block(solid, {x1 - 0.55f, deep, z - 0.02f}, {x1 - 0.24f, deep + 1.5f, z + 0.02f}, M_WOOD, kDarkWood * 1.2f, 0.6f);
        solid.add(chimney(5.0f, 913, 5), place({x1 + 0.4f, top - 0.25f, z1 - 1.0f}, -PI / 2));
        blocks.push_back({x0 - 0.35f, z0 - 0.4f, x1 + 1, z1 + 0.4f});
        look("jars", {x1 - 0.4f, deep + 0.85f, z0 + 2.6f}, 1.1f, 8.0f);
    }
    // ---- the parsonage, above the post office, nearly whole
    {
        const float first = -21.6f, front = 6.6f, y = slopeAt(-25.2f) + 0.45f;
        Framed f;
        f.w = 7.4f, f.d = 6.4f, f.high = 3.1f, f.peak = 2.9f, f.gableFront = true;
        f.paint = kWhite, f.lost = 0.12f, f.roofLost[0] = 0.22f, f.roofLost[1] = 0.40f;
        f.front = {{3.2f, 0.0f, 4.2f, 2.1f}, {1.0f, 0.8f, 2.1f, 2.25f}, {5.3f, 0.8f, 6.4f, 2.25f}, {3.2f, 3.5f, 4.2f, 4.7f}};
        f.left = {{1.4f, 0.8f, 2.5f, 2.2f}, {3.9f, 0.8f, 5.0f, 2.2f}};
        const mat4 at = lot(-1, front, y, first);
        solid.add(framed(f, 47), at);
        block(solid, {-front - f.d, y - 0.05f, first - f.w}, {-front, y, first}, M_WOOD, kDarkWood * 0.8f, 0.7f);
        solid.add(doorLeaf(0.94f, 2.05f, vec3(0.10f, 0.12f, 0.11f)), at * place({3.23f, 0.02f, 0.02f}, 0.35f));
        solid.add(chimney(7.2f, 914, 4), at * place({6.4f, -0.2f, -3.2f}, PI / 2));
        stoop(-1, front, first - 3.7f, y);
        stands_(f, -1, front, y, first);
        tin("tin-condemned", at * place({2.72f, 1.55f, 0.215f}, 0, vec3(1), 0, 0.04f), 0.42f, 0.8f);
        // The parlor: a piano, a sofa nobody was ever let sit on, his books, and the lamp that hung over them.
        solid.add(drowned(piano(8), 21), at * place({1.75f, 0, -6.15f}));
        solid.add(drowned(sofa(vec3(0.05f, 0.085f, 0.055f)), 22), at * place({5.85f, 0, -2.4f}, -PI / 2 - 0.12f));
        solid.add(drowned(bookcase(1.1f, 2.0f, 6, 31), 23), at * place({4.75f, 0, -6.12f}, 0, vec3(1), 0, -0.012f));
        solid.add(drowned(table_(0.95f, 0.95f), 24), at * place({1.75f, 0, -2.3f}, 0.5f)).add(drowned(crockery(3, 5), 25), at * place({1.70f, 0.76f, -2.25f}, 1.4f));
        solid.add(drowned(chair(false), 26), at * place({1.75f, 0, -5.25f}, PI + 0.3f)).add(drowned(chair(false), 27), at * place({0.95f, 0, -1.8f}, 0.9f));
        solid.add(drowned(clock(0.17f, 3.58f), 28), at * place({3.3f, 1.95f, -6.17f}));
        rod(solid, {vec3(at * vec4(1.75f, 3.05f, -2.3f, 1)), vec3(at * vec4(1.78f, 1.86f, -2.3f, 1))}, 0.004f, M_IRON, vec3(0.7f), 0.4f, 5);
        solid.add(drowned(lantern(vec3(0.2f, 0.22f, 0.2f)), 29), at * place({1.78f, 1.50f, -2.3f}, 0.4f));
        for (int k = 0; k < 14; ++k) hangWeed(solid, vec3(at * vec4(rng.range(0.6f, 6.8f), rng.range(1.7f, 3.0f), rng.range(-5.9f, -0.7f), 1)), rng.range(0.3f, 1.3f), 0.035f, rng.next());
        // A dog's house by the step.
        const vec3 k = on(-6.0f, first + 0.75f, 0.05f);
        Mesh h;
        for (float s : {-1.0f, 1.0f}) slab(h, {s * 0.30f, 0, -0.40f}, {0, 0, 0.8f}, {0, 0.42f, 0}, 0.02f, M_WOOD, kWhite * 0.7f);
        slab(h, {-0.30f, 0, -0.40f}, {0.6f, 0, 0}, {0, 0.42f, 0}, 0.02f, M_WOOD, kWhite * 0.7f);
        for (float s : {-1.0f, 1.0f}) slab(h, {s * 0.19f - 0.10f, 0, 0.40f}, {0.2f, 0, 0}, {0, 0.45f, 0}, 0.02f, M_WOOD, kWhite * 0.7f);
        for (float s : {-1.0f, 1.0f}) slab(h, {s * 0.40f, 0.38f, -0.48f}, {0, 0, 0.96f}, {-s * 0.42f, 0.30f, 0}, 0.025f, M_WOOD, kDarkWood);
        solid.add(h, place(k, PI / 2 - 0.2f));
        pillars.push_back({k.x, k.z, 0.42f});
        look("kennel", k + vec3(0.1f, 0.3f, 0), 0.5f, 2.6f);
    }

    // ---- what shuts the street in, from the bottom up. Every lot had its own idea of a fence.
    bars.ironGate({-1.56f, 31.2f}, {1.56f, 31.2f}, 1.80f);
    bars.wall({{1.98f, 31.2f}, {5.9f, 31.2f}, {5.9f, 23.4f}}, 1.10f, true);
    bars.ropes({{5.9f, 23.1f}, {6.25f, 22.6f}, {6.25f, 17.3f}, {5.9f, 16.9f}});
    bars.wall({{5.9f, 16.6f}, {5.9f, 13.6f}, {6.6f, 13.35f}}, 1.05f, true);
    bars.wall({{6.5f, -5.55f}, {5.9f, -5.8f}, {5.9f, -11.3f}, {6.6f, -11.65f}}, 1.10f, true);
    bars.wall({{6.6f, -19.2f}, {5.9f, -19.6f}, {5.9f, -25.4f}}, 1.05f, true);
    bars.farmGate({5.9f, -25.8f}, {5.9f, -28.8f});
    bars.wall({{5.9f, -29.2f}, {5.9f, -40.0f}}, 1.05f, true);

    bars.wall({{-1.98f, 31.2f}, {-5.9f, 31.2f}, {-5.9f, 26.6f}}, 1.10f, true);
    bars.farmGate({-5.9f, 23.3f}, {-5.9f, 26.2f});
    bars.wall({{-5.9f, 22.9f}, {-5.9f, 13.2f}, {-6.5f, 12.75f}}, 1.05f, true);
    bars.wall({{-12.3f, 5.1f}, {-6.3f, 5.1f}, {-5.9f, 4.8f}, {-5.9f, 0.6f}}, 1.0f, true);
    bars.pickets({{-5.9f, 0.2f}, {-5.9f, -5.7f}}, kCream * 0.8f, 0.14f);
    bars.wall({{-5.9f, -6.0f}, {-5.9f, -10.15f}}, 1.0f, true);
    bars.wall({{-5.9f, -17.95f}, {-5.9f, -20.1f}}, 1.0f, true);
    bars.pickets({{-6.5f, -20.2f}, {-6.5f, -21.5f}}, kWhite * 0.8f, 0.10f);
    bars.pickets({{-6.45f, -21.8f}, {-5.35f, -21.8f}, {-5.35f, -24.35f}}, kWhite * 0.8f, 0.12f);
    bars.pickets({{-5.35f, -26.2f}, {-5.35f, -28.9f}, {-6.45f, -28.9f}}, kWhite * 0.8f, 0.16f);
    bars.wall({{-6.5f, -29.25f}, {-5.9f, -29.6f}, {-5.9f, -40.0f}}, 1.05f, true);
}

void StreetPlace::buildClutter() {
    Rng rng(57);
    const auto on = [&](float x, float z, float sink = 0) { return vec3(x, groundAt({x, z}) - sink, z); };
    // Gateposts behind him.
    for (float s : {-1.0f, 1.0f}) {
        solid.add(stoneBlock({0.34f, 2.1f, 0.34f}, 0.2f, 0.03f, 630 + static_cast<int>(s), 9).paint(M_STONE, vec3(0.95f), 0.5f), place(on(s * 1.75f, 31.2f) + vec3(0, 0.75f, 0), 0.1f * s, vec3(1), 0, 0.03f * s));
        pillars.push_back({s * 1.75f, 31.2f, 0.27f});
    }
    // The hitching post: an iron horse's head with a ring in its mouth.
    {
        const vec3 p = on(-4.75f, 17.8f, 0.15f);
        solid.add(tube({p, p + vec3(0.02f, 1.05f, 0)}, {0.045f, 0.038f}, 12).paint(M_IRON, vec3(0.8f), 0.5f));
        Mesh h = surface([](vec3 q) {
            float d = sdCapsule(q, {0, 0.0f, 0}, {0, 0.17f, 0.03f}, 0.040f, 0.046f);
            d = smin(d, sdCapsule(q, {0, 0.19f, 0.03f}, {0, 0.125f, 0.165f}, 0.044f, 0.026f), 0.02f);
            for (float s : {-1.0f, 1.0f}) d = smin(d, sdCapsule(q, {s * 0.022f, 0.22f, 0.0f}, {s * 0.026f, 0.27f, 0.01f}, 0.012f, 0.004f), 0.01f);
            return d + 0.002f * noise3(q * 60.0f);
        }, {-0.08f, -0.06f, -0.08f}, {0.08f, 0.30f, 0.22f}, 0.008f);
        solid.add(h.paint(M_IRON, vec3(0.85f), 0.45f), place(p + vec3(0.02f, 1.05f, 0), PI / 2));
        std::vector<vec3> ring;
        for (int k = 0; k <= 20; ++k) ring.push_back(p + vec3(0.175f, 1.11f, 0) + vec3(0.02f * std::cos(k * PI / 10), 0.055f * std::cos(k * PI / 10), 0.055f * std::sin(k * PI / 10)));
        solid.add(tube(ring, {0.006f}, 6, false).paint(M_IRON, vec3(0.8f), 0.5f));
        hangWeed(solid, p + vec3(0.17f, 1.08f, 0.02f), 0.42f, 0.03f, 5);
        pillars.push_back({p.x, p.z, 0.10f});
        look("hitch", p + vec3(0.05f, 1.15f, 0), 0.35f, 2.4f);
        // The trough beside it.
        const mat4 t = place(on(-4.95f, 19.6f, 0.02f), PI / 2);
        for (float s : {-1.0f, 1.0f}) solid.add(stoneBlock({1.7f, 0.48f, 0.10f}, 0.2f, 0.012f, 640, 9).paint(M_STONE, vec3(0.9f), 0.7f), t * place({0, 0.24f, s * 0.24f}));
        for (float s : {-1.0f, 1.0f}) solid.add(stoneBlock({0.12f, 0.48f, 0.5f}, 0.2f, 0.012f, 641, 7).paint(M_STONE, vec3(0.9f), 0.7f), t * place({s * 0.80f, 0.24f, 0}));
        solid.add(box({1.6f, 0.03f, 0.42f}).paint(M_SILT, vec3(0.25f), 1.0f), t * place({0, 0.40f, 0}));
        blocks.push_back({-5.4f, 18.7f, -4.6f, 20.5f});
    }
    // A carriage wheel, and what it came off.
    solid.add(::wheel(0.60f, 14, M_IRON, vec3(0.8f)), place(on(-5.30f, 14.6f) + vec3(0, 0.52f, 0), PI / 2, vec3(1), -0.28f));
    {
        const mat4 at = place(on(4.9f, 27.0f, 0.1f), 2.9f, vec3(1), 0.03f, 0.20f);
        for (int k = 0; k < 6; ++k) slab(solid, vec3(at * vec4(-0.55f + 0.185f * k, 0.70f, -1.1f, 1)), vec3(at * vec4(0.175f, 0, 0, 0)), vec3(at * vec4(0, 0, 2.2f, 0)), 0.03f, M_WOOD, kGrayWood * rng.range(0.6f, 1.0f));
        for (float s : {-1.0f, 1.0f}) {
            slab(solid, vec3(at * vec4(s * 0.56f, 0.72f, -1.1f, 1)), vec3(at * vec4(0, 0, 2.2f, 0)), vec3(at * vec4(s * 0.10f, 0.30f, 0, 0)), 0.025f, M_WOOD, kGrayWood * 0.8f);
            beam(solid, vec3(at * vec4(s * 0.30f, 0.62f, 1.1f, 1)), vec3(at * vec4(s * 0.26f, 0.12f, 2.9f, 1)), 0.03f, M_WOOD, kGrayWood);
        }
        solid.add(::wheel(0.60f, 14, M_IRON, vec3(0.8f)), at * place({-0.72f, 0.56f, -0.2f}, PI / 2));
        beam(solid, vec3(at * vec4(-0.75f, 0.56f, -0.2f, 1)), vec3(at * vec4(0.72f, 0.56f, -0.2f, 1)), 0.035f, M_IRON, vec3(0.8f));
        for (int k = 0; k < 6; ++k) {
            const vec4 p = at * vec4(0, 0, -0.75f + 0.3f * static_cast<float>(k), 1);
            pillars.push_back({p.x, p.z, 0.62f});
        }
    }
    for (vec3 b : {vec3(-5.1f, 3.6f, 1), vec3(5.0f, 15.2f, 1), vec3(4.7f, -8.2f, 0), vec3(-5.0f, -31.0f, 1), vec3(5.2f, -21.5f, 1)}) {
        const vec3 p = on(b.x, b.y, 0.08f);
        solid.add(barrel(rng), b.z > 0.5f ? place(p, rng.range(0, 6), vec3(1), 0, 0.06f) : place(p + vec3(0, 0.30f, 0), rng.range(0, 6), vec3(1), PI / 2 - 0.06f));
        pillars.push_back({b.x, b.y, 0.36f});
    }
    // A tricycle in the ditch.
    {
        const mat4 at = place(on(3.75f, -9.4f, 0.03f), 0.8f, vec3(1), 0, 0.42f);
        solid.add(::wheel(0.20f, 10, M_IRON, vec3(0.8f)), at * place({0, 0.20f, 0.34f}, PI / 2));
        for (float s : {-1.0f, 1.0f}) solid.add(::wheel(0.12f, 8, M_IRON, vec3(0.8f)), at * place({s * 0.17f, 0.12f, -0.20f}, PI / 2));
        const auto pipe = [&](vec3 a, vec3 b, float r) { rod(solid, {vec3(at * vec4(a, 1)), vec3(at * vec4(b, 1))}, r, M_IRON, vec3(0.9f, 0.45f, 0.35f), 0.5f); };
        pipe({0, 0.22f, 0.34f}, {0, 0.58f, 0.27f}, 0.011f), pipe({0, 0.44f, 0.29f}, {0, 0.16f, -0.20f}, 0.013f), pipe({-0.17f, 0.12f, -0.20f}, {0.17f, 0.12f, -0.20f}, 0.009f);
        pipe({-0.15f, 0.58f, 0.25f}, {0.15f, 0.58f, 0.25f}, 0.010f), pipe({0, 0.28f, 0.0f}, {0, 0.36f, -0.05f}, 0.009f);
        solid.add(stoneBlock({0.13f, 0.03f, 0.18f}, 0.6f, 0.004f, 12, 6).paint(M_LEATHER, vec3(0.4f), 0.6f), at * place({0, 0.37f, -0.06f}));
        look("tricycle", vec3(at * vec4(0, 0.3f, 0.05f, 1)), 0.4f, 2.4f);
    }

    // Howard's wire, coming up from the well house and across to the post office.
    std::vector<vec3> poles;
    for (vec2 p : {vec2(3.2f, 34.0f), vec2(3.35f, 26.0f), vec2(3.25f, 18.0f), vec2(3.4f, 10.2f), vec2(3.2f, 2.4f), vec2(3.3f, -4.8f)}) {
        const vec3 foot = on(p.x, p.y, 0), top = foot + vec3(rng.range(-0.06f, 0.06f), rng.range(1.6f, 1.8f), rng.range(-0.06f, 0.06f));
        solid.add(tube({foot - vec3(0, 0.3f, 0), glm::mix(foot, top, 0.5f) + vec3(0.01f), top}, {0.047f, 0.043f, 0.038f}, 9).paint(M_WOOD, vec3(0.95f), 0.4f));
        solid.add(lathe({{0.0f, 0.07f}, {0.018f, 0.06f}, {0.024f, 0.04f}, {0.014f, 0.03f}, {0.024f, 0.02f}, {0.016f, 0.0f}}, 12).paint(M_GLASS, vec3(1.2f, 1.5f, 1.4f)), place(top));
        poles.push_back(top + vec3(0, 0.03f, 0));
        pillars.push_back({p.x, p.y, 0.07f});
    }
    {   // the last one is taller: the wire has to clear the road
        const vec3 foot = on(-3.75f, -9.6f, 0), top = foot + vec3(0, 3.1f, 0);
        solid.add(tube({foot - vec3(0, 0.3f, 0), top}, {0.055f, 0.042f}, 9).paint(M_WOOD, vec3(0.95f), 0.4f));
        poles.push_back(top);
        pillars.push_back({foot.x, foot.z, 0.08f});
    }
    poles.push_back({-3.9f, 1.5f, -11.4f});
    for (size_t k = 0; k + 1 < poles.size(); ++k) {
        std::vector<vec3> wire;
        for (int s = 0; s <= 14; ++s) {
            const float t = s / 14.0f;
            wire.push_back(glm::mix(poles[k], poles[k + 1], t) - vec3(0, (k + 2 < poles.size() ? 0.30f : 0.08f) * 4 * t * (1 - t), 0));
        }
        solid.add(tube(wire, {0.0055f}, 5).paint(M_LEATHER, vec3(0.3f)));
    }
    // The old power line, up the left side, leaning every way.
    for (int k = 0; k < 7; ++k) {
        const float z = 27 - k * 14.5f, x = -5.15f;
        if (k == 3) continue;  // one is gone altogether, by the post office
        deadPole(solid, place(on(x, z, 0.5f), 0.06f * noise3(vec3(z)), vec3(1), 0.05f * noise3(vec3(z, 1, 0)), 0.07f * noise3(vec3(z, 2, 0)) + (k == 4 ? -0.10f : 0.03f)), 7.2f, rng);
        pillars.push_back({x, z, 0.16f});
    }

    // What lies about: boards, stones, weed, shells.
    const auto clear = [](float x, float z) { return x > kX0 - 0.6f && x < kX1 + 1.4f && z > kZ0 - 0.6f && z < kZ1 + 0.6f; };
    for (int k = 0; k < 70; ++k) {
        const float x = (rng.f() < 0.5f ? -1.0f : 1.0f) * rng.range(2.2f, 5.6f), z = rng.range(-40, 31);
        if (clear(x, z)) continue;
        solid.add(stoneBlock({rng.range(0.6f, 2.2f), 0.045f, rng.range(0.10f, 0.22f)}, 0.25f, 0.008f, rng.next(), 5).paint(M_WOOD, kGrayWood * rng.range(0.6f, 1.2f), 0.8f), place(on(x, z) + vec3(0, 0.025f, 0), rng.range(0, 6.3f), vec3(1), rng.range(-0.05f, 0.05f), rng.range(-0.08f, 0.08f)));
    }
    for (int k = 0; k < 260; ++k) {
        const float x = rng.range(-11, 11), z = rng.range(-42, 34), s = 0.05f + 0.34f * std::pow(rng.f(), 5.0f);
        if (clear(x, z) || std::abs(x) < 1.2f) continue;
        solid.add(stoneBlock(vec3(s * rng.range(1, 1.7f), s * rng.range(0.6f, 1), s * rng.range(1, 1.5f)), 0.75f, s * 0.25f, rng.next(), 4).paint(M_STONE, vec3(rng.range(0.55f, 0.95f)), 0.75f), place(on(x, z) + vec3(0, s * 0.12f, 0), rng.range(0, 6)));
    }
    for (int k = 0; k < 420; ++k) {
        const float x = rng.range(-11, 11), z = rng.range(-42, 34), a = rng.range(0, 6.28f), len = rng.range(0.25f, 0.9f);
        if (clear(x, z)) continue;
        std::vector<vec3> way;
        for (int s = 0; s <= 6; ++s) {
            const float t = s / 6.0f - 0.5f, aa = a + 1.4f * noise3(vec3(k, t * 2, 0));
            way.push_back(on(x + std::cos(aa) * t * len, z + std::sin(aa) * t * len) + vec3(0, 0.008f + 0.012f * rng.f(), 0));
        }
        solid.add(ribbon(way, rng.range(0.015f, 0.045f), {-std::sin(a), 0, std::cos(a)}, 9500 + k).paint(M_WEED, vec3(rng.range(0.6f, 1.0f)), 0.95f));
    }
    for (int k = 0; k < 110; ++k) {
        const float x = rng.range(-5.4f, 5.4f), z = rng.range(-40, 31);
        if (clear(x, z)) continue;
        solid.add(musselShell(rng.range(0.05f, 0.09f)).paint(M_SHELL, vec3(rng.range(0.7f, 1.1f)), 0.6f), place(on(x, z) + vec3(0, -0.006f, 0), rng.range(0, 6), vec3(1), rng.range(-0.3f, 0.3f), rng.range(-0.4f, 0.4f)));
    }
}

// ---------------------------------------------------------------- what stands around it in the fog

Valley StreetPlace::valley() const {
    return {[this](vec2 p) { return ground.contains(p) ? ground.height(p) : lie(p); }, {-134, -144}, {134, 108}, {-11, -44, 11, 36}, kShore + kDown, kWellHouse - 58};
}

void StreetPlace::buildFar() {
    Rng rng(1928);
    const auto on = [&](float x, float z, float sink) { return vec3(x, lie({x, z}) - sink, z); };
    struct Spot { float x, z, yaw; House h; };
    const Spot town[] = {
        {15.5f, -47, -1.35f, {8.0f, 9.0f, 3.6f, 3.0f, 0.30f, 0.60f, 4, 7.0f}},         // the school, half a roof, and its bell tower
        {-13.0f, -58, 0.35f, {9.5f, 15.0f, 6.0f, 4.4f, 0.16f, 0.30f, 4, 13.5f}},       // the meetinghouse
        {21, 30, -1.3f, {6.0f, 7.5f, 3.0f, 2.4f, 0.42f, 0.70f, 3}},
        {-20, 24, 1.35f, {6.5f, 8.5f, 3.4f, 2.6f, 0.30f, 0.55f, 3}},
        {-22, -4, 1.5f, {7.0f, 9.0f, 4.2f, 2.8f, 0.34f, 0.60f, 3}},
        {23, 0, -1.2f, {6.0f, 7.0f, 3.0f, 2.6f, 0.45f, 0.60f, 3}},
    };
    uint32_t seed = 700;
    for (const Spot& s : town) solid.add(house(s.h, ++seed), place(on(s.x, s.z, 0.35f), s.yaw, vec3(1), 0.015f * noise3(vec3(s.x)), 0.03f * noise3(vec3(s.z))));
    for (vec3 c : {vec3(17, 14, 5.6f), vec3(-17, 8, 5.2f), vec3(19, -20, 5.8f), vec3(-18, -28, 5.4f), vec3(7.6f, -33, 5.4f), vec3(-9, -44, 5.0f), vec3(27, -34, 5.6f), vec3(4, -70, 5.4f)})
        solid.add(chimney(c.z, ++seed, 4), place(on(c.x, c.y, 0.2f), rng.range(0, 6.3f), vec3(1), 0, rng.range(-0.05f, 0.05f)));
    for (vec3 t : {vec3(-8.6f, 24, 0.30f), vec3(9.6f, 14.6f, 0.30f), vec3(-9.0f, -1.6f, 0.34f), vec3(9.4f, -24.5f, 0.36f), vec3(-9.2f, -34, 0.34f), vec3(9.0f, -38, 0.32f), vec3(18, 40, 0.42f), vec3(-16, 44, 0.40f), vec3(-26, 14, 0.44f), vec3(28, -14, 0.44f), vec3(-28, -38, 0.44f), vec3(5, -84, 0.46f)})
        drownedTree(solid, on(t.x, t.y, 0.3f), glm::normalize(vec3(rng.range(-0.14f, 0.14f), 1, rng.range(-0.14f, 0.14f))), t.z, t.z * 8.0f, 4, rng.next());

    // The well house, at the bottom, with its door on the far side.
    {
        const vec3 c(0, kDown, kWellHouse);
        for (int side = 0; side < 4; ++side) {
            const mat4 turn = glm::translate(mat4(1), c) * glm::rotate(mat4(1), side * PI / 2, vec3(0, 1, 0));
            for (float y = -0.2f; y < 2.7f; y += 0.36f)
                for (float x = -3.95f; x < 3.9f;) {
                    const float len = std::min(rng.range(0.5f, 1.1f), 3.96f - x);
                    if (!(side == 0 && std::abs(x + len / 2) < 0.8f && y < 2.0f)) solid.add(stoneBlock({len - 0.015f, 0.35f, 0.5f}, 0.38f, 0.05f, rng.next(), 4).paint(M_STONE, vec3(rng.range(0.35f, 0.65f)), 0.7f), turn * place({x + len / 2, y + 0.18f, 3.7f}));
                    x += len;
                }
            for (int r = 0; r < 6; ++r) {
                const float e = 4.13f - r * 0.72f;
                solid.add(box({2 * e, 0.10f, 0.95f}).paint(M_STONE, vec3(0.65f), 0.9f), turn * place({0, 2.82f + r * 0.17f, e - 0.42f}, 0, vec3(1), 0.23f));
            }
        }
    }
    // The dam behind it, and the gatehouse with its one lamp.
    {
        const vec3 o(0, kDown, kWellHouse);
        Mesh face = sheet(190, 200, [&](float u, float v) {
            const float x = -130 + v * 260, y = -4 + u * 48.5f;
            return o + vec3(x, y, 44.6f + y * 0.16f);
        });
        for (Vertex& v : face.v) {  // too far off for a texture: the stains of twenty-nine years, running down
            const float run = fbm(vec3(v.p.x * 0.30f, v.p.y * 0.035f, 1), 4), lift = noise3(vec3(v.p.x * 0.07f, std::floor((v.p.y - o.y - 1.0f) / 3.1f) * 3.7f, 5));
            const float joint = v.p.y - o.y - 1.0f - 3.1f * std::round((v.p.y - o.y - 1.0f) / 3.1f);
            v.material = M_CONCRETE;
            v.tint = vec4(vec3(0.30f, 0.295f, 0.28f) * (1.0f + 0.60f * run + 0.16f * lift) * glm::mix(0.72f, 1.0f, ss(20, 37, v.p.y - o.y)) * (1 - 0.30f * bell(joint / 0.22f)), -1.0f);  // flat paint
        }
        solid.add(face);
        lamp = damTop(solid, o, damStair(solid, o, lie({2.4f, kWellHouse + 42.5f}), false), false);
    }
    lakeBed(solid, valley(), 1939);
    woods(solid, valley(), 4200, 1928);
    newHarken(solid, lights, valley(), 1936);
}

// ---------------------------------------------------------------- the Told

void StreetPlace::buildPeople() {
    const std::pair<size_t, const char*> names[] = {{OldMan, "oldman"}, {OldWoman, "oldwoman"}, {Wife, "wife"}, {Bowler, "bowler"}, {Tall, "tall"}, {Small, "small"}};
    for (const auto& [who, name] : names) {
        Told t = told(name);
        if (who == Wife) ring = t.ring;
        props[who] = std::move(t.mesh);
        props[who + kFarOff] = told(std::string(name) + "-far").mesh;
    }
    stands = {
        {OldMan, {5.95f, 9.30f}, {4.75f, 9.45f}, {1.55f, -5.9f}, slopeAt(9.6f) + 0.40f, 0.05f, "oldman"},
        {OldWoman, {5.95f, 10.05f}, {4.85f, 10.3f}, {-0.75f, -4.7f}, slopeAt(9.6f) + 0.40f, -0.08f, "oldwoman"},
        {Wife, {-5.65f, 9.0f}, {-4.55f, 9.1f}, {-1.75f, -7.9f}, slopeAt(9.0f) + 0.38f, 0.0f, "wife"},
        {OldMan, {5.90f, -1.65f}, {4.70f, -1.5f}, {2.35f, -9.1f}, slopeAt(-1.8f) + 0.38f, 0.10f, "neighbor"},
        {Bowler, {6.55f, -13.6f}, {5.05f, -13.3f}, {-0.75f, -12.2f}, slopeAt(-15.4f) + 0.09f, 0.0f, "bowler"},
        {Tall, {-5.95f, -25.3f}, {-4.80f, -25.1f}, {0.75f, -2.4f}, slopeAt(-25.2f) + 0.43f, -0.05f, "parson"},
    };
    crowd = {{-2.4f, -1.2f, 0.1f}, {2.3f, 0.6f, -0.1f}, {-0.4f, 1.9f, 0.0f}, {1.2f, 4.0f, 0.15f}, {-1.9f, 5.2f, -0.05f}, {0.1f, 7.8f, 0.05f}, {2.0f, 10.4f, 0.0f}, {-1.3f, 12.6f, 0.1f}};
}

// ---------------------------------------------------------------- queries

void StreetPlace::build() {
    start = {0.35f, 0, 28.4f};
    houseAt = {(kX0 + kX1) / 2, 1.9f, (kZ0 + kZ1) / 2};
    houseHalf = {(kX1 - kX0) / 2, 2.2f, (kZ1 - kZ0) / 2};
    houseOpen = 0.85f;
    fogLevel = -3.4f;
    fogThick = 1.15f;
    movers = true;
    key = vec4(glm::normalize(vec3(0.55f, 0.385f, -0.77f)), 0);  // the same moon as at the well house
    const vec3 middle(0, 0, -4);
    keyView = glm::ortho(-46.0f, 46.0f, -30.0f, 30.0f, 1.0f, 220.0f) * glm::lookAt(middle + vec3(key) * 110.0f, middle, vec3(0, 1, 0));
    props.resize(FarOff + kFarOff);
    buildGround();
    buildPostOffice();
    buildLots();
    buildClutter();
    buildFar();
    buildPeople();
}

float StreetPlace::groundAt(vec2 p) const {
    if (inside({p.x, 0, p.y})) return std::max(silt.height(p), 0.0f);
    if (p.x >= kX1 && p.x < kX1 + kWall + 1.05f && std::abs(p.y - kDoorZ) < 0.95f) return -0.03f;
    for (const Deck& d : decks_)
        if (p.x > d.at.x && p.x < d.at.z && p.y > d.at.y && p.y < d.at.w) return d.y;
    return ground.contains(p) ? ground.height(p) : lie(p);
}

vec2 StreetPlace::walk(vec2 from, vec2 to, float r) const {
    vec2 p = to;
    const vec2 mid((kX0 + kX1) / 2, kDoorZ);
    // Ease a walker who is nearly lined up into the doorway instead of stopping them on the jamb.
    const float near = kDoorHalf - r - 0.05f, off = p.y - kDoorZ, dx = from.x - to.x;
    if (std::abs(off) > near && std::abs(off) < 0.85f && std::abs(dx) > 0 && ((dx > 0 && from.x > kX1 && from.x < kX1 + kWall + r + 0.7f) || (dx < 0 && from.x < kX1 && from.x > kX1 - r - 0.6f)))
        p.y -= std::copysign(std::min(std::abs(off) - near, std::abs(dx) * 1.3f), off);
    for (int pass = 0; pass < 3; ++pass) {
        p = around(p, r);
        const vec2 in((kX1 - kX0) / 2 - r, (kZ1 - kZ0) / 2 - r), out((kX1 - kX0) / 2 + kWall + r, (kZ1 - kZ0) / 2 + kWall + r);
        const float gap = kDoorHalf - r;
        const auto room = [&](vec2 q, float slack) { return std::abs(q.x - mid.x) <= in.x + slack && std::abs(q.y - mid.y) <= in.y + slack; };
        const auto doorway = [&](vec2 q, float slack) { return std::abs(q.y - kDoorZ) <= gap + slack && q.x > mid.x + in.x - 0.3f; };
        if (std::abs(p.x - mid.x) < out.x && std::abs(p.y - mid.y) < out.y && !room(p, 0) && !doorway(p, 0)) {
            const bool cameInside = room(from, 0.01f), cameThrough = doorway(from, 0.01f) && from.x < mid.x + out.x + 0.01f;
            vec2 best = from;
            float bd = 1e9f;
            const auto offer = [&](vec2 q) {
                const float d = glm::length(q - p);
                if (d < bd) bd = d, best = q;
            };
            if (cameInside) offer(mid + glm::clamp(p - mid, -in, in));
            if (cameThrough) offer({p.x, glm::clamp(p.y, kDoorZ - gap, kDoorZ + gap)});
            if (!cameInside && !cameThrough) {
                offer({mid.x + (p.x < mid.x ? -out.x : out.x), p.y});
                offer({p.x, mid.y + (p.y < mid.y ? -out.y : out.y)});
            }
            p = best;
        }
    }
    p.y = glm::clamp(p.y, kNorth, south);  // up to where the next scene takes over, and down to the water when it has risen
    return p;
}

Hit StreetPlace::cast(vec3 o, vec3 d) const {
    Hit h{60.0f, o + d * 60.0f, -d, vec3(0.1f)};
    const auto take = [&](float t, vec3 n, vec3 albedo) {
        if (t > 0.05f && t < h.distance) h = {t, o + d * t, n, albedo};
    };
    // March to the ground: the street is a hill.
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
            take(b, {0, 1, 0}, inside(p) ? vec3(0.13f, 0.11f, 0.09f) : vec3(0.10f, 0.085f, 0.07f));
            break;
        }
        before = t;
    }
    const bool in = inside(o);
    for (const Solid& s : walls_) {
        const vec3 inv = 1.0f / (d + vec3(1e-6f)), a = (s.lo - o) * inv, b = (s.hi - o) * inv, lo = glm::min(a, b), hi = glm::max(a, b);
        const float enter = std::max(lo.x, std::max(lo.y, lo.z)), leave = std::min(hi.x, std::min(hi.y, hi.z));
        if (enter > leave || leave < 0) continue;
        const bool within = enter < 0;
        if (within && !in) continue;
        const float t = within ? leave : enter;
        const vec3 p = o + d * t, f = within ? hi : lo;
        const bool door = s.lo.x == kX0 && s.hi.x == kX1 && std::abs(p.x - kX1) < 0.02f && ((std::abs(p.z - kDoorZ) < kDoorHalf && p.y < kDoorTop) || (p.z > -12.65f && p.z < -11.15f && p.y > 0.85f && p.y < 2.15f));
        if (door || (within && f.y <= f.x && f.y <= f.z && d.y > 0)) continue;  // out at the door, the window or the roof
        vec3 n(0);
        const int axis = f.x == t ? 0 : f.y == t ? 1 : 2;
        n[axis] = d[axis] > 0 ? -1.0f : 1.0f;
        take(t, n, s.albedo);
    }
    return h;
}
