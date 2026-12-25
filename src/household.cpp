#include "household.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include <glm/gtc/matrix_transform.hpp>

#include "furniture.h"
#include "util.h"

using glm::mat4;
using glm::vec2;
using glm::vec3;
using glm::vec4;

namespace {
constexpr float PI = 3.14159265f;
const vec3 kOak(0.58f, 0.52f, 0.46f), kBrass(0.95f, 0.70f, 0.32f), kBlack(0.02f);

float turn(int k, int n) { return 2 * PI * static_cast<float>(k) / static_cast<float>(n); }

// Handled for years: lighter where it sticks out, darker and dirtier low down.
Mesh& worn(Mesh& m, float much, float size, uint32_t seed) {
    const float s = static_cast<float>(seed) * 5.3f;
    for (Vertex& v : m.v) v.tint *= vec4(vec3(1 + much * noise3(v.p * size + s) + 0.5f * much * noise3(v.p * size * 3.1f + s)), 1);
    return m;
}
}  // namespace

Mesh books(float run, float tall, uint32_t seed, int kind) {
    Rng rng(seed * 97 + 13);
    Mesh m;
    const vec3 cloth[] = {{0.16f, 0.045f, 0.035f}, {0.05f, 0.075f, 0.06f}, {0.045f, 0.055f, 0.10f}, {0.20f, 0.14f, 0.075f}, {0.09f, 0.065f, 0.05f}, {0.26f, 0.21f, 0.14f}, {0.06f, 0.055f, 0.055f}};
    float x = 0;
    bool leaning = false;
    while (x < run - 0.03f) {
        const float thick = kind ? rng.range(0.038f, 0.066f) : rng.range(0.018f, 0.046f), h = tall * (kind ? rng.range(0.90f, 1.0f) : rng.range(0.72f, 1.0f)), deep = h * rng.range(0.66f, 0.76f);
        if (x + thick > run) break;
        if (!leaning && rng.f() < 0.07f) {  // somebody took one and never brought it back
            x += rng.range(0.03f, 0.07f);
            leaning = true;
            if (x + thick > run) break;
        }
        const float lean = leaning ? 0.17f : rng.range(-0.012f, 0.012f), in = rng.range(0, 0.014f);
        leaning = false;
        const vec3 c = cloth[static_cast<size_t>(rng.f() * 6.99f)] * rng.range(0.7f, 1.3f);
        const mat4 at = place({x + thick / 2, h / 2, -deep / 2 - in}, 0, vec3(1), 0, lean);
        Mesh cover = box({thick, h, deep}, 0.003f).paint(M_CLOTH, c, -0.4f);
        for (Vertex& v : cover.v) {  // faded on the back, rubbed through at the ends
            const float end = ss(0.42f, 0.5f, std::abs(v.p.y) / h), back = ss(0.40f, 0.5f, v.p.z / deep);
            v.tint = vec4(glm::mix(vec3(v.tint), vec3(0.30f, 0.24f, 0.17f), 0.30f * back + 0.35f * end * back), v.tint.a);
        }
        m.add(cover, at);
        m.add(box({thick - 0.006f, h - 0.006f, deep - 0.010f}).paint(M_PAPER, vec3(0.62f, 0.54f, 0.38f)), at * place({0, 0.0045f, -0.004f}));
        const vec3 gilt = rng.f() < 0.6f ? vec3(0.52f, 0.38f, 0.16f) : vec3(0.60f, 0.55f, 0.42f);
        if (kind || rng.f() < 0.4f) m.add(box({thick * 0.84f, h * 0.17f, 0.0016f}).paint(M_PAPER, gilt * (kind ? 1.1f : 0.6f)), at * place({0, h * 0.24f, deep / 2 + 0.0005f}));
        for (float y : {0.36f, 0.10f, -0.36f}) m.add(box({thick * 0.98f, 0.0022f, 0.0016f}).paint(M_PAPER, gilt * 0.7f), at * place({0, h * y, deep / 2 + 0.0003f}));
        x += thick + (lean > 0.1f ? h * 0.16f : 0.0012f);
    }
    return m;
}

Mesh bookcase(float wide, float tall, int shelves, uint32_t seed) {
    Rng rng(seed * 7 + 1);
    Mesh m;
    const float deep = 0.27f, t = 0.022f, w = wide / 2;
    block(m, {-w, 0, 0}, {-w + t, tall, deep}, M_VARNISH, kOak * 0.80f, 0, 0.003f);
    block(m, {w - t, 0, 0}, {w, tall, deep}, M_VARNISH, kOak * 0.80f, 0, 0.003f);
    block(m, {-w - 0.012f, tall, -0.0f}, {w + 0.012f, tall + 0.026f, deep + 0.016f}, M_VARNISH, kOak, 0, 0.005f);
    block(m, {-w, 0.06f, 0}, {w, tall, 0.008f}, M_VARNISH, kOak * 0.45f);
    block(m, {-w, 0, deep - 0.03f}, {w, 0.07f, deep - 0.012f}, M_VARNISH, kOak * 0.70f);
    const float gap = (tall - 0.07f) / static_cast<float>(shelves);
    for (int k = 0; k < shelves; ++k) {
        const float y = 0.07f + gap * static_cast<float>(k);
        const float sag = 0.008f;  // directories are heavy
        m.add(sheet(16, 1, [=](float u, float v) { const float x = (u - 0.5f) * 2 * (w - t); return vec3(x, y + 0.02f - sag * (1 - 4 * (u - 0.5f) * (u - 0.5f)), (1 - v) * (deep - 0.008f)); }).smooth().paint(M_VARNISH, kOak * 0.8f));
        block(m, {-w + t, y - 0.004f - sag * 0.5f, deep - 0.022f}, {w - t, y + 0.018f - sag * 0.5f, deep - 0.006f}, M_VARNISH, kOak * 0.9f, 0, 0.002f);
        const float run = (wide - 2 * t) * rng.range(0.62f, 0.97f);
        m.add(books(run, std::min(gap - 0.045f, k == 0 ? 0.30f : 0.25f), seed + 11 * static_cast<uint32_t>(k + 1), k == 0 ? 1 : 0), place({-w + t + 0.004f, y + 0.014f, deep - 0.035f}));
    }
    return m;
}

Mesh fan() {
    Mesh m;
    const vec3 green(0.045f, 0.060f, 0.052f);
    m.add(lathe({{0.0f, 0.050f}, {0.030f, 0.048f}, {0.050f, 0.034f}, {0.092f, 0.016f}, {0.095f, 0.0f}, {0.0f, 0.0f}}, 36).paint(M_ENAMEL, green));
    rod(m, {{0, 0.04f, 0}, {0, 0.13f, -0.012f}, {0, 0.185f, -0.03f}}, 0.012f, M_ENAMEL, green, 0, 14);
    const mat4 head = place({0, 0.215f, 0.0f}, 0.22f, vec3(1), -0.10f);
    m.add(lathe({{0.0f, 0.075f}, {0.028f, 0.070f}, {0.046f, 0.045f}, {0.048f, -0.03f}, {0.034f, -0.060f}, {0.0f, -0.066f}}, 26).paint(M_ENAMEL, green), head * place({0, 0, -0.045f}, 0, vec3(1), PI / 2));
    const float r = 0.140f, z = 0.055f;
    for (int k = 0; k < 4; ++k) {  // blades, bent out of the flat
        Mesh b = sheet(9, 9, [=](float u, float v) {
            const float d = 0.022f + 0.100f * u, wide = 0.95f * (0.35f + 0.75f * std::sin(std::min(u * 1.25f, 1.0f) * PI * 0.62f)), a = (v - 0.5f) * wide;
            return vec3(d * std::cos(a), d * std::sin(a), z - 0.004f + 0.036f * (v - 0.5f));
        }).smooth().paint(M_STEEL, vec3(0.62f, 0.52f, 0.34f));
        m.add(b, head * glm::rotate(mat4(1), turn(k, 4) + 0.4f, vec3(0, 0, 1)));
        for (Vertex& v : b.v) v.n = -v.n;
    }
    m.add(lathe({{0.0f, 0.022f}, {0.016f, 0.018f}, {0.024f, 0.0f}, {0.0f, -0.01f}}, 18).paint(M_STEEL, vec3(0.62f, 0.52f, 0.34f)), head * place({0, 0, z}, 0, vec3(1), PI / 2));
    const auto ring = [&](float radius, float at, float thick) {
        std::vector<vec3> way;
        for (int k = 0; k <= 40; ++k) way.push_back({radius * std::cos(turn(k, 40)), radius * std::sin(turn(k, 40)), at});
        Mesh t = tube(way, {thick}, 6).paint(M_STEEL, vec3(0.40f, 0.37f, 0.30f));
        m.add(t, head);
    };
    ring(r, z + 0.030f, 0.0028f), ring(r, z - 0.030f, 0.0028f), ring(r + 0.003f, z, 0.0022f), ring(0.034f, z + 0.043f, 0.0024f);
    for (int k = 0; k < 14; ++k) {
        const float a = turn(k, 14), c = std::cos(a), s = std::sin(a), a2 = a + 0.35f;
        m.add(tube({{0.034f * std::cos(a2), 0.034f * std::sin(a2), z + 0.043f}, {0.09f * std::cos(a + 0.18f), 0.09f * std::sin(a + 0.18f), z + 0.044f}, {r * c, r * s, z + 0.030f}, {(r + 0.003f) * c, (r + 0.003f) * s, z}, {r * c, r * s, z - 0.030f}, {0.05f * c, 0.05f * s, z - 0.040f}}, {0.0013f}, 5)
                  .paint(M_STEEL, vec3(0.40f, 0.37f, 0.30f)), head);
    }
    rod(m, {{0.0f, 0.01f, -0.09f}, {0.02f, 0.004f, -0.13f}, {0.10f, 0.004f, -0.15f}}, 0.0032f, M_LEATHER, vec3(0.3f), 0, 6);
    return m;
}

Mesh hotplate() {
    Mesh m;
    m.add(box({0.23f, 0.050f, 0.23f}, 0.010f).paint(M_ENAMEL, vec3(0.42f, 0.41f, 0.36f)), place({0, 0.040f, 0}));
    for (float x : {-0.09f, 0.09f})
        for (float z : {-0.09f, 0.09f}) m.add(lathe({{0.0f, 0.018f}, {0.010f, 0.018f}, {0.012f, 0.0f}, {0.0f, 0.0f}}, 10).paint(M_LEATHER, vec3(0.2f)), place({x, 0, z}));
    m.add(lathe({{0.0f, 0.004f}, {0.080f, 0.004f}, {0.086f, 0.010f}, {0.092f, 0.0f}}, 34).paint(M_IRON, vec3(0.7f, 0.6f, 0.5f)), place({0, 0.064f, 0}));
    std::vector<vec3> way;
    for (int k = 0; k <= 150; ++k) {
        const float a = turn(k, 34), r = 0.018f + 0.056f * static_cast<float>(k) / 150;
        way.push_back({r * std::cos(a), 0.071f, r * std::sin(a)});
    }
    rod(m, way, 0.0036f, M_IRON, vec3(0.9f, 0.55f, 0.35f), 0, 5);
    m.add(lathe({{0.0f, 0.016f}, {0.012f, 0.014f}, {0.015f, 0.0f}}, 14).paint(M_LEATHER, vec3(0.15f)), place({0.06f, 0.040f, 0.115f}, 0, vec3(1), PI / 2));
    return worn(m, 0.25f, 18, 3);
}

Mesh percolator(vec3 metal) {
    Mesh m = lathe({{0.0f, 0.225f}, {0.012f, 0.223f}, {0.016f, 0.212f}, {0.010f, 0.202f}, {0.040f, 0.194f}, {0.052f, 0.184f}, {0.050f, 0.180f}, {0.058f, 0.110f}, {0.068f, 0.030f}, {0.066f, 0.006f}, {0.060f, 0.0f}, {0.0f, 0.0f}}, 34).paint(M_STEEL, metal);
    rod(m, {{-0.054f, 0.110f, 0}, {-0.085f, 0.140f, 0}, {-0.102f, 0.182f, 0}}, 0.0095f, M_STEEL, metal, 0, 12);
    rod(m, {{0.050f, 0.168f, 0}, {0.088f, 0.172f, 0}, {0.104f, 0.150f, 0}, {0.098f, 0.075f, 0}, {0.064f, 0.052f, 0}}, 0.0075f, M_LEATHER, vec3(0.18f), 0, 10);
    for (Vertex& v : m.v) v.tint *= vec4(vec3(1 - 0.55f * ss(0.05f, 0.0f, v.p.y + 0.02f * noise3(v.p * 40.0f))), 1);  // black from the ring
    return m;
}

Mesh suitcase(vec3 size, vec3 hide, uint32_t seed) {
    Mesh m = box(size, 0.022f).paint(M_LEATHER, hide);
    for (Vertex& v : m.v) {
        const vec3 q = glm::abs(v.p) / (size * 0.5f);
        const float corner = ss(1.65f, 1.95f, q.x + q.z) + ss(0.93f, 1.0f, std::max(q.x, q.z)) * 0.4f;
        v.tint *= vec4(glm::mix(vec3(1 + 0.3f * noise3(v.p * 9.0f + static_cast<float>(seed))), vec3(1.9f, 1.6f, 1.3f), 0.5f * corner), 1);
    }
    Mesh all;
    all.add(m, place({0, size.y / 2, 0}));
    block(all, {-size.x / 2 - 0.002f, size.y * 0.52f, -size.z / 2 - 0.002f}, {size.x / 2 + 0.002f, size.y * 0.52f + 0.006f, size.z / 2 + 0.002f}, M_VOID);
    for (float x : {-0.30f, 0.30f}) {
        block(all, {x * size.x - 0.014f, -0.0f, -size.z / 2 - 0.003f}, {x * size.x + 0.014f, size.y + 0.003f, size.z / 2 + 0.003f}, M_LEATHER, hide * 0.55f, 0, 0.003f);
        block(all, {x * size.x - 0.018f, size.y * 0.40f, size.z / 2}, {x * size.x + 0.018f, size.y * 0.64f, size.z / 2 + 0.009f}, M_STEEL, kBrass * 0.7f, 0, 0.003f);
    }
    rod(all, {{-0.055f, size.y * 0.45f, size.z / 2}, {-0.05f, size.y * 0.42f, size.z / 2 + 0.028f}, {0.05f, size.y * 0.42f, size.z / 2 + 0.028f}, {0.055f, size.y * 0.45f, size.z / 2}}, 0.008f, M_LEATHER, hide * 0.6f, 0, 8);
    return all;
}

Mesh boots(vec3 tint, uint32_t seed) {
    const Mesh one = sculpt([](vec3 p) {  // toe toward +z
        const float leg = sdCapsule(p, {0, 0.10f, -0.03f}, {0, 0.40f, -0.035f}, 0.050f, 0.066f), foot = sdEllipsoid(p - vec3(0, 0.052f, 0.055f), {0.049f, 0.050f, 0.115f}), heel = sdEllipsoid(p - vec3(0, 0.055f, -0.030f), {0.043f, 0.060f, 0.052f});
        float d = smin(smin(leg, foot, 0.045f), heel, 0.03f) + 0.0035f * std::sin(p.y * 75.0f + 3 * p.z) * ss(0.09f, 0.14f, p.y) * ss(0.25f, 0.16f, p.y);
        const float sole = std::max(glm::length(vec2(p.x / 0.050f, (p.z - 0.022f) / 0.142f)) - 1, 0.0f) * 0.05f + std::max(std::abs(p.y - 0.010f) - 0.010f, 0.0f);
        d = std::min(std::max(d, 0.004f - p.y), sole - 0.002f);
        d = std::max(d, p.y - 0.345f - 0.02f * p.x / 0.06f);
        return smax(d, -sdCapsule(p, {0, 0.17f, -0.032f}, {0, 0.45f, -0.036f}, 0.043f, 0.061f), 0.004f);  // hollow
    }, {-0.085f, -0.01f, -0.12f}, {0.085f, 0.38f, 0.19f}, 0.0085f).smooth();
    Mesh m;
    for (int k = 0; k < 2; ++k) {
        Mesh b = one;
        b.paint(M_LEATHER, tint, 0.15f);
        for (Vertex& v : b.v) v.tint = vec4(glm::mix(vec3(v.tint) * (1 + 0.2f * noise3(v.p * 14.0f + static_cast<float>(seed))), vec3(0.42f, 0.36f, 0.27f), 0.9f * ss(0.16f, 0.03f, v.p.y + 0.05f * noise3(v.p * 22.0f + static_cast<float>(seed + k)))), v.tint.a);  // lake mud, dry
        m.add(b, k ? place({0.075f, 0.0f, 0.02f}, 0.25f, vec3(1), 0, 0.14f) : place({-0.075f, 0, 0}, -0.12f));
    }
    return m;
}

Mesh toolbox(uint32_t seed) {
    Rng rng(seed + 50);
    Mesh m;
    const vec3 red(0.21f, 0.035f, 0.028f);
    const float w = 0.23f, d = 0.11f, h = 0.17f;
    for (float s : {-1.0f, 1.0f}) {
        block(m, {-w, 0, s * d - 0.003f}, {w, h, s * d + 0.003f}, M_ENAMEL, red, -0.4f, 0.002f);
        block(m, {s * w - 0.003f, 0, -d}, {s * w + 0.003f, h, d}, M_ENAMEL, red, -0.4f, 0.002f);
    }
    block(m, {-w, 0, -d}, {w, 0.006f, d}, M_IRON, vec3(0.8f));
    m.add(box({2 * w, 0.006f, 2 * d}, 0.002f).paint(M_ENAMEL, red, -0.4f), place({0, h + 0.10f, -d - 0.055f}, 0, vec3(1), -1.15f));  // the lid, thrown back
    for (int k = 0; k < 9; ++k) {
        const float x = rng.range(-0.15f, 0.15f), z = rng.range(-0.07f, 0.07f), a = rng.range(-0.35f, 0.35f), len = rng.range(0.14f, 0.24f);
        const vec3 dir(std::cos(a), rng.range(-0.05f, 0.25f), std::sin(a)), p(x * 0.4f, 0.10f + 0.007f * static_cast<float>(k), z);
        if (k % 3 == 0) {  // a wrench
            rod(m, {p - dir * len * 0.5f, p + dir * len * 0.4f}, 0.008f, M_STEEL, vec3(0.42f, 0.38f, 0.33f), 0, 6);
            m.add(lathe({{0.012f, 0.007f}, {0.022f, 0.006f}, {0.022f, -0.006f}, {0.012f, -0.007f}, {0.012f, 0.007f}}, 12).paint(M_STEEL, vec3(0.42f, 0.38f, 0.33f)), place(p + dir * (len * 0.45f)));
        } else {  // something with a wooden handle
            rod(m, {p - dir * len * 0.5f, p}, 0.012f, M_WOOD, vec3(1.0f, 0.75f, 0.5f), 0, 8);
            rod(m, {p, p + dir * len * 0.5f}, 0.0045f, M_STEEL, vec3(0.45f, 0.42f, 0.38f), 0, 6);
        }
    }
    return worn(m, 0.45f, 26, seed);
}

Mesh cot(uint32_t seed, vec3 blanket) {
    Mesh m;
    const float w = 0.34f, l = 0.95f, h = 0.40f;
    for (float x : {-w, w}) rod(m, {{x, h, -l}, {x, h - 0.012f, 0}, {x, h, l}}, 0.021f, M_WOOD, vec3(1.0f, 0.8f, 0.55f), 0, 8);
    for (float z : {-0.78f, 0.0f, 0.78f}) {  // crossed legs
        rod(m, {{-w, h, z}, {w, 0, z + 0.02f}}, 0.017f, M_WOOD, vec3(0.9f, 0.7f, 0.5f), 0, 7);
        rod(m, {{w, h, z - 0.03f}, {-w, 0, z - 0.01f}}, 0.017f, M_WOOD, vec3(0.9f, 0.7f, 0.5f), 0, 7);
    }
    const float s = static_cast<float>(seed);
    const auto bed = [=](float x, float z) { return h - 0.004f - 0.055f * (1 - std::pow(std::abs(x) / w, 2.0f)) * (0.55f + 0.45f * std::cos(z * 1.4f)); };
    m.add(sheet(12, 24, [=](float u, float v) { const float x = (u - 0.5f) * 2 * w, z = (0.5f - v) * 2 * l; return vec3(x, bed(x, z) + 0.012f, z); }).smooth().paint(M_CANVAS, vec3(0.60f, 0.62f, 0.46f)));
    m.add(sheet(12, 24, [=](float u, float v) { const float x = (0.5f - u) * 2 * w, z = (0.5f - v) * 2 * l; return vec3(x, bed(x, z), z); }).smooth().paint(M_CANVAS, vec3(0.45f, 0.46f, 0.35f)));
    m.add(cushion({0.46f, 0.11f, 0.30f}, 0.045f, 0.012f).paint(M_CANVAS, vec3(1.55f, 1.45f, 1.2f)), place({0.02f, h + 0.045f, -l + 0.20f}, 0.12f, vec3(1), 0.08f));
    Mesh wool = sheet(40, 56, [=](float u, float v) {  // thrown off on one side, by somebody who meant to come back to it
        const float z = -0.42f + 1.34f * v, open = 0.22f * ss(0.45f, 0.0f, v), x = glm::mix(-w - 0.13f + open * 2.2f, w + 0.16f, u);
        const float over = std::max(0.0f, std::abs(x) - w), y = bed(std::clamp(x, -w, w), z) + 0.030f - 1.15f * over;
        const float ruck = 0.030f * ss(0.0f, 0.10f, u) * std::exp(-u * 6) + 0.020f * noise3(vec3(u * 4, v * 6, s)) + 0.010f * noise3(vec3(u * 11, v * 14, s + 2));
        return vec3(x - 0.3f * over * (x < 0 ? -1.0f : 1.0f), y + ruck * (over > 0 ? 0.3f : 1.0f), z + 0.03f * noise3(vec3(u * 3, v * 2, s + 7)));
    }).smooth();
    Mesh back = wool;
    m.add(wool.paint(M_WOOL, blanket));
    for (Vertex& v : back.v) v.p -= v.n * 0.004f;
    for (size_t k = 0; k + 2 < back.i.size(); k += 3) std::swap(back.i[k], back.i[k + 1]);
    for (Vertex& v : back.v) v.n = -v.n;
    m.add(back.paint(M_WOOL, blanket * 0.8f));
    return m;
}

Mesh gauge(float r, float reading) {
    Mesh m;
    m.add(lathe({{0.0f, r * 0.18f}, {r * 0.88f, r * 0.18f}, {r * 0.90f, r * 0.30f}, {r, r * 0.28f}, {r * 1.02f, 0.0f}, {0.0f, 0.0f}}, 36).paint(M_STEEL, kBrass * 0.8f), place({}, 0, vec3(1), PI / 2));
    m.add(lathe({{0.0f, 0.001f}, {r * 0.87f, 0.0f}}, 36).paint(M_PAPER, vec3(0.66f, 0.62f, 0.50f)), place({0, 0, r * 0.185f}, 0, vec3(1), PI / 2));
    const float z = r * 0.20f;
    for (int k = 0; k <= 20; ++k) {
        const float a = 0.75f * PI * (1 - 2 * static_cast<float>(k) / 20), c = std::sin(-a), s = std::cos(a), in = k % 5 ? 0.76f : 0.64f;
        rod(m, {{c * r * in, s * r * in, z}, {c * r * 0.83f, s * r * 0.83f, z}}, r * (k % 5 ? 0.010f : 0.018f), M_ENAMEL, kBlack, 0, 4);
    }
    const float a = 0.75f * PI * (1 - 2 * reading);
    rod(m, {{std::sin(a) * r * 0.18f, -std::cos(a) * r * 0.18f, z + r * 0.05f}, {-std::sin(a) * r * 0.72f, std::cos(a) * r * 0.72f, z + r * 0.05f}}, r * 0.022f, M_ENAMEL, vec3(0.25f, 0.03f, 0.02f), 0, 5);
    m.add(ball(r * 0.07f, 10).paint(M_STEEL, kBrass), place({0, 0, z + r * 0.05f}));
    return m;
}

Mesh handwheel(float r, int spokes, vec3 paint) {
    std::vector<vec3> rim;
    for (int k = 0; k <= 48; ++k) rim.push_back({r * std::cos(turn(k, 48)), r * std::sin(turn(k, 48)), 0});
    Mesh m = tube(rim, {r * 0.075f}, 10).paint(M_PAINT, paint, 0.1f);
    for (int k = 0; k < spokes; ++k) {
        const float a = turn(k, spokes), c = std::cos(a), s = std::sin(a);
        m.add(tube({{c * r * 0.12f, s * r * 0.12f, r * 0.06f}, {c * r * 0.55f, s * r * 0.55f, r * 0.10f}, {c * r * 0.97f, s * r * 0.97f, 0}}, {r * 0.055f, r * 0.045f, r * 0.055f}, 8).paint(M_PAINT, paint, 0.1f));
    }
    m.add(lathe({{0.0f, r * 0.22f}, {r * 0.10f, r * 0.22f}, {r * 0.18f, r * 0.12f}, {r * 0.18f, -r * 0.10f}, {0.0f, -r * 0.10f}}, 20).paint(M_IRON, vec3(1.0f)), place({}, 0, vec3(1), PI / 2));
    return worn(m, 0.4f, 8 / r * 0.3f, 4);
}

Mesh lantern(vec3 paint, bool lit) {
    Mesh m = lathe({{0.0f, 0.075f}, {0.030f, 0.075f}, {0.060f, 0.062f}, {0.074f, 0.045f}, {0.078f, 0.010f}, {0.074f, 0.0f}, {0.0f, 0.0f}}, 30).paint(M_ENAMEL, paint, 0.1f);
    m.add(lathe({{0.030f, 0.075f}, {0.034f, 0.088f}, {0.028f, 0.100f}, {0.0f, 0.100f}}, 20).paint(M_STEEL, kBrass * 0.7f));
    m.add(lathe({{0.034f, 0.225f}, {0.046f, 0.190f}, {0.052f, 0.150f}, {0.046f, 0.112f}, {0.036f, 0.092f}}, 28).paint(lit ? M_GLOW : M_GLASS, lit ? vec3(1.0f, 0.62f, 0.26f) : vec3(0.50f, 0.46f, 0.38f), lit ? 0.35f : 0.3f));
    m.add(lathe({{0.0f, 0.300f}, {0.022f, 0.300f}, {0.030f, 0.285f}, {0.030f, 0.258f}, {0.054f, 0.250f}, {0.052f, 0.232f}, {0.036f, 0.225f}, {0.0f, 0.225f}}, 26).paint(M_ENAMEL, paint, 0.1f));
    for (float s : {-1.0f, 1.0f}) {
        rod(m, {{s * 0.066f, 0.050f, 0}, {s * 0.088f, 0.075f, 0}, {s * 0.086f, 0.230f, 0}, {s * 0.060f, 0.275f, 0}, {s * 0.026f, 0.278f, 0}}, 0.0075f, M_ENAMEL, paint, 0.1f, 9);
        for (float y : {0.13f, 0.18f}) rod(m, {{s * 0.086f, y - 0.02f, 0}, {s * 0.02f, y, 0.050f}, {-s * 0.086f, y + 0.02f, 0}}, 0.0014f, M_STEEL, vec3(0.5f), 0, 4);
    }
    rod(m, {{-0.088f, 0.215f, 0}, {-0.080f, 0.300f, -0.02f}, {-0.030f, 0.352f, -0.03f}, {0.030f, 0.352f, -0.03f}, {0.080f, 0.300f, -0.02f}, {0.088f, 0.215f, 0}}, 0.0022f, M_STEEL, vec3(0.5f), 0, 5);
    return worn(m, 0.5f, 20, 6);
}

Mesh coil(float r, int turns, float thick, uint32_t seed) {
    std::vector<vec3> way;
    const float s = static_cast<float>(seed);
    const int n = turns * 30;
    for (int k = 0; k <= n; ++k) {
        const float a = turn(k, 30), t = static_cast<float>(k) / 30, d = r * (1 + 0.14f * noise3(vec3(t * 1.9f, s, 0))) + thick * 1.4f * noise3(vec3(std::floor(t) * 3.1f, s, 5));
        way.push_back({d * std::cos(a), thick * (1 + 1.45f * std::floor(t * 0.62f)) + thick * 0.6f * noise3(vec3(a * 0.6f, s, 9)), d * std::sin(a)});
    }
    way.push_back({r * 1.5f, thick, r * 0.4f});
    way.push_back({r * 1.9f, thick, r * 0.1f});
    Mesh m = tube(way, {thick}, 7).paint(M_CANVAS, vec3(0.95f, 0.78f, 0.52f));
    for (Vertex& v : m.v) v.tint *= vec4(vec3(0.8f + 0.3f * std::sin(std::atan2(v.p.z, v.p.x) * 90 + v.p.y * 500)), 1);  // laid
    return m;
}

Mesh hooks(int n, float gap) {
    Mesh m;
    const float w = gap * static_cast<float>(n) / 2;
    block(m, {-w, -0.045f, 0}, {w, 0.045f, 0.020f}, M_VARNISH, kOak * 0.7f, 0, 0.004f);
    for (int k = 0; k < n; ++k) {
        const float x = (static_cast<float>(k) + 0.5f) * gap - w;
        rod(m, {{x, 0.028f, 0.018f}, {x, 0.030f, 0.055f}, {x, 0.050f, 0.075f}}, 0.0055f, M_IRON, vec3(1.0f), 0, 7);
        rod(m, {{x, -0.018f, 0.018f}, {x, -0.030f, 0.038f}, {x, -0.018f, 0.055f}, {x, 0.0f, 0.058f}}, 0.0050f, M_IRON, vec3(1.0f), 0, 7);
        m.add(ball(0.009f, 8).paint(M_IRON, vec3(1.0f)), place({x, 0.050f, 0.076f}));
    }
    return m;
}

Mesh oilskin(uint32_t seed) {
    const float s = static_cast<float>(seed) * 2.3f;
    Mesh m = sculpt([=](vec3 p) {  // it stands away from the wall by itself, in flat planes
        const float down = -p.y, side = p.x < 0 ? -1.0f : 1.0f;
        const float wide = 0.085f + 0.125f * ss(0.03f, 0.30f, down) + 0.075f * ss(0.40f, 1.10f, down), deep = 0.050f + 0.040f * ss(0.05f, 0.45f, down) + 0.035f * ss(0.5f, 1.10f, down);
        const float crease = 0.012f * (std::abs(noise3(vec3(p.x * 9 + s, p.y * 3.0f, p.z * 8))) + 0.6f * std::abs(noise3(vec3(p.x * 21, p.y * 7.0f + s, 2)))) * ss(0.15f, 0.5f, down);
        const float pleat = 0.010f * std::abs(std::sin(p.x * 34.0f + s)) * ss(0.5f, 1.0f, down);
        const vec2 q(p.x / wide, p.z / deep);
        const float body = std::max({(std::max(glm::length(q), 0.86f * (std::abs(q.x) + 0.60f * std::abs(q.y))) - 1) * deep * 0.8f, -down + 0.04f, down - 1.12f + 0.010f * noise3(vec3(p.x * 6, s, 5))});
        const vec3 a(0.060f * side, -0.085f, 0), b(0.190f * side, -0.27f, 0.006f), c(0.250f * side, -0.58f, 0.020f), d(0.262f * side, -0.82f, 0.045f);
        const float sleeve = std::max(std::min({sdCapsule(p, a, b, 0.048f, 0.068f), sdCapsule(p, b, c, 0.068f, 0.062f), sdCapsule(p, c, d, 0.062f, 0.070f)}), down - 0.835f);
        const float neck = std::max(std::abs(glm::length(vec2(p.x / 0.082f, p.z / 0.055f)) - 1) * 0.05f - 0.009f, std::abs(down - 0.055f) - 0.050f);
        return smin(smin(body, sleeve, 0.012f), neck, 0.010f) + crease + pleat;
    }, {-0.36f, -1.16f, -0.13f}, {0.36f, 0.01f, 0.15f}, 0.0125f).smooth();
    m.paint(M_LEATHER, vec3(0.185f, 0.125f, 0.032f), 0.35f);
    for (Vertex& v : m.v) {
        const float dirt = ss(-0.55f, -1.10f, v.p.y + 0.25f * noise3(v.p * 9.0f + s)), crack = ss(0.45f, 0.75f, std::abs(noise3(v.p * 26.0f + s)));
        v.tint = vec4(glm::mix(vec3(v.tint) * (0.85f + 0.35f * noise3(v.p * 7.0f + s)), vec3(0.09f, 0.075f, 0.050f), 0.75f * dirt + 0.30f * crack), v.tint.a);
    }
    for (int k = 0; k < 4; ++k) block(m, {-0.022f, -0.26f - 0.17f * static_cast<float>(k), 0.094f + 0.008f * static_cast<float>(k)}, {0.022f, -0.245f - 0.17f * static_cast<float>(k), 0.108f + 0.008f * static_cast<float>(k)}, M_STEEL, vec3(0.45f, 0.40f, 0.30f), 0, 0.002f);
    return m;
}

Mesh sack(vec3 tint, uint32_t seed) {
    const float s = static_cast<float>(seed) * 1.9f;
    Mesh m = sculpt([=](vec3 p) {
        const float y = p.y / 0.55f, wide = 0.20f * (1 - 0.35f * ss(0.55f, 1.0f, y)) * (1 + 0.12f * ss(0.4f, 0.0f, y)), deep = wide * 0.68f;
        const float d = (glm::length(vec2(p.x + 0.05f * y * y, p.z + 0.03f * y) / vec2(wide, deep)) - 1) * deep;
        const float fold = 0.014f * std::sin(std::atan2(p.z, p.x) * 7 + s + 2 * p.y) * ss(0.45f, 0.95f, y) + 0.016f * noise3(p * 8.0f + s) + 0.006f * noise3(p * 23.0f + s);
        return smax(smax(d + fold, -p.y, 0.05f), p.y - 0.53f + 0.05f * noise3(vec3(p.x * 8, s, p.z * 8)), 0.02f);
    }, {-0.30f, -0.01f, -0.22f}, {0.30f, 0.60f, 0.22f}, 0.0145f).smooth();
    m.paint(M_CANVAS, tint);
    return worn(m, 0.22f, 7, seed);
}

Mesh bucket(vec3 metal) {
    Mesh m = lathe({{0.095f, 0.0f}, {0.098f, 0.012f}, {0.128f, 0.25f}, {0.134f, 0.256f}, {0.126f, 0.252f}, {0.094f, 0.014f}, {0.0f, 0.014f}}, 32).paint(M_STEEL, metal);
    for (float y : {0.07f, 0.19f}) m.add(lathe({{0.100f + 0.030f * y / 0.25f, y - 0.004f}, {0.104f + 0.030f * y / 0.25f, y}, {0.100f + 0.030f * y / 0.25f, y + 0.004f}}, 32).paint(M_STEEL, metal * 0.9f));
    rod(m, {{-0.132f, 0.235f, 0}, {-0.10f, 0.215f, 0.085f}, {0, 0.200f, 0.142f}, {0.10f, 0.215f, 0.085f}, {0.132f, 0.235f, 0}}, 0.0030f, M_IRON, vec3(1), 0, 6);
    return worn(m, 0.4f, 15, 8);
}

Mesh shovel() {
    Mesh m = sheet(10, 12, [](float u, float v) {
        const float x = (u - 0.5f) * 0.23f * (1 - 0.55f * ss(0.45f, 0.0f, v)), y = 0.30f * v;
        return vec3(x, y, 0.045f * (1 - 4 * (u - 0.5f) * (u - 0.5f)) * ss(0.0f, 0.8f, v) - 0.02f);
    }).smooth();
    Mesh back = m;
    for (size_t k = 0; k + 2 < back.i.size(); k += 3) std::swap(back.i[k], back.i[k + 1]);
    for (Vertex& v : back.v) v.n = -v.n, v.p += v.n * 0.003f;
    m.add(back);
    m.paint(M_IRON, vec3(0.95f, 0.88f, 0.80f), 0.2f);
    rod(m, {{0, 0.26f, 0.015f}, {0, 0.42f, 0.010f}}, 0.021f, M_IRON, vec3(0.9f), 0.2f, 10);
    rod(m, {{0, 0.40f, 0.010f}, {0, 0.75f, -0.012f}, {0, 1.12f, 0}}, 0.0165f, M_WOOD, vec3(1.0f, 0.8f, 0.58f), 0, 9);
    rod(m, {{-0.055f, 1.22f, 0}, {0.055f, 1.22f, 0}}, 0.0150f, M_WOOD, vec3(1.0f, 0.8f, 0.58f), 0, 9);
    for (float s : {-1.0f, 1.0f}) rod(m, {{0, 1.10f, 0}, {s * 0.050f, 1.16f, 0}, {s * 0.055f, 1.22f, 0}}, 0.0085f, M_IRON, vec3(0.9f), 0, 7);
    return m;
}

Mesh cans(int n, float run, uint32_t seed) {
    Rng rng(seed * 11 + 5);
    Mesh m;
    const vec3 labels[] = {{0.40f, 0.07f, 0.045f}, {0.46f, 0.38f, 0.20f}, {0.08f, 0.17f, 0.10f}, {0.10f, 0.13f, 0.24f}, {0.44f, 0.26f, 0.08f}};
    for (int k = 0; k < n; ++k) {
        const float r = rng.f() < 0.3f ? 0.050f : 0.037f, h = r > 0.04f ? 0.118f : 0.105f, x = run * (static_cast<float>(k) + 0.5f) / static_cast<float>(n) + rng.range(-0.008f, 0.008f);
        const vec3 c = labels[static_cast<size_t>(rng.f() * 4.99f)];
        Mesh t = lathe({{0.0f, h - 0.003f}, {r - 0.003f, h - 0.003f}, {r, h}, {r, h - 0.004f}, {r, 0.004f}, {r, 0.0f}, {0.0f, 0.0f}}, 24).paint(M_STEEL, vec3(0.62f, 0.60f, 0.54f));
        Mesh l = lathe({{r + 0.0004f, h - 0.007f}, {r + 0.0004f, 0.007f}}, 24).paint(M_PAPER, c);
        for (Vertex& v : l.v) {  // a band, and a picture of what is in it
            const float a = std::atan2(v.p.x, v.p.z);
            if (std::abs(a) < 0.6f) v.tint = vec4(0.52f, 0.46f, 0.33f, 0);
        }
        m.add(t.add(l), place({x, 0, rng.range(-0.012f, 0.012f)}, rng.range(-0.9f, 0.9f)));
    }
    return worn(m, 0.22f, 22, seed);
}

Mesh clock(float r, float hours) {
    Mesh m = lathe({{0.0f, 0.0f}, {r * 0.88f, 0.0f}, {r * 0.88f, 0.012f}, {r * 0.98f, 0.018f}, {r, -0.02f}}, 34).paint(M_VARNISH, vec3(0.5f));
    m.add(lathe({{0.0f, 0.004f}, {r * 0.875f, 0.004f}}, 34).paint(M_PAPER, vec3(0.72f, 0.66f, 0.50f)));
    for (int k = 0; k < 12; ++k) {
        const float a = turn(k, 12), in = k % 3 ? 0.73f : 0.66f;
        m.add(tube({{std::sin(a) * r * 0.81f, 0.0065f, std::cos(a) * r * 0.81f}, {std::sin(a) * r * in, 0.0065f, std::cos(a) * r * in}}, {r * 0.016f}, 4).paint(M_ENAMEL, kBlack));
    }
    for (int k = 0; k < 2; ++k) {
        const float a = k ? hours / 12 * 2 * PI : (hours - std::floor(hours)) * 2 * PI, len = r * (k ? 0.46f : 0.70f);
        m.add(tube({{0, 0.009f, 0}, {std::sin(a) * len, 0.009f, -std::cos(a) * len}}, {r * (k ? 0.026f : 0.018f)}, 4).paint(M_ENAMEL, kBlack));
    }
    Mesh all;
    all.add(m, place({}, 0, vec3(1), PI / 2));
    return all;
}

Mesh mirror(float wide, float tall) {
    Mesh m;
    const float w = wide / 2, h = tall / 2;
    Mesh glass = sheet(70, 90, [=](float u, float v) { return vec3((u - 0.5f) * wide, (v - 0.5f) * tall, 0.010f); }).paint(M_CHROME, vec3(0.34f, 0.35f, 0.33f));
    for (Vertex& v : glass.v) {  // the silver goes from the edges in
        const float in = std::min(w - std::abs(v.p.x), h - std::abs(v.p.y)), gone = ss(0.034f, 0.0f, in + 0.022f * noise3(v.p * 26.0f) + 0.014f * noise3(v.p * 90.0f));
        if (gone > 0.5f) v.material = static_cast<float>(M_ENAMEL), v.tint = vec4(0.06f, 0.050f, 0.040f, 0);
    }
    m.add(glass);
    for (float s : {-1.0f, 1.0f}) {
        block(m, {s * w - 0.018f, -h - 0.018f, 0}, {s * w + 0.018f, h + 0.018f, 0.022f}, M_VARNISH, kOak * 0.7f, 0, 0.005f);
        block(m, {-w - 0.018f, s * h - 0.018f, 0}, {w + 0.018f, s * h + 0.018f, 0.022f}, M_VARNISH, kOak * 0.7f, 0, 0.005f);
    }
    return m;
}

Mesh crockery(int plates, uint32_t seed) {
    Rng rng(seed + 9);
    Mesh m;
    const vec3 glaze(0.50f, 0.47f, 0.38f);
    for (int k = 0; k < plates; ++k) {
        m.add(lathe({{0.0f, 0.007f}, {0.070f, 0.007f}, {0.080f, 0.011f}, {0.118f, 0.021f}, {0.120f, 0.018f}, {0.078f, 0.004f}, {0.072f, 0.0f}, {0.0f, 0.0f}}, 32).paint(M_ENAMEL, glaze * rng.range(0.9f, 1.05f)), place({rng.range(-0.005f, 0.005f), 0.0085f * static_cast<float>(k), rng.range(-0.005f, 0.005f)}));
    }
    const float y = 0.0085f * static_cast<float>(plates) + 0.002f;
    m.add(lathe({{0.0f, 0.006f}, {0.024f, 0.004f}, {0.030f, 0.0f}, {0.028f, 0.008f}, {0.040f, 0.040f}, {0.043f, 0.068f}, {0.040f, 0.066f}, {0.036f, 0.040f}, {0.0f, 0.012f}}, 28).paint(M_ENAMEL, glaze), place({0.01f, y, 0.01f}));
    rod(m, {{0.050f, y + 0.055f, 0.01f}, {0.075f, y + 0.050f, 0.01f}, {0.072f, y + 0.026f, 0.01f}, {0.047f, y + 0.022f, 0.01f}}, 0.0042f, M_ENAMEL, glaze, 0, 8);
    return worn(m, 0.10f, 14, seed);
}

Mesh basket(uint32_t seed) {
    Mesh m;
    const float s = static_cast<float>(seed);
    const auto ring = [&](float y, float grow) {
        std::vector<vec3> way;
        for (int k = 0; k <= 44; ++k) {
            const float a = turn(k, 44), c = std::cos(a), z = std::sin(a);
            way.push_back({(0.17f + grow) * std::copysign(std::pow(std::abs(c), 0.72f), c), y + 0.003f * std::sin(a * 22), (0.115f + grow) * std::copysign(std::pow(std::abs(z), 0.72f), z)});
        }
        return way;
    };
    for (int k = 0; k < 13; ++k) m.add(tube(ring(0.012f + 0.0125f * static_cast<float>(k), 0.0025f * static_cast<float>(k) + 0.002f * noise3(vec3(static_cast<float>(k), s, 0))), {0.0062f}, 5).paint(M_WOOD, vec3(1.3f, 1.0f, 0.66f) * (0.85f + 0.2f * noise3(vec3(static_cast<float>(k) * 2.1f, s, 1)))));
    m.add(tube(ring(0.178f, 0.035f), {0.0095f}, 7).paint(M_WOOD, vec3(1.2f, 0.95f, 0.64f)));
    block(m, {-0.17f, 0, -0.11f}, {0.17f, 0.008f, 0.11f}, M_WOOD, vec3(1.0f, 0.8f, 0.55f));
    std::vector<vec3> bail;
    for (int k = 0; k <= 14; ++k) bail.push_back({-0.21f * std::cos(PI * static_cast<float>(k) / 14), 0.17f + 0.16f * std::sin(PI * static_cast<float>(k) / 14), 0});
    m.add(tube(bail, {0.0085f}, 7).paint(M_WOOD, vec3(1.2f, 0.95f, 0.64f)));
    return m;
}

Mesh chestOf(float wide, float tall, float deep, int drawers, vec3 wood, vec3 pull) {
    Mesh m;
    const float w = wide / 2;
    block(m, {-w, 0.06f, 0}, {w, tall - 0.02f, deep}, M_VARNISH, wood * 0.8f, 0, 0.004f);
    block(m, {-w - 0.014f, tall - 0.026f, -0.0f}, {w + 0.014f, tall, deep + 0.018f}, M_VARNISH, wood, 0, 0.006f);
    for (float x : {-w + 0.03f, w - 0.03f})
        for (float z : {0.03f, deep - 0.03f}) block(m, {x - 0.02f, 0, z - 0.02f}, {x + 0.02f, 0.07f, z + 0.02f}, M_VARNISH, wood * 0.7f);
    const float gap = (tall - 0.10f) / static_cast<float>(drawers);
    for (int k = 0; k < drawers; ++k) {
        const float y = 0.075f + gap * static_cast<float>(k), out = k == drawers - 2 ? 0.035f : 0.0f;
        block(m, {-w + 0.02f, y, deep - 0.01f}, {w - 0.02f, y + gap - 0.014f, deep + 0.012f + out}, M_VARNISH, wood * (0.95f + 0.05f * static_cast<float>(k % 2)), 0, 0.005f);
        for (float x : {-w * 0.5f, w * 0.5f}) m.add(lathe({{0.0f, 0.024f}, {0.013f, 0.021f}, {0.015f, 0.014f}, {0.007f, 0.008f}, {0.009f, 0.0f}}, 14).paint(M_VARNISH, pull), place({x, y + gap * 0.45f, deep + 0.012f + out}, 0, vec3(1), PI / 2));
    }
    return m;
}

Mesh washstand(uint32_t seed) {
    Mesh m = chestOf(0.72f, 0.74f, 0.42f, 2, vec3(0.62f, 0.55f, 0.46f), vec3(0.4f));
    const vec3 ware(0.56f, 0.54f, 0.47f);
    m.add(lathe({{0.060f, 0.0f}, {0.075f, 0.006f}, {0.150f, 0.085f}, {0.182f, 0.112f}, {0.178f, 0.115f}, {0.144f, 0.088f}, {0.070f, 0.012f}, {0.0f, 0.010f}}, 38).paint(M_ENAMEL, ware), place({-0.02f, 0.74f, 0.21f}));
    Mesh jug = lathe({{0.045f, 0.0f}, {0.062f, 0.010f}, {0.088f, 0.075f}, {0.084f, 0.130f}, {0.052f, 0.195f}, {0.050f, 0.225f}, {0.064f, 0.262f}, {0.060f, 0.264f}, {0.045f, 0.225f}, {0.046f, 0.195f}, {0.0f, 0.18f}}, 32).paint(M_ENAMEL, ware);
    for (Vertex& v : jug.v) v.p.x -= 0.028f * ss(0.23f, 0.265f, v.p.y) * ss(0.03f, 0.065f, -v.p.x);
    rod(jug, {{0.052f, 0.225f, 0}, {0.100f, 0.235f, 0}, {0.118f, 0.180f, 0}, {0.092f, 0.110f, 0}, {0.080f, 0.095f, 0}}, 0.0085f, M_ENAMEL, ware, 0, 10);
    m.add(jug, place({-0.02f, 0.752f, 0.21f}, 0.6f));
    return worn(m, 0.10f, 9, seed);
}

Mesh gasPump(vec3 paint) {
    Mesh m = lathe({{0.0f, 1.42f}, {0.205f, 1.42f}, {0.215f, 1.40f}, {0.205f, 1.37f}, {0.150f, 1.33f}, {0.140f, 1.28f}, {0.150f, 0.52f}, {0.205f, 0.47f}, {0.215f, 0.44f}, {0.215f, 0.10f}, {0.245f, 0.07f}, {0.250f, 0.0f}}, 36).paint(M_PAINT, paint, 0.6f);
    for (int k = 0; k < 10; ++k) {  // ribs, and the bolts round its foot
        const float a = turn(k, 10), c = std::cos(a), s = std::sin(a);
        rod(m, {{0.150f * c, 0.54f, 0.150f * s}, {0.142f * c, 1.27f, 0.142f * s}}, 0.008f, M_PAINT, paint, 0.6f, 6);
        m.add(ball(0.013f, 8).paint(M_IRON, vec3(0.9f), 0.5f), place({0.232f * c, 0.082f, 0.232f * s}));
    }
    m.add(lathe({{0.150f, 2.17f}, {0.160f, 2.16f}, {0.160f, 1.44f}, {0.150f, 1.43f}}, 36).paint(M_GLASS, vec3(0.16f, 0.17f, 0.15f), 0.7f));
    m.add(lathe({{0.0f, 1.56f}, {0.146f, 1.56f}, {0.150f, 1.44f}}, 30).paint(M_ENAMEL, vec3(0.055f, 0.030f, 0.012f), 0.6f));  // the last of it, gone to varnish
    for (int k = 0; k < 4; ++k) {
        const float a = turn(k, 4) + PI / 4;
        rod(m, {{0.178f * std::cos(a), 1.42f, 0.178f * std::sin(a)}, {0.178f * std::cos(a), 2.19f, 0.178f * std::sin(a)}}, 0.009f, M_IRON, vec3(0.8f), 0.5f, 7);
    }
    block(m, {-0.018f, 1.48f, 0.161f}, {0.018f, 2.14f, 0.165f}, M_ENAMEL, vec3(0.52f, 0.49f, 0.40f), 0.4f);
    for (int k = 0; k < 11; ++k) block(m, {-0.017f, 1.52f + 0.058f * static_cast<float>(k), 0.1652f}, {k % 5 ? 0.004f : 0.017f, 1.525f + 0.058f * static_cast<float>(k), 0.1660f}, M_ENAMEL, kBlack);
    m.add(lathe({{0.0f, 2.36f}, {0.050f, 2.36f}, {0.060f, 2.30f}, {0.150f, 2.26f}, {0.200f, 2.21f}, {0.205f, 2.17f}, {0.0f, 2.17f}}, 36).paint(M_PAINT, paint, 0.6f));
    m.add(lathe({{0.0f, 0.062f}, {0.130f, 0.054f}, {0.185f, 0.036f}, {0.200f, 0.0f}, {0.185f, -0.036f}, {0.130f, -0.054f}, {0.0f, -0.062f}}, 40).paint(M_ENAMEL, vec3(0.50f, 0.47f, 0.38f), 0.5f), place({0, 2.555f, 0}, 0, vec3(1), PI / 2));  // the globe. Its lamp went before the war
    m.add(lathe({{0.186f, 0.040f}, {0.206f, 0.012f}, {0.206f, -0.012f}, {0.186f, -0.040f}}, 40).paint(M_IRON, vec3(0.8f), 0.5f), place({0, 2.555f, 0}, 0, vec3(1), PI / 2));
    rod(m, {{0.10f, 1.41f, 0.10f}, {0.16f, 1.34f, 0.17f}, {0.22f, 1.05f, 0.22f}, {0.25f, 0.62f, 0.24f}, {0.27f, 0.38f, 0.20f}, {0.29f, 0.42f, 0.10f}, {0.28f, 0.70f, 0.03f}, {0.25f, 0.98f, 0.0f}, {0.21f, 1.10f, 0.0f}}, 0.021f, M_LEATHER, vec3(0.10f), 0.5f, 10);
    rod(m, {{0.215f, 1.08f, 0.0f}, {0.19f, 1.20f, 0.0f}, {0.225f, 1.28f, 0.02f}}, 0.013f, M_STEEL, kBrass * 0.6f, 0.4f, 8);
    block(m, {0.13f, 1.08f, -0.035f}, {0.235f, 1.095f, 0.035f}, M_IRON, vec3(0.8f), 0.5f);
    rod(m, {{-0.14f, 0.92f, 0.0f}, {-0.20f, 0.92f, 0.0f}, {-0.21f, 0.94f, 0.02f}, {-0.23f, 1.46f, 0.05f}}, 0.014f, M_IRON, vec3(0.9f), 0.5f, 8);  // the handle he pumps it with
    m.add(ball(0.022f, 10).paint(M_IRON, vec3(0.7f), 0.5f), place({-0.23f, 1.47f, 0.05f}));
    for (Vertex& v : m.v) {  // rust, up from the ground and down from the bolts
        if (v.p.y > 2.4f || std::abs(v.p.z) > 0.24f) continue;
        const float r = ss(0.05f, 0.42f, noise3(v.p * 5.0f) + 0.6f * noise3(v.p * vec3(17, 6, 17)) + 0.35f * ss(0.5f, 0.0f, v.p.y));
        if (static_cast<int>(v.material) == M_PAINT) v.tint = vec4(glm::mix(vec3(v.tint), vec3(0.17f, 0.085f, 0.040f), 0.85f * r), v.tint.a * (1 - 0.5f * r));
    }
    return m;
}

Mesh pike() {
    Mesh fish = sculpt([](vec3 p) {
        const float t = std::clamp((p.x + 0.34f) / 0.68f, 0.0f, 1.0f);  // from the tail to the snout
        const float tall = 0.018f + 0.048f * ss(0.02f, 0.40f, t) - 0.044f * ss(0.62f, 1.0f, t), thick = 0.010f + 0.028f * ss(0.02f, 0.45f, t) - 0.018f * ss(0.70f, 1.0f, t);
        const float bend = 0.020f * std::sin(t * 4.2f);
        const vec3 q(p.x, p.y - 0.012f * t, p.z - 0.052f - bend);
        const float body = std::max((glm::length(vec2(q.y / tall, q.z / thick)) - 1) * thick * 0.8f, std::max(-p.x - 0.335f, p.x - 0.335f));
        const auto fin = [&](vec2 at, vec2 size, float lean) {
            const vec2 r(p.x - at.x - lean * (p.y - at.y), p.y - at.y);
            return std::max(std::max(std::abs(r.x) - size.x * (1 - 0.35f * std::abs(r.y) / size.y), std::abs(r.y) - size.y), std::abs(q.z) - 0.0035f - 0.0012f * std::sin(r.x * 420.0f));
        };
        const float tail = std::max({std::abs(p.x + 0.365f) - 0.050f, std::abs(p.y) - 0.030f - 0.85f * (-p.x - 0.325f), -(std::abs(p.y) + 0.9f * (p.x + 0.412f)) , std::abs(p.z - 0.052f - bend) - 0.0040f - 0.001f * std::sin(p.y * 420.0f)});
        float d = smin(body, tail, 0.010f);
        d = smin(d, fin({-0.17f, 0.070f}, {0.050f, 0.036f}, -0.5f), 0.006f);
        d = smin(d, fin({-0.18f, -0.058f}, {0.040f, 0.030f}, 0.5f), 0.006f);
        d = smin(d, fin({0.02f, -0.072f}, {0.026f, 0.026f}, 0.8f), 0.006f);
        const float mouth = std::max(std::abs(p.y - 0.004f - 0.10f * std::max(0.0f, p.x - 0.30f)) - 0.004f - 0.12f * std::max(0.0f, p.x - 0.27f), 0.245f - p.x);
        const float gill = std::abs(glm::length(vec2(p.x - 0.205f, (p.y - 0.006f) * 0.8f)) - 0.040f) - 0.0012f;
        return smax(smax(d, -mouth, 0.004f), -std::max(gill, p.x - 0.19f), 0.003f);
    }, {-0.43f, -0.13f, 0.005f}, {0.35f, 0.13f, 0.115f}, 0.0055f).smooth();
    fish.paint(M_ENAMEL, vec3(1), 0.0f);
    for (Vertex& v : fish.v) {
        const float up = ss(-0.030f, 0.035f, v.p.y), spot = ss(0.18f, 0.32f, noise3(vec3(v.p.x * 38, v.p.y * 60, 3))) * ss(-0.045f, -0.02f, v.p.y) * ss(0.25f, 0.18f, v.p.x);
        vec3 c = glm::mix(vec3(0.30f, 0.26f, 0.15f), vec3(0.055f, 0.060f, 0.028f), up);
        c = glm::mix(c, vec3(0.26f, 0.23f, 0.12f), 0.55f * spot) * (0.75f + 0.35f * noise3(v.p * 60.0f));
        v.tint = vec4(c * (1 - 0.45f * ss(0.0f, 1.0f, v.n.y)), 0.1f);  // and the dust along its back
    }
    Mesh m;
    m.add(lathe({{0.0f, 0.020f}, {0.92f, 0.020f}, {0.97f, 0.014f}, {1.0f, 0.0f}}, 56).paint(M_VARNISH, kOak * 0.45f), place({}, 0, {0.40f, 0.155f, 1.0f}) * place({}, 0, vec3(1), PI / 2));
    m.add(fish);
    m.add(ball(0.0085f, 12).paint(M_GLASS, vec3(0.9f, 0.7f, 0.2f)), place({0.262f, 0.024f, 0.073f}));
    m.add(ball(0.0045f, 8).paint(M_VOID), place({0.263f, 0.024f, 0.0785f}));
    block(m, {-0.060f, -0.135f, 0.019f}, {0.060f, -0.103f, 0.0215f}, M_LEAD, kBrass * 0.7f);
    return m;
}

Mesh churn() {
    const vec3 tin(0.46f, 0.45f, 0.42f);
    Mesh m = lathe({{0.0f, 0.62f}, {0.060f, 0.62f}, {0.070f, 0.605f}, {0.098f, 0.600f}, {0.100f, 0.575f}, {0.080f, 0.565f}, {0.080f, 0.500f}, {0.105f, 0.460f}, {0.150f, 0.400f}, {0.156f, 0.385f}, {0.150f, 0.370f}, {0.150f, 0.040f}, {0.158f, 0.030f}, {0.155f, 0.0f}}, 34).paint(M_STEEL, tin, 0.3f);
    for (float s : {-1.0f, 1.0f}) rod(m, {{s * 0.100f, 0.470f, 0}, {s * 0.160f, 0.490f, 0}, {s * 0.170f, 0.440f, 0}, {s * 0.146f, 0.405f, 0}}, 0.0085f, M_STEEL, tin, 0.3f, 7);
    return worn(m, 0.45f, 9, 5);
}

Mesh ashcan(uint32_t seed) {
    const float s = static_cast<float>(seed) * 3.1f;
    Mesh m = sheet(96, 40, [=](float u, float v) {
        const float a = 2 * PI * u, y = 0.64f * v, dent = 0.040f * ss(0.25f, 0.6f, noise3(vec3(std::cos(a) * 1.3f + s, y * 3.0f, std::sin(a) * 1.3f)));
        const float r = 0.205f + 0.030f * v + 0.0045f * std::sin(a * 24) * ss(0.02f, 0.08f, v) * ss(1.0f, 0.92f, v) + 0.006f * (std::exp(-std::pow((v - 0.33f) * 40, 2.0f)) + std::exp(-std::pow((v - 0.70f) * 40, 2.0f))) - dent;
        return vec3(r * std::cos(-a), y, r * std::sin(-a));
    }).smooth().paint(M_STEEL, vec3(0.34f, 0.33f, 0.31f), 0.4f);
    m.add(lathe({{0.0f, 0.075f}, {0.10f, 0.062f}, {0.20f, 0.035f}, {0.245f, 0.020f}, {0.252f, 0.0f}, {0.245f, -0.025f}, {0.238f, -0.02f}}, 40).paint(M_STEEL, vec3(0.36f, 0.35f, 0.33f), 0.5f), place({0.022f, 0.655f, 0.01f}, s, vec3(1), 0.09f));
    rod(m, {{-0.055f, 0.722f, 0}, {-0.045f, 0.760f, 0}, {0.050f, 0.765f, 0}, {0.060f, 0.724f, 0}}, 0.0065f, M_STEEL, vec3(0.36f), 0.4f, 6);
    return worn(m, 0.5f, 7, seed);
}

Mesh piano(uint32_t seed) {
    Rng rng(seed + 3);
    Mesh m;
    const vec3 wood(0.26f, 0.17f, 0.11f);
    const float w = 0.725f;
    block(m, {-w, 0.10f, 0.0f}, {w, 1.26f, 0.30f}, M_VARNISH, wood, 0, 0.008f);
    block(m, {-w - 0.03f, 1.26f, -0.01f}, {w + 0.03f, 1.30f, 0.34f}, M_VARNISH, wood * 1.1f, 0, 0.008f);
    block(m, {-w, 0.62f, 0.30f}, {w, 0.70f, 0.60f}, M_VARNISH, wood, 0, 0.008f);
    for (float s : {-1.0f, 1.0f}) {
        block(m, {s * (w - 0.035f) - 0.035f, 0.62f, 0.28f}, {s * (w - 0.035f) + 0.035f, 0.84f, 0.60f}, M_VARNISH, wood * 0.95f, 0, 0.014f);
        m.add(lathe({{0.0f, 0.62f}, {0.040f, 0.62f}, {0.042f, 0.56f}, {0.026f, 0.52f}, {0.040f, 0.38f}, {0.026f, 0.16f}, {0.040f, 0.12f}, {0.045f, 0.0f}, {0.0f, 0.0f}}, 16).paint(M_VARNISH, wood), place({s * (w - 0.06f), 0, 0.54f}));
        block(m, {s * w - 0.05f, 0, 0.0f}, {s * w + 0.05f, 0.10f, 0.42f}, M_VARNISH, wood * 0.8f, 0, 0.008f);
        m.add(box({0.56f, 0.40f, 0.012f}, 0.004f).paint(M_VARNISH, wood * 1.25f), place({s * 0.35f, 1.00f, 0.303f}));
        rod(m, {{s * 0.42f, 1.02f, 0.31f}, {s * 0.42f, 1.02f, 0.40f}, {s * 0.42f, 1.05f, 0.42f}}, 0.008f, M_LEAD, kBrass * 0.6f, 0, 7);
    }
    const int n = 49;
    const float gap = 2 * (w - 0.075f) / static_cast<float>(n);
    for (int k = 0; k < n; ++k) {
        const float x = -w + 0.075f + gap * (static_cast<float>(k) + 0.5f), sunk = rng.f() < 0.16f ? 0.016f : 0.0f;
        const bool bare = rng.f() < 0.22f;  // the ivory has come away
        block(m, {x - gap * 0.46f, 0.70f, 0.335f}, {x + gap * 0.46f, 0.724f - sunk - (bare ? 0.003f : 0), 0.555f}, bare ? M_WOOD : M_ENAMEL, bare ? vec3(0.55f, 0.42f, 0.28f) : vec3(0.40f, 0.36f, 0.25f), 0, 0.0015f);
        const int o = k % 7;
        if (o != 2 && o != 6 && k + 1 < n && rng.f() > 0.10f) block(m, {x + gap * 0.24f, 0.72f, 0.335f}, {x + gap * 0.76f, 0.738f - (rng.f() < 0.15f ? 0.010f : 0), 0.475f}, M_ENAMEL, kBlack, 0, 0.002f);
    }
    return m;
}

Mesh reedOrgan(uint32_t seed) {
    Rng rng(seed + 11);
    Mesh m;
    const vec3 wood(0.30f, 0.185f, 0.105f);
    const float w = 0.58f;
    block(m, {-w, 0.0f, 0.0f}, {w, 0.98f, 0.24f}, M_VARNISH, wood, 0, 0.008f);
    block(m, {-w, 0.60f, 0.24f}, {w, 0.70f, 0.56f}, M_VARNISH, wood, 0, 0.008f);
    block(m, {-w + 0.03f, 0.0f, 0.24f}, {w - 0.03f, 0.60f, 0.36f}, M_VARNISH, wood * 0.8f, 0, 0.006f);
    // A high back with a mirror nobody cleaned, and shelves for lamps.
    block(m, {-w + 0.04f, 0.98f, 0.0f}, {w - 0.04f, 1.44f, 0.05f}, M_VARNISH, wood * 0.9f, 0, 0.006f);
    block(m, {-w - 0.02f, 1.44f, -0.01f}, {w + 0.02f, 1.49f, 0.10f}, M_VARNISH, wood * 1.1f, 0, 0.012f);
    m.add(mirror(0.34f, 0.30f), place({0, 1.21f, 0.052f}));
    for (float s : {-1.0f, 1.0f}) {
        block(m, {s * (w - 0.03f) - 0.03f, 0.56f, 0.24f}, {s * (w - 0.03f) + 0.03f, 0.88f, 0.57f}, M_VARNISH, wood * 0.95f, 0, 0.016f);
        block(m, {s * 0.43f - 0.10f, 1.10f, 0.04f}, {s * 0.43f + 0.10f, 1.125f, 0.20f}, M_VARNISH, wood * 1.1f, 0, 0.006f);
        m.add(tube({{s * 0.43f, 1.10f, 0.05f}, {s * 0.43f, 1.06f, 0.14f}, {s * 0.43f, 1.02f, 0.06f}}, {0.012f, 0.016f, 0.010f}, 10).paint(M_VARNISH, wood));
        m.add(lathe({{0.0f, 0.62f}, {0.030f, 0.62f}, {0.034f, 0.55f}, {0.020f, 0.50f}, {0.030f, 0.30f}, {0.018f, 0.10f}, {0.032f, 0.05f}, {0.034f, 0.0f}, {0.0f, 0.0f}}, 14).paint(M_VARNISH, wood), place({s * (w - 0.05f), 0, 0.52f}));
        // The treadles that give it breath.
        m.add(box({0.21f, 0.022f, 0.27f}, 0.004f).paint(M_LEATHER, vec3(0.13f, 0.08f, 0.06f)), place({s * 0.14f, 0.095f, 0.46f}, 0, vec3(1), 0.38f));
    }
    m.add(box({0.62f, 0.27f, 0.016f}, 0.003f).paint(M_VARNISH, wood * 1.15f), place({0, 1.115f, 0.255f}, 0, vec3(1), -0.24f));
    block(m, {-0.32f, 0.965f, 0.22f}, {0.32f, 0.985f, 0.30f}, M_VARNISH, wood * 1.15f, 0, 0.004f);
    m.add(box({0.34f, 0.21f, 0.010f}, 0.002f).paint(M_PAPER, vec3(0.62f, 0.54f, 0.38f)), place({0, 1.10f, 0.272f}, 0, vec3(1), -0.24f));
    for (int k = 0; k < 11; ++k) {  // stops
        const float x = -0.40f + 0.080f * static_cast<float>(k), out = rng.f() < 0.4f ? 0.045f : 0.022f;
        rod(m, {{x, 0.835f, 0.235f}, {x, 0.835f, 0.245f + out}}, 0.006f, M_VARNISH, wood, 0, 7);
        m.add(lathe({{0.0f, 0.010f}, {0.013f, 0.009f}, {0.016f, 0.0f}, {0.0f, 0.0f}}, 14).paint(M_ENAMEL, vec3(0.42f, 0.38f, 0.27f)), place({x, 0.835f, 0.245f + out}, 0, vec3(1), PI / 2));
    }
    const int n = 36;
    const float gap = 2 * (w - 0.065f) / static_cast<float>(n);
    for (int k = 0; k < n; ++k) {
        const float x = -w + 0.065f + gap * (static_cast<float>(k) + 0.5f), sunk = rng.f() < 0.10f ? 0.012f : 0.0f;
        block(m, {x - gap * 0.46f, 0.70f, 0.30f}, {x + gap * 0.46f, 0.722f - sunk, 0.53f}, M_ENAMEL, vec3(0.44f, 0.40f, 0.29f), 0, 0.0015f);
        const int o = k % 7;
        if (o != 2 && o != 6 && k + 1 < n) block(m, {x + gap * 0.24f, 0.72f, 0.30f}, {x + gap * 0.76f, 0.737f, 0.44f}, M_ENAMEL, kBlack, 0, 0.002f);
    }
    return m;
}

Mesh boxStove(vec3 iron) {
    Mesh m;
    m.add(box({0.78f, 0.36f, 0.34f}, 0.022f).paint(M_IRON, iron, 0.2f), place({0, 0.41f, 0}));
    m.add(box({0.84f, 0.030f, 0.40f}, 0.010f).paint(M_IRON, iron * 1.1f, 0.2f), place({0, 0.60f, 0}));
    m.add(box({0.82f, 0.028f, 0.38f}, 0.010f).paint(M_IRON, iron * 1.1f, 0.2f), place({0, 0.235f, 0}));
    for (float s : {-1.0f, 1.0f}) {
        for (float z : {-0.14f, 0.14f}) m.add(tube({{s * 0.34f, 0.23f, z}, {s * 0.38f, 0.12f, z * 1.15f}, {s * 0.36f, 0.0f, z * 1.35f}}, {0.026f, 0.015f, 0.022f}, 9).paint(M_IRON, iron, 0.2f));
        m.add(box({0.50f, 0.20f, 0.010f}, 0.006f).paint(M_IRON, iron * 0.85f, 0.2f), place({0, 0.415f, s * 0.172f}));  // cast panels
        m.add(box({0.42f, 0.13f, 0.010f}, 0.006f).paint(M_IRON, iron * 1.1f, 0.2f), place({0, 0.415f, s * 0.177f}));
    }
    m.add(box({0.018f, 0.24f, 0.24f}, 0.006f).paint(M_IRON, iron * 0.9f, 0.2f), place({-0.395f, 0.415f, 0}));  // the door
    rod(m, {{-0.41f, 0.43f, 0.07f}, {-0.45f, 0.43f, 0.08f}, {-0.45f, 0.37f, 0.08f}}, 0.008f, M_IRON, iron, 0.2f, 8);
    m.add(box({0.22f, 0.018f, 0.42f}, 0.006f).paint(M_IRON, iron * 0.8f, 0.2f), place({-0.48f, 0.245f, 0}));
    for (float x : {-0.18f, 0.24f}) m.add(lathe({{0.0f, 0.012f}, {0.085f, 0.012f}, {0.092f, 0.006f}, {0.092f, 0.0f}}, 24).paint(M_IRON, iron * 1.05f, 0.2f), place({x, 0.614f, 0}));
    m.add(lathe({{0.076f, 0.0f}, {0.076f, 0.06f}, {0.070f, 0.062f}}, 22).paint(M_IRON, iron, 0.2f), place({0.24f, 0.614f, 0}));
    return m;
}

Mesh shutter(float wide, float high, vec3 paint, bool broken, uint32_t seed) {
    Rng rng(seed);
    Mesh m;
    const float rail = 0.055f;
    for (float x : {rail / 2, wide - rail / 2}) m.add(box({rail, high, 0.032f}, 0.004f).paint(M_WOOD, paint, 0.4f).grain(Mesh::Up), place({x, high / 2, 0.022f}));
    for (float y : {0.05f, high * 0.52f, high - 0.04f}) block(m, {rail, y - 0.045f, 0.007f}, {wide - rail, y + 0.045f, 0.037f}, M_WOOD, paint, 0.4f, 0.003f);
    for (float y = 0.12f; y < high - 0.10f; y += 0.041f) {
        if (std::abs(y - high * 0.52f) < 0.065f || (broken && noise3(vec3(y * 1.6f, static_cast<float>(seed), 3)) + rng.range(-0.25f, 0.25f) > 0.18f)) continue;
        const bool hangs = broken && rng.f() < 0.10f;
        m.add(box({wide - 2 * rail - 0.004f, 0.040f, 0.006f}).paint(M_WOOD, paint * rng.range(0.85f, 1.12f), 0.4f), place({wide / 2, y - (hangs ? 0.03f : 0), 0.022f}, 0, vec3(1), -0.75f, hangs ? rng.range(-0.22f, 0.22f) : 0.0f));
    }
    for (float y : {high * 0.16f, high * 0.84f}) block(m, {-0.02f, y - 0.016f, 0.030f}, {wide * 0.42f, y + 0.016f, 0.042f}, M_IRON, vec3(0.24f, 0.20f, 0.18f), 0.4f, 0.003f);
    return m;
}

Mesh sofa(vec3 cloth) {
    Mesh m;
    const vec3 wood(0.30f, 0.19f, 0.12f);
    const float w = 0.85f;
    m.add(cushion({2 * w - 0.12f, 0.16f, 0.56f}, 0.05f, 0.012f).paint(M_CLOTH, cloth), place({0, 0.42f, 0.32f}));
    Mesh back = sheet(44, 12, [=](float u, float v) {  // it swells over the middle and at each end
        const float x = (u - 0.5f) * 2 * (w - 0.04f), rise = 0.42f + 0.10f * std::pow(std::cos(3 * PI * (u - 0.5f)), 2.0f), y = 0.46f + rise * v;
        const float tuft = 0.012f * std::cos(x * 26) * std::cos(y * 26);
        return vec3(x, y, 0.105f + 0.045f * std::sin(PI * v) + tuft * std::sin(PI * v) - 0.05f * v);
    }).smooth();
    m.add(back.paint(M_CLOTH, cloth));
    std::vector<vec3> rim;
    for (int k = 0; k <= 60; ++k) {
        const float u = static_cast<float>(k) / 60;
        rim.push_back({(u - 0.5f) * 2 * w, 0.90f + 0.10f * std::pow(std::cos(3 * PI * (u - 0.5f)), 2.0f), 0.045f});
    }
    m.add(tube(rim, {0.027f}, 10).paint(M_VARNISH, wood));
    block(m, {-w, 0.30f, 0.56f}, {w, 0.375f, 0.60f}, M_VARNISH, wood, 0, 0.010f);
    block(m, {-w, 0.40f, 0.02f}, {w, 0.92f, 0.035f}, M_CLOTH, cloth * 0.6f);
    for (float s : {-1.0f, 1.0f}) {
        m.add(tube({{s * w, 0.90f, 0.05f}, {s * (w + 0.01f), 0.70f, 0.09f}, {s * (w + 0.03f), 0.63f, 0.28f}, {s * (w + 0.05f), 0.60f, 0.48f}, {s * (w + 0.05f), 0.52f, 0.57f}, {s * w, 0.36f, 0.58f}}, {0.026f, 0.028f, 0.032f, 0.036f, 0.034f, 0.028f}, 10).paint(M_VARNISH, wood));
        m.add(tube({{s * (w - 0.03f), 0.34f, 0.57f}, {s * (w - 0.01f), 0.18f, 0.60f}, {s * (w - 0.05f), 0.02f, 0.58f}}, {0.038f, 0.026f, 0.020f}, 10).paint(M_VARNISH, wood));
        block(m, {s * (w - 0.04f) - 0.024f, 0, 0.03f}, {s * (w - 0.04f) + 0.024f, 0.44f, 0.075f}, M_VARNISH, wood * 0.8f, 0, 0.005f);
    }
    return m;
}

Mesh globe(uint32_t seed) {
    const float n = static_cast<float>(seed);
    Mesh m;
    m.add(lathe({{0.0f, 0.030f}, {0.018f, 0.030f}, {0.024f, 0.022f}, {0.070f, 0.014f}, {0.082f, 0.004f}, {0.082f, 0.0f}}, 28).paint(M_IRON, vec3(0.20f), 0.2f));
    m.add(tube({{0, 0.028f, 0}, {0, 0.090f, 0}}, {0.009f}, 12).paint(M_IRON, vec3(0.20f), 0.2f));
    const vec3 middle(0, 0.255f, 0);
    const mat4 lean = glm::translate(mat4(1), middle) * glm::rotate(mat4(1), 0.41f, vec3(0, 0, 1));
    std::vector<vec3> arc;
    for (int k = 0; k <= 20; ++k) arc.push_back(vec3(lean * vec4(0.158f * std::sin(k * PI / 20), 0.158f * std::cos(k * PI / 20), 0, 1)));
    m.add(tube(arc, {0.0045f}, 8).paint(M_LEAD, vec3(0.75f, 0.58f, 0.28f), 0.3f));
    Mesh world = ball(0.148f, 56);
    for (Vertex& v : world.v) {
        const vec3 p = v.p * 13.0f + n;
        const float land = noise3(p) + 0.5f * noise3(p * 2.1f) + 0.2f * noise3(p * 5.0f), lat = v.p.y / 0.148f;
        const vec3 sea(0.075f, 0.105f, 0.095f), states[] = {{0.34f, 0.20f, 0.08f}, {0.32f, 0.27f, 0.13f}, {0.26f, 0.12f, 0.08f}, {0.17f, 0.20f, 0.09f}};
        vec3 tint = land > 0.16f ? states[static_cast<int>((noise3(p * 1.3f + 9.0f) + 1) * 1.99f) & 3] : sea;
        if (land > 0.10f && land < 0.17f) tint *= 0.45f;
        const float line = std::min(std::abs(std::fmod(std::atan2(v.p.z, v.p.x) + 7.0f, 0.5236f) - 0.2618f), std::abs(std::fmod(std::asin(glm::clamp(lat, -1.0f, 1.0f)) + 7.0f, 0.5236f) - 0.2618f));
        if (line < 0.018f) tint *= 0.7f;
        v.material = M_PAPER, v.tint = vec4(tint * (0.85f + 0.3f * noise3(p * 4.0f)), 0.35f);
    }
    return m.add(world, lean);
}

Mesh knitCap(vec3 wool, uint32_t seed) {
    const float n = static_cast<float>(seed) * 1.3f;
    Mesh m = sculpt([=](vec3 p) {  // it hangs by its crown, the brim folded up
        const float down = -p.y, r = 0.028f + 0.058f * ss(0.0f, 0.10f, down) + 0.010f * ss(0.12f, 0.16f, down);
        const float d = (glm::length(vec2(p.x, p.z) / vec2(r, r * 0.62f)) - 1) * r * 0.6f + 0.004f * std::sin(std::atan2(p.z, p.x) * 26.0f) + 0.012f * noise3(p * 14.0f + n);
        return std::max({d - 0.007f * ss(0.150f, 0.154f, down), down - 0.205f, -down - 0.004f});
    }, {-0.12f, -0.22f, -0.09f}, {0.12f, 0.02f, 0.09f}, 0.0062f).smooth();
    m.paint(M_KNIT, wool);
    for (int k = 0; k < 46; ++k) {
        const vec3 way = glm::normalize(vec3(noise3(vec3(k * 3.1f, n, 1)), noise3(vec3(k * 2.3f, 4, n)) + 0.1f, noise3(vec3(n, k * 1.9f, 7))) + vec3(1e-3f));
        m.add(tube({way * 0.004f, way * 0.024f}, {0.0040f, 0.0015f}, 4).paint(M_KNIT, wool * 1.2f), place({0, -0.004f, 0.012f}));
    }
    return m;
}

Mesh mittens(vec3 wool, uint32_t seed) {
    Mesh m;
    const float n = static_cast<float>(seed);
    m.add(tube({{-0.07f, -0.40f, 0.012f}, {-0.05f, -0.18f, 0.014f}, {-0.012f, 0.004f, 0.006f}, {0.012f, 0.004f, 0.006f}, {0.055f, -0.16f, 0.014f}, {0.085f, -0.33f, 0.012f}}, {0.0022f}, 6).paint(M_KNIT, wool * 0.8f));
    for (float s : {-1.0f, 1.0f}) {
        const Mesh one = sculpt([=](vec3 p) {
            const float down = -p.y, wide = 0.028f + 0.012f * ss(0.03f, 0.08f, down);
            float d = std::max((glm::length(vec2(p.x / wide, p.z / 0.014f)) - 1) * 0.014f, std::max(-down, glm::length(vec2(p.x, std::max(0.0f, down - 0.105f))) - 0.040f));
            d = smin(d, sdCapsule(p, {0.026f * s, -0.075f, 0}, {0.050f * s, -0.100f, 0.004f}, 0.012f, 0.011f), 0.010f);
            return d + 0.0012f * std::sin(p.x * 420.0f) * (down < 0.045f ? 1.0f : 0.3f) + 0.003f * noise3(p * 40.0f + n);
        }, {-0.075f, -0.16f, -0.03f}, {0.075f, 0.01f, 0.03f}, 0.0040f).smooth().paint(M_KNIT, wool);
        m.add(one, place({s < 0 ? -0.07f : 0.085f, s < 0 ? -0.395f : -0.325f, 0.012f}, 0.35f * s));
    }
    return m;
}

Mesh scarf(vec3 wool, uint32_t seed) {
    const float n = static_cast<float>(seed);
    Mesh m;
    for (float s : {-1.0f, 1.0f}) {
        const float len = s < 0 ? 0.75f : 0.58f;
        Mesh one = sheet(48, 12, [=](float u, float v) {
            const float down = u * len, w = 0.045f + 0.035f * ss(0.0f, 0.4f, u), across = (v - 0.5f) * 2 * w;
            return vec3(s * (0.012f + 0.050f * ss(0, 0.5f, u)) + across, 0.006f - down, 0.020f + 0.012f * std::sin(across * 70 + n + 3 * u) + 0.010f * noise3(vec3(across * 9, down * 5, n + s)) + 0.012f * s);
        }).paint(M_KNIT, wool);
        for (Vertex& v : one.v) {
            const float down = -v.p.y;
            if (std::fmod(down, 0.16f) > 0.11f) v.tint = vec4(vec3(v.tint) * vec3(0.35f, 0.32f, 0.36f), v.tint.a);
        }
        m.add(one);
        for (int k = 0; k < 14; ++k) {
            const float x = s * 0.062f + (static_cast<float>(k) / 13 - 0.5f) * 0.155f;
            m.add(tube({{x, 0.010f - len, 0.024f + 0.012f * s}, {x + 0.006f * noise3(vec3(k * 3.0f, n, s)), -0.045f - len, 0.024f + 0.012f * s}}, {0.0032f, 0.0018f}, 5).paint(M_KNIT, wool * 0.9f));
        }
    }
    return m;
}

Mesh pail(vec3 metal) {
    Mesh m;
    m.add(lathe({{0.0f, 0.0f}, {0.062f, 0.0f}, {0.066f, 0.006f}, {0.070f, 0.138f}, {0.073f, 0.142f}}, 28).paint(M_STEEL, metal, 0.3f));
    m.add(lathe({{0.075f, 0.128f}, {0.076f, 0.150f}, {0.070f, 0.156f}, {0.020f, 0.153f}, {0.0f, 0.153f}}, 28).paint(M_STEEL, metal * 0.9f, 0.3f));
    std::vector<vec3> bail;
    for (int k = 0; k <= 14; ++k) bail.push_back({0.076f * std::cos(k * PI / 14), 0.120f + 0.030f * std::sin(k * PI / 14), 0.075f * std::sin(k * PI / 14)});
    return m.add(tube(bail, {0.0024f}, 6).paint(M_IRON, vec3(0.25f), 0.3f));
}

Mesh drowned(Mesh m, uint32_t seed) {
    const float s = static_cast<float>(seed) * 4.7f;
    for (Vertex& v : m.v) {
        const float a = noise3(v.p * 4.0f + s), b = noise3(v.p * 13.0f + s);
        vec3 c = vec3(v.tint) * (0.62f + 0.22f * a);
        c = glm::mix(c, vec3(glm::dot(c, vec3(0.34f))) * vec3(0.95f, 1.05f, 0.80f), 0.55f);          // the color goes first
        c = glm::mix(c, vec3(0.055f, 0.070f, 0.035f), 0.55f * ss(0.0f, 0.5f, a + 0.5f * b));
        const float lies = ss(0.35f, 0.85f, v.n.y + 0.25f * b);
        v.tint = vec4(glm::mix(c, vec3(0.185f, 0.165f, 0.125f) * (1 + 0.3f * b), 0.88f * lies), glm::mix(0.75f, 0.45f, lies));
        if (static_cast<int>(v.material) == M_PAPER) v.material = M_SILT, v.tint = vec4(vec3(0.42f, 0.38f, 0.30f) * (1 + 0.4f * a), 0.7f);  // pulp
    }
    return m;
}
