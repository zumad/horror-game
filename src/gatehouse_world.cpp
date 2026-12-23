#include "gatehouse_world.h"

#include <algorithm>
#include <cmath>

#include <glm/gtc/matrix_transform.hpp>

#include "furniture.h"
#include "util.h"

using glm::mat4;
using glm::vec2;
using glm::vec3;
using glm::vec4;

namespace {
constexpr float PI = 3.14159265f;
const vec3 kBlack(0.012f), kBrass(1.5f, 1.12f, 0.5f), kChrome(0.33f, 0.34f, 0.36f);
const vec3 kCream(0.70f, 0.66f, 0.50f), kGreen(0.16f, 0.24f, 0.17f), kDoorPaint(0.050f, 0.085f, 0.060f), kWood(0.95f, 0.85f, 0.78f);

vec3 at(const mat4& m, vec3 p) { return vec3(m * vec4(p, 1)); }

// How far a point is up the hill that closes the yard on two sides.
float hill(vec2 p) { return std::max(-6.4f - p.x, p.y - 11.6f - 0.5f * std::max(0.0f, p.x - 8.0f)) + 0.9f * noise3(vec3(p.x * 0.22f, 4, p.y * 0.22f)); }

// A black Ford of 1949, nose at +z, wheels on y = 0. Tudor, one owner, not washed.
struct CarParts { Mesh body, lenses; };
CarParts sedan() {
    CarParts c;
    const auto shell = [](vec3 p) {
        const vec3 q = p - vec3(0, 1.22f, -0.24f);
        const float lean = 1 + 0.30f * std::max(q.y, 0.0f);
        return sdRoundBox({q.x * lean, q.y, q.z * (1 + 0.45f * std::max(q.y, 0.0f))}, {0.76f, 0.37f, 1.16f}, 0.27f);
    };
    const auto sdf = [&](vec3 p) {
        const float ax = std::abs(p.x);
        float body = sdRoundBox(p - vec3(0, 0.72f, 0), {0.90f, 0.32f, 2.40f}, 0.20f);
        body = smin(body, sdRoundBox(p - vec3(0, 0.93f, 1.42f), {0.64f, 0.18f, 0.98f}, 0.16f), 0.14f);
        body = smin(body, sdRoundBox(p - vec3(0, 0.93f, -1.62f), {0.64f, 0.18f, 0.74f}, 0.16f), 0.14f);
        const float top = shell(p);
        body = smin(body, top, 0.07f);
        const float room = std::min(top + 0.075f, sdRoundBox(p - vec3(0, 0.76f, -0.16f), {0.80f, 0.34f, 1.00f}, 0.08f));
        body = std::max(body, -room);
        // Glass: two each side, the windshield, the back.
        const float y = std::abs(p.y - 1.27f) - 0.175f;
        const float sides = std::max({y, std::min(std::abs(p.z - 0.18f) - 0.36f, std::abs(p.z + 0.72f) - 0.42f), 0.45f - ax});
        const float front = std::max({std::abs(p.y - 1.315f) - 0.200f, ax - 0.66f, 0.45f - p.z, p.z - 1.3f});
        const float rear = std::max({std::abs(p.y - 1.30f) - 0.13f, ax - 0.50f, p.z + 0.95f});
        body = std::max(body, -std::min({sides, front, rear}));
        for (float z : {1.46f, -1.46f}) body = std::max(body, -std::max(glm::length(vec2(p.y - 0.36f, p.z - z)) - 0.43f, 0.60f - ax));
        // The lines of the door and the hood.
        const float door = std::max(std::min(std::abs(p.z - 0.62f), std::abs(p.z + 0.27f)), std::max(0.42f - p.y, p.y - 1.12f));
        return std::max(body, -std::max(door - 0.012f, 0.84f - ax));
    };
    const vec3 paint(0.016f, 0.021f, 0.024f);
    c.body = surface(sdf, {-1.0f, 0.30f, -2.5f}, {1.0f, 1.70f, 2.5f}, 0.034f).paint(M_ENAMEL, paint, 0.7f);
    Mesh& m = c.body;
    for (float s : {-1.0f, 1.0f}) {
        for (float z : {1.46f, -1.46f}) {
            const mat4 hub = place({s * 0.74f, 0.36f, z}, 0, vec3(1), 0, -s * PI / 2);
            m.add(lathe({{0.0f, 0.06f}, {0.21f, 0.06f}, {0.225f, 0.085f}, {0.31f, 0.095f}, {0.355f, 0.06f}, {0.360f, 0.0f}, {0.355f, -0.06f}, {0.30f, -0.09f}, {0.0f, -0.09f}}, 30).paint(M_LEATHER, vec3(0.10f), 0.3f), hub);
            m.add(lathe({{0.0f, 0.105f}, {0.05f, 0.102f}, {0.085f, 0.088f}, {0.12f, 0.085f}, {0.205f, 0.070f}, {0.215f, 0.058f}}, 26).paint(M_ENAMEL, kChrome * 0.7f, 0.4f), hub);
        }
        rod(m, {{s * 0.905f, 0.80f, 2.05f}, {s * 0.915f, 0.80f, 0.5f}, {s * 0.915f, 0.80f, -1.9f}}, 0.012f, M_ENAMEL, kChrome, 0.5f);
        rod(m, {{s * 0.905f, 0.95f, -0.20f}, {s * 0.935f, 0.955f, -0.19f}, {s * 0.935f, 0.955f, -0.06f}, {s * 0.905f, 0.95f, -0.05f}}, 0.010f, M_ENAMEL, kChrome, 0.5f);
        // Lamps, front and back.
        const mat4 lamp = place({s * 0.70f, 0.80f, 2.36f}, 0, vec3(1), PI / 2);
        m.add(lathe({{0.098f, 0.055f}, {0.112f, 0.050f}, {0.118f, 0.030f}, {0.118f, -0.06f}}, 28).paint(M_ENAMEL, kChrome, 0.5f), lamp);
        m.add(lathe({{0.0f, 0.062f}, {0.055f, 0.057f}, {0.100f, 0.040f}}, 24).paint(M_GLASS, vec3(1.5f), 0.6f), lamp);
        c.lenses.add(lathe({{0.0f, 0.066f}, {0.055f, 0.061f}, {0.098f, 0.044f}}, 24).paint(M_GLOW, vec3(1.0f, 0.90f, 0.68f), 0.5f), lamp);
        m.add(ball(0.052f).paint(M_ENAMEL, vec3(0.22f, 0.012f, 0.010f), 0.5f), place({s * 0.72f, 0.80f, -2.36f}, 0, {1.5f, 0.7f, 0.8f}));
    }
    for (float s : {-1.0f, 1.0f}) {  // bumpers
        std::vector<vec3> bar;
        for (int k = 0; k <= 12; ++k) {
            const float u = k / 6.0f - 1;
            bar.push_back({u * 0.94f, 0.47f, s * (2.53f - 0.16f * std::pow(std::abs(u), 3.0f))});
        }
        m.add(tube(bar, {0.062f}, 10).paint(M_ENAMEL, kChrome, 0.5f));
        for (float x : {-0.34f, 0.34f}) m.add(ball(0.055f).paint(M_ENAMEL, kChrome, 0.5f), place({x, 0.50f, s * 2.57f}, 0, {0.8f, 2.0f, 0.8f}));
    }
    // The bullet in the grille.
    m.add(lathe({{0.0f, 0.15f}, {0.05f, 0.13f}, {0.085f, 0.07f}, {0.10f, 0.0f}, {0.125f, 0.01f}, {0.13f, -0.03f}}, 24).paint(M_ENAMEL, kChrome, 0.5f), place({0, 0.74f, 2.37f}, 0, vec3(1), PI / 2));
    for (float y : {0.70f, 0.78f}) rod(m, {{-0.58f, y, 2.38f}, {0.58f, y, 2.38f}}, 0.017f, M_ENAMEL, kChrome, 0.5f);
    block(m, {-0.58f, 0.62f, 2.30f}, {0.58f, 0.86f, 2.36f}, M_VOID);
    rod(m, {{0, 1.12f, 2.28f}, {0, 1.135f, 1.6f}, {0, 1.14f, 0.95f}}, 0.010f, M_ENAMEL, kChrome, 0.5f);
    rod(m, {{0, 1.105f, 0.88f}, {0, 1.46f, 0.56f}}, 0.007f, M_ENAMEL, kChrome * 0.3f);
    for (float s : {0.16f, -0.46f}) rod(m, {{s + 0.16f, 1.115f, 0.93f}, {s - 0.20f, 1.16f, 0.875f}}, 0.006f, M_IRON);
    // Glass nobody can see through at night, except the window that is rolled down.
    auto pane = [&](vec3 a, vec3 b, vec3 d) {
        m.add(sheet(2, 2, [=](float u, float v) { return a + (b - a) * u + (d - a) * v; }).paint(M_GLASS, vec3(0.05f, 0.06f, 0.065f), 0.9f));
    };
    pane({0.742f, 1.08f, 0.55f}, {0.742f, 1.08f, -0.19f}, {0.655f, 1.46f, 0.50f});
    for (float s : {-1.0f, 1.0f}) pane({s * 0.735f, 1.08f, -0.29f}, {s * 0.70f, 1.08f, -1.16f}, {s * 0.650f, 1.46f, -0.29f});
    pane({-0.52f, 1.14f, -1.36f}, {0.52f, 1.14f, -1.36f}, {-0.50f, 1.45f, -1.18f});
    // Inside: a bench, a dash, a wheel.
    block(m, {-0.78f, 0.40f, -1.1f}, {0.78f, 0.44f, 0.86f}, M_LEATHER, vec3(0.22f));
    m.add(box({1.42f, 0.20f, 0.52f}, 0.06f).paint(M_CANVAS, vec3(0.42f, 0.38f, 0.33f)), place({0, 0.66f, -0.22f}));
    m.add(box({1.42f, 0.52f, 0.14f}, 0.05f).paint(M_CANVAS, vec3(0.42f, 0.38f, 0.33f)), place({0, 0.95f, -0.50f}, 0, vec3(1), -0.18f));
    m.add(box({1.46f, 0.17f, 0.22f}, 0.05f).paint(M_ENAMEL, vec3(0.045f, 0.05f, 0.05f)), place({0, 1.02f, 0.74f}));
    m.add(lathe({{0.0f, 0.006f}, {0.075f, 0.006f}, {0.080f, 0.0f}}, 24).paint(M_PAPER, vec3(0.35f, 0.33f, 0.26f)), place({0.38f, 1.03f, 0.632f}, 0, vec3(1), -PI / 2));
    // Lit from behind, as long as the key is turned.
    c.lenses.add(lathe({{0.0f, 0.007f}, {0.070f, 0.007f}}, 24).paint(M_GLOW, vec3(0.070f, 0.105f, 0.060f), 0.22f), place({0.38f, 1.03f, 0.630f}, 0, vec3(1), -PI / 2));
    for (int k = 0; k <= 10; ++k) {  // miles an hour
        const float a = PI * (1.15f - 0.13f * k), r = k % 2 ? 0.060f : 0.054f;
        rod(m, {{0.38f - r * std::cos(a), 1.03f + r * std::sin(a), 0.6215f}, {0.38f - 0.066f * std::cos(a), 1.03f + 0.066f * std::sin(a), 0.6215f}}, 0.0012f, M_VOID, vec3(1), 0, 4);
    }
    rod(m, {{0.38f, 1.03f, 0.6205f}, {0.38f + 0.048f, 1.012f, 0.6205f}}, 0.0014f, M_ENAMEL, vec3(0.25f, 0.02f, 0.01f), 0, 4);
    std::vector<vec3> ring;
    for (int k = 0; k <= 32; ++k) ring.push_back({0.205f * std::cos(k * PI / 16), 0.205f * std::sin(k * PI / 16), 0});
    const mat4 wheel = place({0.38f, 1.005f, 0.40f}, 0, vec3(1), 0.55f);
    m.add(tube(ring, {0.013f}, 8, false).paint(M_ENAMEL, kBlack), wheel);
    for (float a : {0.35f, PI - 0.35f, -PI / 2}) rod(m, {at(wheel, {0, 0, 0.02f}), at(wheel, {0.2f * std::cos(a), 0.2f * std::sin(a), 0})}, 0.008f, M_ENAMEL, kChrome * 0.6f);
    rod(m, {at(wheel, {0, 0, 0}), {0.38f, 0.72f, 0.80f}}, 0.022f, M_ENAMEL, kBlack);
    // On the floor of the passenger's side: one small sandal, right foot.
    const mat4 shoe = place({-0.30f, 0.445f, 0.34f}, 0.9f, vec3(1.12f));
    m.add(sheet(14, 5, [](float u, float v) {
        const float z = (u - 0.5f) * 0.165f, w = 0.031f * std::sqrt(std::max(0.02f, 1 - std::pow(std::abs(2 * u - 1), 3.0f))) * (0.85f + 0.3f * u);
        return vec3((v - 0.5f) * 2 * w + 0.004f * std::sin(u * 3), 0.012f + 0.006f * std::cos(u * 5), z);
    }).paint(M_LEATHER, vec3(1.5f, 0.75f, 0.42f)), shoe);
    for (float z : {-0.045f, 0.030f, 0.050f}) {
        std::vector<vec3> strap;
        for (int k = 0; k <= 8; ++k) strap.push_back({-0.030f + 0.060f * k / 8.0f, 0.012f + 0.030f * std::sin(k * PI / 8), z});
        m.add(tube(strap, {0.0045f}, 5).paint(M_LEATHER, vec3(1.5f, 0.75f, 0.42f)), shoe);
    }
    return c;
}

// A door on its hinge: the origin is the foot of the hinge, the leaf runs along +x.
Mesh boardDoor(float w, float h) {
    Mesh m;
    block(m, {0.004f, 0.01f, -0.022f}, {w - 0.004f, h - 0.006f, 0.022f}, M_ENAMEL, kDoorPaint, 0.3f);
    for (float s : {-1.0f, 1.0f}) {
        for (vec4 p : {vec4(0.10f, 0.14f, w - 0.10f, 0.86f), vec4(0.10f, 1.02f, w - 0.10f, h - 0.14f)}) {  // two panels
            for (vec4 e : {vec4(p.x, p.y, p.z, p.y + 0.03f), vec4(p.x, p.w - 0.03f, p.z, p.w), vec4(p.x, p.y, p.x + 0.03f, p.w), vec4(p.z - 0.03f, p.y, p.z, p.w)})
                block(m, {e.x, e.y, s * 0.026f - 0.005f}, {e.z, e.w, s * 0.026f + 0.005f}, M_ENAMEL, kDoorPaint * 0.8f, 0.3f);
        }
        m.add(ball(0.030f, 18).paint(M_LEAD, kBrass), place({w - 0.075f, 0.98f, s * 0.070f}, 0, {1, 1, 0.8f}));
        block(m, {w - 0.105f, 0.86f, s * 0.024f - 0.003f}, {w - 0.045f, 1.06f, s * 0.024f + 0.003f}, M_LEAD, kBrass * 0.7f);
    }
    rod(m, {{w - 0.075f, 0.98f, -0.07f}, {w - 0.075f, 0.98f, 0.07f}}, 0.010f, M_LEAD, kBrass);
    return m;
}
Mesh ironDoor(float w, float h) {
    Mesh m;
    const vec3 gray(0.050f, 0.058f, 0.056f);
    block(m, {0.004f, 0.01f, -0.020f}, {w - 0.004f, h - 0.006f, 0.020f}, M_ENAMEL, gray, 0.12f);
    for (float s : {-1.0f, 1.0f}) {
        for (float y : {0.18f, 0.98f, h - 0.20f}) block(m, {0.0f, y - 0.045f, s * 0.024f - 0.006f}, {w - 0.02f, y + 0.045f, s * 0.024f + 0.006f}, M_IRON, vec3(0.55f), 0.2f);
        for (float y : {0.18f, 0.98f, h - 0.20f})
            for (int k = 0; k < 6; ++k) m.add(ball(0.011f, 8).paint(M_IRON, vec3(0.6f)), place({0.08f + k * (w - 0.17f) / 5, y, s * 0.032f}));
        block(m, {w - 0.17f, 0.86f, s * 0.030f - 0.012f}, {w - 0.05f, 1.10f, s * 0.030f + 0.012f}, M_IRON, vec3(0.9f), 0, 0.006f);
        rod(m, {{w - 0.11f, 1.045f, s * 0.04f}, {w - 0.11f, 1.045f, s * 0.085f}, {w - 0.21f, 1.045f, s * 0.090f}}, 0.010f, M_IRON, vec3(1.1f));
        m.add(ball(0.012f, 10).paint(M_VOID), place({w - 0.11f, 0.945f, s * 0.040f}, 0, {0.7f, 1.0f, 0.4f}));
        block(m, {w - 0.114f, 0.918f, s * 0.041f - 0.003f}, {w - 0.106f, 0.945f, s * 0.041f + 0.003f}, M_VOID);
    }
    return m;
}
// Hangs from the origin by its bow, flat against x = 0.
Mesh key() {
    Mesh m;
    std::vector<vec3> bow;
    for (int k = 0; k <= 18; ++k) bow.push_back({0, -0.014f + 0.016f * std::cos(k * PI / 9), 0.013f * std::sin(k * PI / 9)});
    m.add(tube(bow, {0.0026f}, 6, false).paint(M_LEAD, vec3(1.5f, 1.35f, 1.0f)));
    rod(m, {{0, -0.030f, 0}, {0, -0.088f, 0}}, 0.0032f, M_LEAD, vec3(1.5f, 1.35f, 1.0f), 0, 8);
    for (float y : {-0.085f, -0.074f}) block(m, {-0.0016f, y, 0}, {0.0016f, y + 0.006f, 0.015f}, M_LEAD, vec3(1.5f, 1.35f, 1.0f));
    return m;
}
}  // namespace

void GatehousePlace::build() {
    air = Air::Valley;
    houseAt = {0, 1.3f, 0};
    houseHalf = {kX + 0.18f, 1.35f, kZ + 0.18f};
    fogThick = 3.4f;
    moon = glm::normalize(vec3(0.62f, 0.34f, -0.71f));
    moonlight = vec3(0.185f, 0.228f, 0.285f) * 0.42f;
    lamp = {0, -1e4f, 0};
    // The lamp over the door is all the light there is.
    const vec3 bulb(-1.10f, 2.68f, 3.02f), aim = glm::normalize(vec3(0.30f, -1.0f, 0.80f));
    key = vec4(bulb, 2);
    keyView = glm::perspective(2.60f, 1.0f, 0.07f, 40.0f) * glm::lookAt(bulb, bulb + aim, vec3(0, 0, 1));
    glows = {{{-1.1f, 0.35f, 3.4f}, vec3(0.10f), true}, {{-1.05f, 0.25f, 1.55f}, vec3(0.012f), true}};

    buildCar();
    buildGround();
    buildHouse();
    buildRoom();
    buildDesk();
    buildYard();
    start = {beside.x, std::atan2(0.80f, 0.60f), beside.z};
}

float GatehousePlace::groundAt(vec2 p) const {
    if (p.y < -3.7f) return -0.02f + (p.y + 3.7f) * 0.61f;
    if (p.y < kZ + 0.86f && (p.y < kZ + kWall || (p.x > -1.8f && p.x < -0.4f))) return p.y > -2.4f && p.y < 2.4f ? 0.0f : -0.02f;
    return ground.height(p);
}

void GatehousePlace::buildGround() {
    ground.lo = {-9, 2.4f};
    ground.hi = {13, 13.4f};
    ground.w = 1100;
    ground.h = 550;
    ground.data.resize(static_cast<size_t>(ground.w) * ground.h);
    const vec2 mid(car[3].x, car[3].z), along(-0.80f, -0.60f), across(0.60f, -0.80f);
    for (int y = 0; y < ground.h; ++y)
        for (int x = 0; x < ground.w; ++x) {
            const vec2 p = ground.lo + (vec2(x, y) + 0.5f) * ground.cell(), d = p - mid;
            const float lumps = fbm(vec3(p.x * 1.1f, 31, p.y * 1.1f), 4), stones = fbm(vec3(p.x * 14, 8, p.y * 14), 2);
            float h = kYard + 0.030f * std::max(lumps, -0.12f) + 0.007f * stones;
            // Ruts, where people always turn round.
            const float back = glm::dot(d, -along), bend = 0.035f * back * back * ss(0, 1, back);
            const float rut = std::exp(-std::pow((std::abs(glm::dot(d, across) + bend) - 0.74f) / 0.12f, 2.0f)) * ss(-1.7f, -1.2f, back);
            h -= 0.035f * rut * (0.7f + 0.3f * std::sin(back * 40));
            const float flat = ss(1.3f, 0.3f, std::max(std::abs(p.x + 1.1f) - 0.6f, p.y - 2.9f));  // trodden, by the step
            h = glm::mix(h, kYard + 0.004f * stones, flat);
            const float wet = glm::clamp(0.42f + 0.65f * ss(0.02f, -0.12f, lumps + 0.3f * fbm(vec3(p.x * 0.4f, 3, p.y * 0.4f), 2) + 0.045f - 0.10f * rut) * (1 - flat), 0.0f, 1.0f);
            ground.data[static_cast<size_t>(y) * ground.w + x] = {h, wet};
        }
    terrain = sheet(110, 220, [&](float u, float v) {
        const vec2 p = ground.lo + vec2(v, u) * (ground.hi - ground.lo);
        return vec3(p.x, ground.height(p), p.y);
    }).paint(M_MUD, vec3(0.80f, 0.82f, 0.84f));

    // The hill the dam is built into.
    solid.add(sheet(70, 80, [](float u, float v) {
        const vec2 p(-46 + v * 62, -8 + u * 56);
        const float h = hill(p);
        if (p.y < 1.9f && h < 1.0f) return vec3(p.x, -45.0f, p.y);  // the valley side
        return vec3(p.x, h < -0.4f ? kYard - 0.35f : kYard - 0.25f + 0.62f * (h + 0.4f) + 0.35f * noise3(vec3(p.x * 0.7f, 2, p.y * 0.7f)) * ss(0, 2, h), p.y);
    }).smooth().paint(M_MUD, vec3(0.62f, 0.68f, 0.52f), 0.25f));
    Rng rng(301);
    for (int k = 0; k < 420; ++k) {
        const vec2 p(rng.range(-44, 15), rng.range(-6, 46));
        const float h = hill(p);
        if (h < 1.3f || (p.y < 3 && p.x > -4)) continue;
        const float tall = rng.range(6, 13);
        solid.add(conifer(tall, tall * rng.range(0.16f, 0.23f), rng), place({p.x, kYard + 0.6f * h - 0.3f, p.y}, rng.range(0, 6), vec3(1), rng.range(-0.04f, 0.04f), rng.range(-0.04f, 0.04f)));
    }
    for (int k = 0; k < 90; ++k) {  // dead grass along the foot of it
        const vec2 p(rng.range(-9, 12), rng.range(2.6f, 14));
        const float h = hill(p);
        if (h < -0.9f || h > 0.8f) continue;
        for (int b = 0; b < 7; ++b) {
            const vec3 foot(p.x + rng.range(-0.12f, 0.12f), kYard - 0.05f + 0.6f * std::max(0.0f, h + 0.4f), p.y + rng.range(-0.12f, 0.12f)), lean(rng.range(-0.18f, 0.18f), rng.range(0.25f, 0.55f), rng.range(-0.18f, 0.18f));
            solid.add(tube({foot, foot + lean * 0.6f, foot + lean + vec3(lean.x, -0.06f, lean.z) * 0.5f}, {0.005f, 0.004f, 0.001f}, 3).paint(M_WEED, vec3(1.9f, 1.6f, 1.0f), 0.3f));
        }
    }
}

void GatehousePlace::buildHouse() {
    // Walls in two skins: poured concrete outside, painted plaster inside.
    struct Hole { float a, b, lo, hi; };
    auto wall = [&](bool alongX, float side, std::vector<Hole> holes) {
        const float half = alongX ? kX : kZ, face = side * (alongX ? kZ : kX), reach = alongX ? half + kWall : half;
        auto piece = [&](float a, float b, float lo, float hi, bool out) {
            const float n0 = out ? face + side * 0.06f : face, n1 = out ? face + side * kWall : face + side * 0.06f;
            const vec3 p = alongX ? vec3(a, lo, std::min(n0, n1)) : vec3(std::min(n0, n1), lo, a), q = alongX ? vec3(b, hi, std::max(n0, n1)) : vec3(std::max(n0, n1), hi, b);
            if (out) return block(solid, p, q, M_CONCRETE, vec3(0.92f, 0.90f, 0.84f), 0.45f);
            const float line = 1.12f;  // green to the elbow, cream above, the way the state likes it
            if (lo < line) block(solid, p, {q.x, std::min(hi, line), q.z}, M_PLASTER, kGreen);
            if (hi > line) block(solid, {p.x, std::max(lo, line), p.z}, q, M_PLASTER, kCream);
        };
        for (bool out : {false, true}) {
            const float end = out ? reach : half, foot = out ? -0.4f : 0.0f, top = out ? kHigh + 0.12f : kHigh;
            float x = -end;
            for (const Hole& h : holes) {
                piece(x, h.a, foot, top, out);
                if (h.lo > 0) piece(h.a, h.b, foot, h.lo, out);
                piece(h.a, h.b, h.hi, top, out);
                x = h.b;
            }
            piece(x, end, foot, top, out);
        }
    };
    const Hole front(kDoor0, kDoor1, 0, kDoorTop), pane{0.55f, 1.65f, 0.95f, 2.0f}, stair{kStair0, kStair1, 0, kDoorTop}, view{0.10f, 1.30f, 1.02f, 2.02f};
    wall(true, 1, {front, pane});
    wall(true, -1, {stair, view});
    wall(false, 1, {});
    wall(false, -1, {});
    block(solid, {-kX - kWall, -0.4f, -kZ - kWall}, {kX + kWall, 0, kZ + kWall}, M_CONCRETE, vec3(0.52f, 0.47f, 0.42f), 0.1f);
    block(solid, {-kX, kHigh, -kZ}, {kX, kHigh + 0.06f, kZ}, M_PLASTER, kCream * 0.8f);
    for (float z : {-1.1f, 0.35f}) block(solid, {-kX, kHigh - 0.15f, z - 0.07f}, {kX, kHigh, z + 0.07f}, M_VARNISH, kWood * 0.5f);
    // Doorsteps, frames, sills.
    auto frame = [&](const Hole& h, float side) {
        const float z = side * (kZ + 0.15f);
        for (float x : {h.a, h.b - 0.05f}) block(solid, {x, h.lo, z - 0.11f}, {x + 0.05f, h.hi, z + 0.11f}, M_ENAMEL, kDoorPaint, 0.2f);
        block(solid, {h.a, h.hi - 0.05f, z - 0.11f}, {h.b, h.hi, z + 0.11f}, M_ENAMEL, kDoorPaint, 0.2f);
        if (h.lo > 0) block(solid, {h.a - 0.06f, h.lo - 0.05f, z - 0.20f}, {h.b + 0.06f, h.lo, z + 0.22f}, M_CONCRETE, vec3(1.1f), 0.5f);
    };
    frame(front, 1);
    frame(pane, 1);
    frame(stair, -1);
    frame(view, -1);
    for (float side : {1.0f, -1.0f}) {  // sashes. The one over the valley is up a hand's width, for the wire
        const Hole& h = side > 0 ? pane : view;
        const float z = side * (kZ + 0.16f), lift = side > 0 ? 0.0f : 0.09f, mid = (h.lo + h.hi) / 2;
        for (float y : {h.lo + lift, mid - 0.02f, h.hi - 0.09f}) block(solid, {h.a + 0.05f, y, z - 0.02f}, {h.b - 0.05f, y + 0.04f, z + 0.02f}, M_ENAMEL, kDoorPaint * 1.3f, 0.2f);
        for (float x : {h.a + 0.05f, (h.a + h.b) / 2 - 0.012f, h.b - 0.085f}) block(solid, {x, h.lo + lift, z - 0.018f}, {x + 0.03f, h.hi - 0.05f, z + 0.018f}, M_ENAMEL, kDoorPaint * 1.3f, 0.2f);
    }
    props.resize(6);
    props[FrontDoor] = boardDoor(kDoor1 - kDoor0 - 0.10f, kDoorTop - 0.05f);
    props[StairDoor] = ironDoor(kStair1 - kStair0 - 0.10f, kDoorTop - 0.05f);

    // The roof, and the date in the gable that faces the road.
    for (float s : {-1.0f, 1.0f}) {
        const vec3 eave(0, kHigh + 0.10f, s * (kZ + 0.72f)), ridge(0, kHigh + 1.55f, 0);
        solid.add(sheet(8, 2, [&](float u, float v) { return glm::mix(eave, ridge, v) + vec3((u - 0.5f) * 6.5f, 0, 0); }).paint(M_WOOD, vec3(0.30f, 0.31f, 0.33f), 0.6f));
        solid.add(sheet(8, 2, [&](float u, float v) { return glm::mix(eave, ridge, v) + vec3((u - 0.5f) * 6.5f, -0.09f, 0); }).paint(M_WOOD, vec3(0.5f), 0.2f));
        block(solid, {-3.25f, eave.y - 0.10f, eave.z - 0.02f}, {3.25f, eave.y + 0.01f, eave.z + 0.02f}, M_ENAMEL, kDoorPaint, 0.4f);
        solid.add(sheet(10, 2, [&](float u, float v) { return vec3(s * (kX + kWall - 0.02f), kHigh + 0.1f + v * 1.32f * (1 - std::abs(2 * u - 1)), (u - 0.5f) * 5.0f); }).paint(M_CONCRETE, vec3(0.92f, 0.90f, 0.84f), 0.4f));
    }
    // One lamp, on a bent arm.
    const vec3 bulb(key);
    rod(solid, {{bulb.x, 2.28f, kZ + kWall}, {bulb.x, 2.42f, kZ + kWall + 0.04f}, {bulb.x, 2.84f, kZ + kWall + 0.12f}, {bulb.x, 2.96f, bulb.z - 0.16f}, {bulb.x, 2.93f, bulb.z - 0.02f}, {bulb.x, 2.82f, bulb.z}}, 0.013f, M_IRON, vec3(0.8f), 0.4f);
    solid.add(lathe({{0.0f, 0.155f}, {0.030f, 0.150f}, {0.045f, 0.110f}, {0.075f, 0.085f}, {0.165f, 0.040f}, {0.172f, 0.025f}, {0.165f, 0.030f}, {0.070f, 0.075f}, {0.0f, 0.10f}}, 30).paint(M_ENAMEL, vec3(0.03f, 0.09f, 0.05f), 0.4f), place(bulb));
    horizon.add(ball(0.034f).paint(M_GLOW, vec3(1.0f, 0.80f, 0.50f), 0.5f), place(bulb));  // not in its own shadow
}

void GatehousePlace::buildRoom() {
    Rng rng(310);
    auto write = [&](const std::string& s, vec3 p, float h, vec3 color, float yaw) { decals.push_back({s, glm::translate(mat4(1), p) * glm::rotate(mat4(1), yaw, vec3(0, 1, 0)), h, color}); };
    // Over the iron door.
    block(solid, {kStair0 + 0.10f, kDoorTop + 0.10f, -kZ}, {kStair1 - 0.10f, kDoorTop + 0.24f, -kZ + 0.014f}, M_ENAMEL, vec3(0.75f, 0.72f, 0.62f));
    write("FOOT STAIR", {kStair0 + 0.165f, kDoorTop + 0.143f, -kZ + 0.017f}, 0.062f, vec3(0.02f), 0);

    // The key board. Six hooks, five keys, and a card that was right once.
    const float wx = -kX, by = 1.50f;
    block(solid, {wx, by - 0.12f, -1.74f}, {wx + 0.022f, by + 0.13f, -0.92f}, M_VARNISH, kWood * 0.8f, 0, 0.006f);
    for (int k = 0; k < 6; ++k) {
        const vec3 h(wx + 0.024f, by + 0.030f, -1.00f - k * 0.130f);
        hooks[k] = h + vec3(0.020f, 0, 0);
        rod(solid, {h, h + vec3(0.024f, -0.004f, 0), h + vec3(0.030f, 0.012f, 0)}, 0.0028f, M_LEAD, kBrass, 0, 6);
        solid.add(lathe({{0.0f, 0.004f}, {0.011f, 0.003f}, {0.013f, 0.0f}}, 12).paint(M_LEAD, kBrass), place(h, 0, vec3(1), 0, -PI / 2));
        write(std::to_string(k + 1), {wx + 0.025f, by + 0.068f, h.z + 0.008f}, 0.030f, vec3(0.75f, 0.66f, 0.42f), PI / 2);
    }
    props[Key] = ::key();
    const vec3 card(wx + 0.004f, by - 0.01f, -0.76f);
    block(solid, card - vec3(0.003f, 0.085f, 0.062f), card + vec3(0, 0.085f, 0.062f), M_PAPER, vec3(0.86f, 0.82f, 0.68f));
    const char* typed[] = {"KEYS", "1 Office", "2 Stores", "3 Crane", "4 Foot stair", "5 Gate room", "6 Boat"};
    for (int k = 0; k < 7; ++k) write(typed[k], {card.x + 0.002f, card.y + 0.060f - k * 0.022f, card.z + 0.050f}, 0.0105f, vec3(0.03f), PI / 2);
    things.push_back({"card", card, 0.10f, 1.5f, card + vec3(0.66f, 0.0f, -0.36f), true, true});

    // The telephone company's telephone, and what somebody did to it.
    const vec3 box0(wx, 1.42f, 0.42f);
    wallPhone = box0 + vec3(0.08f, 0, 0);
    solid.add(box({0.10f, 0.27f, 0.20f}, 0.02f).paint(M_ENAMEL, kBlack), place(box0 + vec3(0.055f, 0, 0)));
    solid.add(lathe({{0.0f, 0.012f}, {0.046f, 0.010f}, {0.050f, 0.0f}}, 24).paint(M_ENAMEL, kChrome * 0.5f), place(box0 + vec3(0.106f, -0.03f, 0), 0, vec3(1), 0, -PI / 2));
    rod(solid, {box0 + vec3(0.09f, 0.09f, 0.10f), box0 + vec3(0.09f, 0.09f, 0.15f), box0 + vec3(0.10f, 0.11f, 0.16f)}, 0.006f, M_ENAMEL, kChrome * 0.6f);
    rod(solid, {box0 + vec3(0.095f, 0.085f, 0.155f), box0 + vec3(0.10f, -0.09f, 0.165f)}, 0.013f, M_ENAMEL, kBlack);
    for (float y : {0.095f, -0.105f}) solid.add(ball(0.029f).paint(M_ENAMEL, kBlack), place(box0 + vec3(0.10f, y, 0.160f), 0, {1.1f, 0.7f, 1}));
    rod(solid, {box0 + vec3(0.03f, -0.13f, 0.04f), box0 + vec3(0.035f, -0.30f, 0.05f), box0 + vec3(0.09f, -0.52f, 0.03f), box0 + vec3(0.13f, -0.60f, -0.06f)}, 0.0055f, M_ENAMEL, kBlack);
    for (int k = 0; k < 4; ++k) {
        const vec3 e = box0 + vec3(0.13f, -0.60f, -0.06f);
        rod(solid, {e, e + vec3(0.012f, -0.012f - 0.006f * k, -0.012f + 0.008f * k), e + vec3(0.022f, -0.05f - 0.01f * k, -0.03f + 0.018f * k)}, 0.0012f, M_LEAD, k % 2 ? vec3(2.0f, 0.9f, 0.4f) : vec3(1.4f), 0, 4);
    }
    for (int k = 0; k < 9; ++k) {  // a strip of plaster came with it
        const vec3 p(wx + 0.001f, 0.30f + k * 0.072f, 0.46f + 0.03f * noise3(vec3(k * 1.7f)));
        solid.add(box({0.008f, 0.085f, 0.045f + 0.02f * rng.f()}, 0.003f).paint(M_CONCRETE, vec3(1.7f, 1.6f, 1.4f)), place(p, 0, vec3(1), rng.range(-0.4f, 0.4f)));
        solid.add(stoneBlock(vec3(0.03f, 0.014f, 0.03f) * rng.range(0.5f, 1.4f), 0.3f, 0.002f, 500 + k, 3).paint(M_PLASTER, kGreen), place({wx + rng.range(0.05f, 0.30f), 0.006f, 0.44f + rng.range(-0.25f, 0.25f)}, rng.range(0, 6)));
    }
    things.push_back({"wallphone", wallPhone, 0.24f, 1.7f, {}, false, true});

    // The map. Contours, if you like.
    const vec3 map(kX - 0.004f, 1.58f, -0.62f);
    block(solid, map - vec3(0.002f, 0.40f, 0.54f), map + vec3(0.002f, 0.40f, 0.54f), M_PAPER, vec3(0.83f, 0.79f, 0.64f));
    for (int ring = 0; ring < 2; ++ring) {
        std::vector<vec3> way;
        for (int k = 0; k <= 520; ++k) {
            const float a = k * 0.075f + ring * PI, r = 0.010f + 0.0090f * a * (1 + 0.16f * noise3(vec3(std::cos(a) * 1.4f, std::sin(a) * 1.4f, 3)));
            const vec2 q(std::cos(a) * r * 1.30f - 0.05f, std::sin(a) * r * 0.92f + 0.03f);
            if (std::abs(q.x) > 0.52f || std::abs(q.y) > 0.38f) break;
            way.push_back(map + vec3(-0.0036f, q.y, q.x));
        }
        rod(solid, way, 0.0022f, M_PAPER, vec3(0.22f, 0.12f, 0.05f), 0, 4);
    }
    for (vec2 c : {vec2(0.52f, 0.38f), vec2(-0.52f, 0.38f), vec2(0.52f, -0.38f), vec2(-0.52f, -0.38f)}) solid.add(ball(0.006f, 8).paint(M_LEAD, kBrass), place(map + vec3(-0.004f, c.y, c.x)));
    things.push_back({"map", map, 0.40f, 1.9f, map + vec3(-0.72f, 0.02f, 0.04f), true, true});

    // The last day, framed.
    const vec3 pic(kX - 0.006f, 1.58f, 0.62f);
    block(solid, pic - vec3(0.004f, 0.19f, 0.26f), pic + vec3(0.004f, 0.19f, 0.26f), M_PAPER, vec3(0.42f, 0.36f, 0.26f));
    block(solid, pic - vec3(0.0052f, 0.135f, 0.20f), pic + vec3(0.0052f, 0.135f, 0.20f), M_PAPER, vec3(0.15f, 0.125f, 0.09f));
    for (int k = 0; k < 26; ++k) solid.add(ball(0.0062f, 6).paint(M_PAPER, vec3(0.42f, 0.36f, 0.27f)), place(pic + vec3(-0.0045f, -0.045f + 0.022f * (k % 3), -0.165f + 0.0131f * k)));
    for (float e : {-1.0f, 1.0f}) {
        block(solid, pic + vec3(-0.012f, e * 0.20f - 0.013f, -0.275f), pic + vec3(0.006f, e * 0.20f + 0.013f, 0.275f), M_VARNISH, vec3(0.35f));
        block(solid, pic + vec3(-0.012f, -0.20f, e * 0.268f - 0.013f), pic + vec3(0.006f, 0.20f, e * 0.268f + 0.013f), M_VARNISH, vec3(0.35f));
    }
    things.push_back({"photo", pic, 0.26f, 1.8f, pic + vec3(-0.55f, 0.01f, 0), true, true});

    // The stove in the corner, two days cold.
    const vec3 st(2.02f, 0, 1.70f);
    const vec3 iron(0.16f, 0.155f, 0.15f);
    solid.add(lathe({{0.0f, 0.80f}, {0.20f, 0.80f}, {0.215f, 0.78f}, {0.19f, 0.76f}, {0.185f, 0.62f}, {0.235f, 0.44f}, {0.225f, 0.30f}, {0.16f, 0.20f}, {0.19f, 0.16f}, {0.0f, 0.15f}}, 26).paint(M_LEAD, iron, 0.1f), place(st));
    for (int k = 0; k < 3; ++k) {
        const float a = 0.5f + k * 2 * PI / 3;
        rod(solid, {st + vec3(0.15f * std::cos(a), 0.18f, 0.15f * std::sin(a)), st + vec3(0.21f * std::cos(a), 0.0f, 0.21f * std::sin(a))}, 0.018f, M_LEAD, iron);
    }
    solid.add(box({0.15f, 0.13f, 0.02f}, 0.006f).paint(M_LEAD, iron * 1.4f), place(st + vec3(-0.17f, 0.42f, -0.16f), PI * 0.76f));
    rod(solid, {st + vec3(0.10f, 0.78f, 0.10f), st + vec3(0.12f, 1.5f, 0.12f), st + vec3(0.12f, kHigh, 0.12f)}, 0.062f, M_LEAD, iron, 0, 14);
    const vec3 pot = st + vec3(-0.06f, 0.803f, -0.05f), blue(0.045f, 0.075f, 0.13f);
    solid.add(lathe({{0.0f, 0.205f}, {0.012f, 0.200f}, {0.012f, 0.185f}, {0.050f, 0.172f}, {0.054f, 0.160f}, {0.082f, 0.030f}, {0.080f, 0.0f}, {0.0f, 0.0f}}, 24).paint(M_ENAMEL, blue), place(pot));
    rod(solid, {pot + vec3(-0.055f, 0.055f, -0.045f), pot + vec3(-0.095f, 0.105f, -0.080f), pot + vec3(-0.115f, 0.155f, -0.095f)}, 0.011f, M_ENAMEL, blue);
    rod(solid, {pot + vec3(0.045f, 0.145f, 0.035f), pot + vec3(0.10f, 0.150f, 0.08f), pot + vec3(0.10f, 0.05f, 0.08f), pot + vec3(0.06f, 0.035f, 0.05f)}, 0.006f, M_ENAMEL, kBlack);
    things.push_back({"coffee", pot + vec3(0, 0.10f, 0), 0.20f, 1.8f, {}, false, true});
    pillars.push_back({st.x + 0.05f, st.z + 0.05f, 0.28f});

    // His oilskins, and rolled drawings nobody will unroll again.
    for (int k = 0; k < 3; ++k) rod(solid, {{0.10f + 0.22f * k, 1.72f, kZ}, {0.10f + 0.22f * k, 1.71f, kZ - 0.07f}, {0.10f + 0.22f * k, 1.75f, kZ - 0.09f}}, 0.006f, M_LEAD, kBrass);
    block(solid, {-0.02f, 1.68f, kZ - 0.02f}, {0.50f, 1.76f, kZ}, M_VARNISH, kWood * 0.7f);
    Mesh oil = coat();
    oil.paint(M_ENAMEL, vec3(0.34f, 0.24f, 0.035f));
    solid.add(oil, place({0.32f, 1.70f, kZ - 0.13f}, 0.1f, {0.95f, 0.95f, 0.75f}));
    const vec3 bin(2.20f, 0, -1.86f);
    block(solid, bin + vec3(-0.17f, 0, -0.17f), bin + vec3(0.17f, 0.42f, 0.17f), M_WOOD, vec3(1.0f), 0, 0.01f);
    for (int k = 0; k < 9; ++k) {
        const vec3 a = bin + vec3(rng.range(-0.11f, 0.11f), 0.05f, rng.range(-0.11f, 0.11f)), b = a + vec3(rng.range(-0.10f, 0.06f), rng.range(0.75f, 1.05f), rng.range(-0.05f, 0.10f));
        solid.add(tube({a, b}, {rng.range(0.018f, 0.030f)}, 12).paint(M_PAPER, vec3(0.80f, 0.77f, 0.66f) * rng.range(0.75f, 1.0f)));
        solid.add(ball(0.017f, 8).paint(M_VOID), place(b, 0, {0.8f, 0.2f, 0.8f}));
    }
    blocks.push_back({2.0f, -2.2f, 2.5f, -1.66f});
    // A bulb on a wire. He took the good one for the lantern.
    rod(solid, {{0.3f, kHigh, 0.2f}, {0.3f, 2.18f, 0.2f}}, 0.004f, M_ENAMEL, kBlack);
    solid.add(lathe({{0.0f, 0.06f}, {0.018f, 0.06f}, {0.022f, 0.0f}, {0.014f, 0.0f}, {0.0f, 0.03f}}, 14).paint(M_ENAMEL, kBlack), place({0.3f, 2.13f, 0.2f}));
}

void GatehousePlace::buildDesk() {
    Rng rng(320);
    const float x0 = 0.02f, x1 = 1.56f, back = -kZ + 0.03f, front = -1.44f, top = kDesk;
    const vec3 wood = kWood * 0.9f;
    block(solid, {x0, top - 0.04f, back}, {x1, top, front}, M_VARNISH, wood, 0, 0.010f);
    block(solid, {x0 + 0.03f, 0, back + 0.03f}, {x0 + 0.08f, top - 0.04f, front - 0.03f}, M_VARNISH, wood * 0.8f);
    // Three drawers on the right. The second one runs.
    const float d0 = 1.08f, d1 = 1.52f, z = front - 0.03f;
    block(solid, {d0, 0.04f, back + 0.03f}, {d0 + 0.03f, top - 0.04f, z}, M_VARNISH, wood * 0.75f);
    block(solid, {d1 - 0.03f, 0.04f, back + 0.03f}, {d1, top - 0.04f, z}, M_VARNISH, wood * 0.75f);
    block(solid, {d0 + 0.03f, 0.04f, back + 0.03f}, {d1 - 0.03f, top - 0.05f, back + 0.06f}, M_VOID);
    Mesh open;
    for (int k = 0; k < 3; ++k) {
        const float y = 0.07f + (2 - k) * 0.215f;
        const vec3 mid((d0 + d1) / 2, y, z);
        Mesh face;
        block(face, {-0.195f, 0, -0.012f}, {0.195f, 0.205f, 0.012f}, M_VARNISH, wood, 0, 0.006f);
        rod(face, {{-0.05f, 0.11f, 0.010f}, {-0.045f, 0.105f, 0.032f}, {0.045f, 0.105f, 0.032f}, {0.05f, 0.11f, 0.010f}}, 0.006f, M_LEAD, kBrass);
        if (k != 1) {
            solid.add(face, place(mid));
            continue;
        }
        drawer = place(mid);
        open = face;
        const float deep = 0.52f;
        block(open, {-0.185f, 0.010f, -deep}, {0.185f, 0.018f, 0}, M_VARNISH, wood * 0.7f);
        for (float s : {-1.0f, 1.0f}) block(open, {s * 0.182f - 0.006f, 0.010f, -deep}, {s * 0.182f + 0.006f, 0.16f, 0}, M_VARNISH, wood * 0.7f);
        block(open, {-0.185f, 0.010f, -deep}, {0.185f, 0.16f, -deep + 0.012f}, M_VARNISH, wood * 0.7f);
        // Maps, an envelope, a school exercise book.
        for (int s = 0; s < 5; ++s) open.add(sheetOfPaper(0.32f, 0.42f, vec3(0.75f, 0.71f, 0.58f)), place({rng.range(-0.01f, 0.01f), 0.022f + 0.003f * s, -0.27f + rng.range(-0.02f, 0.02f)}, rng.range(-0.05f, 0.05f)));
        const vec3 e(-0.085f, 0.045f, -0.16f), b(0.075f, 0.043f, -0.17f);
        open.add(box({0.115f, 0.010f, 0.225f}, 0.003f).paint(M_PAPER, vec3(0.72f, 0.58f, 0.34f)), place(e, 0.12f));
        open.add(box({0.10f, 0.004f, 0.03f}, 0.001f).paint(M_PAPER, vec3(0.42f, 0.50f, 0.38f)), place(e + vec3(0, 0.006f, 0.108f), 0.12f));
        open.add(box({0.165f, 0.012f, 0.205f}, 0.002f).paint(M_PAPER, vec3(0.10f, 0.14f, 0.24f)), place(b, -0.10f));
        open.add(sheetOfPaper(0.09f, 0.05f, vec3(0.85f, 0.82f, 0.72f)), place(b + vec3(0, 0.007f, -0.03f), -0.10f));
        money = mid + e + vec3(0, 0, 0.27f);
        list = mid + b + vec3(0, 0, 0.27f);
    }
    props[Drawer] = open;
    blocks.push_back({x0 - 0.02f, -2.2f, x1 + 0.02f, front + 0.02f});

    // Howard's evenings: the log, a pencil, Tuesday's paper, the survey telephone.
    const mat4 log = place({0.62f, top, -1.70f}, 0.06f);
    for (float s : {-1.0f, 1.0f}) {
        solid.add(sheet(10, 2, [s](float u, float v) { return vec3(s * 0.205f * u, 0.010f + 0.016f * std::sin(std::min(1.0f, u * 1.25f) * PI) * (1 - u * 0.4f), (v - 0.5f) * 0.29f); }).paint(M_PAPER, vec3(0.86f, 0.83f, 0.71f)), log);
        for (int k = 0; k < (s < 0 ? 11 : 8); ++k) {
            const float y = -0.115f + 0.021f * k, len = rng.range(0.10f, 0.165f);
            std::vector<vec3> line;
            for (int j = 0; j <= 14; ++j) {
                const float u = (0.02f + len * j / 14.0f) / 0.205f;
                line.push_back(at(log, {s > 0 ? 0.205f * u : -0.205f + 0.205f * u, 0.0112f + 0.016f * std::sin(std::min(1.0f, (s > 0 ? u : 1 - u) * 1.25f) * PI) * (1 - (s > 0 ? u : 1 - u) * 0.4f), y + 0.0016f * std::sin(j * 2.3f + k)}));
            }
            rod(solid, line, 0.0007f, M_PAPER, vec3(0.05f, 0.05f, 0.12f), 0, 3);
        }
    }
    solid.add(box({0.43f, 0.008f, 0.305f}, 0.002f).paint(M_LEATHER, vec3(0.25f)), log * place({0, 0.004f, 0}));
    rod(solid, {at(log, {0.12f, 0.030f, 0.09f}), at(log, {0.02f, 0.030f, 0.125f})}, 0.0036f, M_ENAMEL, vec3(0.55f, 0.36f, 0.03f), 0, 6);
    things.push_back({"log", at(log, {0, 0.02f, 0}), 0.20f, 1.7f, at(log, {0, 0.56f, 0.20f}), true, true});

    const mat4 news = place({0.24f, top, -1.98f}, -0.16f);
    solid.add(box({0.30f, 0.016f, 0.20f}, 0.004f).paint(M_PAPER, vec3(0.62f, 0.60f, 0.52f)), news * place({0, 0.008f, 0}));
    for (int k = 0; k < 64; ++k) {
        const int gx = k % 8, gy = k / 8;
        const vec3 c(0.02f + gx * 0.0125f, 0.0166f, -0.055f + gy * 0.0125f);
        solid.add(box({0.0115f, 0.0006f, 0.0115f}).paint(M_PAPER, (gx * 3 + gy * 5) % 7 == 0 ? vec3(0.03f) : vec3(0.80f, 0.78f, 0.70f)), news * place(c));
    }
    for (int k = 0; k < 9; ++k) solid.add(box({0.105f, 0.0005f, 0.0030f}).paint(M_PAPER, vec3(0.20f)), news * place({-0.075f, 0.0164f, -0.054f + 0.0165f * k}));
    const mat4 flat = glm::rotate(mat4(1), -PI / 2, vec3(1, 0, 0));
    decals.push_back({"HARKEN VALLEY RECORD", news * place({-0.128f, 0.0172f, -0.073f}) * flat, 0.0125f, vec3(0.05f)});
    decals.push_back({"TUES. NOV 12", news * place({0.016f, 0.0172f, 0.062f}) * flat, 0.0085f, vec3(0.05f)});
    things.push_back({"newspaper", at(news, {0, 0.02f, 0}), 0.15f, 1.8f, at(news, {0.02f, 0.42f, 0.16f}), true, true});

    cradle = place({1.30f, top, -1.98f}, -0.22f);
    Mesh set;
    fieldTelephone(set, props[Receiver]);
    solid.add(set, cradle);
    phone = at(cradle, {0, 0.20f, 0.03f});
    things.push_back({"phone", phone, 0.24f, 1.9f, {}, false, true});
    // Its wire goes out under the sash and down, a long way.
    std::vector<vec3> wire{at(cradle, {-0.09f, 0.05f, -0.03f}), {1.10f, top + 0.004f, -2.02f}, {1.02f, top + 0.02f, -2.12f}, {0.98f, 1.03f, -2.17f}, {0.97f, 1.045f, -2.35f}, {0.97f, 0.98f, -2.56f}};
    for (int k = 1; k <= 16; ++k) wire.push_back({0.97f + 0.30f * k, 0.98f - 0.05f * k - 0.055f * k * k, -2.56f - 0.75f * k});
    rod(solid, wire, 0.0032f, M_LEATHER, vec3(0.3f), 0, 6);
    // Mug, ruler, a tin of pencils.
    solid.add(lathe({{0.036f, 0.085f}, {0.039f, 0.085f}, {0.040f, 0.0f}, {0.0f, 0.0f}, {0.0f, 0.02f}, {0.035f, 0.022f}, {0.036f, 0.085f}}, 22).paint(M_ENAMEL, vec3(0.62f, 0.60f, 0.54f)), place({0.93f, top, -1.86f}));
    solid.add(lathe({{0.034f, 0.095f}, {0.036f, 0.095f}, {0.036f, 0.0f}, {0.0f, 0.0f}}, 18).paint(M_IRON, vec3(1.2f)), place({0.52f, top, -2.06f}));
    for (int k = 0; k < 6; ++k) rod(solid, {{0.52f + rng.range(-0.02f, 0.02f), top + 0.01f, -2.06f + rng.range(-0.02f, 0.02f)}, {0.52f + rng.range(-0.05f, 0.05f), top + rng.range(0.14f, 0.18f), -2.06f + rng.range(-0.04f, 0.05f)}}, 0.0035f, M_ENAMEL, k % 2 ? vec3(0.55f, 0.36f, 0.03f) : vec3(0.35f, 0.03f, 0.02f), 0, 6);
    solid.add(chair(false), place({0.52f, 0, -0.98f}, 0.5f));
    pillars.push_back({0.52f, -0.98f, 0.24f});
}

void GatehousePlace::buildYard() {
    Rng rng(330);
    const vec3 gray(0.92f, 0.90f, 0.84f);
    // The step, and what was left on it.
    block(solid, {-1.78f, kYard - 0.2f, kZ + kWall}, {-0.42f, -0.02f, kZ + 0.86f}, M_CONCRETE, gray * 0.9f, 0.6f, 0.012f);
    const vec3 milk(-0.60f, -0.018f, 2.74f);
    solid.add(sheetOfPaper(0.11f, 0.15f, vec3(0.86f, 0.84f, 0.74f)), place(milk + vec3(0.035f, 0.001f, 0.055f), 0.4f));
    for (int k = 0; k < 4; ++k) solid.add(box({0.075f - 0.012f * (k % 2), 0.0004f, 0.003f}).paint(M_PAPER, vec3(0.08f)), place(milk + vec3(0.035f, 0.001f, 0.055f), 0.4f) * place({0, 0.001f, 0.012f + 0.014f * k}));
    solid.add(lathe({{0.0f, 0.232f}, {0.018f, 0.232f}, {0.021f, 0.226f}, {0.017f, 0.215f}, {0.019f, 0.180f}, {0.040f, 0.135f}, {0.042f, 0.120f}, {0.042f, 0.006f}, {0.036f, 0.0f}, {0.0f, 0.0f}}, 24).paint(M_ENAMEL, vec3(0.86f, 0.84f, 0.76f), 0.4f), place(milk));
    things.push_back({"milk", milk + vec3(0, 0.10f, 0.02f), 0.26f, 1.9f, milk + vec3(0.12f, 0.52f, 0.42f), true, false});

    // The wall over the valley, and the road along the top of the dam, going out into nothing.
    block(solid, {kX + kWall, kYard - 1.5f, kZ}, {64, 0.86f, kZ + kWall}, M_CONCRETE, gray, 0.55f);
    block(solid, {kX + kWall, 0.86f, kZ - 0.05f}, {64, 0.98f, kZ + kWall + 0.05f}, M_CONCRETE, gray * 0.85f, 0.6f, 0.012f);
    block(solid, {8.6f, kYard - 0.6f, kZ + kWall}, {64, kYard + 0.012f, 8.2f}, M_CONCRETE, vec3(0.42f, 0.42f, 0.43f), 0.7f);
    block(solid, {10.2f, kYard - 0.6f, 8.2f}, {64, 0.86f, 8.5f}, M_CONCRETE, gray, 0.55f);
    for (float x = 6.0f; x < 60; x += 3.6f) block(solid, {x - 0.16f, kYard - 0.4f, kZ + kWall}, {x + 0.16f, 0.90f, kZ + kWall + 0.10f}, M_CONCRETE, gray * 0.95f, 0.55f, 0.01f);
    block(solid, {-60, -30, kZ - 0.6f}, {64, kYard - 0.3f, kZ + 0.2f}, M_CONCRETE, gray, 0.6f);
    // Behind the iron door: a landing, two hundred steps, a rail.
    block(solid, {kStair0 - 0.25f, -0.6f, -3.72f}, {kStair1 + 0.25f, -0.02f, -kZ - kWall + 0.02f}, M_CONCRETE, gray * 0.8f, 0.7f, 0.01f);
    for (int k = 0; k < 44; ++k) block(solid, {kStair0 - 0.15f, -0.60f - 0.171f * k, -3.72f - 0.28f * (k + 1)}, {kStair1 + 0.15f, -0.19f - 0.171f * k, -3.70f - 0.28f * k}, M_CONCRETE, gray * rng.range(0.70f, 0.85f), 0.8f, 0.012f);
    for (float x : {kStair0 - 0.12f, kStair1 + 0.12f}) {
        for (float y : {0.50f, 0.95f}) rod(solid, {{x, y, -2.55f}, {x, y, -3.75f}, {x, y - 7.3f, -15.75f}}, 0.019f, M_IRON, vec3(0.8f), 0.6f);
        for (int k = 0; k < 9; ++k) rod(solid, {{x, -0.1f - 0.86f * k, -3.75f - 1.41f * k}, {x, 0.95f - 0.86f * k, -3.75f - 1.41f * k}}, 0.017f, M_IRON, vec3(0.8f), 0.6f);
    }

    // The state's opinion.
    const mat4 board = place({-3.75f, 0, 5.05f}, 0.95f);
    for (float x : {-0.5f, 0.5f}) rod(solid, {at(board, {x, -0.6f, -0.05f}), at(board, {x, 1.72f, -0.05f})}, 0.045f, M_WOOD, vec3(1.0f), 0.5f, 7);
    solid.add(box({1.32f, 0.82f, 0.03f}, 0.006f).paint(M_ENAMEL, vec3(0.50f, 0.48f, 0.41f), 0.4f), board * place({0, 1.28f, 0}));
    const auto print = [&](const std::string& s, float x, float y, float h) { decals.push_back({s, board * glm::translate(mat4(1), {x, y, 0.019f}), h, vec3(0.02f)}); };
    print("HARKEN DAM", -0.545f, 1.48f, 0.125f);
    print("METROPOLITAN DISTRICT", -0.57f, 1.33f, 0.062f);
    print("WATER SUPPLY", -0.325f, 1.235f, 0.062f);
    print("NO TRESPASSING", -0.565f, 1.02f, 0.094f);
    pillars.push_back({-3.75f, 5.05f, 0.30f});
    pillars.push_back({-4.05f, 5.45f, 0.20f});
    pillars.push_back({-3.45f, 4.65f, 0.20f});

    // Poles along the road, and one wire to the house.
    std::vector<vec3> tops;
    for (vec2 p : {vec2(7.4f, 9.9f), vec2(24, 9.0f), vec2(41, 9.0f), vec2(58, 9.0f)}) {
        const vec3 top(p.x + 0.05f, 6.6f, p.y);
        rod(solid, {{p.x, -0.6f, p.y}, {p.x + 0.02f, 3, p.y}, top}, 0.12f, M_WOOD, vec3(0.75f), 0.5f, 10);
        block(solid, top + vec3(-0.05f, -0.62f, -0.8f), top + vec3(0.05f, -0.50f, 0.8f), M_WOOD, vec3(0.7f), 0.5f);
        for (float z : {-0.7f, -0.35f, 0.35f, 0.7f}) solid.add(lathe({{0.0f, 0.10f}, {0.028f, 0.09f}, {0.035f, 0.05f}, {0.020f, 0.0f}}, 10).paint(M_GLASS, vec3(1.2f, 1.5f, 1.4f)), place(top + vec3(0, -0.50f, z)));
        tops.push_back(top + vec3(0, -0.40f, 0));
    }
    auto hang = [&](vec3 a, vec3 b, float sag) {
        std::vector<vec3> way;
        for (int s = 0; s <= 14; ++s) way.push_back(glm::mix(a, b, s / 14.0f) - vec3(0, sag * 4 * (s / 14.0f) * (1 - s / 14.0f), 0));
        rod(solid, way, 0.009f, M_LEATHER, vec3(0.2f), 0, 4);
    };
    for (size_t k = 0; k + 1 < tops.size(); ++k)
        for (float z : {-0.7f, -0.35f, 0.35f, 0.7f}) hang(tops[k] + vec3(0, 0, z), tops[k + 1] + vec3(0, 0, z), 0.7f);
    hang(tops[0] + vec3(0, 0, -0.7f), {2.6f, 3.1f, 2.2f}, 0.35f);
    pillars.push_back({7.4f, 9.9f, 0.14f});
    // Oil drums, a coil of cable, stones along the foot of the hill.
    for (vec2 p : {vec2(-4.9f, 3.25f), vec2(-4.25f, 3.05f)}) {
        solid.add(lathe({{0.0f, 0.86f}, {0.27f, 0.86f}, {0.285f, 0.875f}, {0.285f, 0.58f}, {0.295f, 0.57f}, {0.285f, 0.56f}, {0.285f, 0.30f}, {0.295f, 0.29f}, {0.285f, 0.28f}, {0.285f, 0.0f}, {0.0f, 0.0f}}, 26).paint(M_PAINT, vec3(0.10f, 0.045f, 0.030f), 0.6f), place({p.x, kYard, p.y}));
        pillars.push_back({p.x, p.y, 0.29f});
    }
    for (int k = 0; k < 90; ++k) {
        const vec2 p(rng.range(-9, 12), rng.range(2.8f, 13.5f));
        const float h = hill(p);
        if (h < -0.7f || h > 1.0f) continue;
        const float s = 0.05f + 0.35f * std::pow(rng.f(), 3.0f), g = rng.range(0.55f, 0.9f);
        solid.add(stoneBlock(vec3(s, s * 0.7f, s * 0.9f), 0.45f, s * 0.10f, 700 + k, 4).paint(M_STONE, vec3(g), 0.6f), place({p.x, kYard + 0.6f * std::max(0.0f, h + 0.4f), p.y}, rng.range(0, 6)));
    }

    // Where a walker cannot go.
    const float w = kWall;
    for (vec4 b : {vec4(-12, kZ, kDoor0 + 0.05f, kZ + w), vec4(kDoor1 - 0.05f, kZ, 64, kZ + w), vec4(-kX - w, -kZ - w, -kX, kZ + w), vec4(kX, -kZ - w, kX + w, kZ + w),
                   vec4(-kX - w, -9, kStair0 + 0.05f, -kZ), vec4(kStair1 - 0.05f, -9, kX + w, -kZ)}) blocks.push_back(b);
}

void GatehousePlace::buildCar() {
    const vec3 where(4.55f, kYard - 0.015f, 6.35f);
    car = place(where, std::atan2(-0.80f, -0.60f));
    CarParts parts = sedan();
    solid.add(parts.body, car);
    props.resize(6);
    props[Lenses] = parts.lenses;
    seat = at(car, {0.36f, 1.315f, 0.0f});
    headlights = at(car, {0, 0.86f, 2.62f});
    beside = at(car, {1.45f, 0, 0.10f});
    beside.y = 0;
    decals.push_back({"MASS 57", car * place({-0.095f, 0.565f, -2.605f}, PI) * place({-0.19f, 0.02f, 0.0f}), 0.030f, vec3(0.5f)});
    things.push_back({"sandal", at(car, {-0.30f, 0.47f, 0.34f}), 0.60f, 2.1f, at(car, {-0.50f, 1.17f, 0.20f}), true, false});
    for (float z : {-1.7f, -0.6f, 0.6f, 1.75f}) {
        const vec3 p = at(car, {0, 0, z});
        pillars.push_back({p.x, p.z, 0.94f});
    }
}

vec2 GatehousePlace::walk(vec2 from, vec2 to, float r) const {
    vec2 p = to;
    // Ease a walker who is nearly lined up into a doorway instead of stopping them on the jamb.
    const auto ease = [&](float a, float b, float z) {
        const float mid = (a + b) / 2, near = (b - a) / 2 - 0.05f - r - 0.04f, off = p.x - mid, d = std::abs(from.y - to.y);
        if (std::abs(p.y - z) < r + 0.45f && std::abs(off) > near && std::abs(off) < (b - a) / 2 + 0.25f) p.x -= std::copysign(std::min(std::abs(off) - near, d * 1.3f), off);
    };
    if (frontOpen) ease(kDoor0, kDoor1, kZ + 0.15f);
    if (stairOpen) ease(kStair0, kStair1, -kZ - 0.15f);
    const auto shut = [&](float a, float b, float z) {
        if (p.x > a - r && p.x < b + r && std::abs(p.y - z) < r + 0.05f) p.y = from.y > z ? z + r + 0.05f : z - r - 0.05f;
    };
    // An open door is still a door.
    const auto leaf = [&](vec2 a, vec2 b) {
        const vec2 d = b - a, near = a + d * glm::clamp(glm::dot(p - a, d) / glm::dot(d, d), 0.0f, 1.0f), out = p - near;
        const float far = glm::length(out);
        if (far < r + 0.03f && far > 1e-4f) p = near + out / far * (r + 0.03f);
    };
    for (int pass = 0; pass < 4; ++pass) {
        p = around(p, r);
        if (frontOpen) leaf({kDoor0 + 0.05f, kZ + 0.05f}, {kDoor0 - 0.10f, kZ - 0.66f});
        if (stairOpen) leaf({kStair0 + 0.05f, -kZ - 0.25f}, {kStair0 - 0.10f, -kZ - 0.96f});
        if (!frontOpen) shut(kDoor0, kDoor1, kZ + 0.15f);
        if (!stairOpen) shut(kStair0, kStair1, -kZ - 0.15f);
    }
    p.y = std::max(p.y, -8.6f);
    if (p.y > kZ + kWall) {
        p.x = glm::clamp(p.x, -5.9f, 9.2f);
        p.y = std::min(p.y, 10.9f);
    }
    return p;
}

Hit GatehousePlace::cast(vec3 o, vec3 d) const {
    Hit h{30.0f, o + d * 30.0f, -d, vec3(0.08f)};
    auto take = [&](float t, vec3 n, vec3 albedo) {
        if (t > 0.05f && t < h.distance) h = {t, o + d * t, n, albedo};
    };
    const bool in = inside(o);
    if (d.y < -1e-3f) take(((in ? 0.0f : kYard) - o.y) / d.y, {0, 1, 0}, in ? vec3(0.10f, 0.09f, 0.08f) : vec3(0.09f, 0.085f, 0.08f));
    if (in) {
        if (d.y > 1e-3f) take((kHigh - o.y) / d.y, {0, -1, 0}, vec3(0.25f, 0.23f, 0.17f));
        for (int axis = 0; axis < 3; axis += 2) {
            if (std::abs(d[axis]) < 1e-4f) continue;
            const float s = d[axis] > 0 ? 1.0f : -1.0f, t = (s * (axis ? kZ : kX) - o[axis]) / d[axis];
            const vec3 p = o + d * t;
            if (axis == 2 && s > 0 && frontOpen && p.x > kDoor0 && p.x < kDoor1 && p.y < kDoorTop) continue;
            if (axis == 2 && s < 0 && stairOpen && p.x > kStair0 && p.x < kStair1 && p.y < kDoorTop) continue;
            vec3 n(0);
            n[axis] = -s;
            take(t, n, p.y < 1.12f ? vec3(0.07f, 0.10f, 0.07f) : vec3(0.30f, 0.28f, 0.21f));
        }
    } else if (d.z < -1e-3f && o.z > kZ) {
        const float t = (kZ + kWall - o.z) / d.z;
        const vec3 p = o + d * t;
        if (p.y < (std::abs(p.x) < kX + kWall ? 2.8f : 0.98f) && !(frontOpen && p.x > kDoor0 && p.x < kDoor1 && p.y < kDoorTop)) take(t, {0, 0, 1}, vec3(0.24f, 0.23f, 0.21f));
    }
    if (!in) {  // the car
        const float r = 1.0f, a = d.x * d.x + d.z * d.z;
        const vec2 q(o.x - car[3].x, o.z - car[3].z);
        const float b = q.x * d.x + q.y * d.z, c = glm::dot(q, q) - r * r, k = b * b - a * c;
        if (a > 1e-6f && k > 0) {
            const float t = (-b - std::sqrt(k)) / a;
            const vec3 p = o + d * t;
            if (p.y < 1.4f) take(t, glm::normalize(vec3(p.x - car[3].x, 0, p.z - car[3].z)), vec3(0.03f));
        }
    }
    return h;
}
