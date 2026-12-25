#include "kitchen_world.h"

#include <algorithm>
#include <cmath>

#include <glm/gtc/matrix_transform.hpp>

#include "clutter.h"
#include "furniture.h"
#include "household.h"
#include "util.h"

using glm::mat4;
using glm::vec2;
using glm::vec3;
using glm::vec4;
using P = KitchenPlace;

namespace {
constexpr float PI = 3.14159265f;
const vec3 kWall(0.74f, 0.66f, 0.46f), kGreen(0.30f, 0.38f, 0.30f), kWhite(0.66f, 0.64f, 0.57f), kChrome(0.62f, 0.62f, 0.60f), kIron(0.10f);
constexpr float kPane0 = -1.32f, kPane1 = 0.02f, kSill = 1.10f, kHead = 2.08f;  // the window
constexpr float kStove0 = 0.24f, kStove1 = 1.16f, kStoveZ = -1.08f, kCounterZ = -1.17f;
constexpr float kTableX = -0.35f, kTableZ = -0.04f;

vec3 at(const mat4& m, vec3 p) { return vec3(m * vec4(p, 1)); }

Mesh cup(vec3 tint) {
    Mesh m = lathe({{0.0f, 0.006f}, {0.030f, 0.006f}, {0.036f, 0.080f}, {0.040f, 0.082f}, {0.036f, 0.0f}, {0.0f, 0.0f}}, 26).paint(M_ENAMEL, tint, 0.2f);
    std::vector<vec3> ear;
    for (int k = 0; k <= 10; ++k) ear.push_back({0.037f + 0.024f * std::sin(k * PI / 10), 0.042f + 0.024f * std::cos(k * PI / 10), 0});
    rod(m, ear, 0.0045f, M_ENAMEL, tint, 0.2f, 7);
    return m;
}
Mesh plate(float r, vec3 tint) { return lathe({{0.0f, 0.004f}, {r * 0.62f, 0.004f}, {r * 0.74f, 0.010f}, {r, 0.018f}, {r * 0.99f, 0.0145f}, {r * 0.66f, 0.0f}, {0.0f, 0.0f}}, 40).paint(M_ENAMEL, tint, 0.2f); }
}  // namespace

void KitchenPlace::build() {
    air = Air::Room;
    start = {0.42f, 0.12f, 2.05f};
    window = {kPane0, kSill, kPane1, kHead};
    windowZ = kBack - 0.10f;
    // The sun is over the garage next door, and right in everybody's eyes.
    const vec3 sun = glm::normalize(vec3(-0.13f, 0.27f, -0.95f)), middle(-0.2f, 1.1f, 0);
    key = vec4(sun, 0);
    keySize = 2048;
    keySoft = 0.02f;
    keyView = glm::ortho(-2.6f, 2.6f, -2.6f, 2.6f, 1.0f, 16.0f) * glm::lookAt(middle + sun * 8.0f, middle, vec3(0, 1, 0));
    movers = true;
    seat = place({kTableX, 0, 0.80f}, PI);
    stand = place({0.72f, 0, -0.71f}, PI);
    pan = {0.86f, 0.945f, -1.30f};
    hem = {kTableX + 0.13f, 0.415f, 0.90f};
    buildRoom();
    buildCounter();
    buildStove();
    buildTable();
    buildWalls();
    props.resize(Count);
    props[Spoon].add(tube({{0, 0, 0}, {0, 0, 0.26f}}, {0.0055f, 0.0065f}, 8).paint(M_WOOD, vec3(1.9f, 1.4f, 0.9f)));  // from the hand along +z
    props[Spoon].add(ball(0.024f, 12).paint(M_WOOD, vec3(1.6f, 1.15f, 0.75f)), place({0, 0, 0.285f}, 0, {1, 0.35f, 1.4f}));
    props[Spoon].add(tube({{0, 0, 0}, {0, 0, -0.07f}}, {0.0055f, 0.006f}, 8).paint(M_WOOD, vec3(1.9f, 1.4f, 0.9f)));
    props[Drop].add(ball(0.0042f, 8).paint(M_ENAMEL, vec3(0.10f, 0.10f, 0.09f), 1), place({0, 0, 0}, 0, {1, 1.5f, 1}));
    people = {Figure::load("nancy"), Figure::load("cook")};

    light.name = "kitchen";
    light.lo = {-kX - 0.0137f, -0.0137f, kBack - 0.0337f};
    light.hi = {kX + 0.0137f, kHigh + 0.0137f, kFront + 0.0137f};
    light.sky = vec3(0.62f, 0.72f, 0.86f);
    shine = {vec3(0.5f, 0.45f, 0.35f), vec3(0.4f, 0.36f, 0.28f), vec3(0.15f, 0.13f, 0.10f), vec4(0, 0, 0, 1)};
    grime = 0.9f;
    light.lay(*this, [](Vertex& v) {  // rented by the week, and nobody ever scrubbed for the next one
        const int m = static_cast<int>(v.material);
        const float a = noise3(v.p * 0.9f + 23.0f), b = noise3(v.p * 3.2f + 7.0f), c = noise3(v.p * 10.0f + 4.0f);
        const float grease = std::exp(-1.1f * glm::dot((v.p - vec3(0.72f, 1.75f, kBack)) * vec3(1, 0.55f, 1), (v.p - vec3(0.72f, 1.75f, kBack)) * vec3(1, 0.55f, 1)));
        if (m == M_PLASTER) {
            const float run = noise3(vec3(v.p.x * 7, 0.4f * v.p.y, v.p.z * 7)), corner = std::min(kX - std::abs(v.p.x), v.p.z - kBack);
            float dark = 0.10f + 0.28f * a + 0.16f * b + 0.08f * c + 0.36f * ss(1.6f, 2.5f, v.p.y) + 0.85f * grease + 0.30f * ss(0.4f, 0.0f, corner + 0.2f * b);
            dark += 0.55f * ss(0.24f, 0.0f, std::abs(std::abs(v.p.x - (kPane0 + kPane1) / 2) - (kPane1 - kPane0) / 2) + 0.12f * run) * ss(1.25f, 0.95f, v.p.y) * (v.p.z < kBack + 0.05f ? 1.0f : 0.0f);
            v.tint = vec4(vec3(v.tint) * glm::mix(vec3(1), vec3(0.36f, 0.25f, 0.13f), glm::clamp(dark, 0.0f, 0.92f)), v.tint.a);
        } else if (m == M_CHECK) {  // worn through to the brown in front of the sink and the stove
            const float path = std::max(ss(0.55f, 0.1f, std::abs(v.p.z + 0.80f) + 0.25f * b) * ss(1.5f, 1.0f, std::abs(v.p.x + 0.1f)), ss(0.7f, 0.2f, glm::length(vec2(v.p.x - 0.5f, (v.p.z - 1.6f) * 0.6f)) + 0.2f * b));
            v.tint = vec4(glm::mix(vec3(v.tint) * (0.80f + 0.25f * b), vec3(0.42f, 0.30f, 0.20f) * (1 + 0.3f * c), 0.75f * path * ss(-0.35f, 0.35f, b + 0.5f * c)), v.tint.a);
        } else if (m == M_ENAMEL && v.p.z < -0.9f && v.p.x > kStove0 - 0.02f && v.p.y < 1.2f) {  // what has boiled over, and rust from below
            const float rust = ss(0.55f, 0.85f, 0.5f + 0.5f * noise3(v.p * 15.0f) + 0.35f * ss(0.3f, 0.0f, v.p.y)), burnt = ss(0.35f, 0.9f, 0.5f + 0.5f * noise3(v.p * vec3(20, 5, 20)) + 0.4f * ss(0.6f, 0.95f, v.p.y) - 0.15f);
            v.tint = vec4(glm::mix(vec3(v.tint) * (0.92f + 0.10f * b), vec3(0.26f, 0.13f, 0.055f), glm::clamp(0.55f * rust + 0.38f * burnt, 0.0f, 0.8f)), v.tint.a);
        }
    });
}

void KitchenPlace::buildRoom() {
    Rng rng(1957);
    solid.add(sheet(40, 40, [](float u, float v) { return vec3(glm::mix(-kX, kX, v), 0.0012f * noise3(vec3(u * 9, v * 9, 1)), glm::mix(kBack, kFront, u)); }).smooth().paint(M_CHECK, vec3(0.68f, 0.61f, 0.45f), 0.12f));
    const float t = 0.14f;
    const auto wall = [&](vec3 lo, vec3 hi) { block(solid, lo, hi, M_PLASTER, kWall, -0.7f); };
    wall({-kX - t, 0, kBack}, {-kX, kHigh, kFront}), wall({kX, 0, kBack}, {kX + t, kHigh, kFront}), wall({-kX, 0, kFront}, {kX, kHigh, kFront + t});
    wall({-kX - t, 0, kBack - t}, {kPane0, kHigh, kBack}), wall({kPane1, 0, kBack - t}, {kX + t, kHigh, kBack});
    wall({kPane0, 0, kBack - t}, {kPane1, kSill, kBack}), wall({kPane0, kHead, kBack - t}, {kPane1, kHigh, kBack});
    block(solid, {-kX - t, kHigh, kBack - t}, {kX + t, kHigh + 0.08f, kFront + t}, M_PLASTER, vec3(0.72f, 0.68f, 0.56f), -0.7f);
    for (float x : {-kX, kX}) block(solid, {x - 0.014f, 0, kBack}, {x + 0.014f, 0.11f, kFront}, M_ENAMEL, kGreen, 0, 0.003f);
    // Two sashes, the lower one up a hand's width, and a short curtain that has seen a lot of dinners.
    const float z0 = kBack - 0.09f;
    for (float x : {kPane0 - 0.04f, kPane1 + 0.04f}) block(solid, {x - 0.045f, kSill - 0.03f, kBack - 0.01f}, {x + 0.045f, kHead + 0.07f, kBack + 0.024f}, M_ENAMEL, kGreen, 0, 0.004f);
    block(solid, {kPane0 - 0.10f, kHead, kBack - 0.01f}, {kPane1 + 0.10f, kHead + 0.09f, kBack + 0.028f}, M_ENAMEL, kGreen, 0, 0.004f);
    block(solid, {kPane0 - 0.10f, kSill - 0.035f, kBack - t}, {kPane1 + 0.10f, kSill, kBack + 0.08f}, M_ENAMEL, kGreen * 1.05f, 0, 0.005f);
    const float mid = 1.60f;
    for (float y : {kSill + 0.09f, mid, kHead - 0.02f}) block(solid, {kPane0, y - 0.022f, z0 - 0.015f}, {kPane1, y + 0.022f, z0 + 0.018f}, M_ENAMEL, kGreen, 0, 0.003f);
    for (float x : {kPane0 + 0.018f, (kPane0 + kPane1) / 2, kPane1 - 0.018f}) block(solid, {x - (std::abs(x + 0.65f) < 0.1f ? 0.010f : 0.018f), kSill, z0 - 0.012f}, {x + (std::abs(x + 0.65f) < 0.1f ? 0.010f : 0.018f), kHead, z0 + 0.014f}, M_ENAMEL, kGreen, 0, 0.003f);
    rod(solid, {{kPane0 - 0.06f, 2.10f, kBack + 0.045f}, {kPane1 + 0.06f, 2.095f, kBack + 0.045f}}, 0.006f, M_LEAD, vec3(1.3f, 1.0f, 0.5f), 0, 8);
    solid.add(sheet(22, 160, [](float u, float v) {
        const float x = glm::mix(kPane0 - 0.05f, kPane1 + 0.05f, v), fold = std::sin(v * 78 + 3 * noise3(vec3(v * 5, 1, 1)));
        return vec3(x, 2.095f - (0.24f + 0.012f * fold) * u, kBack + 0.045f + 0.013f * fold * (0.35f + 0.65f * u));
    }).smooth().paint(M_CLOTH, vec3(0.62f, 0.20f, 0.13f)));
    for (float s : {0.0f, 1.0f})  // and one each side
        solid.add(sheet(40, 40, [=](float u, float v) {
            const float fold = std::sin(v * 27 + 2 * noise3(vec3(v * 3, u * 2, s))), tie = 1 - 0.35f * std::sin(PI * std::min(u * 1.25f, 1.0f));
            const float x = s > 0 ? kPane1 + 0.06f - 0.20f * v * tie : kPane0 - 0.06f + 0.20f * v * tie;
            return vec3(x, 2.09f - 0.92f * u, kBack + 0.055f + 0.012f * fold);
        }).smooth().paint(M_CLOTH, vec3(0.70f, 0.62f, 0.46f)));
    // Outside: more light than anything else, a line of wash, the side of the house next door.
    Mesh sky = sheet(20, 30, [](float u, float v) { return vec3(glm::mix(-16.0f, 16.0f, v), glm::mix(-3.0f, 13.0f, u), -15.0f); });
    sky.paint(M_GLOW, vec3(1), 0.49f);
    for (Vertex& v : sky.v) v.tint = vec4(glm::mix(vec3(1.0f, 0.95f, 0.84f), vec3(0.80f, 0.90f, 1.0f), ss(0, 9, v.p.y)), 0.49f);
    horizon.add(sky);
    Mesh next;
    block(next, {-9.0f, -2, -13.0f}, {-2.6f, 2.55f, -9.0f}, M_GLOW, vec3(0.80f, 0.74f, 0.62f), 0.26f);
    for (int k = 0; k < 10; ++k) block(next, {-9.0f, 0.2f + 0.24f * k, -8.99f}, {-2.6f, 0.215f + 0.24f * k, -8.98f}, M_GLOW, vec3(0.6f, 0.55f, 0.46f), 0.2f);
    rod(next, {{-2.8f, 2.35f, -7.5f}, {1.0f, 2.20f, -7.2f}, {5.0f, 2.45f, -6.9f}}, 0.012f, M_GLOW, vec3(0.3f), 0.1f, 5);
    for (int k = 0; k < 5; ++k) {
        const float x = -1.9f + 0.95f * k, w = rng.range(0.4f, 0.8f), h = rng.range(0.6f, 1.1f);
        next.add(sheet(8, 8, [=](float u, float v) { return vec3(x + w * v + 0.04f * std::sin(u * 3 + k), 2.27f - h * u, -7.3f + 0.10f * u * std::sin(v * 5 + k)); }).paint(M_GLOW, vec3(0.92f, 0.90f, 0.86f) * rng.range(0.7f, 1.0f), 0.36f));
    }
    horizon.add(next);
}

void KitchenPlace::buildCounter() {
    Rng rng(12);
    const float x0 = -kX, x1 = 0.20f, s0 = -1.10f, s1 = -0.42f;  // the sink is between those two
    for (vec2 q : {vec2(x0, s0), vec2(s1, x1)}) block(solid, {q.x, kTop - 0.038f, kBack}, {q.y, kTop, kCounterZ}, M_LAMINATE, vec3(0.62f, 0.52f, 0.36f), 0.1f, 0.004f);
    for (vec2 q : {vec2(x0, s0), vec2(s1, x1)}) block(solid, {q.x, kTop - 0.040f, kCounterZ}, {q.y, kTop + 0.001f, kCounterZ + 0.006f}, M_CHROME, vec3(0.7f));
    block(solid, {x0, 0.10f, kBack}, {x1, kTop - 0.04f, kCounterZ - 0.03f}, M_ENAMEL, kGreen * 0.9f);
    block(solid, {x0, 0, kBack}, {x1, 0.10f, kCounterZ - 0.09f}, M_VOID, vec3(0));
    for (int k = 0; k < 4; ++k) {
        const float a = x0 + 0.03f + 0.495f * k;
        block(solid, {a, 0.13f, kCounterZ - 0.03f}, {a + 0.465f, 0.68f, kCounterZ - 0.010f}, M_ENAMEL, kGreen * rng.range(0.9f, 1.05f), 0, 0.004f);
        block(solid, {a, 0.70f, kCounterZ - 0.03f}, {a + 0.465f, 0.84f, kCounterZ - 0.010f}, M_ENAMEL, kGreen * rng.range(0.9f, 1.05f), 0, 0.004f);
        for (float y : {0.62f, 0.77f}) rod(solid, {{a + 0.20f, y, kCounterZ - 0.012f}, {a + 0.20f, y, kCounterZ + 0.014f}, {a + 0.27f, y, kCounterZ + 0.014f}, {a + 0.27f, y, kCounterZ - 0.012f}}, 0.0045f, M_CHROME, kChrome, 0, 6);
    }
    // An iron sink that used to be white.
    const vec3 iron(0.60f, 0.58f, 0.50f);
    for (float x : {s0, s1}) block(solid, {x - 0.03f, 0.70f, kBack + 0.08f}, {x + 0.03f, kTop + 0.012f, kCounterZ + 0.012f}, M_ENAMEL, iron, 0.2f, 0.012f);
    block(solid, {s0, 0.64f, kCounterZ - 0.05f}, {s1, kTop + 0.012f, kCounterZ + 0.014f}, M_ENAMEL, iron, 0.2f, 0.012f);
    block(solid, {s0, 0.70f, kBack}, {s1, kTop + 0.16f, kBack + 0.09f}, M_ENAMEL, iron, 0.2f, 0.012f);
    block(solid, {s0, 0.68f, kBack}, {s1, 0.70f, kCounterZ}, M_ENAMEL, iron * 0.7f, 0.6f);
    rod(solid, {{-0.76f, 1.00f, kBack + 0.09f}, {-0.76f, 1.01f, kBack + 0.16f}, {-0.76f, 1.10f, kBack + 0.19f}, {-0.76f, 1.12f, kBack + 0.26f}, {-0.76f, 1.06f, kBack + 0.29f}}, 0.010f, M_CHROME, kChrome, 0, 10);
    for (float x : {-0.88f, -0.64f}) {
        rod(solid, {{x, 1.00f, kBack + 0.09f}, {x, 1.00f, kBack + 0.14f}}, 0.012f, M_CHROME, kChrome);
        for (int k = 0; k < 4; ++k) rod(solid, {{x, 1.00f, kBack + 0.14f}, {x + 0.026f * std::cos(k * PI / 2 + 0.4f), 1.00f + 0.026f * std::sin(k * PI / 2 + 0.4f), kBack + 0.145f}}, 0.005f, M_CHROME, kChrome);
    }
    // Last night's plates, a rag over the tap end, soap, a jar with two brushes in it.
    for (int k = 0; k < 5; ++k) solid.add(plate(0.115f, kWhite * (k == 2 ? vec3(0.7f, 0.8f, 0.9f) : vec3(1))), place({-0.27f + 0.045f * k, kTop + 0.12f, -1.50f}, 0, vec3(1), 0, PI / 2 - 0.16f));
    for (float z : {-1.60f, -1.40f}) rod(solid, {{-0.33f, kTop + 0.012f, z}, {0.0f, kTop + 0.012f, z}}, 0.0035f, M_CHROME, kChrome);
    for (int k = 0; k < 7; ++k) rod(solid, {{-0.31f + 0.048f * k, kTop + 0.012f, -1.60f}, {-0.31f + 0.048f * k, kTop + 0.10f, -1.55f}, {-0.31f + 0.048f * k, kTop + 0.10f, -1.45f}, {-0.31f + 0.048f * k, kTop + 0.012f, -1.40f}}, 0.0022f, M_CHROME, kChrome, 0, 5);
    solid.add(rag(vec3(0.60f, 0.52f, 0.40f), 5, 0.30f), place({-0.50f, kTop + 0.014f, -1.20f}, 0.4f));
    solid.add(can(0.036f, 0.15f, vec3(0.60f, 0.45f, 0.10f)), place({-1.17f, kTop, -1.62f}));
    solid.add(lathe({{0.0f, 0.10f}, {0.032f, 0.10f}, {0.034f, 0.004f}, {0.0f, 0.0f}}, 20).paint(M_ENAMEL, vec3(0.30f, 0.33f, 0.30f), 0.3f), place({0.10f, kTop, -1.66f}));
    for (float s : {-1.0f, 1.0f}) rod(solid, {{0.10f, kTop + 0.05f, -1.66f}, {0.10f + 0.03f * s, kTop + 0.24f, -1.68f}}, 0.005f, M_WOOD, vec3(1.4f, 1.0f, 0.7f));
    solid.add(radio(), place({-1.53f, kTop, -1.50f}, 0.42f));
    rod(solid, {{-1.60f, kTop + 0.05f, -1.60f}, {-1.70f, kTop + 0.004f, -1.66f}, {-1.76f, kTop + 0.15f, -1.72f}}, 0.0035f, M_LEATHER, vec3(0.25f, 0.18f, 0.12f), 0, 6);
    solid.add(ashtray(31, 4), place({-1.30f, kTop, -1.32f}));
    solid.add(cup(kWhite), place({-1.24f, kTop, -1.48f}, 2.1f));
}

void KitchenPlace::buildStove() {
    const float zb = kBack + 0.02f, cx = (kStove0 + kStove1) / 2;
    block(solid, {kStove0, 0.10f, zb}, {kStove1, 0.885f, kStoveZ - 0.02f}, M_ENAMEL, kWhite, 0.2f, 0.012f);
    for (float x : {kStove0 + 0.05f, kStove1 - 0.05f}) rod(solid, {{x, 0, kStoveZ - 0.06f}, {x, 0.12f, kStoveZ - 0.06f}}, 0.022f, M_IRON, kIron);
    block(solid, {kStove0 + 0.05f, 0.24f, kStoveZ - 0.02f}, {kStove0 + 0.58f, 0.76f, kStoveZ + 0.008f}, M_ENAMEL, kWhite * 1.02f, 0.2f, 0.010f);  // the oven
    block(solid, {kStove0 + 0.62f, 0.24f, kStoveZ - 0.02f}, {kStove1 - 0.04f, 0.76f, kStoveZ + 0.006f}, M_ENAMEL, kWhite * 0.98f, 0.2f, 0.010f);
    rod(solid, {{kStove0 + 0.12f, 0.70f, kStoveZ}, {kStove0 + 0.12f, 0.70f, kStoveZ + 0.036f}, {kStove0 + 0.51f, 0.70f, kStoveZ + 0.036f}, {kStove0 + 0.51f, 0.70f, kStoveZ}}, 0.009f, M_CHROME, kChrome);
    // The rail along the top he is holding on to, with a towel over the end.
    rod(solid, {{kStove0 + 0.03f, 0.880f, kStoveZ - 0.01f}, {kStove0 + 0.03f, 0.895f, kStoveZ + 0.045f}, {kStove1 - 0.03f, 0.895f, kStoveZ + 0.045f}, {kStove1 - 0.03f, 0.880f, kStoveZ - 0.01f}}, 0.011f, M_CHROME, kChrome, 0, 10);
    solid.add(sheet(40, 16, [](float u, float v) {
        const float over = (u - 0.42f) * 0.62f, x = 1.02f + (v - 0.5f) * 0.19f * (1 - 0.12f * std::abs(over)) + 0.006f * std::sin(u * 9);
        const float fold = 0.007f * std::sin(v * 15 + u * 4), side = over < 0 ? -1.0f : 1.0f, d = std::max(std::abs(over) - 0.016f, 0.0f);
        return vec3(x, 0.908f - d - (d > 0 ? 0.004f : 0.0f), kStoveZ + 0.045f + side * std::min(std::abs(over), 0.016f) + fold * std::min(d * 9, 1.0f));
    }).smooth().paint(M_CLOTH, vec3(0.62f, 0.56f, 0.44f)));
    for (int k = 0; k < 5; ++k) {  // knobs
        const mat4 knob = place({kStove0 + 0.16f + 0.15f * k, 0.822f, kStoveZ - 0.02f}, 0, vec3(1), PI / 2);
        solid.add(lathe({{0.0f, 0.036f}, {0.017f, 0.034f}, {0.020f, 0.010f}, {0.026f, 0.0f}}, 20).paint(M_ENAMEL, vec3(0.03f), 0.2f), knob);
        solid.add(box({0.006f, 0.010f, 0.032f}, 0.002f).paint(M_ENAMEL, vec3(0.03f)), knob * place({0, 0.036f, 0}, 0.3f * k * k));
    }
    // Four rings of iron, black with use.
    block(solid, {kStove0 + 0.03f, 0.883f, zb + 0.06f}, {kStove1 - 0.03f, 0.890f, kStoveZ - 0.05f}, M_ENAMEL, vec3(0.20f, 0.18f, 0.15f), 0.2f, 0.003f);
    for (float x : {cx - 0.20f, pan.x})
        for (float z : {pan.z, -1.54f}) {
            for (float r : {0.045f, 0.088f}) {
                std::vector<vec3> ring;
                for (int k = 0; k <= 24; ++k) ring.push_back({x + r * std::cos(k * PI / 12), 0.908f, z + r * std::sin(k * PI / 12)});
                rod(solid, ring, 0.0055f, M_IRON, kIron, 0.1f, 6);
            }
            for (int k = 0; k < 4; ++k) rod(solid, {{x + 0.03f * std::cos(k * PI / 2 + 0.78f), 0.910f, z + 0.03f * std::sin(k * PI / 2 + 0.78f)}, {x + 0.125f * std::cos(k * PI / 2 + 0.78f), 0.910f, z + 0.125f * std::sin(k * PI / 2 + 0.78f)}, {x + 0.130f * std::cos(k * PI / 2 + 0.78f), 0.888f, z + 0.130f * std::sin(k * PI / 2 + 0.78f)}}, 0.0055f, M_IRON, kIron, 0.1f, 6);
        }
    for (int k = 0; k < 26; ++k) solid.add(ball(0.0045f, 6).paint(M_GLOW, vec3(0.10f, 0.28f, 1.0f), 0.30f), place({pan.x + 0.042f * std::cos(k * PI / 13), 0.900f, pan.z + 0.042f * std::sin(k * PI / 13)}, 0, {1, 2.0f, 1}));
    // The frying pan, its handle to him, and what is in it.
    solid.add(lathe({{0.0f, 0.008f}, {0.100f, 0.008f}, {0.122f, 0.046f}, {0.127f, 0.046f}, {0.106f, 0.0f}, {0.0f, 0.0f}}, 36).paint(M_IRON, vec3(0.13f), 0.5f), place({pan.x, 0.916f, pan.z}));
    rod(solid, {{pan.x + 0.10f, 0.955f, pan.z + 0.07f}, {pan.x + 0.17f, 0.972f, pan.z + 0.12f}, {pan.x + 0.25f, 0.980f, pan.z + 0.17f}}, 0.010f, M_IRON, vec3(0.13f), 0.3f);
    solid.add(sheet(30, 30, [&](float u, float v) {
        const vec2 q((u - 0.5f) * 0.19f, (v - 0.5f) * 0.19f);
        const float r = glm::length(q), in = r > 0.093f ? 0.093f / r : 1.0f;
        return vec3(pan.x + q.x * in, 0.927f + 0.008f * noise3(vec3(q.x * 38, q.y * 38, 2)) + 0.005f * noise3(vec3(q.x * 90, q.y * 90, 5)), pan.z + q.y * in);
    }).smooth().paint(M_ENAMEL, vec3(0.62f, 0.42f, 0.08f), 0.5f));
    // A kettle at the back, and the guard behind with a clock that has stopped.
    const vec3 k(cx - 0.20f, 0.915f, -1.54f);
    solid.add(lathe({{0.0f, 0.178f}, {0.012f, 0.176f}, {0.014f, 0.160f}, {0.045f, 0.152f}, {0.088f, 0.115f}, {0.105f, 0.060f}, {0.102f, 0.0f}, {0.0f, 0.0f}}, 34).paint(M_ENAMEL, vec3(0.10f, 0.17f, 0.23f), 0.3f), place(k));
    rod(solid, {k + vec3(-0.085f, 0.07f, 0.03f), k + vec3(-0.13f, 0.11f, 0.05f), k + vec3(-0.155f, 0.145f, 0.06f)}, 0.014f, M_ENAMEL, vec3(0.10f, 0.17f, 0.23f), 0.3f);
    std::vector<vec3> bail;
    for (int j = 0; j <= 12; ++j) bail.push_back(k + vec3(0.075f * std::cos(j * PI / 12), 0.135f + 0.105f * std::sin(j * PI / 12), 0));
    rod(solid, bail, 0.006f, M_IRON, kIron);
    block(solid, {kStove0, 0.885f, zb}, {kStove1, 1.13f, zb + 0.075f}, M_ENAMEL, kWhite, 0.2f, 0.014f);
    solid.add(lathe({{0.0f, 0.006f}, {0.050f, 0.006f}, {0.056f, 0.010f}, {0.060f, 0.0f}}, 32).paint(M_ENAMEL, vec3(0.60f, 0.57f, 0.46f)), place({cx, 1.03f, zb + 0.076f}, 0, vec3(1), PI / 2));
    for (vec2 h : {vec2(2.2f, 0.028f), vec2(5.0f, 0.040f)}) rod(solid, {{cx, 1.03f, zb + 0.085f}, {cx + std::sin(h.x) * h.y, 1.03f + std::cos(h.x) * h.y, zb + 0.085f}}, 0.0016f, M_IRON, kIron, 0, 5);
    for (int j = 0; j < 2; ++j) solid.add(lathe({{0.0f, 0.088f}, {0.010f, 0.088f}, {0.021f, 0.070f}, {0.023f, 0.0f}, {0.0f, 0.0f}}, 18).paint(j ? M_ENAMEL : M_CHROME, j ? vec3(0.42f, 0.05f, 0.04f) : kChrome, 0.2f), place({kStove1 - 0.12f + 0.055f * j, 1.13f, zb + 0.04f}));
    // The icebox: round shoulders, one chrome handle, humming.
    solid.add(box({0.56f, 1.42f, 0.60f}, 0.07f).paint(M_ENAMEL, kWhite * 1.05f, 0.2f), place({1.505f, 0.79f, -1.42f}));
    solid.add(box({0.545f, 1.36f, 0.05f}, 0.045f).paint(M_ENAMEL, kWhite * 1.08f, 0.2f), place({1.505f, 0.80f, -1.105f}));
    rod(solid, {{1.30f, 1.16f, -1.08f}, {1.30f, 1.15f, -1.045f}, {1.30f, 0.98f, -1.040f}, {1.30f, 0.97f, -1.08f}}, 0.012f, M_CHROME, kChrome, 0, 10);
    for (int j = 0; j < 2; ++j) solid.add(carton({0.19f, 0.27f - 0.05f * j, 0.07f}, 60 + static_cast<uint32_t>(j)), place({1.40f + 0.20f * j, 1.50f, -1.44f}, 0.2f - 0.5f * j));
    solid.add(newspaper(14), place({1.60f, 1.505f, -1.25f}, 1.2f));
}

void KitchenPlace::buildTable() {
    const vec3 top(0.60f, 0.50f, 0.36f);
    solid.add(box({1.06f, 0.034f, 0.76f}, 0.008f).paint(M_LAMINATE, top, 0.15f), place({kTableX, kTable - 0.017f, kTableZ}));
    for (float z : {-0.383f, 0.383f}) block(solid, {kTableX - 0.52f, kTable - 0.036f, kTableZ + z - 0.003f}, {kTableX + 0.52f, kTable - 0.002f, kTableZ + z + 0.003f}, M_CHROME, vec3(0.7f));
    for (float x : {-0.533f, 0.533f}) block(solid, {kTableX + x - 0.003f, kTable - 0.036f, kTableZ - 0.37f}, {kTableX + x + 0.003f, kTable - 0.002f, kTableZ + 0.37f}, M_CHROME, vec3(0.7f));
    for (float x : {-1.0f, 1.0f})
        for (float z : {-1.0f, 1.0f}) rod(solid, {{kTableX + x * 0.44f, kTable - 0.03f, kTableZ + z * 0.29f}, {kTableX + x * 0.47f, 0.0f, kTableZ + z * 0.32f}}, 0.014f, M_CHROME, kChrome, 0, 10);
    solid.add(chair(false), place({kTableX, 0, 0.80f}));  // hers
    solid.add(chair(false), place({kTableX + 0.86f, 0, kTableZ + 0.10f}, PI / 2 + 0.5f));
    // Her place is laid. So is his.
    solid.add(plate(0.108f, kWhite), place({kTableX, kTable, kTableZ + 0.20f}));
    rod(solid, {{kTableX + 0.15f, kTable + 0.004f, kTableZ + 0.12f}, {kTableX + 0.152f, kTable + 0.004f, kTableZ + 0.30f}}, 0.0045f, M_CHROME, kChrome, 0, 6);
    solid.add(lathe({{0.0f, 0.105f}, {0.0265f, 0.105f}, {0.0270f, 0.112f}, {0.0295f, 0.112f}, {0.0270f, 0.0f}, {0.0f, 0.0f}}, 26).paint(M_ENAMEL, vec3(0.76f, 0.75f, 0.70f), 0.3f), place({kTableX - 0.17f, kTable, kTableZ + 0.10f}));  // milk, to the brim. Nobody has touched it
    solid.add(plate(0.108f, kWhite), place({kTableX + 0.33f, kTable, kTableZ + 0.02f}));
    solid.add(cup(kWhite * vec3(0.9f, 0.95f, 1.0f)), place({kTableX + 0.40f, kTable, kTableZ - 0.18f}, 0.6f));
    solid.add(lathe({{0.0f, 0.235f}, {0.019f, 0.235f}, {0.021f, 0.222f}, {0.018f, 0.205f}, {0.022f, 0.175f}, {0.040f, 0.140f}, {0.042f, 0.010f}, {0.038f, 0.0f}, {0.0f, 0.0f}}, 28).paint(M_ENAMEL, vec3(0.72f, 0.71f, 0.66f), 0.35f), place({kTableX - 0.36f, kTable, kTableZ - 0.18f}));
    solid.add(box({0.185f, 0.27f, 0.062f}, 0.002f).paint(M_PAPER, vec3(0.62f, 0.42f, 0.10f)), place({kTableX - 0.19f, kTable + 0.135f, kTableZ - 0.24f}, 0.22f));
    for (float s : {1.0f}) decals.push_back({"CORN FLAKES", place({kTableX - 0.19f, kTable + 0.135f, kTableZ - 0.24f}, 0.22f) * place({-0.078f, 0.050f * s, 0.0318f}), 0.0205f, vec3(0.40f, 0.03f, 0.02f)});
    solid.add(lathe({{0.0f, 0.095f}, {0.034f, 0.095f}, {0.034f, 0.082f}, {0.037f, 0.078f}, {0.037f, 0.004f}, {0.0f, 0.0f}}, 24).paint(M_ENAMEL, vec3(0.16f, 0.018f, 0.022f), 0.4f), place({kTableX + 0.06f, kTable, kTableZ - 0.22f}));
    solid.add(lathe({{0.0f, 0.010f}, {0.035f, 0.010f}, {0.036f, 0.0f}}, 24).paint(M_LEAD, vec3(1.1f, 1.0f, 0.8f)), place({kTableX + 0.06f, kTable + 0.086f, kTableZ - 0.22f}));
    solid.add(crumbs(0.40f, 0.30f, 60, 18), place({kTableX + 0.25f, kTable + 0.0005f, kTableZ + 0.05f}));
    // What she has let go of so far.
    const vec3 water(0.055f, 0.045f, 0.034f);
    Mesh pool = sheet(60, 60, [](float u, float v) {
        const float a = u * 2 * PI, r = v * (0.27f + 0.05f * std::sin(a * 2 + 1) + 0.035f * std::sin(a * 5) + 0.018f * noise3(vec3(std::cos(a) * 4, std::sin(a) * 4, 2)));
        return vec3(r * std::cos(a) * 1.15f, 0.0030f * (1 - std::pow(v, 6.0f)) + 0.0004f, r * std::sin(a));
    });
    solid.add(pool.smooth().paint(M_ENAMEL, water, 1), place({kTableX + 0.05f, 0, 0.92f}));
    solid.add(footprints(52, water, 1), place({kTableX + 0.48f, 0.0025f, 1.78f}, 0.42f));
    solid.add(footprints(53, water, 1), place({kTableX + 0.24f, 0.0025f, 1.34f}, 0.50f));
}

void KitchenPlace::buildWalls() {
    const mat4 back = place({0, 0, kBack});
    // A shelf over the stove, and what a man on his own keeps there.
    block(solid, {0.30f, 1.60f, kBack}, {1.10f, 1.622f, kBack + 0.17f}, M_ENAMEL, kGreen, 0, 0.003f);
    for (int k = 0; k < 4; ++k) {
        const float r = 0.052f - 0.005f * k, h = 0.15f - 0.018f * k;
        solid.add(lathe({{0.0f, h + 0.018f}, {0.010f, h + 0.016f}, {0.012f, h + 0.004f}, {r + 0.002f, h}, {r + 0.002f, h - 0.018f}, {r, h - 0.020f}, {r, 0.0f}, {0.0f, 0.0f}}, 28).paint(M_ENAMEL, vec3(0.52f, 0.12f, 0.08f) * (1 - 0.05f * k), 0.1f), place({0.40f + 0.13f * k, 1.622f, kBack + 0.085f}));
    }
    solid.add(bottle(0.27f, vec3(0.05f, 0.03f, 0.012f), vec3(0.62f, 0.54f, 0.36f), 0.4f), place({0.98f, 1.622f, kBack + 0.08f}));
    solid.add(::pan(0.095f), back * place({1.24f, 1.95f, 0.02f}));
    solid.add(ladle(), back * place({1.40f, 1.93f, 0.02f}));
    // The calendar that hangs in the diner. He never brought one home.
    const mat4 page = back * place({0.72f, 2.04f, 0.004f}, 0, vec3(1), 0, 0.012f);
    solid.add(box({0.30f, 0.44f, 0.004f}).paint(M_PAPER, vec3(0.74f, 0.70f, 0.58f)), page);
    solid.add(box({0.27f, 0.19f, 0.002f}).paint(M_PAPER, vec3(0.40f, 0.47f, 0.42f)), page * place({0, 0.105f, 0.003f}));
    lakeView(page * place({0, 0.010f, 0.0042f}));
    decals.push_back({"NOVEMBER", page * place({-0.127f, -0.040f, 0.0035f}), 0.034f, vec3(0.32f, 0.03f, 0.02f)});
    for (int r = 0; r < 5; ++r) block(solid, at(page, {-0.13f, -0.075f - 0.030f * r, 0.0022f}), at(page, {0.13f, -0.0742f - 0.030f * r, 0.0030f}), M_VOID);
    // His coat and his hat, on the wall by the door. They are dry.
    solid.add(::hooks(3, 0.24f), place({-kX + 0.012f, 1.80f, 0.10f}, PI / 2));
    solid.add(coat(Coat::Canvas, vec3(0.44f, 0.36f, 0.25f), 17), place({-kX + 0.095f, 1.765f, 0.10f}, PI / 2 - 0.05f, vec3(1.0f, 1.0f, 0.95f)));
    solid.add(hat(), place({-kX + 0.045f, 1.79f, -0.14f}, 0, vec3(1), 0, -PI / 2 + 0.22f));
    // Flypaper, from the summer.
    solid.add(sheet(60, 3, [](float u, float v) {
        const float a = 9.0f * u + 0.6f * std::sin(u * 5), w = (v - 0.5f) * 0.040f;
        return vec3(-0.98f + w * std::cos(a) + 0.006f * std::sin(u * 4), kHigh - 0.02f - 0.62f * u, -0.62f + w * std::sin(a));
    }).smooth().paint(M_PAPER, vec3(0.50f, 0.33f, 0.09f), 0.6f));
    Rng rng(44);
    for (int k = 0; k < 24; ++k) {
        const float u = rng.range(0.08f, 0.98f), a = 9.0f * u + 0.6f * std::sin(u * 5), w = rng.range(-0.016f, 0.016f), s = k % 2 ? 1.0f : -1.0f;
        solid.add(ball(0.0042f, 7).paint(M_ENAMEL, vec3(0.012f)), place({-0.98f + w * std::cos(a) + 0.006f * std::sin(u * 4) - s * 0.003f * std::sin(a), kHigh - 0.02f - 0.62f * u, -0.62f + w * std::sin(a) + s * 0.003f * std::cos(a)}, 0, {0.8f, 1.5f, 0.8f}));
    }
    // A month of papers he means to take down, the pail, and a mop that has been needed.
    for (int k = 0; k < 13; ++k) solid.add(box({0.37f, 0.012f, 0.28f}, 0.003f).paint(M_PAPER, vec3(0.56f, 0.51f, 0.40f) * rng.range(0.75f, 1.05f)), place({-1.53f + rng.range(-0.014f, 0.014f), 0.006f + 0.0125f * k, -0.76f + rng.range(-0.014f, 0.014f)}, PI / 2 + rng.range(-0.07f, 0.07f)));
    solid.add(newspaper(23), place({-1.53f, 0.166f, -0.76f}, 0.25f));
    solid.add(bucket(vec3(0.44f, 0.43f, 0.40f)), place({1.50f, 0, -0.78f}, 0.7f, vec3(0.95f)));
    rod(solid, {{1.52f, 0.12f, -0.74f}, {1.755f, 1.42f, -0.62f}}, 0.012f, M_WOOD, vec3(0.62f, 0.45f, 0.28f), 0, 9);
    for (int k = 0; k < 46; ++k) {
        const float a = rng.range(0, 2 * PI), r = rng.range(0.02f, 0.085f);
        solid.add(tube({{1.525f, 0.27f, -0.735f}, {1.525f + 0.6f * r * std::cos(a), 0.22f, -0.75f + 0.6f * r * std::sin(a)}, {1.51f + r * std::cos(a), 0.10f + rng.range(0, 0.05f), -0.77f + r * std::sin(a)}}, {0.005f, 0.006f, 0.004f}, 5).paint(M_CANVAS, vec3(0.42f, 0.38f, 0.30f), 0.6f));
    }
    // A bulb in a glass bowl, off.
    rod(solid, {{-0.2f, kHigh, 0.3f}, {-0.2f, kHigh - 0.05f, 0.3f}}, 0.05f, M_LEAD, vec3(1.2f, 0.9f, 0.5f));
    solid.add(lathe({{0.0f, -0.10f}, {0.07f, -0.085f}, {0.13f, -0.03f}, {0.14f, 0.0f}}, 32).paint(M_ENAMEL, vec3(0.55f, 0.52f, 0.42f)), place({-0.2f, kHigh - 0.05f, 0.3f}));
    // The way out to the hall, behind whoever is looking.
    block(solid, {0.55f, 0, kFront - 0.012f}, {1.40f, 2.05f, kFront + 0.02f}, M_VARNISH, vec3(0.6f), 0, 0.004f);
    for (float x : {0.50f, 1.45f}) block(solid, {x - 0.05f, 0, kFront - 0.026f}, {x + 0.05f, 2.12f, kFront + 0.02f}, M_ENAMEL, kGreen, 0, 0.003f);
}

Hit KitchenPlace::cast(vec3 o, vec3 d) const { return {3.0f, o + d * 3.0f, -d, vec3(0.3f)}; }
