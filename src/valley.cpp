#include "valley.h"

#include <algorithm>
#include <cmath>

#include <glm/gtc/matrix_transform.hpp>

#include "furniture.h"
#include "ruins.h"
#include "util.h"

using glm::mat4;
using glm::vec2;
using glm::vec3;
using glm::vec4;

namespace {
constexpr float PI = 3.14159265f;

bool within(vec4 r, float x, float z, float more = 0) { return x > r.x - more && x < r.z + more && z > r.y - more && z < r.w + more; }

// The hills either side, from s meters outside the old field walls up to the ridge.
float hill(vec2 p, float side) {
    const float w = p.x < 0 ? 0.0f : 40.0f, far = ss(3, 32, side);
    // Spurs run out into the valley, and hollows go back into the hill.
    const float s = std::max(0.0f, side + far * (17 * noise3(vec3(p.y * 0.021f, w, 1.5f)) + 7 * noise3(vec3(p.y * 0.058f, w, 2.5f)) + 5 * noise3(vec3(p.x * 0.03f, w, p.y * 0.03f))));
    const float ridge = 47 + 15 * noise3(vec3(p.y * 0.0165f, w, 3.5f)) + 5 * noise3(vec3(p.y * 0.05f, w, 4.5f));
    float h = 0.05f * side + ridge * (0.22f * ss(6, 46, s) + 0.78f * ss(30, 112, s));
    // Water has cut its way down between them, narrow at the bottom of each cut.
    const float cut = fbm(vec3(p.y * 0.036f + 0.35f * noise3(vec3(p.x * 0.028f, w, p.y * 0.028f)), p.x * 0.010f, w + 5.5f), 2);
    const float v = 1 - std::min(1.0f, std::abs(cut) * 4.2f);
    h -= 6.0f * v * v * ss(10, 48, s) * (1 - 0.55f * ss(84, 112, s));
    h += far * (2.4f * fbm(vec3(p.x * 0.047f, w + 6.5f, p.y * 0.047f), 4) + 0.55f * fbm(vec3(p.x * 0.21f, w + 7.5f, p.y * 0.21f), 3));
    return h;
}
}  // namespace

float pathX(float z) { return 0.55f * std::sin(z * 0.16f) + 0.6f * ss(20, 40, z); }

float broadGround(vec2 p) {
    float h = 0.14f * fbm(vec3(p.x * 0.22f, 3.0f, p.y * 0.22f), 3);
    h += -0.42f * ss(9, 27, p.y);                          // down to the dam
    h += 0.02f * std::max(0.0f, -6.0f - p.y);              // up toward Main Street
    h += 0.09f * std::min(std::pow(std::abs(p.x) / 11.0f, 2.0f), 4.0f);  // banks either side
    const float side = std::max(0.0f, std::abs(p.x) - 13.0f), up = std::max(0.0f, -31.0f - p.y);
    h += 0.075f * up;                                      // Main Street, uphill to the north
    h += 0.9f * fbm(vec3(p.x * 0.05f, 9, p.y * 0.05f), 3) * ss(0, 25, std::max(side, up));
    if (side > 0) h += hill(p, side);
    h -= 0.05f * std::exp(-std::pow((p.x - pathX(p.y)) / 0.9f, 2.0f)) * ss(4, 8, std::abs(p.y));
    const float d = std::max(std::abs(p.x), std::abs(p.y));
    return h * ss(3.6f, 6.5f, d);
}

void tintGround(Mesh& ground, float shore) {
    for (Vertex& v : ground.v) {
        const float y = v.p.y - shore - 1.6f * noise3(vec3(v.p.x * 0.05f, 7, v.p.z * 0.05f));
        const float dry = ss(0.0f, 2.0f, y), band = ss(-5.5f, -1.0f, y) * (1 - dry), steep = ss(0.90f, 0.72f, v.n.y);
        vec3 c = glm::mix(vec3(1), vec3(1.75f, 1.70f, 1.58f), band * (0.75f + 0.25f * noise3(v.p * 0.3f)));
        c = glm::mix(c, vec3(0.62f, 0.50f, 0.38f), dry);
        c *= glm::mix(1.0f, 0.72f, steep * (1 - dry));  // where it is steep the silt has slid, and the wet clay shows
        c *= 1.0f + 0.22f * fbm(vec3(v.p.x * 0.09f, 3, v.p.z * 0.09f), 3);
        v.tint = vec4(c, v.tint.a);
    }
}

Mesh farGround(const Valley& v, vec4 near) {
    const vec2 size = v.hi - v.lo;
    Mesh m = sheet(static_cast<int>(size.y / 1.6f), static_cast<int>(size.x / 1.6f), [&](float a, float b) {
        const vec2 p = v.lo + vec2(b, a) * size;
        return vec3(p.x, v.height(p) - (within(near, p.x, p.y, -2) ? 0.6f : 0.0f), p.y);
    });
    std::vector<uint32_t> kept;  // nothing of it in the middle, where there are pools and cellars
    for (size_t k = 0; k < m.i.size(); k += 3) {
        const auto inner = [&](size_t c) { return within(near, m.v[m.i[k + c]].p.x, m.v[m.i[k + c]].p.z, -3); };
        if (!inner(0) || !inner(1) || !inner(2)) kept.insert(kept.end(), {m.i[k], m.i[k + 1], m.i[k + 2]});
    }
    m.i = kept;
    m.paint(M_MUD);
    tintGround(m, v.shore);
    return m;
}

void woods(Mesh& m, const Valley& v, int trees, uint32_t seed) {
    Rng rng(seed);
    for (int k = 0; k < trees; ++k) {
        const float x = rng.range(v.lo.x + 2, v.hi.x - 2), z = rng.range(v.lo.y + 2, v.hi.y - 2), roll = rng.f();
        const uint32_t id = rng.next();
        const float y = v.height({x, z}), edge = y - v.shore - 1.6f * noise3(vec3(x * 0.05f, 7, z * 0.05f));
        // The town keeps its own slope open, down to where the shore was.
        if (x < 0 && std::abs(z - v.village) < 66 + 6 * noise3(vec3(z * 0.1f, 1, 1)) && roll < 0.93f) continue;
        if (edge < 0.8f || (edge < 5 && roll < 0.5f)) continue;
        Rng own(id);
        const float stand = noise3(vec3(x * 0.03f, 21, z * 0.03f));  // pines keep together, and so do the oaks
        if (stand + own.range(-0.35f, 0.35f) > -0.05f) {
            const float high = own.range(5.0f, 9.5f) * (1.15f + 0.45f * stand) * ss(-1, 5, edge);
            m.add(conifer(high, high * own.range(0.15f, 0.25f), own), place({x, y - 0.3f, z}, own.range(0, 6), vec3(1), own.range(-0.05f, 0.05f), own.range(-0.05f, 0.05f)));
        } else {
            Mesh bare;  // November: no leaves
            drownedTree(bare, {0, 0, 0}, glm::normalize(vec3(own.range(-0.1f, 0.1f), 1, own.range(-0.1f, 0.1f))), own.range(0.15f, 0.24f), own.range(3.6f, 5.4f), 2, own.next());
            for (Vertex& q : bare.v) q.tint = vec4(0.50f, 0.47f, 0.44f, 0.2f);
            m.add(bare, glm::translate(mat4(1), vec3(x, y - 0.2f, z)));
        }
    }
}

void lakeBed(Mesh& m, const Valley& v, uint32_t seed) {
    Rng rng(seed);
    const auto on = [&](float x, float z, float sink = 0) { return vec3(x, v.height({x, z}) - sink, z); };
    // Most of it lies near: what is a hundred meters off nobody can make out.
    const auto somewhere = [&](float reach) {
        for (;;) {
            const float side = rng.f() < 0.5f ? -1.0f : 1.0f, x = side * (10 + reach * std::pow(rng.f(), 1.7f)), z = rng.range(v.lo.y * 0.75f, v.hi.y - 3);
            if (!within(v.kept, x, z) && x > v.lo.x + 2 && x < v.hi.x - 2) return vec2(x, z);
        }
    };
    // They cut every tree in the valley before they let the water in.
    for (int k = 0; k < 620; ++k) {
        const vec2 q = somewhere(84);
        const float r = rng.range(0.14f, 0.42f), high = rng.range(0.25f, 0.75f);
        if (v.height(q) > v.shore - 0.5f || noise3(vec3(q.x * 0.035f, 31, q.y * 0.035f)) < -0.25f) continue;
        m.add(lathe({{r * 1.9f, -0.2f}, {r * 1.25f, high * 0.25f}, {r, high * 0.6f}, {r * 0.97f, high}, {0.0f, high + 0.03f}}, 8).grain(Mesh::Up).paint(M_BARK, vec3(rng.range(0.55f, 0.90f)), 0.4f),
              place(on(q.x, q.y, 0.05f), rng.range(0, 6), vec3(1, 1, rng.range(0.8f, 1.1f)), rng.range(-0.12f, 0.12f), rng.range(-0.12f, 0.12f)));
        if (std::abs(q.x) < 45) bareRoots(m, on(q.x, q.y), r * 1.1f, 4 + k % 3, 5, seed * 977 + static_cast<uint32_t>(k));
    }
    for (int k = 0; k < 520; ++k) {
        const vec2 q = somewhere(80);
        const float s = 0.12f + 1.0f * std::pow(rng.f(), 3.5f), g = rng.range(0.55f, 0.95f);
        m.add(stoneBlock(vec3(s * rng.range(1, 1.7f), s * rng.range(0.6f, 1), s * rng.range(1, 1.5f)), 0.75f, s * 0.25f, rng.next(), s > 0.6f ? 6 : 3).paint(M_STONE, vec3(g), 0.6f), place(on(q.x, q.y, -s * 0.10f), rng.range(0, 6), vec3(1), rng.range(-0.2f, 0.2f), rng.range(-0.2f, 0.2f)));
    }
    // Trunks that floated until they were full, and lay down where they were.
    for (int k = 0; k < 90; ++k) {
        const vec2 q = somewhere(60);
        const float a = rng.range(0, 6.28f), len = rng.range(2.0f, 7.0f), r = rng.range(0.08f, 0.20f);
        std::vector<vec3> way;
        for (int s = 0; s <= 4; ++s) way.push_back(on(q.x + std::cos(a) * len * (s / 4.0f - 0.5f), q.y + std::sin(a) * len * (s / 4.0f - 0.5f)) + vec3(0, r * (0.5f + 0.25f * (s % 2)), 0));
        m.add(tube(way, {r, r * 0.92f, r * 0.8f, r * 0.7f, r * 0.55f}, 7).paint(M_BARK, vec3(rng.range(0.55f, 0.85f)), 0.5f));
    }
    // Field walls. They run straight up over everything, the way they do in this country.
    for (int k = 0; k < 9; ++k) {
        const float side = k % 2 ? 1.0f : -1.0f, z0 = glm::mix(v.lo.y * 0.6f, v.hi.y - 12, (k + 0.5f) / 9.0f) + rng.range(-5, 5), along = rng.range(-0.22f, 0.22f), end = rng.range(44, 82);
        for (float d = 14; d < end; d += 0.78f) {
            const float x = side * d, z = z0 + along * (d - 14) + 0.5f * noise3(vec3(d * 0.1f, k, 0));
            if (within(v.kept, x, z) || x < v.lo.x || x > v.hi.x || v.height({x, z}) > v.shore + 6) continue;
            const float up = noise3(vec3(d * 0.13f, k, 8));
            const int courses = up < -0.45f ? 0 : up < 0.05f ? 1 : 2;
            for (int c = 0; c < courses; ++c)
                m.add(stoneBlock({rng.range(0.7f, 0.95f), 0.40f, rng.range(0.5f, 0.75f)}, 0.5f, 0.09f, rng.next(), d < 34 ? 5 : 3).paint(M_STONE, vec3(rng.range(0.6f, 0.95f)), 0.6f), place(on(x, z) + vec3(0, 0.10f + 0.36f * c, 0), rng.range(-0.3f, 0.3f), vec3(1), 0, rng.range(-0.12f, 0.12f)));
            if (courses == 0 && rng.f() < 0.8f) m.add(stoneBlock({0.6f, 0.36f, 0.5f}, 0.6f, 0.09f, rng.next(), 3).paint(M_STONE, vec3(0.8f), 0.6f), place(on(x, z + rng.range(-1.2f, 1.2f)) + vec3(0, 0.05f, 0), rng.range(0, 6)));
        }
    }
    // Snags: the ones they missed.
    for (int k = 0; k < 34; ++k) {
        const vec2 q = somewhere(74);
        if (v.height(q) > v.shore - 1) continue;
        const float r = rng.range(0.20f, 0.38f);
        drownedTree(m, on(q.x, q.y, 0.3f), glm::normalize(vec3(rng.range(-0.2f, 0.2f), 1, rng.range(-0.2f, 0.2f))), r, r * rng.range(7, 10), std::abs(q.x) < 40 ? 3 : 2, rng.next());
    }
    // And by the edge of where people went: boards, stones, weed, the same as everywhere.
    for (int k = 0; k < 260; ++k) {
        const vec2 q = somewhere(26);
        const float s = 0.06f + 0.30f * std::pow(rng.f(), 4.0f);
        m.add(stoneBlock(vec3(s * rng.range(1, 1.7f), s * rng.range(0.6f, 1), s * rng.range(1, 1.5f)), 0.75f, s * 0.25f, rng.next(), 3).paint(M_STONE, vec3(rng.range(0.55f, 0.95f)), 0.75f), place(on(q.x, q.y, -s * 0.12f), rng.range(0, 6)));
    }
    for (int k = 0; k < 110; ++k) {
        const vec2 q = somewhere(26);
        m.add(stoneBlock({rng.range(0.6f, 2.8f), 0.045f, rng.range(0.10f, 0.24f)}, 0.25f, 0.008f, rng.next(), 3).paint(M_WOOD, kGrayWood * rng.range(0.6f, 1.2f), 0.8f), place(on(q.x, q.y) + vec3(0, 0.03f, 0), rng.range(0, 6.3f), vec3(1), rng.range(-0.05f, 0.05f), rng.range(-0.08f, 0.08f)));
    }
    for (int k = 0; k < 420; ++k) {
        const vec2 q = somewhere(24);
        const float a = rng.range(0, 6.28f), len = rng.range(0.4f, 1.5f);
        std::vector<vec3> way;
        for (int s = 0; s <= 5; ++s) {
            const float t = s / 5.0f - 0.5f, aa = a + 1.4f * noise3(vec3(k, t * 2, 0));
            way.push_back(on(q.x + std::cos(aa) * t * len, q.y + std::sin(aa) * t * len) + vec3(0, 0.02f + 0.02f * rng.f(), 0));
        }
        m.add(ribbon(way, rng.range(0.03f, 0.08f), {-std::sin(a), 0, std::cos(a)}, 7000 + k).paint(M_WEED, vec3(rng.range(0.6f, 1.0f)), 0.95f));
    }
}

void newHarken(Mesh& m, std::vector<vec4>& lights, const Valley& v, uint32_t seed) {
    Rng rng(seed);
    const int kHouses = 19;
    int lit = 0;
    for (int k = 0; k < kHouses; ++k) {
        const float z = v.village - 57 + k * 114.0f / (kHouses - 1) + rng.range(-1.8f, 1.8f);
        // Each stands where its slope tops out, or as near to it as its neighbor lets it.
        float x = v.lo.x + 14, best = -1e9f;
        for (float t = v.lo.x + 14; t < -74; t += 2) {
            const float score = v.height({t, z}) + 0.16f * t;
            if (score > best) best = score, x = t;
        }
        x += (k % 3) * 4.0f;
        const bool diner = k == 11;
        const float w = diner ? 11.0f : rng.range(6.5f, 9.5f), d = rng.range(6.0f, 8.0f), wall = diner ? 3.0f : rng.f() < 0.5f ? 5.4f : 3.4f, peak = diner ? 0.5f : rng.range(2.2f, 3.6f), yaw = PI / 2 + rng.range(-0.35f, 0.35f);
        const mat4 at = place({x, v.height({x + 4, z}) - 0.2f, z}, yaw);
        const bool gable = rng.f() < 0.5f;
        const vec3 paint = vec3(rng.range(0.55f, 1.15f)) * vec3(1.0f, 0.98f, 0.93f), roof(0.28f);
        Mesh h;  // the front faces +z, down into the valley
        h.add(box({w, wall + 3, d}).paint(M_WOOD, paint, 0.3f), place({0, wall / 2 - 1.5f, 0}));
        if (gable) {
            slab(h, {-w / 2 - 0.3f, wall - 0.1f, -d / 2 - 0.4f}, {w / 2 + 0.3f, peak + 0.1f, 0}, {0, 0, d + 0.8f}, 0.2f, M_WOOD, roof);
            slab(h, {w / 2 + 0.3f, wall - 0.1f, -d / 2 - 0.4f}, {-w / 2 - 0.3f, peak + 0.1f, 0}, {0, 0, d + 0.8f}, 0.2f, M_WOOD, roof);
            for (int s = 0; s < 7; ++s) h.add(box({w * (1 - s / 7.0f), peak / 7 + 0.02f, d}).paint(M_WOOD, paint, 0.3f), place({0, wall + peak * (s + 0.4f) / 7, 0}));
        } else {
            slab(h, {-w / 2 - 0.4f, wall - 0.1f, d / 2 + 0.3f}, {w + 0.8f, 0, 0}, {0, peak + 0.1f, -d / 2 - 0.3f}, 0.2f, M_WOOD, roof);
            slab(h, {-w / 2 - 0.4f, wall - 0.1f, -d / 2 - 0.3f}, {w + 0.8f, 0, 0}, {0, peak + 0.1f, d / 2 + 0.3f}, 0.2f, M_WOOD, roof);
            for (int s = 0; s < 7; ++s) h.add(box({w, peak / 7 + 0.02f, d * (1 - s / 7.0f)}).paint(M_WOOD, paint, 0.3f), place({0, wall + peak * (s + 0.4f) / 7, 0}));
        }
        h.add(box({0.7f, 1.8f, 0.7f}).paint(M_STONE, vec3(0.55f, 0.42f, 0.38f)), place({w * 0.22f, wall + peak + 0.2f, -0.3f}));
        const int across = diner ? 5 : 3, floors = wall > 5 ? 2 : 1;
        const int on = diner ? 2 : (k * 7 + 3) % 19 < 11 ? static_cast<int>(rng.next() % (across * floors)) : -1;
        for (int f = 0; f < floors; ++f)
            for (int c = 0; c < across; ++c) {
                const vec3 p((c - (across - 1) / 2.0f) * w / across, 1.75f + 2.6f * f, d / 2 + 0.02f);
                const bool now = diner || f * across + c == on;
                h.add(box({diner ? 1.7f : 0.95f, 1.35f, 0.05f}).paint(now ? M_GLOW : M_VOID, vec3(1.0f, 0.62f, 0.28f), now ? 0.10f : 0.0f), place(p));
                if (f * across + c == on && lit < 14) lights.push_back(vec4(vec3(at * vec4(p + vec3(0, 0, 0.1f), 1)), 0.0f)), ++lit;
            }
        if (diner) {
            const vec3 p(w * 0.36f, wall + 1.7f, d / 2 - 0.5f);
            beam(h, {p.x, wall, p.z}, {p.x, p.y + 0.7f, p.z}, 0.08f, M_IRON, vec3(0.6f));
            h.add(box({2.6f, 1.0f, 0.15f}).paint(M_GLOW, vec3(1.0f, 0.12f, 0.06f), 0.16f), place(p));
            lights.push_back(vec4(vec3(at * vec4(p + vec3(0, 0, 0.2f), 1)), 1.0f));
        }
        m.add(h, at);
    }
}

void deadPole(Mesh& m, const mat4& at, float high, Rng& rng) {
    Mesh p;
    const bool snapped = rng.f() < 0.2f;
    const float top = snapped ? high * rng.range(0.45f, 0.7f) : high;
    p.add(tube({{0, 0, 0}, {0.03f, top * 0.5f, 0}, {0, top, 0}}, {0.15f, 0.125f, 0.10f}, 10).paint(M_WOOD, vec3(0.72f), 0.6f));
    if (snapped) {
        for (int k = 0; k < 6; ++k) beam(p, {0.05f * std::cos(k * 1.05f), top - 0.1f, 0.05f * std::sin(k * 1.05f)}, {0.07f * std::cos(k * 1.05f), top + rng.range(0.1f, 0.5f), 0.07f * std::sin(k * 1.05f)}, 0.018f, M_WOOD, vec3(0.9f), 0.5f);
    } else {
        for (float y : {high - 0.4f, high - 1.05f}) {
            const float droop = rng.f() < 0.3f ? rng.range(-0.5f, 0.5f) : rng.range(-0.05f, 0.05f);
            const vec3 a(-1.02f, y - droop, 0.11f), b(1.02f, y + droop, 0.11f);
            beam(p, a, b, 0.062f, M_WOOD, vec3(0.7f));
            for (float t : {0.05f, 0.28f, 0.72f, 0.95f})
                if (rng.f() < 0.55f) p.add(lathe({{0.0f, 0.13f}, {0.03f, 0.11f}, {0.045f, 0.06f}, {0.03f, 0.0f}}, 10).paint(M_GLASS, vec3(1.2f, 1.5f, 1.4f)), place(glm::mix(a, b, t) + vec3(0, 0.05f, 0)));
                else p.add(tube({glm::mix(a, b, t), glm::mix(a, b, t) + vec3(0, 0.17f, 0)}, {0.012f}, 5).paint(M_IRON, vec3(0.7f), 0.5f));  // only the pin
            for (int j = 0; j < 5; ++j) hangWeed(p, glm::mix(a, b, rng.f()) - vec3(0, 0.05f, 0), rng.range(0.3f, 1.3f), 0.045f, rng.next());
        }
    }
    m.add(p, at);
}

// Five flights, back and forth, carried on the ribs.
vec3 damStair(Mesh& m, vec3 o, float foot, bool close) {
    const float kRise = 0.2f, kRun = 0.3f;
    const auto out = [&](float y) { return o.z + 44.6f + (y - o.y) * 0.16f - 1.45f; };  // the face leans back, and the stair with it
    const vec3 wall(0.9f);
    float x = o.x + 2.4f, y = foot + 0.06f;
    for (int f = 0; f < 5; ++f) {
        const float way = f % 2 ? -1.0f : 1.0f, z = out(y), x0 = x, y0 = y, wide = 1.5f;
        const int steps = f < 4 ? 49 : 27;
        const float x1 = x0 + way * kRun * steps, y1 = y0 + kRise * steps;
        if (close)
            for (int k = 0; k < steps; ++k) m.add(stoneBlock({0.36f, 0.24f, 1.3f}, 0.1f, 0.012f, 900 + f * 50 + k, f == 0 ? 4 : 2).paint(M_CONCRETE, wall, 0.8f), place({x0 + way * kRun * k, y0 + kRise * k, z}));
        else
            slab(m, {x0, y0 - 0.1f, z - 0.65f}, {x1 - x0, y1 - y0, 0}, {0, 0, 1.3f}, 0.2f, M_CONCRETE, wall);
        x = x1, y = y1;
        for (float side : {-0.62f, 0.62f}) beam(m, {x0, y0 - 0.22f, z + side}, {x, y - 0.22f, z + side}, 0.11f, M_CONCRETE, vec3(0.8f), 0.8f);
        // Where one flight stops, a landing reaches back to where the next one starts.
        const float reach = out(y) - z, rail = z - 0.62f, corner = x + way * (wide - 0.2f);
        m.add(box({wide, 0.22f, 1.3f + reach}).paint(M_CONCRETE, wall, 0.7f), place({x + way * (wide / 2 - 0.15f), y - 0.02f, z + reach / 2}));
        beam(m, {x + way * 0.6f, y - 0.1f, z}, {x + way * 0.6f, y - 1.9f, out(y - 1.9f) + 1.45f}, 0.10f, M_CONCRETE, vec3(0.8f), 0.7f);
        for (float up : {0.62f, 1.07f}) m.add(tube({{x0, y0 + up, rail}, {x, y + up, rail}, {corner, y + up, rail}, {corner, y + up, rail + 1.2f + reach}}, {0.022f}, 7).paint(M_IRON, vec3(0.8f), 0.6f));
        std::vector<vec3> posts{{corner, y, rail}, {corner, y, rail + 1.2f + reach}};
        for (int k = 0; k <= steps; k += 5) posts.push_back({x0 + way * kRun * k, y0 + kRise * k, rail});
        for (vec3 p : posts) m.add(tube({p - vec3(0, 0.1f, 0), p + vec3(0, 1.07f, 0)}, {0.02f}, 6).paint(M_IRON, vec3(0.8f), 0.6f));
        if (f < 4) x += way * 0.15f;
    }
    return {x, y, out(y)};
}

vec3 damTop(Mesh& m, vec3 o, vec3 stairTop, bool close) {
    const float crest = 44.4f, back = 44.6f + crest * 0.16f, front = back - 1.0f, step = stairTop.y - o.y;
    const mat4 at = glm::translate(mat4(1), o);
    Mesh t;
    t.add(box({260, 0.9f, 1.4f}).paint(M_CONCRETE, vec3(0.9f), 0.4f), place({0, crest, back + 0.3f}));
    for (float x = -120; x <= 120; x += 7.5f) t.add(box({1.5f, 60, 1.6f}).paint(M_CONCRETE, vec3(close ? 0.8f : 0.24f), close ? 0.6f : -1.0f), place({x + 3.5f, crest - 30.4f, back - 30 * 0.16f + 0.1f}, 0, vec3(1), 0.1587f));
    for (float x = -60; x <= 60; x += 2.5f) beam(t, {x, crest, back - 0.2f}, {x, crest + 1.5f, back - 0.2f}, 0.05f, M_IRON, vec3(0.6f));
    beam(t, {-60, crest + 1.45f, back - 0.2f}, {60, crest + 1.45f, back - 0.2f}, 0.05f, M_IRON, vec3(0.6f));
    t.add(box({6.5f, 5.5f, 5.0f}).paint(M_CONCRETE, vec3(0.8f), 0.4f), place({12.5f, crest + 2.6f, back + 1.5f}));
    slab(t, {8.8f, crest + 5.2f, back - 1.5f}, {3.7f, 2.0f, 0}, {0, 0, 6}, 0.15f, M_WOOD, vec3(0.3f));
    slab(t, {16.2f, crest + 5.2f, back - 1.5f}, {-3.7f, 2.0f, 0}, {0, 0, 6}, 0.15f, M_WOOD, vec3(0.3f));
    // The stair comes out at its door, and the lamp hangs beside it.
    t.add(box({6.0f, 0.22f, 2.6f}).paint(M_CONCRETE, vec3(0.85f), 0.6f), place({12.6f, step - 0.02f, front - 0.9f}));
    t.add(box({1.0f, 2.1f, 0.10f}).paint(M_WOOD, vec3(0.35f, 0.42f, 0.36f), 0.3f), place({12.2f, step + 1.12f, front - 0.02f}));
    beam(t, {10.9f, crest + 2.75f, front}, {10.9f, crest + 2.75f, front - 0.4f}, 0.03f, M_IRON, vec3(0.6f));
    m.add(t, at);
    return o + vec3(10.9f, crest + 2.5f, front - 0.4f);
}
