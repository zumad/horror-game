// What is left standing in Harken: houses, chimneys, and what was in them.
#include "ruins.h"

#include <algorithm>
#include <cmath>

#include <glm/gtc/matrix_transform.hpp>

#include "furniture.h"

using glm::mat4;
using glm::vec2;
using glm::vec3;
using glm::vec4;

namespace {
constexpr float PI = 3.14159265f;
// Boards come off in patches, not one by one.
bool gone(vec3 p, float seed, float lost) { return lost > 0 && 0.5f + 0.75f * noise3(p * 0.33f + vec3(seed)) + 0.25f * noise3(p * 1.7f + vec3(seed)) < lost; }
}  // namespace

// Which way a sawyer would have cut it.
Mesh::Grain grainOf(vec3 d) {
    const vec3 a = glm::abs(d);
    return a.y > std::max(a.x, a.z) ? Mesh::Up : a.z > a.x ? Mesh::Deep : Mesh::Across;
}

// A board or a wall panel spanned by two edges.
void slab(Mesh& m, vec3 corner, vec3 u, vec3 v, float thick, Material mat, vec3 tint, float wet) {
    const vec3 n = glm::normalize(glm::cross(u, v)) * thick;
    mat4 t(glm::vec4(u, 0), glm::vec4(v, 0), glm::vec4(n, 0), glm::vec4(corner + (u + v) * 0.5f, 1));
    m.add(box({1, 1, 1}).paint(mat, tint, wet).grain(grainOf(glm::length(u) > glm::length(v) ? u : v)), t);
}
void beam(Mesh& m, vec3 a, vec3 b, float r, Material mat, vec3 tint, float wet) {
    m.add(tube({a, b}, {r}, 4).paint(mat, tint, wet).grain(grainOf(b - a)));
}
// A frame with boards on it, twenty-nine years under water.
Mesh house(const House& h, uint32_t seed) {
    Mesh m;
    Rng rng(seed);
    const float s = static_cast<float>(seed) * 0.37f, X = h.w / 2, Z = h.d / 2;
    m.add(stoneBlock({h.w + 0.4f, 0.7f, h.d + 0.4f}, 0.1f, 0.05f, seed, 8).paint(M_STONE, vec3(0.75f), 0.7f), place({0, 0.05f, 0}));
    m.add(box({h.w + 0.24f, 3.2f, h.d + 0.24f}).paint(M_STONE, vec3(0.42f), 0.7f), place({0, -1.7f, 0}));  // on a slope, the cellar shows
    const float y0 = 0.35f;
    auto side = [&](vec3 from, vec3 along, float length, bool gable) {
        const int n = static_cast<int>(length / 0.42f);
        const vec3 out = glm::cross(along, vec3(0, 1, 0));
        for (int k = 0; k < n; ++k) {
            const float t = (k + 0.5f) / n, x = t * length;
            float top = h.wall;
            if (gable) top += h.roof * (1 - std::abs(2 * t - 1));
            // Openings, evenly spaced, the way a carpenter would.
            const float slot = length / h.windows, inSlot = std::fmod(x, slot) / slot;
            const bool open = std::abs(inSlot - 0.5f) < 0.45f / slot;
            const vec3 foot = from + along * (x - length / (2.0f * n));
            auto board = [&](float a, float b) {
                if (b - a < 0.1f) return;
                const vec3 mid = foot + vec3(0, (a + b) / 2, 0);
                if (gone(mid, s, h.wallsLost)) return;
                const float g = rng.range(0.75f, 1.15f), slip = rng.f() < 0.07f ? rng.range(-0.5f, 0.0f) : 0.0f;
                slab(m, foot + vec3(0, y0 + a + slip, 0) + out * 0.03f, along * (length / n * 0.94f) + vec3(0, rng.range(-0.02f, 0.02f), 0), vec3(0, b - a, 0), 0.035f, M_WOOD, h.paint * g);
            };
            if (open) {
                board(0, h.wall * 0.30f);
                board(h.wall * 0.80f, top);
            } else {
                board(0, top);
            }
        }
    };
    side({-X, 0, Z}, {1, 0, 0}, h.w, true);
    side({X, 0, -Z}, {-1, 0, 0}, h.w, true);
    side({X, 0, Z}, {0, 0, -1}, h.d, false);
    side({-X, 0, -Z}, {0, 0, 1}, h.d, false);
    // The frame.
    for (float sx : {-1.0f, 1.0f})
        for (float z = -Z; z <= Z + 0.01f; z += h.d / 3) {
            beam(m, {sx * X * 0.97f, 0, z * 0.98f}, {sx * X * 0.97f, y0 + h.wall, z * 0.98f}, 0.11f, M_WOOD, kDarkWood);
            beam(m, {sx * X * 0.97f, y0 + h.wall * 0.55f, z * 0.98f}, {sx * X * 0.4f, y0 + h.wall, z * 0.98f}, 0.06f, M_WOOD, kDarkWood);
        }
    const vec3 ridge(0, y0 + h.wall + h.roof, 0);
    const int rafters = std::max(3, static_cast<int>(h.d / 0.9f));
    for (int k = 0; k <= rafters; ++k) {
        const float z = -Z + h.d * k / rafters;
        for (float sx : {-1.0f, 1.0f}) {
            if (gone({sx * 3, 9, z}, s + 5, h.roofLost * 0.55f)) continue;
            beam(m, {sx * (X + 0.25f), y0 + h.wall - 0.1f, z}, ridge + vec3(0, 0, z), 0.07f, M_WOOD, kDarkWood);
        }
    }
    beam(m, ridge + vec3(0, 0, -Z), ridge + vec3(0, 0, Z), 0.09f, M_WOOD, kDarkWood);
    const float slope = std::sqrt(X * X + h.roof * h.roof);
    const int rows = static_cast<int>(slope / 0.5f), cols = std::max(2, static_cast<int>(h.d / 1.6f));
    for (float sx : {-1.0f, 1.0f})
        for (int r = 0; r < rows; ++r)
            for (int c = 0; c < cols; ++c) {
                const float a = static_cast<float>(r) / rows, z = -Z - 0.2f + (h.d + 0.4f) * c / cols;
                const vec3 low = glm::mix(vec3(sx * (X + 0.3f), y0 + h.wall, z), ridge + vec3(0, 0, z), a) + vec3(0, 0.08f, 0);
                if (gone(low, s + 11, h.roofLost)) continue;
                slab(m, low, vec3(0, 0, (h.d + 0.4f) / cols), (ridge + vec3(0, 0.08f, z) - vec3(sx * (X + 0.3f), y0 + h.wall + 0.08f, z)) / static_cast<float>(rows) * 1.06f, 0.04f, M_WOOD, kDarkWood * rng.range(0.7f, 1.1f));
            }
    if (h.tower > 0) {
        const float t = 1.55f, z = Z + t * 0.6f;
        for (int k = 0; k < 4; ++k) {
            const mat4 at = glm::translate(mat4(1), vec3(0, y0, z)) * glm::rotate(mat4(1), k * PI / 2, vec3(0, 1, 0));
            Mesh f;
            const float shaft = h.tower * 0.72f;
            for (int b = 0; b < 8; ++b) {
                const float x = -t + b * t / 4;
                if (!gone(vec3(x, 3, k * 5.0f), s + 20, h.wallsLost * 0.8f)) slab(f, {x, 0, t}, {t / 4 * 0.95f, 0, 0}, {0, shaft, 0}, 0.04f, M_WOOD, kGrayWood * rng.range(0.8f, 1.1f));
            }
            // The belfry: four posts and nothing hanging in it.
            beam(f, {t * 0.92f, 0, t * 0.92f}, {t * 0.92f, h.tower, t * 0.92f}, 0.14f, M_WOOD, kDarkWood);
            slab(f, {-t, h.tower, t}, {2 * t, 0, 0}, {0, 0.35f, 0}, 0.1f, M_WOOD, kGrayWood);
            slab(f, {-t * 1.08f, h.tower + 0.35f, t * 1.08f}, {t * 1.08f, 2.4f, -t * 1.08f}, {t * 1.08f, -2.4f, t * 1.08f}, 0.05f, M_WOOD, kDarkWood);
            m.add(f, at);
        }
    }
    return m;
}

// ---------------------------------------------------------------- near enough to see the nails

namespace {
float topAt(float x, float length, float high, float peak) { return high + peak * (1 - std::abs(2 * x / length - 1)); }

// One wall. Runs along +x from the origin and faces +z, with its inner face on z = 0.
Mesh frameWall(float length, float high, float peak, const std::vector<Opening>& open, const Framed& f, uint32_t seed) {
    Mesh m;
    Rng rng(seed);
    const float s = static_cast<float>(seed) * 0.61f, lap = 0.125f;
    // What is left of a course of boards between the openings.
    const auto spans = [&](float y, float a, float b) {
        std::vector<vec2> out{{a, b}};
        for (const Opening& o : open) {
            if (y < o.y0 || y > o.y1) continue;
            std::vector<vec2> next;
            for (vec2 r : out) {
                if (o.x0 > r.x) next.push_back({r.x, std::min(r.y, o.x0)});
                if (o.x1 < r.y) next.push_back({std::max(r.x, o.x1), r.y});
            }
            out = next;
        }
        return out;
    };
    for (float y = -0.10f; y < high + peak - 0.05f; y += lap) {
        const float in = y > high ? length / 2 * (y - high) / std::max(peak, 0.01f) : 0.0f;
        for (vec2 r : spans(y + lap / 2, in, length - in))
            for (float x = r.x; x < r.y - 0.02f;) {
                float len = rng.range(1.0f, 2.7f);
                if (r.y - x - len < 0.35f) len = r.y - x;
                const vec3 mid(x + len / 2, y + lap / 2, 0.142f);
                const float bare = f.fresh ? 0.0f : glm::smoothstep(0.15f, -0.25f, noise3(vec3(mid.x * 1.3f, mid.y * 2.1f, s)) + 0.5f * noise3(vec3(mid.x * 5, mid.y * 7, s)));
                if (!gone({mid.x * 1.2f, mid.y * 2.4f, s}, s, f.lost)) {
                    const bool loose = rng.f() < 0.05f;
                    const float g = rng.range(0.78f, 1.12f);
                    m.add(box({len - 0.006f, lap + 0.022f, 0.016f}).paint(M_WOOD, glm::mix(f.paint, kGrayWood, bare) * g, 0.55f),
                          place(mid - vec3(0, loose ? 0.05f : 0, loose ? -0.015f : 0), 0, vec3(1), -0.13f, loose ? rng.range(-0.05f, 0.05f) : rng.range(-0.003f, 0.003f)));
                }
                x += len;
            }
    }
    // The frame behind them.
    const int studs = std::max(2, static_cast<int>(length / 0.58f + 0.5f));
    for (int k = 0; k <= studs; ++k) {
        const float x = glm::mix(0.05f, length - 0.05f, static_cast<float>(k) / studs), top = topAt(x, length, high, peak);
        float y = -0.1f;
        std::vector<Opening> cut;
        for (const Opening& o : open)
            if (x > o.x0 && x < o.x1) cut.push_back(o);
        std::sort(cut.begin(), cut.end(), [](const Opening& a, const Opening& b) { return a.y0 < b.y0; });
        const auto stud = [&](float a, float b) {
            if (b - a > 0.05f) m.add(box({0.05f, b - a, 0.10f}).paint(M_WOOD, kDarkWood * rng.range(0.8f, 1.1f), 0.6f).grain(Mesh::Up), place({x, (a + b) / 2, 0.07f}));
        };
        for (const Opening& o : cut) stud(y, o.y0), y = o.y1;
        stud(y, top);
    }
    block(m, {0, -0.16f, 0.015f}, {length, -0.02f, 0.13f}, M_WOOD, kDarkWood, 0.6f);
    block(m, {0, high - 0.1f, 0.015f}, {length, high, 0.13f}, M_WOOD, kDarkWood, 0.6f);
    for (float x : {0.0f, length}) block(m, {x - 0.07f, -0.12f, 0.0f}, {x + 0.07f, high, 0.175f}, M_WOOD, glm::mix(f.paint, kGrayWood, 0.6f) * 0.95f, 0.5f);
    if (f.lined)
        for (float x = 0; x < length - 0.01f; x += 0.118f) {
            const float c = std::min(x + 0.059f, length), top = topAt(c, length, high, peak);
            float y = 0;
            const auto plank = [&](float a, float b) {
                if (b - a < 0.05f || gone({c * 1.5f, (a + b) * 0.8f, s + 30}, s + 30, f.lost * 0.55f)) return;
                for (vec2 r : {vec2(a, std::min(b, 1.05f)), vec2(std::max(a, 1.05f), b)}) {
                    if (r.y - r.x < 0.02f) continue;
                    const float g = rng.range(0.82f, 1.08f);
                    const vec3 color = r.x < 1.0f ? vec3(0.36f, 0.44f, 0.36f) : vec3(0.98f, 0.94f, 0.80f);
                    if (f.fresh) {  // tight, and the joint is a shade in the paint: a real groove is thinner than a pixel and glitters
                        m.add(box({0.118f, r.y - r.x, 0.014f}).paint(M_PAPER, color * g, 0.45f).grain(Mesh::Up), place({c, (r.x + r.y) / 2, 0.004f}));
                        m.add(box({0.004f, r.y - r.x, 0.0156f}).paint(M_PAPER, color * 0.55f, 0.6f).grain(Mesh::Up), place({c + 0.059f, (r.x + r.y) / 2, 0.004f}));
                        continue;
                    }
                    m.add(box({0.112f, r.y - r.x, 0.014f}).paint(M_WOOD, glm::mix(color, kGrayWood * 0.7f, 0.35f + 0.35f * noise3(vec3(c * 3, r.x * 4, s))) * g, 0.45f).grain(Mesh::Up), place({c, (r.x + r.y) / 2, 0.004f}));
                }
            };
            for (const Opening& o : open)
                if (c > o.x0 && c < o.x1) plank(y, o.y0), y = o.y1;
            plank(y, top);
        }
    if (f.lined) block(m, {0, 1.03f, -0.022f}, {open.empty() ? length : 0.01f, 1.075f, 0.004f}, M_WOOD, vec3(0.34f, 0.42f, 0.34f), 0.4f);
    // Casings, and the bars of a window with nothing in it.
    for (const Opening& o : open) {
        const vec3 trim = glm::mix(f.paint, kGrayWood, f.fresh ? 0.0f : 0.45f) * 0.9f;
        const bool door = o.y0 < 0.1f;
        for (float x : {o.x0, o.x1}) block(m, {x - 0.05f, o.y0 - 0.02f, -0.025f}, {x + 0.05f, o.y1, 0.185f}, M_WOOD, trim, 0.5f, 0.004f);
        block(m, {o.x0 - 0.10f, o.y1 - 0.03f, -0.025f}, {o.x1 + 0.10f, o.y1 + 0.09f, 0.20f}, M_WOOD, trim, 0.5f, 0.004f);
        if (door) continue;
        block(m, {o.x0 - 0.09f, o.y0 - 0.07f, -0.04f}, {o.x1 + 0.09f, o.y0, 0.23f}, M_WOOD, trim, 0.5f, 0.004f);
        const float cy = (o.y0 + o.y1) / 2, w = (o.x1 - o.x0) / 2;
        if (o.y1 - o.y0 > 2.2f)  // a tall one: twelve panes over twelve
            for (int k = 1; k < 8; ++k)
                if (const float y = glm::mix(o.y0, o.y1, k / 8.0f); k != 4 && (f.fresh || rng.f() < 0.65f)) block(m, {o.x0, y - 0.011f, 0.075f}, {o.x1, y + 0.011f, 0.105f}, M_WOOD, trim, 0.5f);
        block(m, {o.x0 + 0.04f, cy - 0.03f, 0.07f}, {o.x1 - 0.04f, cy + 0.03f, 0.115f}, M_WOOD, trim, 0.5f);
        for (int k = 1; k < 3; ++k)
            for (int h = 0; h < 2; ++h) {
                if (!f.fresh && rng.f() < 0.35f) continue;
                const float x = o.x0 + 2 * w * k / 3, a = h ? cy : o.y0, b = h ? o.y1 : cy;
                block(m, {x - 0.011f, a, 0.075f}, {x + 0.011f, b, 0.105f}, M_WOOD, trim, 0.5f);
            }
        if (f.fresh) continue;
        // A few teeth of glass.
        for (int k = 0; k < 7; ++k) {
            const bool low = k % 2;
            const float x = rng.range(o.x0 + 0.08f, o.x1 - 0.08f), y = low ? o.y0 : cy + 0.03f, h = rng.range(0.04f, 0.16f), wide = rng.range(0.03f, 0.09f);
            Mesh t;
            t.v = {{{x - wide, y, 0.09f}, {0, 0, 1}}, {{x + wide, y, 0.09f}, {0, 0, 1}}, {{x + rng.range(-wide, wide), y + h, 0.09f}, {0, 0, 1}}};
            t.i = {0, 1, 2};
            m.add(t.paint(M_GLASS, vec3(0.5f, 0.6f, 0.58f), 0.9f));
        }
    }
    return m;
}

// One slope of a roof: the eave from a to b, and what to add to reach the ridge.
void slope(Mesh& m, vec3 a, vec3 b, vec3 rise, float lost, uint32_t seed, vec4 shaft = vec4(0)) {
    Rng rng(seed);
    const float s = static_cast<float>(seed) * 0.43f, length = glm::length(b - a);
    const int rafters = std::max(3, static_cast<int>(length / 0.62f));
    for (int k = 0; k <= rafters; ++k) {
        const vec3 p = glm::mix(a, b, static_cast<float>(k) / rafters);
        if (shaft.z > shaft.x && p.z > shaft.y && p.z < shaft.w) {  // stops where the tower goes through
            beam(m, p - rise * 0.06f, p + rise * (((rise.x > 0 ? shaft.x : shaft.z) - p.x) / rise.x), 0.055f, M_WOOD, kDarkWood);
            continue;
        }
        if (lost > 0.6f && k > 0 && k < rafters && rng.f() < (lost > 0.99f ? 0.55f : 0.16f)) {  // broken off part way
            beam(m, p - rise * 0.06f, p + rise * rng.range(0.25f, 0.6f), 0.055f, M_WOOD, kDarkWood);
            continue;
        }
        beam(m, p - rise * 0.06f, p + rise, 0.055f, M_WOOD, kDarkWood);
    }
    const vec3 along = (b - a) / length, out = glm::normalize(glm::cross(b - a, rise)) * (glm::cross(b - a, rise).y < 0 ? -1.0f : 1.0f);
    const float up = glm::length(rise);
    const int rows = static_cast<int>(up / 0.24f);
    for (int r = 0; r < rows; ++r)
        for (float x = -0.18f - 0.3f * (r % 2); x < length + 0.15f;) {
            const float len = rng.range(0.55f, 1.1f), x0 = std::max(x, -0.18f), x1 = std::min(x + len, length + 0.18f);
            x += len;
            const vec3 at = a - rise * 0.06f + rise * ((r + 0.5f) / rows) + along * ((x0 + x1) / 2) + out * 0.085f;
            if (x1 - x0 < 0.05f || lost > 0.99f || gone({x0 * 1.1f, r * 0.5f, s}, s, lost)) continue;
            if (at.x > shaft.x && at.x < shaft.z && at.z > shaft.y && at.z < shaft.w) continue;
            mat4 t(1);
            const vec3 steep = rise / up;
            t[0] = vec4(along, 0), t[1] = vec4(glm::normalize(steep + out * 0.07f), 0), t[2] = vec4(out, 0), t[3] = vec4(at, 1);
            m.add(box({x1 - x0 - 0.008f, 0.30f, 0.018f}).paint(M_WOOD, kDarkWood * rng.range(0.6f, 1.05f), 0.6f).grain(grainOf(b - a)), t);
        }
}
}  // namespace

Mesh framed(const Framed& f, uint32_t seed) {
    Mesh m;
    Rng rng(seed);
    const auto wall = [&](vec3 from, float yaw, float length, bool gable, const std::vector<Opening>& open, uint32_t k) { m.add(frameWall(length, f.high, gable ? f.peak : 0, open, f, seed * 7 + k), place(from, yaw)); };
    wall({0, 0, 0}, 0, f.w, f.gableFront, f.front, 1);
    wall({f.w, 0, 0}, PI / 2, f.d, !f.gableFront, f.right, 2);
    wall({f.w, 0, -f.d}, PI, f.w, f.gableFront, f.back, 3);
    wall({0, 0, -f.d}, -PI / 2, f.d, !f.gableFront, f.left, 4);
    const float e = 0.42f, y = f.high;  // eaves
    if (f.gableFront) {
        const vec3 rise(f.w / 2 + e, f.peak + f.peak * e / (f.w / 2), 0), drop(-e, -f.peak * e / (f.w / 2), 0);
        slope(m, vec3(0, y, 0.25f) + drop, vec3(0, y, -f.d - 0.25f) + drop, rise, f.roofLost[0], seed + 11, f.shaft);
        slope(m, vec3(f.w, y, 0.25f) + drop * vec3(-1, 1, 1), vec3(f.w, y, -f.d - 0.25f) + drop * vec3(-1, 1, 1), rise * vec3(-1, 1, 1), f.roofLost[1], seed + 12, f.shaft);
        beam(m, {f.w / 2, y + f.peak - 0.02f, f.shaft.z > f.shaft.x ? f.shaft.y : 0.3f}, {f.w / 2, y + f.peak - 0.02f, -f.d - 0.3f}, 0.07f, M_WOOD, kDarkWood);
    } else {
        const vec3 rise(0, f.peak + f.peak * e / (f.d / 2), -f.d / 2 - e), drop(0, -f.peak * e / (f.d / 2), e);
        slope(m, vec3(-0.25f, y, 0) + drop, vec3(f.w + 0.25f, y, 0) + drop, rise, f.roofLost[0], seed + 11);
        slope(m, vec3(-0.25f, y, -f.d) + drop * vec3(1, 1, -1), vec3(f.w + 0.25f, y, -f.d) + drop * vec3(1, 1, -1), rise * vec3(1, 1, -1), f.roofLost[1], seed + 12);
        beam(m, {-0.3f, y + f.peak - 0.02f, -f.d / 2}, {f.w + 0.3f, y + f.peak - 0.02f, -f.d / 2}, 0.07f, M_WOOD, kDarkWood);
    }
    // Field stone under the sills.
    const auto footing = [&](vec3 a, vec3 b) {
        const float len = glm::length(b - a), yaw = std::atan2(-(b.z - a.z), b.x - a.x);
        for (int c = 0; c < 3; ++c)
            for (float t = 0; t < len;) {
                const float w = rng.range(0.35f, 0.75f), g = rng.range(0.6f, 0.95f);
                m.add(stoneBlock({w, 0.26f, 0.42f}, 0.35f, 0.04f, rng.next(), 5).paint(M_STONE, vec3(g), 0.7f), place(glm::mix(a, b, std::min((t + w / 2) / len, 1.0f)) + vec3(0, -0.28f - 0.24f * c, 0), yaw));
                t += w;
            }
    };
    footing({0, 0, 0.0f}, {f.w, 0, 0.0f});
    footing({f.w, 0, 0}, {f.w, 0, -f.d});
    footing({0, 0, -f.d}, {0, 0, 0});
    if (f.fresh) return m;
    // Weed where the water left it: along the eaves and over the doors.
    for (int k = 0; k < static_cast<int>(f.w * 6); ++k) hangWeed(m, {rng.range(0, f.w), (k % 3 ? f.high : f.high * 0.72f) + rng.range(-0.12f, 0.1f), 0.19f}, rng.range(0.12f, 0.6f), rng.range(0.015f, 0.05f), rng.next());
    for (const Opening& o : f.front)
        for (int k = 0; k < 9; ++k) hangWeed(m, {rng.range(o.x0, o.x1), o.y1 + 0.06f, 0.2f}, rng.range(0.08f, 0.34f), rng.range(0.015f, 0.035f), rng.next());
    return m;
}

Mesh doorLeaf(float w, float h, vec3 paint) {
    Mesh m;
    m.add(box({w, h, 0.024f}).paint(M_WOOD, paint * 0.8f, 0.4f).grain(Mesh::Up), place({w / 2, h / 2, 0}));
    const auto rail = [&](float x0, float y0, float x1, float y1) { block(m, {x0, y0, -0.021f}, {x1, y1, 0.021f}, M_WOOD, paint, 0.4f, 0.004f); };
    rail(0, 0, 0.11f, h), rail(w - 0.11f, 0, w, h);
    rail(0.11f, 0, w - 0.11f, 0.22f), rail(0.11f, h - 0.13f, w - 0.11f, h), rail(0.11f, h * 0.44f, w - 0.11f, h * 0.44f + 0.15f);
    rail(w / 2 - 0.05f, 0.22f, w / 2 + 0.05f, h - 0.13f);
    for (float s : {-1.0f, 1.0f}) {
        m.add(lathe({{0.0f, 0.058f}, {0.018f, 0.055f}, {0.027f, 0.040f}, {0.018f, 0.024f}, {0.010f, 0.018f}, {0.012f, 0.0f}}, 16).paint(M_LEAD, vec3(1.2f, 0.95f, 0.5f), 0.4f), place({w - 0.055f, h * 0.47f, s * 0.02f}, 0, vec3(1), s * PI / 2));
        block(m, {w - 0.085f, h * 0.41f, s * 0.021f - 0.002f}, {w - 0.025f, h * 0.51f, s * 0.021f + 0.002f}, M_IRON, vec3(0.7f), 0.4f);
    }
    return m;
}

void hangWeed(Mesh& m, vec3 from, float len, float width, uint32_t seed) {
    std::vector<vec3> path;
    const float s = static_cast<float>(seed % 4096) * 0.37f;
    for (int k = 0; k <= 6; ++k) {
        const float t = k / 6.0f;
        path.push_back(from + vec3(0.04f * noise3(vec3(t * 2, s, 1)), -len * t, 0.02f + 0.03f * noise3(vec3(t * 2, s, 2))));
    }
    m.add(ribbon(path, width, vec3(std::cos(s), 0, std::sin(s)), seed).paint(M_WEED, vec3(0.75f + 0.25f * noise3(vec3(s, 0, 0))), 0.9f));
}

// The chimney stays up when the house has gone.
Mesh chimney(float height, uint32_t seed, int detail) {
    Mesh m;
    Rng rng(seed);
    float y = -0.2f;
    int course = 0;
    while (y < height) {
        const float h = rng.range(0.20f, 0.30f), t = y / height;
        const float w = glm::mix(1.7f, 0.78f, glm::smoothstep(0.30f, 0.50f, t)), d = glm::mix(0.95f, 0.66f, glm::smoothstep(0.30f, 0.50f, t));
        const bool hearth = y > 0.05f && y < 1.05f;
        if (y > height - 0.7f && rng.f() < 0.4f) break;  // the top has been coming off for years
        for (float s : {-1.0f, 1.0f}) {
            const float inner = hearth ? 0.42f : 0.0f, half = w / 2 - inner, shift = hearth ? 0 : (course % 2 ? 0.12f : -0.12f) * w;
            const float len = half + (hearth ? 0 : -s * shift);
            const float g = rng.range(0.6f, 0.95f);
            m.add(stoneBlock({len * 0.985f, h * 0.96f, d}, 0.28f, 0.045f, rng.next(), detail).paint(M_STONE, vec3(g, g * 0.96f, g * 0.9f), 0.5f),
                  place({s * (inner + len / 2) + (hearth ? 0 : shift), y + h / 2, 0}));
        }
        y += h;
        ++course;
    }
    m.add(stoneBlock({1.5f, 0.2f, 0.9f}, 0.2f, 0.03f, seed + 1, detail).paint(M_STONE, vec3(0.8f), 0.5f), place({0, 1.13f, 0.1f}));
    slab(m, {-0.42f, 0, -0.28f}, {0.84f, 0, 0}, {0, 1.1f, 0}, 0.1f, M_STONE, vec3(0.12f));
    m.add(stoneBlock({1.9f, 0.16f, 0.9f}, 0.2f, 0.03f, seed + 2, detail).paint(M_STONE, vec3(0.7f), 0.8f), place({0, 0.04f, 0.8f}));
    return m;
}

Mesh wheel(float r, int spokes, Material mat, vec3 tint) {
    Mesh m;
    std::vector<vec3> rim;
    for (int k = 0; k <= 28; ++k) rim.push_back({r * std::cos(k * 2 * PI / 28), r * std::sin(k * 2 * PI / 28), 0});
    m.add(tube(rim, {0.032f}, 6, false).paint(mat, tint, 0.6f));
    for (int k = 0; k < spokes; ++k) {
        const float a = k * 2 * PI / spokes;
        m.add(tube({{0, 0, 0}, {r * std::cos(a), r * std::sin(a), 0}}, {0.020f, 0.014f}, 5).paint(M_WOOD, kDarkWood * 1.2f, 0.6f));
    }
    m.add(tube({{0, 0, -0.09f}, {0, 0, 0.09f}}, {0.065f}, 10).paint(mat, tint, 0.6f));
    return m;
}

// The last truck out, or nearly. Nose at +z.
Mesh truck() {
    Mesh m;
    const vec3 rust(0.85f), paint(0.050f, 0.068f, 0.055f);
    for (float s : {-1.0f, 1.0f}) {
        beam(m, {s * 0.42f, 0.62f, -2.3f}, {s * 0.42f, 0.62f, 1.75f}, 0.075f, M_IRON, rust);
        for (float z : {-1.45f, 1.35f}) m.add(wheel(0.42f, 12, M_IRON, rust), place({s * 0.74f, 0.42f, z}, PI / 2));
        // Fender: a bow over the front wheel, running back into the step.
        Mesh f = sheet(16, 3, [s](float u, float v) {
            const float a = u * PI * 0.92f;
            const vec2 c = u < 0.8f ? vec2(1.35f + 0.56f * std::cos(a), 0.42f + 0.56f * std::sin(a)) : glm::mix(vec2(1.35f + 0.56f * std::cos(0.8f * PI * 0.92f), 0.42f + 0.56f * std::sin(0.8f * PI * 0.92f)), vec2(-0.25f, 0.50f), (u - 0.8f) / 0.2f);
            return vec3(s * (0.60f + 0.27f * v), c.y, c.x);
        });
        m.add(f.paint(M_PAINT, paint, 0.5f));
        m.add(lathe({{0.0f, 0.12f}, {0.07f, 0.10f}, {0.115f, 0.03f}, {0.12f, 0.0f}, {0.0f, 0.01f}}, 16).paint(M_IRON, vec3(1.1f), 0.4f), place({s * 0.46f, 1.06f, 1.86f}, 0, vec3(1), -PI / 2));
        // Cab posts and doors.
        beam(m, {s * 0.68f, 0.7f, 0.42f}, {s * 0.64f, 1.98f, 0.30f}, 0.04f, M_PAINT, paint);
        beam(m, {s * 0.68f, 0.7f, -0.55f}, {s * 0.66f, 1.98f, -0.55f}, 0.05f, M_PAINT, paint);
        if (s < 0) slab(m, {s * 0.69f, 0.66f, -0.55f}, {0, 0, 0.98f}, {0, 0.62f, 0}, 0.04f, M_PAINT, paint);
        else slab(m, {0.70f, 0.64f, 0.42f}, {0.86f, -0.03f, -0.30f}, {0, 0.62f, 0}, 0.04f, M_PAINT, paint);  // left open
    }
    m.add(box({0.74f, 0.52f, 0.98f}, 0.07f).paint(M_PAINT, paint, 0.5f), place({0, 0.99f, 1.02f}));          // hood
    m.add(box({0.70f, 0.66f, 0.12f}, 0.05f).paint(M_IRON, vec3(1.1f), 0.5f), place({0, 1.00f, 1.60f}));     // radiator
    for (int k = 0; k < 9; ++k) beam(m, {-0.26f + k * 0.065f, 0.74f, 1.67f}, {-0.26f + k * 0.065f, 1.24f, 1.67f}, 0.009f, M_IRON, vec3(0.5f));
    m.add(box({1.42f, 0.07f, 1.05f}, 0.03f).paint(M_PAINT, paint * 0.8f, 0.6f), place({0, 2.02f, -0.12f}, 0, vec3(1), 0.03f));
    slab(m, {-0.66f, 0.66f, -0.58f}, {1.32f, 0, 0}, {0, 0.75f, 0}, 0.04f, M_PAINT, paint);
    m.add(box({1.22f, 0.16f, 0.46f}, 0.05f).paint(M_LEATHER, vec3(0.35f), 0.7f), place({0, 0.98f, -0.28f}));  // seat
    m.add(box({1.22f, 0.5f, 0.12f}, 0.05f).paint(M_LEATHER, vec3(0.35f), 0.7f), place({0, 1.26f, -0.49f}));
    std::vector<vec3> ring;
    for (int k = 0; k <= 20; ++k) ring.push_back({0.2f * std::cos(k * PI / 10), 0.2f * std::sin(k * PI / 10), 0});
    m.add(tube(ring, {0.014f}, 6, false).paint(M_IRON, vec3(0.5f)), place({-0.33f, 1.34f, 0.08f}, 0, vec3(1), -0.9f));
    // The bed, and what stakes are left.
    for (int k = 0; k < 7; ++k)
        if (k != 4) slab(m, {-0.82f + k * 0.235f, 0.78f, -2.45f}, {0.22f, 0, 0}, {0, 0, 1.8f}, 0.04f, M_WOOD, kDarkWood * (1 + 0.1f * (k % 3)));
    for (float s : {-1.0f, 1.0f})
        for (float z : {-2.4f, -1.55f, -0.7f}) {
            beam(m, {s * 0.84f, 0.7f, z}, {s * (0.86f + (z < -2 ? 0.09f : 0)), 1.42f, z}, 0.035f, M_WOOD, kDarkWood);
            if (z < -1 && !(s > 0 && z > -2)) slab(m, {s * 0.86f, 1.12f, z}, {0, 0, 0.85f}, {0, 0.17f, 0}, 0.03f, M_WOOD, kGrayWood);
        }
    return m;
}

Mesh stove() {
    Mesh m;
    const vec3 iron(0.040f, 0.038f, 0.036f);
    m.add(box({0.95f, 0.62f, 0.62f}, 0.03f).paint(M_PAINT, iron, 0.5f), place({0, 0.55f, 0}));
    m.add(box({1.08f, 0.045f, 0.74f}, 0.012f).paint(M_PAINT, iron * 1.2f, 0.5f), place({0, 0.885f, 0}));
    m.add(box({1.02f, 0.5f, 0.05f}, 0.012f).paint(M_PAINT, iron, 0.5f), place({0, 1.15f, -0.32f}));
    m.add(box({1.02f, 0.03f, 0.24f}, 0.008f).paint(M_PAINT, iron, 0.5f), place({0, 1.4f, -0.2f}));
    for (vec2 p : {vec2(-0.24f, 0.13f), vec2(0.24f, 0.13f), vec2(-0.24f, -0.16f), vec2(0.24f, -0.16f)})
        m.add(lathe({{0.0f, 0.012f}, {0.10f, 0.012f}, {0.115f, 0.0f}}, 18).paint(M_PAINT, iron * 0.7f, 0.4f), place({p.x, 0.905f, p.y}));
    m.add(box({0.46f, 0.36f, 0.03f}, 0.01f).paint(M_PAINT, iron * 1.25f, 0.5f), place({0.16f, 0.52f, 0.36f}, 0.5f));  // oven door, ajar
    m.add(box({0.26f, 0.22f, 0.03f}, 0.01f).paint(M_PAINT, iron * 1.25f, 0.5f), place({-0.3f, 0.62f, 0.32f}));
    for (float x : {-0.42f, 0.42f})
        for (float z : {-0.25f, 0.25f}) m.add(tube({{x, 0.26f, z}, {x * 1.08f, 0.1f, z * 1.1f}, {x * 1.12f, -0.1f, z * 1.2f}}, {0.04f, 0.022f, 0.03f}, 7).paint(M_PAINT, iron, 0.6f));
    m.add(tube({{0.28f, 0.9f, -0.2f}, {0.28f, 1.75f, -0.2f}, {0.30f, 1.95f, -0.24f}}, {0.075f}, 12).paint(M_PAINT, iron, 0.5f));
    // A kettle nobody took off.
    m.add(lathe({{0.0f, 0.17f}, {0.02f, 0.165f}, {0.045f, 0.14f}, {0.10f, 0.11f}, {0.115f, 0.05f}, {0.10f, 0.0f}}, 18).paint(M_IRON, vec3(1.0f), 0.4f), place({-0.24f, 0.915f, 0.13f}));
    m.add(tube({{-0.33f, 1.0f, 0.13f}, {-0.31f, 1.13f, 0.13f}, {-0.24f, 1.17f, 0.13f}, {-0.17f, 1.13f, 0.13f}, {-0.15f, 1.0f, 0.13f}}, {0.008f}, 6).paint(M_IRON, vec3(0.8f)));
    return m;
}

Mesh barrel(Rng& rng) {
    Mesh m = lathe({{0.0f, 0.86f}, {0.24f, 0.86f}, {0.26f, 0.88f}, {0.30f, 0.66f}, {0.32f, 0.44f}, {0.30f, 0.22f}, {0.26f, 0.0f}, {0.0f, 0.0f}}, 20).paint(M_WOOD, kDarkWood * rng.range(1.0f, 1.5f), 0.7f);
    for (float y : {0.14f, 0.32f, 0.56f, 0.74f}) {
        std::vector<vec3> hoop;
        const float r = 0.325f - 0.13f * std::pow((y - 0.44f) / 0.44f, 2.0f) * 0.55f;
        for (int k = 0; k <= 20; ++k) hoop.push_back({r * std::cos(k * PI / 10), y, r * std::sin(k * PI / 10)});
        m.add(tube(hoop, {0.012f}, 4, false).paint(M_IRON, vec3(0.8f), 0.6f));
    }
    return m;
}

// Howard's transit on its legs, the way he left it.
Mesh transit() {
    Mesh m;
    const vec3 brass(0.55f, 0.42f, 0.20f), top(0, 1.32f, 0);
    for (int k = 0; k < 3; ++k) {
        const float a = 0.4f + k * 2 * PI / 3;
        for (float s : {-1.0f, 1.0f})
            beam(m, top + vec3(0.06f * std::sin(a + s * 0.5f), -0.02f, 0.06f * std::cos(a + s * 0.5f)), {0.52f * std::sin(a + s * 0.03f), -0.04f, 0.52f * std::cos(a + s * 0.03f)}, 0.016f, M_WOOD, vec3(1.0f, 0.72f, 0.42f), 0.2f);
    }
    m.add(lathe({{0.0f, 0.10f}, {0.05f, 0.10f}, {0.055f, 0.05f}, {0.09f, 0.045f}, {0.09f, 0.0f}, {0.0f, 0.0f}}, 20).paint(M_LEAD, brass, 0.2f), place(top));
    for (float s : {-1.0f, 1.0f}) beam(m, top + vec3(s * 0.055f, 0.08f, 0), top + vec3(s * 0.05f, 0.24f, 0), 0.012f, M_LEAD, brass, 0.2f);
    m.add(tube({top + vec3(0, 0.235f, -0.17f), top + vec3(0, 0.225f, 0.02f), top + vec3(0, 0.22f, 0.15f)}, {0.021f, 0.023f, 0.017f}, 14).paint(M_PAINT, vec3(0.05f), 0.2f));
    m.add(lathe({{0.052f, 0.006f}, {0.058f, 0.006f}, {0.058f, -0.006f}, {0.052f, -0.006f}, {0.052f, 0.006f}}, 24).paint(M_LEAD, brass, 0.2f), place(top + vec3(0.062f, 0.23f, 0), 0, vec3(1), 0, PI / 2));
    return m;
}

Mesh bedstead() {
    Mesh m;
    const vec3 iron(0.8f);
    for (float z : {-0.95f, 0.95f}) {
        const float h = z < 0 ? 1.15f : 0.8f;
        m.add(tube({{-0.5f, -0.2f, z}, {-0.5f, h - 0.2f, z}, {-0.36f, h, z}, {0.36f, h, z}, {0.5f, h - 0.2f, z}, {0.5f, -0.2f, z}}, {0.021f}, 8).paint(M_IRON, iron, 0.6f));
        for (int k = 0; k < 6; ++k) beam(m, {-0.36f + k * 0.144f, 0.32f, z}, {-0.36f + k * 0.144f, h, z}, 0.008f, M_IRON, iron);
        beam(m, {-0.5f, 0.32f, z}, {0.5f, 0.32f, z}, 0.014f, M_IRON, iron);
    }
    for (float x : {-0.48f, 0.48f}) beam(m, {x, 0.32f, -0.95f}, {x, 0.32f, 0.95f}, 0.02f, M_IRON, iron);
    for (int k = 1; k < 12; ++k) beam(m, {-0.48f, 0.31f - 0.04f * std::sin(k * PI / 12), -0.95f + k * 0.158f}, {0.48f, 0.31f - 0.04f * std::sin(k * PI / 12), -0.95f + k * 0.158f}, 0.006f, M_IRON, iron);
    return m;
}

// A bough: it goes on past its side branches, thinner after each, and ends where it snapped.
static void bough(Mesh& m, vec3 p, vec3 dir, float r, float len, int depth, uint32_t id) {
    Rng b(id);
    const int n = depth > 1 ? 5 : 4;
    const float thin = depth ? 0.66f : 0.35f;
    std::vector<vec3> way{p};
    std::vector<float> rad{r};
    for (int k = 1; k <= n; ++k) {
        dir = glm::normalize(dir + 0.26f * vec3(b.range(-1, 1), b.range(-0.45f, 0.70f), b.range(-1, 1)));
        way.push_back(p += dir * len / static_cast<float>(n));
        rad.push_back(r * glm::mix(1.0f, thin, static_cast<float>(k) / static_cast<float>(n)));
    }
    m.add(tube(way, rad, depth > 2 ? 9 : depth > 0 ? 5 : 4).paint(M_BARK, vec3(0.62f), 0.45f));
    if (depth == 0) return;
    if (b.f() < 0.85f) bough(m, p, glm::normalize(dir + 0.4f * vec3(b.range(-1, 1), b.range(-0.2f, 0.6f), b.range(-1, 1))), rad.back() * 0.94f, len * b.range(0.55f, 0.85f), depth - 1, b.next());
    const vec3 side = glm::normalize(glm::cross(dir, std::abs(dir.y) > 0.8f ? vec3(1, 0, 0) : vec3(0, 1, 0))), other = glm::cross(dir, side);
    const float round = b.range(0, 2 * PI);
    for (int k = 0; k < 2; ++k) {
        const float a = round + static_cast<float>(k) * b.range(2.0f, 4.0f);
        const size_t from = static_cast<size_t>(n - 1 - 2 * k);
        bough(m, way[from], glm::normalize(0.80f * dir + b.range(0.7f, 1.1f) * (side * std::cos(a) + other * std::sin(a)) + vec3(0, 0.25f, 0)), rad[from] * b.range(0.42f, 0.60f), len * b.range(0.42f, 0.75f), depth - 1, b.next());
    }
}

void bareRoots(Mesh& m, vec3 p, float r, int count, int sides, uint32_t id) {
    Rng b(id);
    const float first = b.range(0, 2 * PI);
    for (int k = 0; k < count; ++k) {
        const float a = first + (static_cast<float>(k) + b.range(-0.3f, 0.3f)) * 2 * PI / static_cast<float>(count), far = r * b.range(2.6f, 4.6f), bend = b.range(-0.5f, 0.5f), thick = b.range(0.75f, 1.15f);
        const auto out = [&](float t, float up) { return p + vec3(std::cos(a + bend * t * t), 0, std::sin(a + bend * t * t)) * far * t + vec3(0, up * r, 0); };
        m.add(tube({out(0.10f, 1.05f), out(0.32f, 0.42f), out(0.60f, 0.16f), out(1.0f, -0.35f)}, {r * 0.40f * thick, r * 0.31f * thick, r * 0.21f * thick, r * 0.09f}, sides, false).paint(M_BARK, vec3(0.62f), 0.45f));
    }
}

// A big drowned tree, branch by branch. The lake has washed the ground from between its roots.
void drownedTree(Mesh& m, vec3 p, vec3 dir, float r, float len, int depth, uint32_t id) {
    Rng b(id);
    const bool big = depth > 2;
    const float girth = r * 0.80f, sunk = big ? 0.3f : 0.2f, turn = b.range(0, 6);
    const vec3 foot = p;
    std::vector<vec3> way{p};
    std::vector<float> rad{girth * 1.75f}, flare{1};
    const auto on = [&](float step, float wide, float fluted) { way.push_back(p += dir * step), rad.push_back(girth * wide), flare.push_back(fluted); };
    on(sunk, 1.48f, 0.9f), on(girth * 0.8f, 1.16f, 0.5f), on(girth * 1.5f, 1.0f, 0.2f);
    const float rest = len * 0.92f;
    for (int k = 1; k <= 4; ++k) {
        dir = glm::normalize(dir + 0.17f * vec3(b.range(-1, 1), b.range(-0.2f, 0.8f), b.range(-1, 1)));
        on(rest / 4, 1.0f - 0.075f * static_cast<float>(k), 0.08f);
    }
    const int sides = big ? 16 : 8;
    Mesh trunk = tube(way, rad, sides);
    // It is no pipe: the roots run up into it as ribs, and it has grown round its own knots.
    for (size_t k = 0; k < way.size() * static_cast<size_t>(sides); ++k) {
        Vertex& v = trunk.v[k];
        const size_t ring = k / static_cast<size_t>(sides);
        const float a = std::atan2(v.n.z, v.n.x);
        v.p += v.n * rad[ring] * (0.20f * flare[ring] * std::sin(a * 5 + turn) + 0.10f * noise3(v.p * 2.3f + turn));
    }
    m.add(trunk.smooth().paint(M_BARK, vec3(0.62f), 0.45f));
    if (big) bareRoots(m, foot + vec3(0, sunk, 0), girth * 1.15f, 6, 7, b.next());
    const vec3 side = glm::normalize(glm::cross(dir, vec3(1, 0, 0))), other = glm::cross(dir, side);
    const float round = b.range(0, 2 * PI);
    for (int k = 0; k < 3; ++k) {
        const float a = round + (static_cast<float>(k) + b.range(-0.25f, 0.25f)) * 2 * PI / 3, away = k ? b.range(0.65f, 1.05f) : 0.30f;
        const size_t from = way.size() - 1 - static_cast<size_t>(k);
        bough(m, way[from], glm::normalize(dir + away * (side * std::cos(a) + other * std::sin(a)) + vec3(0, 0.15f, 0)), rad[from] * (k ? b.range(0.50f, 0.66f) : 0.92f), len * (k ? b.range(0.50f, 0.75f) : 0.75f), depth - 1, b.next());
    }
}
