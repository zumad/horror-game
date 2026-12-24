// What is left of Harken around the well house: things to walk past, and shapes behind them in the
// fog. Walking from the dam to Main Street should never look the same twice.
#include <algorithm>
#include <cmath>

#include <glm/gtc/matrix_transform.hpp>

#include "furniture.h"
#include "ruins.h"
#include "wellhouse_world.h"

using glm::mat4;
using glm::vec2;
using glm::vec3;

namespace {
constexpr float PI = 3.14159265f;
}  // namespace

void World::buildScenery() {
    Rng rng(1957);
    auto on = [&](float x, float z, float sink = 0.0f) {
        return vec3(x, ground.contains({x, z}) ? groundAt({x, z}) - sink : broadGround({x, z}) - sink, z);
    };
    auto solidAt = [&](float x, float z, float r) { pillars.push_back({x, z, r}); };
    auto look = [&](const char* id, vec3 at, float size, float reach) { things.push_back({id, at, size, reach, {}, false, false}); };

    // ---- the dam foot: Howard's work, and the pipe the river used to go through
    {
        const vec3 p = on(-3.9f, 34.6f);
        solid.add(transit(), place(p, 0.35f));
        solidAt(p.x, p.z, 0.42f);
        look("transit", p + vec3(0, 1.35f, 0), 0.4f, 2.4f);
        const mat4 crate = place(on(-4.75f, 35.5f, 0.03f), 0.5f);
        solid.add(stoneBlock({0.62f, 0.34f, 0.4f}, 0.12f, 0.004f, 31, 5).paint(M_WOOD, vec3(1.5f, 1.35f, 1.0f), 0.2f), crate * place({0, 0.17f, 0}));
        for (int k = 0; k < 7; ++k) beam(solid, vec3(crate * glm::vec4(-0.22f + 0.07f * k, 0.25f, 0.02f * (k % 3), 1)), vec3(crate * glm::vec4(-0.25f + 0.085f * k, 0.72f + 0.05f * (k % 4), 0.08f, 1)), 0.014f, M_WOOD, vec3(1.7f, 1.5f, 1.1f), 0.1f);
        solidAt(-4.75f, 35.5f, 0.38f);
        // Ranging poles, red and white, marching off toward the town.
        for (vec2 q : {vec2(-4.6f, 28.2f), vec2(-8.4f, 20.9f), vec2(-5.4f, 13.2f), vec2(-5.8f, -4.5f), vec2(-6.2f, -13.0f)}) {
            const vec3 foot = on(q.x, q.y, 0.2f), lean(rng.range(-0.07f, 0.07f), 0, rng.range(-0.07f, 0.07f));
            for (int k = 0; k < 5; ++k)
                solid.add(tube({foot + (vec3(0, 1, 0) + lean) * (0.44f * k), foot + (vec3(0, 1, 0) + lean) * (0.44f * (k + 1))}, {0.017f}, 8).paint(M_PAINT, k % 2 ? vec3(0.75f, 0.73f, 0.68f) : vec3(0.42f, 0.05f, 0.04f), 0.3f));
            solidAt(q.x, q.y, 0.05f);
        }
        // The outlet works.
        const float x = -7.4f, y = on(x, 41.5f).y;
        for (float s : {-1.0f, 1.0f}) solid.add(stoneBlock({0.7f, 3.4f, 3.4f}, 0.12f, 0.03f, 40 + static_cast<int>(s), 8).paint(M_CONCRETE, vec3(0.85f), 0.8f), place({x + s * 1.75f, y + 1.3f, 43.2f}));
        solid.add(stoneBlock({4.5f, 0.6f, 3.5f}, 0.15f, 0.03f, 43, 8).paint(M_CONCRETE, vec3(0.85f), 0.8f), place({x, y + 3.2f, 43.2f}));
        slab(solid, {x - 1.4f, y - 0.5f, 43.4f}, {2.8f, 0, 0}, {0, 3.6f, 0}, 0.1f, M_VOID, vec3(1));
        for (int k = 0; k < 11; ++k) solid.add(tube({{x - 1.35f + k * 0.27f, y - 0.4f, 41.85f}, {x - 1.35f + k * 0.27f + (k == 7 ? 0.10f : 0), y + 1.4f, 41.85f + (k == 7 ? 0.14f : 0)}, {x - 1.35f + k * 0.27f, y + 2.95f, 41.85f}}, {0.028f}, 7).paint(M_IRON, vec3(0.9f), 0.9f));
        for (float h : {0.5f, 1.7f}) beam(solid, {x - 1.45f, y + h, 41.8f}, {x + 1.45f, y + h, 41.8f}, 0.04f, M_IRON, vec3(0.9f), 0.9f);
        for (int k = 0; k < 26; ++k) {
            const vec3 p0(x - 1.3f + rng.range(0, 2.6f), y + rng.range(0.6f, 2.9f), 41.78f);
            const float len = rng.range(0.3f, 1.1f);
            solid.add(ribbon({p0, p0 - vec3(0.02f, len * 0.35f, 0.03f), p0 - vec3(-0.02f, len * 0.7f, 0), p0 - vec3(0, len, 0.02f)}, rng.range(0.03f, 0.07f), {1, 0, 0}, 800 + k).paint(M_WEED, vec3(0.8f), 1.0f));
        }
        blocks.push_back({x - 2.2f, 41.2f, x + 2.2f, 44});
    }

    // ---- the truck, in to its axles
    {
        const vec3 p = on(5.7f, 21.8f, 0.34f);
        const mat4 at = place(p, 2.75f, vec3(1), 0.07f, 0.11f);
        solid.add(truck(), at);
        for (float z : {-1.9f, -1.0f, -0.1f, 0.8f, 1.5f}) {
            const vec3 c = vec3(at * glm::vec4(0, 0, z, 1));
            solidAt(c.x, c.z, 0.85f);
        }
        look("truck", vec3(at * glm::vec4(0, 1.2f, 0.2f, 1)), 1.1f, 3.6f);
        for (int k = 0; k < 22; ++k) {
            const vec3 e = vec3(at * glm::vec4(rng.range(-0.8f, 0.8f), k % 2 ? 1.42f : 2.03f, k % 2 ? rng.range(-2.4f, -0.7f) : rng.range(-0.6f, 0.4f), 1));
            const float len = rng.range(0.2f, 0.7f);
            solid.add(ribbon({e, e - vec3(0.02f, len * 0.4f, 0), e - vec3(0, len * 0.75f, 0.02f), e - vec3(0.02f, len, 0)}, 0.035f, {1, 0, 0}, 840 + k).paint(M_WEED, vec3(0.8f), 0.9f));
        }
    }

    // ---- a swing still on its tree
    {
        const vec3 p = on(8.2f, 13.0f), bough = p + vec3(-0.75f, 2.62f, 0.1f), end = p + vec3(-2.7f, 2.95f, 0.5f);
        solid.add(tube({p + vec3(0.16f, 1.25f, 0), p + vec3(0.06f, 1.75f, 0.02f), p + vec3(-0.25f, 2.3f, 0.05f), bough, glm::mix(bough, end, 0.5f) + vec3(0, 0.10f, 0), end}, {0.10f, 0.115f, 0.11f, 0.10f, 0.08f, 0.04f}, 12).paint(M_BARK, vec3(0.7f), 0.45f));
        for (int k = 0; k < 7; ++k) {
            const vec3 q = glm::mix(bough, end, 0.45f + 0.09f * k), d(rng.range(-0.9f, -0.2f), rng.range(0.1f, 0.6f), rng.range(-0.8f, 0.8f));
            solid.add(tube({q, q + d * 0.5f, q + d * 0.9f + vec3(0, 0.12f, 0)}, {0.035f, 0.02f, 0.006f}, 6).paint(M_BARK, vec3(0.6f), 0.45f));
        }
        const vec3 a = glm::mix(bough, end, 0.40f) + vec3(0, 0.07f, 0), b = glm::mix(bough, end, 0.70f) + vec3(0, 0.05f, 0);
        const float seat = p.y + 0.52f;
        solid.add(tube({a, vec3(a.x - 0.02f, seat + 0.05f, a.z)}, {0.013f}, 6).paint(M_CANVAS, vec3(0.36f, 0.32f, 0.24f), 0.5f));
        solid.add(tube({b, vec3(b.x + 0.02f, seat, b.z)}, {0.013f}, 6).paint(M_CANVAS, vec3(0.36f, 0.32f, 0.24f), 0.5f));
        const vec3 mid = (a + b) * 0.5f;
        solid.add(stoneBlock({0.58f, 0.035f, 0.2f}, 0.3f, 0.004f, 71, 5).paint(M_WOOD, kGrayWood, 0.4f), place({mid.x, seat, mid.z}, std::atan2(-(b.z - a.z), b.x - a.x), vec3(1), 0, 0.08f));
        solidAt(mid.x, mid.z, 0.25f);
        look("swing", {mid.x, seat + 0.35f, mid.z}, 0.6f, 2.8f);
    }

    // ---- a kitchen with no house around it, west of the way
    {
        const vec3 p = on(-7.3f, -13.6f, 0.1f);
        solid.add(chimney(4.6f, 81, 6), place(p, 1.25f));
        for (float t : {-0.6f, 0.0f, 0.6f}) solidAt(p.x + std::cos(1.25f) * t, p.z - std::sin(1.25f) * t, 0.5f);
        const vec3 q = on(-5.5f, -10.9f, 0.05f);
        solid.add(stove(), place(q, 0.7f, vec3(1), 0.04f, 0.05f));
        solidAt(q.x, q.z, 0.55f);
        look("stove", q + vec3(0, 0.95f, 0), 0.6f, 2.5f);
        // Its cellar walls, knee high.
        auto wall = [&](vec2 a, vec2 b) {
            const float len = glm::distance(a, b);
            for (float t = 0; t < len; t += 0.44f)
                for (int c = 0; c < 2 + static_cast<int>(1.4f * noise3(vec3(a.x + t, b.y, 3)) + 0.6f); ++c) {
                    const vec2 s = glm::mix(a, b, t / len);
                    const float g = rng.range(0.6f, 0.95f);
                    solid.add(stoneBlock({0.46f, 0.24f, 0.42f}, 0.35f, 0.05f, rng.next(), 5).paint(M_STONE, vec3(g), 0.6f), place(on(s.x, s.y) + vec3(0, 0.02f + 0.22f * c, 0), std::atan2(-(b.y - a.y), b.x - a.x) + rng.range(-0.1f, 0.1f)));
                }
        };
        wall({-9.3f, -16.6f}, {-3.6f, -16.0f});
        wall({-9.6f, -16.2f}, {-9.3f, -7.8f});
        wall({-9.2f, -7.6f}, {-6.6f, -7.6f});
        for (float x = -9; x < -3.4f; x += 0.7f) solidAt(x, -16.3f, 0.3f);
        for (float x = -9; x < -6.4f; x += 0.7f) solidAt(x, -7.6f, 0.3f);
        const vec3 bed = on(8.5f, -9.6f, 0.16f);
        solid.add(bedstead(), place(bed, 0.8f, vec3(1), 0.05f, -0.06f));
        solidAt(bed.x - 0.35f, bed.z - 0.35f, 0.55f);
        solidAt(bed.x + 0.35f, bed.z + 0.35f, 0.55f);
    }

    // ---- clutter: barrels, planks, a wheel, a length of picket fence
    for (vec3 b : {vec3(-6.9f, 25.2f, 1), vec3(-6.2f, 25.8f, 0), vec3(7.4f, 6.6f, 1), vec3(6.7f, 5.9f, 0), vec3(8.4f, -19.5f, 0), vec3(4.8f, 36.4f, 1)}) {
        const vec3 p = on(b.x, b.y, 0.12f);
        solid.add(barrel(rng), b.z > 0.5f ? place(p, rng.range(0, 6), vec3(1), 0, 0.08f) : place(p + vec3(0, 0.30f, 0), rng.range(0, 6), vec3(1), PI / 2 - 0.06f));
        solidAt(b.x, b.y, 0.36f);
    }
    solid.add(wheel(0.62f, 14, M_IRON, vec3(0.8f)), place(on(-9.4f, 3.2f) + vec3(0, 0.52f, 0), 1.35f, vec3(1), 0.32f));
    for (int k = 0; k < 90; ++k) {
        const float x = rng.range(-11, 11), z = rng.range(-28, 40);
        if ((std::abs(x) < 5 && std::abs(z) < 5) || std::abs(x - pathX(z)) < 1.1f) continue;
        solid.add(stoneBlock({rng.range(0.6f, 2.4f), 0.045f, rng.range(0.10f, 0.22f)}, 0.25f, 0.008f, rng.next(), 5).paint(M_WOOD, kGrayWood * rng.range(0.6f, 1.2f), 0.8f),
                  place(on(x, z) + vec3(0, 0.025f, 0), rng.range(0, 6.3f), vec3(1), rng.range(-0.05f, 0.05f), rng.range(-0.08f, 0.08f)));
    }
    for (int k = 0; k < 44; ++k) {  // the pickets lead to the gate
        const float z = -26.6f + k * 0.21f, x = 3.1f + 0.05f * k;
        if (noise3(vec3(z * 0.8f, 4, 4)) < -0.25f) continue;
        const vec3 p = on(x, z);
        const float h = rng.range(0.8f, 1.0f);
        solid.add(stoneBlock({0.075f, h, 0.02f}, 0.3f, 0.004f, rng.next(), 4).paint(M_WOOD, vec3(1.5f, 1.48f, 1.42f), 0.4f), place(p + vec3(0, h / 2 - 0.12f, 0), PI / 2 - 0.23f, vec3(1), rng.range(-0.08f, 0.08f), rng.range(-0.16f, 0.16f)));
        if (k % 9 == 0) solidAt(x, z, 0.12f);
    }

    // ---- the town, uphill and to the sides. Shapes only: nobody can walk there yet.
    struct Spot { float x, z, yaw; House h; };
    const Spot town[] = {
        {-21, -44, 1.35f, {6.5f, 8.5f, 3.4f, 2.6f, 0.30f, 0.55f, 3}},
        {19, -40, -1.45f, {6.0f, 7.5f, 3.0f, 2.4f, 0.42f, 0.70f, 3}},
        {-18, -66, 1.5f, {7.0f, 9.0f, 5.2f, 2.8f, 0.26f, 0.45f, 3}},
        {23, -63, -1.2f, {7.0f, 8.0f, 3.6f, 3.0f, 0.36f, 0.62f, 4}},      // the school, half a roof
        {7, -98, 0.12f, {9.5f, 15.0f, 6.0f, 4.4f, 0.16f, 0.30f, 4, 13.5f}},  // the meetinghouse
        {-31, 17, 0.5f, {8.5f, 13.0f, 4.2f, 4.6f, 0.52f, 0.72f, 3}},       // a barn, mostly ribs
        {29, 31, -0.7f, {6.0f, 7.0f, 3.0f, 2.6f, 0.45f, 0.60f, 3}},
    };
    uint32_t seed = 300;
    for (const Spot& s : town) solid.add(house(s.h, ++seed), place(on(s.x, s.z, 0.35f), s.yaw, vec3(1), 0.015f * noise3(vec3(s.x)), 0.04f * noise3(vec3(s.z))));
    for (vec3 c : {vec3(-24, 1, 5.2f), vec3(-17.5f, 33, 4.6f), vec3(19, 8, 5.6f), vec3(25, -12, 6.0f), vec3(-20, -22, 5.4f), vec3(-34, -30, 5.8f), vec3(14.5f, -52, 5.2f), vec3(-12, -54, 6.0f), vec3(36, -40, 5.6f), vec3(-9, -80, 5.4f)})
        solid.add(chimney(c.z, ++seed, 4), place(on(c.x, c.y, 0.2f), rng.range(0, 6.3f), vec3(1), 0, rng.range(-0.05f, 0.05f)));

    // The old power poles up the street, those that are left. Nobody strung them again.
    for (int k = 0; k < 8; ++k) {
        const float z = 30 - k * 19.0f, x = -13.2f + 0.10f * std::abs(z) * (k > 3 ? 0.6f : 0.0f);
        if (k == 5) {  // this one lies where it fell
            const vec3 a = on(x + 1.0f, z, -0.16f), b = on(x + 5.5f, z - 5.5f, -0.22f);
            solid.add(tube({a, (a + b) * 0.5f + vec3(0, 0.1f, 0), b}, {0.15f, 0.125f, 0.10f}, 9).paint(M_WOOD, vec3(0.7f), 0.7f));
            continue;
        }
        deadPole(solid, place(on(x, z, 0.6f), 0.25f * noise3(vec3(z)), vec3(1), 0.10f * noise3(vec3(z, 1, 0)), (k == 2 ? 0.26f : 0.10f) * (noise3(vec3(z, 2, 0)) + 0.4f)), 8.2f, rng);
    }

    // Big drowned trees on the banks.
    for (vec3 t : {vec3(-17, 11, 0.36f), vec3(16.5f, 20, 0.34f), vec3(21, -2, 0.42f), vec3(-19, -9, 0.40f), vec3(15.5f, -26, 0.36f), vec3(-15, -34, 0.38f), vec3(-27, 34, 0.40f), vec3(33, 12, 0.44f), vec3(-38, 2, 0.46f), vec3(38, -22, 0.44f), vec3(-28, -56, 0.44f), vec3(32, -80, 0.46f), vec3(-6, -118, 0.46f), vec3(-44, -80, 0.5f)})
        drownedTree(solid, on(t.x, t.y, 0.3f), glm::normalize(vec3(rng.range(-0.12f, 0.12f), 1, rng.range(-0.12f, 0.12f))), t.z, t.z * 9.0f, 4, rng.next());

    lakeBed(solid, valley(), 1938);
    woods(solid, valley(), 4200, 1927);
    newHarken(solid, lights, valley(), 1936);

    lamp = damTop(solid, {0, 0, 0}, stairTop, true);
}
