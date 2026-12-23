#include "furniture.h"

#include <algorithm>
#include <cmath>

#include <glm/gtc/matrix_transform.hpp>

using glm::mat4;
using glm::vec2;
using glm::vec3;
using glm::vec4;

namespace {
constexpr float PI = 3.14159265f;
const vec3 kBlack(0.012f), kChrome(0.33f, 0.34f, 0.36f);

vec3 at(const mat4& m, vec3 p) { return vec3(m * glm::vec4(p, 1)); }
}  // namespace

void block(Mesh& m, vec3 lo, vec3 hi, Material mat, vec3 tint, float wet, float bevel) {
    const vec3 d = hi - lo;
    m.add(box(d, bevel).paint(mat, tint, wet).grain(d.y > 1.5f * std::max(d.x, d.z) ? Mesh::Up : d.z > 1.5f * std::max(d.x, d.y) ? Mesh::Deep : Mesh::Across), place((lo + hi) * 0.5f));
}
void rod(Mesh& m, std::vector<vec3> way, float r, Material mat, vec3 tint, float wet, int sides) {
    m.add(tube(way, {r}, sides).paint(mat, tint, wet));
}
Mesh ball(float r, int sides) {
    std::vector<vec2> p;
    for (int k = 0; k <= 8; ++k) p.push_back({r * std::sin(k * PI / 8), r * std::cos(k * PI / 8)});
    return lathe(p, sides);
}
Mesh sheetOfPaper(float w, float d, vec3 tint) { return box({w, 0.0012f, d}).paint(M_PAPER, tint); }

Mesh chair(bool swivel) {
    Mesh m;
    const vec3 wood(0.8f);
    if (swivel) {
        for (int k = 0; k < 4; ++k) {
            const float a = 0.4f + k * PI / 2;
            const vec3 foot(0.30f * std::cos(a), 0.05f, 0.30f * std::sin(a));
            rod(m, {{0, 0.16f, 0}, foot + vec3(0, 0.03f, 0)}, 0.022f, M_VARNISH, wood);
            m.add(ball(0.028f, 10).paint(M_IRON, vec3(0.8f)), place(foot - vec3(0, 0.02f, 0)));
        }
        rod(m, {{0, 0.12f, 0}, {0, 0.44f, 0}}, 0.026f, M_IRON, vec3(0.8f));
        m.add(box({0.50f, 0.09f, 0.48f}, 0.035f).paint(M_LEATHER, vec3(0.55f), 0.3f), place({0, 0.48f, 0}));
        m.add(box({0.48f, 0.42f, 0.07f}, 0.03f).paint(M_LEATHER, vec3(0.55f), 0.3f), place({0, 0.86f, 0.25f}, 0, vec3(1), 0.16f));
        for (float s : {-1.0f, 1.0f}) {
            rod(m, {{s * 0.24f, 0.50f, 0.16f}, {s * 0.27f, 0.70f, 0.14f}, {s * 0.27f, 0.70f, -0.16f}, {s * 0.24f, 0.51f, -0.18f}}, 0.018f, M_VARNISH, wood);
            rod(m, {{s * 0.17f, 0.46f, 0.22f}, {s * 0.17f, 0.72f, 0.24f}}, 0.015f, M_IRON, vec3(0.8f));
        }
        return m;
    }
    for (float x : {-0.19f, 0.19f})
        for (float z : {-0.18f, 0.18f}) rod(m, {{x * 1.12f, 0, z * 1.15f}, {x, 0.44f, z}}, 0.019f, M_VARNISH, wood);
    m.add(box({0.44f, 0.035f, 0.42f}, 0.015f).paint(M_VARNISH, wood), place({0, 0.455f, 0}));
    for (float x : {-0.19f, 0.19f}) rod(m, {{x, 0.45f, 0.19f}, {x * 1.02f, 0.93f, 0.27f}}, 0.019f, M_VARNISH, wood);
    for (float y : {0.62f, 0.76f, 0.90f}) m.add(box({0.38f, 0.06f, 0.016f}, 0.006f).paint(M_VARNISH, wood), place({0, y, 0.19f + (y - 0.45f) * 0.166f}, 0, vec3(1), 0.16f));
    return m;
}

void telephone(Mesh& set, Mesh& receiver) {
    Mesh m;
    const auto body = [](vec3 p) {
        const float up = glm::clamp(p.y / 0.095f, 0.0f, 1.0f);
        const vec3 half(glm::mix(0.092f, 0.066f, up), 0.050f, glm::mix(0.108f, 0.046f, up));
        const float shell = sdRoundBox(p - vec3(0, 0.050f, -0.022f * up), half - 0.018f, 0.018f);
        const float cradle = smin(sdCapsule(p, {-0.066f, 0.108f, -0.060f}, {-0.066f, 0.108f, 0.002f}, 0.012f, 0.012f), sdCapsule(p, {0.066f, 0.108f, -0.060f}, {0.066f, 0.108f, 0.002f}, 0.012f, 0.012f), 0.004f);
        return smin(shell, cradle, 0.012f);
    };
    m.add(surface(body, {-0.115f, -0.01f, -0.13f}, {0.115f, 0.13f, 0.13f}, 0.0052f).paint(M_ENAMEL, kBlack));
    const auto hand = [](vec3 p) {
        const float bar = sdCapsule(p, {-0.070f, 0.024f, 0}, {0.070f, 0.024f, 0}, 0.0135f, 0.0135f);
        const float ear = std::min(sdCapsule(p, {-0.088f, 0.012f, 0}, {-0.092f, -0.006f, 0}, 0.024f, 0.028f), sdCapsule(p, {0.088f, 0.012f, 0}, {0.092f, -0.006f, 0}, 0.024f, 0.028f));
        return smin(bar, ear, 0.022f);
    };
    receiver.add(surface(hand, {-0.13f, -0.045f, -0.04f}, {0.13f, 0.05f, 0.04f}, 0.0048f).paint(M_ENAMEL, kBlack), place({0, 0.130f, -0.030f}));
    // The dial lies on the slope in front.
    const mat4 dial = place({0, 0.064f, 0.072f}, 0, vec3(1), 0.98f);
    m.add(lathe({{0.0f, 0.004f}, {0.043f, 0.004f}, {0.046f, 0.0f}}, 28).paint(M_ENAMEL, vec3(0.03f)), dial);
    m.add(lathe({{0.0f, 0.0085f}, {0.016f, 0.0085f}, {0.017f, 0.004f}}, 18).paint(M_PAPER, vec3(0.75f)), dial);
    for (int k = 0; k < 10; ++k) {
        const float a = 0.6f + k * 0.50f;
        m.add(lathe({{0.0f, 0.0055f}, {0.0056f, 0.0055f}, {0.0062f, 0.0042f}}, 10).paint(M_PAPER, vec3(0.62f)), dial * place({0.0315f * std::cos(a), 0, 0.0315f * std::sin(a)}));
    }
    set = m;
}

void fieldTelephone(Mesh& t, Mesh& receiver) {
    t.add(box({0.21f, 0.22f, 0.10f}, 0.014f).paint(M_CANVAS, vec3(0.130f, 0.155f, 0.085f), 0.15f), place({0, 0.11f, 0.02f}));
    t.add(box({0.215f, 0.075f, 0.108f}, 0.012f).paint(M_CANVAS, vec3(0.105f, 0.128f, 0.070f), 0.15f), place({0, 0.2f, 0.022f}));
    t.add(box({0.024f, 0.045f, 0.006f}, 0.002f).paint(M_LEAD, vec3(1.6f, 1.4f, 0.9f)), place({0, 0.158f, 0.078f}));
    t.add(tube({{0.105f, 0.09f, 0.02f}, {0.125f, 0.09f, 0.02f}, {0.128f, 0.13f, 0.02f}, {0.150f, 0.13f, 0.02f}}, {0.005f, 0.005f, 0.005f, 0.008f}, 8).paint(M_LEAD, vec3(1.3f)));
    t.add(tube({{-0.1f, 0.2f, 0.0f}, {-0.07f, 0.36f, -0.05f}, {0.0f, 0.42f, -0.075f}, {0.07f, 0.36f, -0.05f}, {0.1f, 0.2f, 0.0f}}, {0.006f}, 6).paint(M_LEATHER, vec3(0.6f)));
    // The handset lies across the top.
    receiver.add(tube({{-0.085f, 0.268f, 0.02f}, {-0.04f, 0.285f, 0.02f}, {0.04f, 0.285f, 0.02f}, {0.085f, 0.268f, 0.02f}}, {0.012f, 0.0135f, 0.0135f, 0.012f}, 10).paint(M_PAINT, vec3(0.03f)));
    for (float s : {-1.0f, 1.0f})
        receiver.add(lathe({{0.0f, 0.0f}, {0.026f, 0.002f}, {0.029f, 0.012f}, {0.02f, 0.03f}, {0.012f, 0.036f}}, 16).paint(M_PAINT, vec3(0.03f)), place({s * 0.088f, 0.24f, 0.02f}, 0, vec3(1), 0, -s * 0.2f));
}

Mesh coat() {
    return sheet(60, 24, [](float u, float v) {
        const float a = u * 2 * PI, fold = 0.022f * std::sin(a * 7) * v + 0.012f * std::sin(a * 13 + 2) * v;
        const float r = glm::mix(0.030f, 0.17f, std::min(1.0f, v * 5)) + 0.05f * v + fold;
        return vec3(r * std::cos(a) * 1.05f, -1.12f * v + 0.03f * std::sin(a * 2), r * std::sin(a) * 0.62f);
    }).smooth().paint(M_CANVAS, vec3(0.75f, 0.66f, 0.50f));
}

Mesh conifer(float tall, float wide, Rng& rng) {
    Mesh tree;
    for (int s = 0; s < 5; ++s) {
        const float a = s / 5.0f, base = tall * (0.10f + 0.80f * a), r = wide * (1.05f - a);
        tree.add(lathe({{0.0f, tall * 0.30f * (1.1f - 0.6f * a)}, {r * 0.45f, tall * 0.07f}, {r, -tall * 0.03f}, {0.0f, tall * 0.02f}}, 7), place({0, base, 0}, rng.range(0, 6)));
    }
    return tree.paint(M_WEED, vec3(0.30f, 0.42f, 0.30f), 0.2f);
}

// A black Ford of 1949, nose at +z, wheels on y = 0. Tudor, one owner, not washed.
Sedan sedan() {
    Sedan c;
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
