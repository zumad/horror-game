#include "clutter.h"

#include <algorithm>
#include <cmath>

#include "furniture.h"
#include "util.h"

using glm::mat4;
using glm::vec2;
using glm::vec3;

namespace {
constexpr float PI = 3.14159265f;
const vec3 kPaper(0.86f, 0.83f, 0.74f), kCard(0.42f, 0.29f, 0.17f);

// A sheet that has been handled: it no longer lies flat.
Mesh leaf(float w, float d, float curl, uint32_t seed, vec3 tint) {
    const float s = static_cast<float>(seed) * 3.7f;
    Mesh m = sheet(10, 8, [=](float u, float v) {
        const float x = (u - 0.5f) * w, z = (0.5f - v) * d, edge = std::max(std::abs(u - 0.5f), std::abs(v - 0.5f)) * 2;
        return vec3(x, 0.0006f + curl * (0.35f * std::abs(noise3(vec3(x * 9, s, z * 9))) + edge * edge * edge * std::max(0.0f, noise3(vec3(u * 1.3f, s + 5, v * 1.3f)) + 0.35f)), z);
    });
    m.paint(M_PAPER, tint);
    for (Vertex& v : m.v) v.tint *= glm::vec4(vec3(1 - 0.16f * ss(0.75f, 1.0f, std::max(std::abs(v.p.x) / w, std::abs(v.p.z) / d) * 2)), 1);
    return m;
}
}  // namespace

Mesh cigarette(bool smoked, uint32_t seed) {
    Rng rng(seed * 31 + 7);
    Mesh m;
    if (!smoked) return m.add(tube({{-0.035f, 0.004f, 0}, {0.035f, 0.004f, 0}}, {0.004f}, 8).paint(M_PAPER, vec3(1.0f)));
    const float len = rng.range(0.014f, 0.026f), bend = rng.range(-0.004f, 0.004f), squash = rng.range(0.6f, 1.0f);
    m.add(tube({{0, 0.004f, 0}, {len * 0.6f, 0.004f, 0}, {len, 0.0035f, bend}}, {0.0040f, 0.0040f, 0.0040f * squash}, 7).paint(M_PAPER, vec3(0.80f, 0.74f, 0.62f)));
    return m.add(tube({{len, 0.0035f, bend}, {len + 0.004f, 0.003f, bend * 1.5f}}, {0.0039f * squash, 0.0022f}, 6).paint(M_PAPER, vec3(0.045f, 0.040f, 0.036f)));
}

Mesh ashtray(uint32_t seed, int butts, vec3 glass) {
    Rng rng(seed * 131 + 3);
    Mesh m = sculpt([](vec3 p) {  // heavy pressed glass, four notches in its rim
        const float r = glm::length(vec2(p.x, p.z)), a = std::atan2(p.z, p.x);
        float d = sdRoundBox(vec3(r, p.y - 0.017f, 0), {0.060f, 0.017f, 1}, 0.004f);
        d = smax(d, -(glm::length(vec3(p.x, (p.y - 0.036f) * 1.75f, p.z)) - 0.050f), 0.003f);
        const float b = std::fmod(a + 2 * PI + PI / 4, PI / 2) - PI / 4;
        return smax(d, -(glm::length(vec2(r * std::sin(b), p.y - 0.035f)) - 0.0055f + 0.02f * ss(0.045f, 0.030f, r)), 0.002f);
    }, {-0.068f, -0.004f, -0.068f}, {0.068f, 0.040f, 0.068f}, 0.0032f).paint(M_ENAMEL, glass);
    Mesh ash = sheet(10, 24, [&](float u, float v) {
        const float r = u * 0.036f, a = 2 * PI * v;
        const vec3 p(r * std::cos(a), 0, r * std::sin(a));
        return p + vec3(0, 0.0115f + 0.0035f * noise3(p * 70.0f + static_cast<float>(seed)) - 0.0015f * u, 0);
    });
    ash.paint(M_ENAMEL, vec3(0.16f), -1.0f);
    for (Vertex& v : ash.v) v.tint = glm::vec4(vec3(0.20f, 0.19f, 0.18f) * (0.8f + 0.7f * noise3(v.p * 160.0f)), -1);
    m.add(ash.smooth());
    for (int k = 0; k < butts; ++k) {
        const float a = rng.range(0, 6.28f), r = rng.range(0.0f, 0.026f);
        m.add(cigarette(true, seed + static_cast<uint32_t>(k)), place({r * std::cos(a), 0.012f + 0.0035f * static_cast<float>(k / 4), r * std::sin(a)}, rng.range(0, 6.28f), vec3(1), rng.range(-0.3f, 0.3f), rng.range(-0.1f, 0.7f)));
    }
    if (butts > 2) m.add(cigarette(true, seed + 77), place({0.049f, 0.031f, 0}, PI, vec3(1), 0, -0.25f));
    return m;
}

Mesh smokes(uint32_t seed) {
    Rng rng(seed);
    Mesh m = box({0.056f, 0.021f, 0.070f}, 0.003f).paint(M_PAPER, vec3(0.75f, 0.72f, 0.64f));
    for (Vertex& v : m.v) v.p += 0.0014f * noise3(v.p * 60.0f + static_cast<float>(seed));
    Mesh all;
    all.add(m, place({0, 0.0105f, 0}));
    block(all, {-0.0285f, 0.0005f, -0.012f}, {0.0285f, 0.0218f, 0.024f}, M_PAPER, vec3(0.42f, 0.055f, 0.045f));
    block(all, {-0.020f, 0.0215f, 0.000f}, {0.020f, 0.0222f, 0.012f}, M_PAPER, vec3(0.80f, 0.76f, 0.66f));
    for (int k = 0; k < 3; ++k) all.add(cigarette(false), place({-0.016f + 0.009f * static_cast<float>(k), 0.0065f, -0.018f - 0.008f * rng.f()}, PI / 2));
    all.add(box({0.040f, 0.0035f, 0.048f}, 0.001f).paint(M_PAPER, vec3(0.10f, 0.16f, 0.22f)), place({0.070f, 0.002f, 0.022f}, 0.5f));
    return all;
}

Mesh newspaper(uint32_t seed) {
    Rng rng(seed * 57 + 9);
    const float w = 0.31f, d = 0.20f;
    Mesh m;
    const vec3 tint(0.56f, 0.53f, 0.45f);
    for (int k = 0; k < 7; ++k) {  // the edges of the leaves, none quite over the last
        Mesh l = leaf(w - rng.range(0, 0.008f), d - rng.range(0, 0.008f), 0.006f, seed + static_cast<uint32_t>(k), tint * rng.range(0.90f, 1.05f));
        m.add(l, place({rng.range(-0.004f, 0.004f), 0.0022f * static_cast<float>(k), rng.range(-0.004f, 0.004f)}, rng.range(-0.02f, 0.02f)));
    }
    const float top = 0.0022f * 6 + 0.0016f;
    rod(m, {{-w / 2, 0.007f, d / 2 - 0.004f}, {w / 2, 0.007f, d / 2 - 0.004f}}, 0.0068f, M_PAPER, tint, 0, 8);  // the fold
    const auto over = [&](float x, float z) { return top + 0.006f * 0.35f * std::abs(noise3(vec3(x * 9, static_cast<float>(seed + 6) * 3.7f, z * 9))); };
    const auto ink = [&](float x0, float z0, float x1, float z1, float dark) {
        Mesh s = sheet(std::max(2, static_cast<int>((x1 - x0) / 0.012f)), 2, [&](float u, float v) { const float x = x0 + (x1 - x0) * u, z = z1 + (z0 - z1) * v; return vec3(x, over(x, z), z); });
        m.add(s.paint(M_PAPER, tint * dark));
    };
    for (float x = -w / 2 + 0.012f; x < w / 2 - 0.03f; x += 0.010f + rng.range(0.004f, 0.012f)) ink(x, -d / 2 + 0.010f, x + rng.range(0.006f, 0.012f), -d / 2 + 0.030f, 0.16f);  // a headline, as far as one reads it from here
    ink(-w / 2 + 0.010f, -d / 2 + 0.040f, -w / 2 + 0.112f, -d / 2 + 0.120f, 0.34f);  // a photograph
    ink(-w / 2 + 0.030f, -d / 2 + 0.052f, -w / 2 + 0.066f, -d / 2 + 0.118f, 0.62f);
    for (int c = 0; c < 4; ++c)
        for (int k = 0; k < 24; ++k) {
            const float z = -d / 2 + 0.042f + 0.0060f * static_cast<float>(k), x = -w / 2 + 0.012f + 0.073f * static_cast<float>(c);
            if (z > d / 2 - 0.02f || (c < 2 && z < -d / 2 + 0.126f && x < -w / 2 + 0.115f)) continue;
            ink(x, z, x + 0.066f * rng.range(0.80f, 1.0f), z + 0.0022f, 0.50f);
        }
    return m;
}

Mesh papers(int sheets, uint32_t seed, vec3 tint) {
    Rng rng(seed * 97 + 1);
    Mesh m;
    for (int k = 0; k < sheets; ++k)
        m.add(leaf(0.215f, 0.28f, k == sheets - 1 ? 0.012f : 0.004f, seed + static_cast<uint32_t>(k), tint * rng.range(0.82f, 1.06f)), place({rng.range(-0.012f, 0.012f), 0.0011f * static_cast<float>(k), rng.range(-0.012f, 0.012f)}, rng.range(-0.09f, 0.09f)));
    return m;
}

Mesh crumpled(uint32_t seed) {
    const float s = static_cast<float>(seed) * 7.3f;
    Mesh m = sculpt([=](vec3 p) {
        const vec3 q = p * 55.0f + s;
        return glm::length(p - vec3(0, 0.030f, 0)) - 0.030f - 0.010f * std::abs(noise3(q)) + 0.012f * std::abs(noise3(q * 1.9f + 3.0f));
    }, {-0.05f, -0.015f, -0.05f}, {0.05f, 0.075f, 0.05f}, 0.0035f).smooth();
    return m.paint(M_PAPER, kPaper);
}

Mesh bottle(float tall, vec3 glass, vec3 label, float full) {
    const float r = tall * 0.150f, neck = r * 0.36f;
    Mesh m = lathe({{0.0f, tall}, {neck * 1.12f, tall}, {neck * 1.18f, tall * 0.965f}, {neck, tall * 0.955f}, {neck, tall * 0.74f}, {neck * 1.5f, tall * 0.665f}, {r * 0.94f, tall * 0.575f}, {r, tall * 0.53f}, {r, tall * 0.02f}, {r * 0.90f, 0.0f}, {0.0f, 0.0f}}, 24).paint(M_GLASS, glass);
    if (full > 0) m.add(lathe({{r * 1.004f, tall * 0.52f * full}, {r * 1.004f, tall * 0.02f}}, 24).paint(M_GLASS, glass * 0.35f));
    Mesh paper = sheet(20, 4, [=](float u, float v) {
        const float a = (u - 0.5f) * 3.6f;
        return vec3(std::sin(a) * r * 1.012f, tall * (0.17f + 0.28f * v), std::cos(a) * r * 1.012f);
    });
    return m.add(paper.paint(M_PAPER, label));
}

Mesh can(float r, float tall, vec3 label) {
    Mesh m = lathe({{0.0f, tall - 0.002f}, {r * 0.92f, tall - 0.002f}, {r * 0.95f, tall}, {r, tall}, {r, tall - 0.004f}, {r * 0.985f, tall - 0.006f}, {r * 0.985f, 0.006f}, {r, 0.004f}, {r, 0.0f}, {0.0f, 0.0f}}, 24).paint(M_STEEL, vec3(1.1f));
    m.add(lathe({{r * 0.992f, tall - 0.008f}, {r * 0.992f, 0.008f}}, 24).paint(M_PAPER, label));
    return m.add(sheet(8, 2, [=](float u, float v) { const float a = (u - 0.5f) * 1.5f; return vec3(std::sin(a) * r * 1.001f, tall * (0.34f + 0.36f * v), std::cos(a) * r * 1.001f); }).paint(M_PAPER, glm::mix(label, vec3(0.80f, 0.74f, 0.58f), 0.8f)));
}

Mesh carton(vec3 size, uint32_t seed) {
    Rng rng(seed * 11 + 5);
    const float s = static_cast<float>(seed) * 5.1f;
    Mesh m = box({size.x, size.y, size.z}, 0.002f), all;
    Mesh soft = sheet(1, 1, [](float, float) { return vec3(0); });
    soft = sculpt([=](vec3 p) { return sdRoundBox(p, size * 0.5f, 0.004f) + 0.006f * noise3(p * 7.0f + s); }, -size * 0.5f - 0.02f, size * 0.5f + 0.02f, 0.022f).smooth();
    all.add(soft.paint(M_PAPER, kCard), place({0, size.y / 2, 0}));
    for (int k = 0; k < 2; ++k) {  // two flaps
        const float side = k ? 1.0f : -1.0f, up = rng.range(0.10f, 0.75f);
        all.add(box({size.x * 0.98f, 0.0035f, size.z * 0.49f}, 0.001f).paint(M_PAPER, kCard * 1.1f), place({0, size.y + 0.004f, side * size.z / 2}, 0, vec3(1), side * up) * place({0, 0, -side * size.z * 0.245f}));
    }
    all.add(box({size.x * 0.42f, size.y * 0.30f, 0.001f}).paint(M_PAPER, vec3(0.62f, 0.55f, 0.40f)), place({size.x * rng.range(-0.15f, 0.15f), size.y * 0.52f, size.z / 2 + 0.0045f}, 0, vec3(1), 0, rng.range(-0.04f, 0.04f)));
    return all;
}

Mesh crate(uint32_t seed) {
    Rng rng(seed * 23 + 4);
    Mesh m;
    const float w = 0.46f, d = 0.31f, h = 0.125f;
    const vec3 wood(3.4f, 2.7f, 1.7f), red(0.42f, 0.06f, 0.05f);
    for (float s : {-1.0f, 1.0f}) {
        for (float y : {0.034f, 0.095f}) {
            block(m, {-w / 2, y - 0.026f, s * d / 2 - 0.006f}, {w / 2, y + 0.026f, s * d / 2 + 0.006f}, M_WOOD, wood * rng.range(0.7f, 1.1f), 0, 0.002f);
        }
        block(m, {s * w / 2 - 0.008f, 0, -d / 2}, {s * w / 2 + 0.008f, h, d / 2}, M_WOOD, wood * rng.range(0.7f, 1.0f), 0, 0.002f);
        block(m, {-w * 0.33f, 0.074f, s * (d / 2 + 0.0055f) - 0.001f}, {w * 0.33f, 0.112f, s * (d / 2 + 0.0055f) + 0.001f}, M_PAINT, red);
    }
    block(m, {-w / 2, 0, -d / 2}, {w / 2, 0.010f, d / 2}, M_WOOD, wood * 0.8f);
    for (int x = 0; x < 6; ++x)
        for (int z = 0; z < 4; ++z) {
            if (rng.f() < 0.22f) continue;
            const bool full = rng.f() < 0.35f;
            const Mesh b = bottle(0.200f, vec3(0.6f, 1.1f, 0.8f), vec3(0.45f, 0.06f, 0.05f), full ? 1.2f : 0.0f);
            m.add(b, place({-w / 2 + 0.046f + 0.0735f * static_cast<float>(x), 0.010f, -d / 2 + 0.044f + 0.0745f * static_cast<float>(z)}, rng.range(0, 6), vec3(1), rng.range(-0.04f, 0.04f), rng.range(-0.04f, 0.04f)));
        }
    return m;
}

Mesh rag(vec3 color, uint32_t seed, float size) {
    const float s = static_cast<float>(seed) * 9.1f;
    Mesh m = sheet(64, 64, [=](float u, float v) {  // dropped in a heap: ridges that run one way, and its corners flat
        const vec2 q(u - 0.5f, v - 0.5f);
        const float bend = 0.30f * noise3(vec3(q.x * 2.2f, s, q.y * 2.2f)), gather = ss(0.62f, 0.10f, glm::length(q * vec2(1.0f, 1.3f)));
        const float along = q.x * 21 + 9 * bend + 2.5f * noise3(vec3(q.x * 4, s + 6, q.y * 3)), fold = 0.5f + 0.5f * std::sin(along);
        const vec3 p((q.x * (1 - 0.42f * gather) + 0.018f * std::cos(along) * gather + 0.25f * bend * q.y) * size, 0, -(q.y + 0.10f * noise3(vec3(q.y * 3, s + 4, q.x * 3))) * size * 0.9f);
        const float high = (0.55f + 0.9f * noise3(vec3(q.x * 3, s + 8, q.y * 3))) * fold * fold + 0.35f * std::abs(noise3(vec3(q.x * 9, s + 2, q.y * 9)));
        return p + vec3(0, 0.0016f + std::max(0.0f, high) * gather * 0.105f * size, 0);
    });
    m.paint(M_CLOTH, color);
    for (Vertex& v : m.v) v.tint *= glm::vec4(vec3(1 - 0.55f * ss(0.0f, 0.4f, noise3(v.p * 14.0f + s))), 1);
    return m;
}

Mesh mop() {
    Mesh m = lathe({{0.118f, 0.27f}, {0.150f, 0.275f}, {0.153f, 0.262f}, {0.142f, 0.258f}, {0.115f, 0.012f}, {0.112f, 0.0f}, {0.0f, 0.0f}}, 28).paint(M_STEEL, vec3(0.75f));
    m.add(lathe({{0.0f, 0.175f}, {0.130f, 0.175f}}, 28).paint(M_ENAMEL, vec3(0.055f, 0.050f, 0.040f)));  // the water in it has done three floors
    rod(m, {{-0.145f, 0.262f, 0}, {-0.120f, 0.17f, 0.12f}, {0, 0.13f, 0.17f}, {0.120f, 0.17f, 0.12f}, {0.145f, 0.262f, 0}}, 0.0035f, M_STEEL, vec3(0.8f), 0, 6);
    const vec3 foot(0.02f, 0.30f, -0.02f), top(0.09f, 1.42f, -0.27f);
    rod(m, {foot, top}, 0.0125f, M_WOOD, vec3(3.2f, 2.5f, 1.6f), 0, 10);
    Rng rng(9);
    for (int k = 0; k < 46; ++k) {
        const float a = rng.range(0, 6.28f), r = rng.range(0.02f, 0.10f);
        const vec3 out(std::cos(a), 0, std::sin(a));
        m.add(tube({foot + vec3(0, 0.03f, 0), foot + out * r * 0.5f + vec3(0, 0.005f, 0), foot + out * r + vec3(0, -0.07f, 0), foot + out * (r + rng.range(-0.01f, 0.02f)) + vec3(0, -0.16f, 0)}, {0.0045f}, 5).paint(M_WOOL, vec3(1.7f, 1.6f, 1.4f) * rng.range(0.6f, 1.0f), 0.5f));
    }
    return m;
}

Mesh pan(float r) {
    Mesh dish = lathe({{0.0f, 0.004f}, {r * 0.80f, 0.004f}, {r * 0.97f, 0.040f}, {r, 0.042f}, {r * 0.99f, 0.036f}, {r * 0.83f, 0.0f}, {0.0f, 0.0f}}, 32).paint(M_LEAD, vec3(0.22f, 0.21f, 0.20f));
    Mesh m;
    m.add(dish, place({0, -0.19f - r, 0.004f}, 0, vec3(1), PI / 2));
    rod(m, {{0, -0.19f, 0.036f}, {0, -0.10f, 0.022f}, {0, 0.0f, 0.014f}}, 0.0085f, M_LEAD, vec3(0.25f), 0, 8);
    return m;
}

Mesh ladle() {
    Mesh m;
    rod(m, {{0, 0.0f, 0.012f}, {0, -0.02f, 0.016f}, {0, -0.27f, 0.010f}, {0, -0.30f, 0.020f}}, 0.0040f, M_STEEL, vec3(1.0f), 0, 8);
    m.add(lathe({{0.0f, -0.030f}, {0.026f, -0.022f}, {0.042f, 0.0f}, {0.040f, 0.0f}, {0.025f, -0.019f}, {0.0f, -0.027f}}, 20).paint(M_STEEL), place({0, -0.300f, 0.055f}, 0, vec3(1), -0.5f));
    return m;
}

Mesh flyPaper(uint32_t seed) {
    Rng rng(seed * 3 + 8);
    const float len = 0.52f, w = 0.017f;
    const auto way = [=](float t) { return 5.5f * t + 0.6f * std::sin(t * 9); };
    Mesh m = sheet(60, 3, [=](float u, float v) {
        const float a = way(u), x = (v - 0.5f) * 2 * w;
        return vec3(x * std::cos(a), -0.03f - len * u, x * std::sin(a));
    }).paint(M_VARNISH, vec3(4.2f, 3.0f, 1.0f));
    m.add(lathe({{0.0f, 0.0f}, {0.011f, 0.0f}, {0.011f, -0.05f}, {0.0f, -0.05f}}, 14).paint(M_PAPER, vec3(0.45f, 0.30f, 0.12f)), place({0, -0.03f - len, 0}));
    rod(m, {{0, 0, 0}, {0, -0.035f, 0}}, 0.0012f, M_PAPER, kPaper, 0, 4);
    for (int k = 0; k < 44; ++k) {
        const float t = rng.f(), a = way(t), x = rng.range(-0.9f, 0.9f) * w, side = rng.f() < 0.5f ? -1.0f : 1.0f;
        const vec3 along(std::cos(a), 0, std::sin(a)), out = vec3(-along.z, 0, along.x) * side;
        const mat4 p = place(vec3(0, -0.03f - len * t, 0) + along * x + out * 0.0022f, rng.range(0, 6), vec3(1), rng.range(0, 6));
        m.add(ball(0.0026f, 6).paint(M_ENAMEL, vec3(0.02f), -1.0f), p * place({}, 0, {0.8f, 0.8f, 1.5f}));
        m.add(box({0.0052f, 0.0004f, 0.0040f}).paint(M_PAPER, vec3(0.16f, 0.15f, 0.13f)), p * place({0, 0.0016f, -0.002f}, 0.5f));
    }
    return m;
}

Mesh radio() {
    Mesh m = sculpt([](vec3 p) { return sdRoundBox(p, {0.150f, 0.092f, 0.075f}, 0.028f); }, {-0.17f, -0.11f, -0.09f}, {0.17f, 0.11f, 0.09f}, 0.008f).paint(M_ENAMEL, vec3(0.060f, 0.022f, 0.012f));
    Mesh all;
    all.add(m, place({0, 0.092f, 0}));
    for (int k = 0; k < 9; ++k) block(all, {-0.130f, 0.040f + 0.0125f * static_cast<float>(k), 0.070f}, {0.030f, 0.046f + 0.0125f * static_cast<float>(k), 0.0785f}, M_ENAMEL, vec3(0.16f, 0.12f, 0.07f));
    all.add(lathe({{0.0f, 0.004f}, {0.042f, 0.004f}, {0.047f, 0.007f}, {0.050f, 0.0f}}, 28).paint(M_ENAMEL, vec3(0.42f, 0.36f, 0.24f)), place({0.088f, 0.112f, 0.074f}, 0, vec3(1), PI / 2));
    rod(all, {{0.088f, 0.112f, 0.081f}, {0.112f, 0.138f, 0.081f}}, 0.0016f, M_ENAMEL, vec3(0.35f, 0.03f, 0.02f), 0, 5);
    for (float x : {0.062f, 0.114f}) all.add(lathe({{0.0f, 0.016f}, {0.012f, 0.014f}, {0.015f, 0.0f}}, 14).paint(M_ENAMEL, vec3(0.30f, 0.24f, 0.15f)), place({x, 0.040f, 0.074f}, 0, vec3(1), PI / 2));
    return all;
}

Mesh extinguisher() {
    const vec3 brass(1.05f, 0.62f, 0.24f);
    Mesh m;
    m.add(lathe({{0.0f, 0.60f}, {0.022f, 0.60f}, {0.034f, 0.585f}, {0.034f, 0.56f}, {0.050f, 0.545f}, {0.080f, 0.515f}, {0.088f, 0.48f}, {0.088f, 0.02f}, {0.082f, 0.0f}, {0.0f, 0.0f}}, 32).paint(M_STEEL, brass * 1.3f), place({0, 0, 0.10f}));
    rod(m, {{-0.045f, 0.585f, 0.10f}, {-0.045f, 0.625f, 0.10f}, {0.045f, 0.625f, 0.10f}, {0.045f, 0.585f, 0.10f}}, 0.006f, M_STEEL, brass, 0, 8);
    rod(m, {{0.0f, 0.555f, 0.135f}, {0.05f, 0.55f, 0.18f}, {0.095f, 0.44f, 0.185f}, {0.105f, 0.20f, 0.17f}, {0.100f, 0.10f, 0.165f}}, 0.0085f, M_LEATHER, vec3(0.35f), 0, 8);
    block(m, {-0.045f, 0.22f, 0.186f}, {0.045f, 0.36f, 0.191f}, M_PAPER, vec3(0.50f, 0.40f, 0.22f), 0, 0.001f);
    block(m, {-0.03f, 0.10f, -0.0f}, {0.03f, 0.50f, 0.014f}, M_IRON, vec3(1.2f));
    return m;
}

Mesh drips(float wide, float tall, uint32_t seed, vec3 tint) {
    Rng rng(seed * 71 + 2);
    Mesh m;
    const int n = static_cast<int>(wide / 0.05f) + 2;
    for (int k = 0; k < n; ++k) {
        const float x = rng.range(-wide / 2, wide / 2), len = tall * rng.range(0.25f, 1.0f), w = rng.range(0.0015f, 0.0045f);
        std::vector<vec3> way;
        for (int j = 0; j <= 8; ++j) way.push_back({x + 0.004f * noise3(vec3(static_cast<float>(j) * 0.7f, static_cast<float>(k), static_cast<float>(seed))), -len * static_cast<float>(j) / 8, 0.0004f});
        m.add(sheet(8, 1, [&](float u, float v) { const size_t j = static_cast<size_t>(u * 8 + 0.5f); return way[std::min<size_t>(j, 8)] + vec3((0.5f - v) * 2 * w * (1 - 0.5f * u), 0, 0); }).paint(M_ENAMEL, tint, -1.0f));
    }
    return m;
}

Mesh peeling(float wide, float tall, uint32_t seed, vec3 paint, vec3 under) {
    const float s = static_cast<float>(seed) * 9.7f;
    const auto edge = [=](float a) { return 0.5f * (0.72f + 0.30f * noise3(vec3(2.1f * std::cos(a), 2.1f * std::sin(a), s)) + 0.20f * noise3(vec3(6 * std::cos(a), 6 * std::sin(a), s + 4))); };
    const auto at = [=](float a, float r) { return vec3(wide * r * std::cos(a), tall * r * std::sin(a), 0); };
    Mesh m = sheet(6, 56, [=](float u, float v) { return at(2 * PI * v, edge(2 * PI * v) * u) + vec3(0, 0, 0.0008f); }).paint(M_CONCRETE, under, -1.0f);
    // The skin that has not dropped off yet stands away from the wall all round, most of all at the bottom.
    Mesh curl = sheet(5, 112, [=](float u, float v) {
        const float a = 2 * PI * v, lift = (0.35f + 0.65f * ss(0.3f, -0.8f, std::sin(a))) * ss(-0.35f, 0.30f, noise3(vec3(3.1f * std::cos(a), 3.1f * std::sin(a), s + 9)));
        const float in = 0.050f * lift * u, r = edge(a) * 1.02f;
        const vec3 p = at(a, r), way = glm::normalize(vec3(-std::cos(a), -std::sin(a), 0));
        return p + way * in * (1 - 0.45f * u) + vec3(0, 0, 0.0014f + in * (0.30f + 0.75f * u));
    }).smooth().paint(M_PLASTER, paint, -1.0f);
    for (Vertex& v : curl.v) v.tint *= glm::vec4(vec3(1 - 0.35f * ss(0.004f, 0.03f, v.p.z)), 1);
    return m.add(curl);
}

Mesh crumbs(float wide, float deep, int n, uint32_t seed) {
    Rng rng(seed * 19 + 6);
    Mesh m;
    for (int k = 0; k < n; ++k) {
        const float a = rng.range(0, 6.28f), r = std::sqrt(rng.f()) * 0.5f * rng.range(0.3f, 1.0f), s = rng.range(0.0006f, 0.0022f);
        m.add(box({s * 2, s * 1.3f, s * 1.6f}).paint(M_PAPER, vec3(0.42f, 0.26f, 0.11f) * rng.range(0.6f, 1.5f)), place({wide * r * std::cos(a), s * 0.6f, deep * r * std::sin(a)}, rng.range(0, 6)));
    }
    return m;
}
