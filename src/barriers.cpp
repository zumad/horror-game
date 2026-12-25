#include "barriers.h"

#include <algorithm>
#include <cmath>
#include <string>

#include "furniture.h"
#include "ruins.h"
#include "util.h"

using glm::mat4;
using glm::vec2;
using glm::vec3;
using glm::vec4;

namespace {
constexpr float PI = 3.14159265f;
const vec3 kCedar(0.92f, 0.89f, 0.84f), kRust(0.78f, 0.58f, 0.46f), kRed(0.62f, 0.07f, 0.05f);

// A picket: a board with a point on it, standing on y = 0.
Mesh picket(float wide, float high, float thick) {
    Mesh m;
    const vec2 line[] = {{-wide / 2, 0}, {wide / 2, 0}, {wide / 2, high - wide * 0.8f}, {0, high}, {-wide / 2, high - wide * 0.8f}};
    const auto face = [&](float z, float n) {
        const uint32_t base = static_cast<uint32_t>(m.v.size());
        for (vec2 q : line) m.v.push_back({{q, z}, {0, 0, n}});
        for (uint32_t k = 1; k + 1 < 5; ++k) {
            if (n > 0) m.i.insert(m.i.end(), {base, base + k, base + k + 1});
            else m.i.insert(m.i.end(), {base, base + k + 1, base + k});
        }
    };
    face(thick / 2, 1), face(-thick / 2, -1);
    for (int k = 0; k < 5; ++k) {
        const vec2 a = line[k], b = line[(k + 1) % 5], n = glm::normalize(vec2(b.y - a.y, a.x - b.x));
        const uint32_t base = static_cast<uint32_t>(m.v.size());
        for (vec3 q : {vec3(a, thick / 2), vec3(a, -thick / 2), vec3(b, -thick / 2), vec3(b, thick / 2)}) m.v.push_back({q, vec3(n, 0)});
        m.i.insert(m.i.end(), {base, base + 1, base + 2, base, base + 2, base + 3});
    }
    return m;
}
}  // namespace

vec3 Barriers::on(vec2 p, float up) const { return {p.x, place_.groundAt(p) + up, p.y}; }

template <class F>
void Barriers::each(const Way& way, F f) {
    for (size_t k = 0; k + 1 < way.size(); ++k) {
        const vec2 d = way[k + 1] - way[k];
        f(way[k], way[k + 1], std::atan2(-d.y, d.x), glm::length(d));
    }
}

void Barriers::stop(vec2 a, vec2 b, float r) {
    const float len = glm::distance(a, b);
    const int n = std::max(1, static_cast<int>(std::ceil(len / 0.35f)));
    for (int k = 0; k <= n; ++k) {
        const vec2 p = glm::mix(a, b, static_cast<float>(k) / static_cast<float>(n));
        place_.pillars.push_back({p.x, p.y, r});
    }
}

void Barriers::strand(vec3 a, vec3 b, float sag, float r, Material mat, vec3 tint, bool barbs) {
    std::vector<vec3> line;
    for (int k = 0; k <= 8; ++k) {
        const float t = static_cast<float>(k) / 8;
        line.push_back(glm::mix(a, b, t) - vec3(0, 4 * sag * t * (1 - t), 0) + 0.012f * vec3(rng_.range(-1, 1), rng_.range(-1, 1), rng_.range(-1, 1)));
    }
    line.front() = a, line.back() = b;
    place_.solid.add(tube(line, {r}, 5).paint(mat, tint, 0.5f));
    if (!barbs) return;
    const float len = glm::distance(a, b);
    for (float t = 0.08f; t < len; t += rng_.range(0.13f, 0.18f)) {
        const float u = t / len * 8;
        const size_t k = std::min(static_cast<size_t>(u), size_t{7});
        const vec3 at = glm::mix(line[k], line[k + 1], u - static_cast<float>(k)), way = glm::normalize(vec3(rng_.range(-1, 1), rng_.range(-1, 1), rng_.range(-1, 1)));
        place_.solid.add(tube({at - 0.017f * way, at + 0.017f * way}, {0.0016f}, 3).paint(mat, tint, 0.5f));
    }
}

void Barriers::rag(vec3 at, vec3 color, float len) {
    const float a = rng_.range(0, 6.28f), width = rng_.range(0.035f, 0.06f), seed = rng_.range(0, 99);
    place_.solid.add(sheet(7, 3, [&](float u, float v) {
        const float x = (v - 0.5f) * width * (1 - 0.3f * u);
        return at + vec3(x * std::cos(a) + 0.03f * noise3(vec3(u * 3, v, seed)), -len * u, x * std::sin(a) + 0.04f * noise3(vec3(u * 3, v, seed + 9)));
    }).paint(M_CANVAS, color, 0.6f));
}

// ---------------------------------------------------------------- stone

void Barriers::wall(const Way& way, float high, bool wired) {
    each(way, [&](vec2 a, vec2 b, float yaw, float len) {
        const vec2 dir = (b - a) / std::max(len, 1e-3f), side(-dir.y, dir.x);
        const auto tall = [&](vec2 p) { return high * (0.88f + 0.24f * noise3(vec3(p * 0.55f, 3))); };
        // Big ones at the foot, smaller as it goes up, every course breaking the joints of the one below.
        float y = 0;
        for (int c = 0; y < high * 1.2f; ++c) {
            const float course = glm::mix(0.30f, 0.17f, std::min(y / high, 1.0f)) * rng_.range(0.9f, 1.1f), deep = glm::mix(0.62f, 0.38f, std::min(y / high, 1.0f));
            for (float t = c % 2 ? -0.18f : 0.0f; t < len;) {
                const float w = glm::mix(0.62f, 0.34f, std::min(y / high, 1.0f)) * rng_.range(0.6f, 1.35f);
                const vec2 p = a + dir * std::min(t + w / 2, len);
                t += w * 0.97f;
                if (y + course * 0.6f > tall(p)) continue;
                const float g = rng_.range(0.48f, 0.98f);
                place_.solid.add(stoneBlock({w, course * 1.12f, deep * rng_.range(0.85f, 1.1f)}, 0.42f, 0.055f, rng_.next(), 4).paint(M_STONE, vec3(g, g, g * rng_.range(0.90f, 0.99f)), 0.6f),
                                 place(on(p, y + course / 2) + vec3(rng_.range(-0.03f, 0.03f), 0, rng_.range(-0.03f, 0.03f)), yaw + rng_.range(-0.09f, 0.09f), vec3(1), rng_.range(-0.05f, 0.05f), rng_.range(-0.05f, 0.05f)));
            }
            y += course;
        }
        // The top: stones on edge, like books, where they have not been taken.
        for (float t = 0.1f; t < len;) {
            const float w = rng_.range(0.12f, 0.24f);
            const vec2 p = a + dir * t;
            t += w * 1.15f;
            if (noise3(vec3(p * 0.4f, 9)) > 0.42f) continue;
            const float g = rng_.range(0.55f, 1.05f), h = rng_.range(0.22f, 0.36f);
            place_.solid.add(stoneBlock({w, h, rng_.range(0.30f, 0.42f)}, 0.4f, 0.04f, rng_.next(), 4).paint(M_STONE, vec3(g, g, g * 0.95f), 0.5f), place(on(p, tall(p) + h * 0.30f), yaw + rng_.range(-0.12f, 0.12f), vec3(1), 0, rng_.range(-0.28f, 0.05f)));
        }
        // What has come off it lies along the foot.
        for (float t = 0; t < len; t += rng_.range(0.5f, 1.6f)) {
            const float s = rng_.range(0.12f, 0.34f), away = (rng_.f() < 0.5f ? -1.0f : 1.0f) * rng_.range(0.40f, 0.85f);
            const vec2 p = a + dir * t + side * away;
            place_.solid.add(stoneBlock(vec3(s * 1.4f, s * 0.8f, s), 0.6f, 0.05f, rng_.next(), 4).paint(M_STONE, vec3(rng_.range(0.5f, 0.9f)), 0.7f), place(on(p, s * 0.2f), rng_.range(0, 6), vec3(1), rng_.range(-0.3f, 0.3f), rng_.range(-0.3f, 0.3f)));
        }
        for (float t = 0; t < len; t += 0.15f) {
            const vec2 p = a + dir * t + side * (rng_.f() < 0.5f ? -0.24f : 0.24f);
            hangWeed(place_.solid, on(p, tall(p) + 0.05f), rng_.range(0.15f, 0.6f), rng_.range(0.03f, 0.07f), rng_.next());
        }
        if (wired) {
            const int n = std::max(1, static_cast<int>(std::round(len / 2.6f)));
            std::vector<vec3> tops;
            for (int k = 0; k <= n; ++k) {
                const vec2 p = a + dir * (len * static_cast<float>(k) / static_cast<float>(n));
                const vec3 foot = on(p, tall(p) - 0.25f), top = foot + vec3(rng_.range(-0.08f, 0.08f), rng_.range(0.72f, 0.88f), rng_.range(-0.08f, 0.08f));
                place_.solid.add(tube({foot, glm::mix(foot, top, 0.5f) + 0.02f * vec3(rng_.range(-1, 1), 0, rng_.range(-1, 1)), top}, {0.040f, 0.034f, 0.030f}, 8).paint(M_BARK, kCedar * 0.7f, 0.4f));
                tops.push_back(top);
            }
            for (size_t k = 0; k + 1 < tops.size(); ++k)
                for (float down : {0.05f, 0.30f})
                    if (rng_.f() < 0.9f) {
                        strand(tops[k] - vec3(0, down, 0), tops[k + 1] - vec3(0, down, 0), rng_.range(0.02f, 0.14f), 0.0032f, M_IRON, kRust, true);
                        if (rng_.f() < 0.7f) hangWeed(place_.solid, glm::mix(tops[k], tops[k + 1], rng_.range(0.2f, 0.8f)) - vec3(0, down + 0.06f, 0), rng_.range(0.15f, 0.5f), 0.04f, rng_.next());
                    }
        }
        stop(a, b, 0.32f);
    });
}

void Barriers::boulders(const Way& way, float size) {
    each(way, [&](vec2 a, vec2 b, float, float len) {
        for (float t = 0; t < len;) {
            const float s = size * rng_.range(0.7f, 1.25f), g = rng_.range(0.5f, 0.85f);
            const vec2 p = glm::mix(a, b, std::min((t + s * 0.4f) / len, 1.0f)) + 0.12f * size * vec2(rng_.range(-1, 1), rng_.range(-1, 1));
            place_.solid.add(stoneBlock(vec3(s * 1.15f, s * 0.95f, s), 0.72f, s * 0.13f, rng_.next(), 10).paint(M_STONE, vec3(g, g, g * 0.96f), 0.6f), place(on(p, s * 0.28f), rng_.range(0, 6), vec3(1), rng_.range(-0.25f, 0.25f), rng_.range(-0.25f, 0.25f)));
            for (int k = 0; k < 4; ++k) hangWeed(place_.solid, on(p + 0.42f * s * vec2(rng_.range(-1, 1), rng_.range(-1, 1)), s * 0.62f), rng_.range(0.15f, 0.5f), 0.05f, rng_.next());
            place_.pillars.push_back({p.x, p.y, s * 0.5f});
            t += s * 0.85f;
        }
    });
}

// ---------------------------------------------------------------- wood

void Barriers::pickets(const Way& way, vec3 paint, float lost, float high) {
    each(way, [&](vec2 a, vec2 b, float yaw, float len) {
        const vec2 dir = (b - a) / std::max(len, 1e-3f);
        const int bays = std::max(1, static_cast<int>(std::round(len / 2.1f)));
        const float bay = len / static_cast<float>(bays);
        const auto worn = [&](vec3 p) { return glm::mix(kGrayWood * 0.75f, paint, ss(-0.15f, 0.25f, noise3(p * 1.7f) + 0.25f)) * rng_.range(0.75f, 1.05f); };
        for (int k = 0; k <= bays; ++k) {
            const vec2 p = a + dir * (bay * static_cast<float>(k));
            const mat4 at = place(on(p, -0.1f), yaw, vec3(1), rng_.range(-0.06f, 0.06f), rng_.range(-0.04f, 0.04f));
            place_.solid.add(box({0.10f, high + 0.24f, 0.10f}, 0.006f).paint(M_WOOD, worn(on(p)), 0.5f).grain(Mesh::Up), at * place({0, (high + 0.24f) / 2, 0}));
            place_.solid.add(stoneBlock({0.135f, 0.035f, 0.135f}, 0.2f, 0.004f, rng_.next(), 4).paint(M_WOOD, worn(on(p)), 0.5f), at * place({0, high + 0.255f, 0}));
        }
        for (int k = 0; k < bays; ++k) {
            const vec2 p = a + dir * (bay * static_cast<float>(k)), q = p + dir * bay;
            const float lean = rng_.range(-0.13f, 0.13f), drop = rng_.f() < 0.25f ? rng_.range(0.05f, 0.16f) : 0.0f;
            for (float y : {0.30f, high - 0.24f}) beam(place_.solid, on(p, y), on(q, y - drop), 0.030f, M_WOOD, worn(on(p)) * 0.85f);
            int gone = 0;
            for (float t = 0.115f; t < bay - 0.07f; t += 0.128f) {
                if (gone < 2 && rng_.f() < lost) {
                    ++gone;
                    continue;
                }
                gone = 0;
                const vec2 at = p + dir * t;
                const float slip = rng_.f() < 0.10f ? rng_.range(-0.30f, 0.30f) : rng_.range(-0.02f, 0.02f), broken = rng_.f() < 0.06f ? rng_.range(0.5f, 0.8f) : 1.0f;
                const float out = rng_.f() < 0.5f ? 0.040f : 0.036f;
                place_.solid.add(picket(0.072f, high * broken * rng_.range(0.98f, 1.02f), 0.018f).paint(M_WOOD, worn(on(at)), 0.5f).grain(Mesh::Up),
                                 place(on(at, 0.05f - drop * t / bay), yaw, vec3(1), lean * 0.3f, slip) * place({0, 0, out}));
            }
            for (int w = 0; w < 5; ++w) hangWeed(place_.solid, on(p + dir * rng_.range(0, bay), rng_.f() < 0.5f ? 0.34f : high - 0.2f) + vec3(0, 0, 0.05f), rng_.range(0.12f, 0.4f), rng_.range(0.02f, 0.05f), rng_.next());
        }
        stop(a, b, 0.14f);
    });
}

void Barriers::rails(const Way& way) {
    each(way, [&](vec2 a, vec2 b, float yaw, float len) {
        const vec2 dir = (b - a) / std::max(len, 1e-3f);
        const int bays = std::max(1, static_cast<int>(std::round(len / 2.7f)));
        const float bay = len / static_cast<float>(bays);
        for (int k = 0; k <= bays; ++k) {
            const vec2 p = a + dir * (bay * static_cast<float>(k));
            const vec3 foot = on(p, -0.2f), top = foot + vec3(rng_.range(-0.09f, 0.09f), rng_.range(1.45f, 1.65f), rng_.range(-0.09f, 0.09f));
            place_.solid.add(tube({foot, glm::mix(foot, top, 0.45f) + vec3(0.02f, 0, -0.01f), top}, {0.085f, 0.078f, 0.066f}, 9).paint(M_WOOD, kCedar * rng_.range(0.6f, 0.85f), 0.5f));
        }
        for (int k = 0; k < bays; ++k) {
            const vec2 p = a + dir * (bay * static_cast<float>(k)), q = p + dir * bay;
            for (float y : {0.42f, 0.78f, 1.14f}) {
                const bool down = rng_.f() < 0.14f;
                const vec3 u = on(p, y + rng_.range(-0.04f, 0.04f)), v = on(q, down ? 0.06f : y + rng_.range(-0.04f, 0.04f));
                const vec3 over = 0.12f * (v - u) / glm::length(v - u);
                place_.solid.add(tube({u - over, glm::mix(u, v, 0.35f) + vec3(0, rng_.range(-0.03f, 0.01f), 0), glm::mix(u, v, 0.7f) + vec3(0, rng_.range(-0.03f, 0.01f), 0), v + over}, {0.036f, 0.055f, 0.050f, 0.032f}, 6).paint(M_WOOD, kCedar * rng_.range(0.6f, 0.95f), 0.5f));
                for (int w = 0; w < 3; ++w) hangWeed(place_.solid, glm::mix(u, v, rng_.f()), rng_.range(0.1f, 0.5f), rng_.range(0.03f, 0.06f), rng_.next());
            }
        }
        (void)yaw;
        stop(a, b, 0.14f);
    });
}

void Barriers::wire(const Way& way, float high, const char* sign) {
    std::vector<vec3> tops, feet;
    each(way, [&](vec2 a, vec2 b, float, float len) {
        const int bays = std::max(1, static_cast<int>(std::round(len / 2.4f)));
        for (int k = tops.empty() ? 0 : 1; k <= bays; ++k) {
            const vec2 p = glm::mix(a, b, static_cast<float>(k) / static_cast<float>(bays));
            const vec3 foot = on(p, -0.2f), top = foot + vec3(rng_.range(-0.13f, 0.13f), high + 0.3f + rng_.range(-0.05f, 0.12f), rng_.range(-0.13f, 0.13f));
            place_.solid.add(tube({foot, glm::mix(foot, top, 0.33f) + 0.03f * vec3(rng_.range(-1, 1), 0, rng_.range(-1, 1)), glm::mix(foot, top, 0.7f) + 0.03f * vec3(rng_.range(-1, 1), 0, rng_.range(-1, 1)), top}, {0.062f, 0.054f, 0.050f, 0.043f}, 8).paint(rng_.f() < 0.5f ? M_BARK : M_WOOD, kCedar * rng_.range(0.55f, 0.8f), 0.5f));
            tops.push_back(top), feet.push_back(foot);
        }
        stop(a, b, 0.12f);
    });
    for (size_t k = 0; k + 1 < tops.size(); ++k)
        for (float t : {0.36f, 0.56f, 0.76f, 0.95f}) {
            const vec3 u = glm::mix(feet[k], tops[k], t), v = glm::mix(feet[k + 1], tops[k + 1], t);
            if (rng_.f() < 0.07f) continue;
            strand(u, v, rng_.range(0.01f, 0.10f), 0.0034f, M_IRON, kRust, true);
            if (!sign && rng_.f() < 0.5f) hangWeed(place_.solid, glm::mix(u, v, rng_.range(0.15f, 0.85f)) - vec3(0, 0.03f, 0), rng_.range(0.15f, 0.7f), rng_.range(0.03f, 0.07f), rng_.next());
        }
    if (!sign) return;
    // A plate wired up between every other pair of posts, facing the ground he stands on.
    const vec2 home(place_.start.x, place_.start.z);
    for (size_t k = 0; k + 1 < tops.size(); k += 2) {
        const vec3 mid = glm::mix(glm::mix(feet[k], tops[k], 0.76f), glm::mix(feet[k + 1], tops[k + 1], 0.76f), 0.5f), d = tops[k + 1] - tops[k];
        float yaw = std::atan2(-d.z, d.x);
        if (glm::dot(vec2(std::sin(yaw), std::cos(yaw)), home - vec2(mid.x, mid.z)) < 0) yaw += PI;
        const mat4 at = place(mid + vec3(0.03f * std::sin(yaw), -0.06f, 0.03f * std::cos(yaw)), yaw, vec3(1), 0, rng_.range(-0.07f, 0.07f));
        const float wide = 0.052f * static_cast<float>(std::string(sign).size()) + 0.08f;
        place_.solid.add(box({wide, 0.22f, 0.006f}, 0.002f).paint(M_ENAMEL, vec3(0.66f, 0.63f, 0.54f), 0.4f), at);
        place_.solid.add(box({wide - 0.03f, 0.19f, 0.0064f}, 0.002f).paint(M_ENAMEL, vec3(0.60f, 0.57f, 0.48f), 0.4f), at);
        place_.decals.push_back({sign, at * place({-0.026f * static_cast<float>(std::string(sign).size()), -0.03f, 0.0045f}), 0.075f, vec3(0.30f, 0.03f, 0.02f)});
    }
}

void Barriers::ropes(const Way& way) {
    std::vector<vec3> eyes;
    each(way, [&](vec2 a, vec2 b, float, float len) {
        const int bays = std::max(1, static_cast<int>(std::round(len / 1.9f)));
        for (int k = eyes.empty() ? 0 : 1; k <= bays; ++k) {
            const vec2 p = glm::mix(a, b, static_cast<float>(k) / static_cast<float>(bays));
            const vec3 foot = on(p, -0.2f), top = foot + vec3(rng_.range(-0.07f, 0.07f), rng_.range(1.28f, 1.38f), rng_.range(-0.07f, 0.07f)), neck = glm::mix(foot, top, 0.80f);
            place_.solid.add(tube({foot, neck}, {0.024f, 0.024f}, 8).paint(M_WOOD, vec3(1.15f, 1.02f, 0.78f), 0.3f));
            place_.solid.add(tube({neck, top}, {0.0255f, 0.0255f}, 8).paint(M_PAINT, vec3(1.35f, 1.32f, 1.22f), 0.2f));
            eyes.push_back(neck);
        }
        stop(a, b, 0.10f);
    });
    for (size_t k = 0; k + 1 < eyes.size(); ++k) {
        const float sag = rng_.range(0.05f, 0.13f);
        strand(eyes[k], eyes[k + 1], sag, 0.008f, M_CANVAS, vec3(1.15f, 1.02f, 0.76f), false);
        place_.solid.add(tube({eyes[k] - vec3(0, 0.02f, 0), eyes[k] + vec3(0, 0.02f, 0)}, {0.034f, 0.034f}, 8).paint(M_CANVAS, vec3(1.1f, 0.95f, 0.7f), 0.3f));
        for (float t : {0.33f, 0.70f}) rag(glm::mix(eyes[k], eyes[k + 1], t) - vec3(0, 4 * sag * t * (1 - t) - 0.01f, 0), kRed, rng_.range(0.16f, 0.30f));
    }
}

void Barriers::thorn(const Way& way, float high, float thick) {
    each(way, [&](vec2 a, vec2 b, float, float len) {
        const vec2 dir = (b - a) / std::max(len, 1e-3f), side(-dir.y, dir.x);
        for (float t = 0; t < len; t += 0.085f) {
            const vec2 p = a + dir * t + side * rng_.range(-0.5f, 0.5f) * thick;
            vec3 at = on(p, -0.05f), go = glm::normalize(vec3(rng_.range(-0.5f, 0.5f), 1, rng_.range(-0.5f, 0.5f)));
            const float r = rng_.range(0.009f, 0.021f), tall = high * rng_.range(0.7f, 1.2f), g = rng_.range(0.55f, 1.0f);
            std::vector<vec3> stem{at};
            for (int k = 0; k < 5; ++k) {
                go = glm::normalize(go + 0.75f * vec3(rng_.range(-1, 1), rng_.range(-0.35f, 0.45f), rng_.range(-1, 1)));
                stem.push_back(at += go * (tall * 0.27f));
            }
            place_.solid.add(tube(stem, {r * 1.4f, r, r * 0.85f, r * 0.65f, r * 0.45f, r * 0.2f}, 5).paint(M_BARK, vec3(g), 0.5f));
            for (int k = 1; k < 5; ++k)
                for (int n = 0; n < 2; ++n) {
                    const vec3 out = glm::normalize(vec3(rng_.range(-1, 1), rng_.range(-0.3f, 0.9f), rng_.range(-1, 1))), kink = glm::normalize(out + 0.8f * vec3(rng_.range(-1, 1), rng_.range(-0.5f, 0.8f), rng_.range(-1, 1)));
                    const vec3 from = stem[static_cast<size_t>(k)];
                    const float reach = rng_.range(0.10f, 0.26f);
                    place_.solid.add(tube({from, from + out * reach, from + out * reach + kink * reach * 0.9f}, {r * 0.45f, r * 0.32f, r * 0.10f}, 3).paint(M_BARK, vec3(g * 0.9f), 0.5f));
                }
            if (rng_.f() < 0.35f) hangWeed(place_.solid, stem[2 + rng_.next() % 3], rng_.range(0.12f, 0.6f), rng_.range(0.03f, 0.07f), rng_.next());
        }
        stop(a, b, std::max(0.22f, thick * 0.55f));
    });
}

void Barriers::farmGate(vec2 a, vec2 b, float ajar) {
    each({a, b}, [&](vec2, vec2, float yaw, float len) {
        const vec2 end = a + len * vec2(std::cos(yaw + ajar), -std::sin(yaw + ajar));
        const mat4 at = place(on(a, 0.10f), yaw + ajar, vec3(1), 0, std::atan2(on(end).y - on(a).y, len) - 0.02f);
        const vec3 gray = kGrayWood * 0.85f;
        for (float x : {0.06f, len - 0.06f}) place_.solid.add(stoneBlock({0.09f, 1.18f, 0.045f}, 0.1f, 0.006f, rng_.next(), 6).paint(M_WOOD, gray, 0.5f).grain(Mesh::Up), at * place({x, 0.62f, 0}));
        for (float y : {0.12f, 0.34f, 0.58f, 0.84f, 1.12f}) place_.solid.add(stoneBlock({len - 0.02f, 0.085f, 0.028f}, 0.1f, 0.006f, rng_.next(), 8).paint(M_WOOD, gray * rng_.range(0.8f, 1.1f), 0.5f), at * place({len / 2, y, 0.030f}, 0, vec3(1), 0, rng_.range(-0.012f, 0.012f)));
        beam(place_.solid, vec3(at * vec4(0.10f, 0.14f, -0.02f, 1)), vec3(at * vec4(len - 0.10f, 1.10f, -0.02f, 1)), 0.030f, M_WOOD, gray * 0.9f);
        for (vec2 p : {a, b}) {
            const vec3 foot = on(p, -0.2f);
            place_.solid.add(tube({foot, foot + vec3(0.02f, 0.9f, 0), foot + vec3(rng_.range(-0.05f, 0.05f), 1.78f, rng_.range(-0.05f, 0.05f))}, {0.105f, 0.095f, 0.088f}, 10).paint(M_WOOD, gray * 0.8f, 0.5f));
            place_.pillars.push_back({p.x, p.y, 0.14f});
        }
        // Chained to the post it shuts against, and nobody has the key.
        std::vector<vec3> chain;
        for (int k = 0; k <= 26 && ajar == 0; ++k) {
            const float t = static_cast<float>(k) * 2 * PI / 26;
            chain.push_back(vec3(at * vec4(len - 0.03f + 0.15f * std::cos(t), 0.90f + 0.035f * std::sin(t * 2) - 0.06f * std::cos(t), 0.135f * std::sin(t), 1)));
        }
        if (ajar == 0) place_.solid.add(tube(chain, {0.010f, 0.006f, 0.010f, 0.006f, 0.010f, 0.006f, 0.010f, 0.006f, 0.010f, 0.006f, 0.010f, 0.006f, 0.010f, 0.006f, 0.010f, 0.006f, 0.010f, 0.006f, 0.010f, 0.006f, 0.010f, 0.006f, 0.010f, 0.006f, 0.010f, 0.006f, 0.010f}, 6).paint(M_IRON, kRust, 0.5f));
        for (int k = 0; k < 9; ++k) hangWeed(place_.solid, vec3(at * vec4(rng_.range(0.1f, len - 0.1f), 0.34f + 0.26f * static_cast<float>(rng_.next() % 4), 0.05f, 1)), rng_.range(0.12f, 0.5f), rng_.range(0.03f, 0.06f), rng_.next());
        stop(a, end, 0.12f);
    });
}

void Barriers::pipeGate(vec2 a, vec2 b) {
    each({a, b}, [&](vec2, vec2, float yaw, float len) {
        const mat4 at = place(on(a), yaw, vec3(1), 0, std::atan2(on(b).y - on(a).y, len));
        const vec3 white(1.15f, 1.12f, 1.00f);
        const auto pipe = [&](std::vector<vec3> way, float r, vec3 tint) {
            for (vec3& p : way) p = vec3(at * vec4(p, 1));
            rod(place_.solid, way, r, M_PAINT, tint, 0.4f, 12);
        };
        for (float x : {0.0f, len}) {
            pipe({{x, -0.3f, 0}, {x, 1.32f, 0}}, 0.075f, white * 0.85f);
            place_.solid.add(ball(0.078f).paint(M_PAINT, white * 0.8f, 0.4f), at * place({x, 1.32f, 0}));
        }
        // The arm, red and white, and the stay under it.
        const int bands = std::max(3, static_cast<int>(len / 0.55f)) | 1;
        for (int k = 0; k < bands; ++k) {
            const float x0 = len * static_cast<float>(k) / static_cast<float>(bands), x1 = len * static_cast<float>(k + 1) / static_cast<float>(bands);
            pipe({{x0, 1.05f, 0}, {x1, 1.05f, 0}}, 0.045f, k % 2 ? vec3(0.46f, 0.045f, 0.030f) : white);
        }
        pipe({{0.04f, 0.45f, 0}, {len - 0.04f, 0.45f, 0}}, 0.032f, white * 0.8f);
        for (float t = 0.5f; t < 5; ++t) pipe({{len * t / 5, 0.45f, 0}, {len * t / 5, 1.05f, 0}}, 0.022f, white * 0.75f);
        for (float s : {-1.0f, 1.0f}) place_.solid.add(lathe({{0.0f, 0.004f}, {0.19f, 0.004f}, {0.20f, 0.0f}}, 28).paint(M_ENAMEL, vec3(0.42f, 0.030f, 0.020f), 0.4f), at * place({len / 2, 1.05f, s * 0.052f}, 0, vec3(1), s * PI / 2));
        block(place_.solid, vec3(at * vec4(len - 0.13f, 0.90f, 0, 1)) - vec3(0.035f, 0.05f, 0.035f), vec3(at * vec4(len - 0.13f, 0.90f, 0, 1)) + vec3(0.035f, 0.03f, 0.035f), M_IRON, vec3(0.8f), 0.4f, 0.006f);
        stop(a, b, 0.14f);
    });
}

void Barriers::boards(const Way& way, float high, vec3 paint) {
    each(way, [&](vec2 a, vec2 b, float yaw, float len) {
        const vec2 dir = (b - a) / std::max(len, 1e-3f);
        for (float t = 0; t < len;) {
            const float w = std::min(rng_.range(0.13f, 0.20f), len - t + 0.02f), g = rng_.range(0.6f, 1.05f);
            const vec2 p = a + dir * (t + w / 2);
            t += w;
            const float h = high + rng_.range(-0.05f, 0.05f) - (rng_.f() < 0.06f ? rng_.range(0.2f, 0.6f) : 0.0f);
            place_.solid.add(stoneBlock({w - 0.007f, h, 0.022f}, 0.06f, 0.004f, rng_.next(), 5).paint(M_WOOD, glm::mix(kGrayWood * 0.55f, paint, ss(-0.2f, 0.4f, noise3(vec3(p * 1.3f, 7)))) * g, 0.6f).grain(Mesh::Up), place(on(p, h / 2 - 0.02f), yaw, vec3(1), rng_.range(-0.015f, 0.015f), rng_.range(-0.012f, 0.012f)));
        }
        const int posts = std::max(1, static_cast<int>(std::round(len / 2.4f)));
        for (int k = 0; k <= posts; ++k) {
            const vec2 p = a + dir * (len * static_cast<float>(k) / static_cast<float>(posts));
            for (float s : {-0.065f, 0.065f}) place_.solid.add(box({0.10f, high + 0.12f, 0.09f}, 0.006f).paint(M_WOOD, kGrayWood * 0.55f, 0.6f).grain(Mesh::Up), place(on(p, high / 2), yaw) * place({0, 0, s}));
        }
        stop(a, b, 0.16f);
    });
}

void Barriers::ironGate(vec2 a, vec2 b, float high, float ajar) {
    const float half = glm::distance(a, b) / 2;
    const vec2 dir = (b - a) / (2 * half);
    const float yaw = std::atan2(-dir.y, dir.x);
    for (int side = 0; side < 2; ++side) {
        const vec2 hinge = side ? b : a;
        const mat4 at = place(on(hinge, 0.07f), side ? yaw + PI - ajar : yaw + ajar, vec3(1), 0, -0.018f);
        const auto bar = [&](vec3 p, vec3 q, float r) { rod(place_.solid, {vec3(at * vec4(p, 1)), vec3(at * vec4(q, 1))}, r, M_IRON, kRust * rng_.range(0.8f, 1.1f), 0.5f, 7); };
        const float w = half - 0.02f;
        const auto top = [&](float x) { return high * (0.86f + 0.14f * std::sin(PI / 2 * x / w)); };
        bar({0, 0, 0}, {0, high * 0.98f, 0}, 0.018f), bar({w, 0, 0}, {w, high, 0}, 0.014f);
        for (float y : {0.08f, 0.42f}) bar({0, y, 0}, {w, y, 0}, 0.012f);
        for (int k = 0; k < 6; ++k) {
            const float x0 = w * static_cast<float>(k) / 6, x1 = w * static_cast<float>(k + 1) / 6;
            bar({x0, top(x0) - 0.14f, 0}, {x1, top(x1) - 0.14f, 0}, 0.011f);
        }
        const int n = std::max(4, static_cast<int>(w / 0.115f));
        for (int k = 1; k < n; ++k) {
            const float x = w * static_cast<float>(k) / static_cast<float>(n), bent = rng_.f() < 0.12f ? rng_.range(-0.05f, 0.05f) : 0.0f, end = top(x);
            if (rng_.f() < 0.04f) continue;
            rod(place_.solid, {vec3(at * vec4(x, 0.08f, 0, 1)), vec3(at * vec4(x + bent, end * 0.55f, bent, 1)), vec3(at * vec4(x, end, 0, 1))}, 0.0075f, M_IRON, kRust * rng_.range(0.75f, 1.1f), 0.5f, 6);
            place_.solid.add(lathe({{0.0f, 0.085f}, {0.006f, 0.060f}, {0.017f, 0.026f}, {0.008f, 0.006f}, {0.012f, 0.0f}}, 6).paint(M_IRON, kRust, 0.5f), at * place({x, end, 0}, 0, vec3(1, 1, 0.5f)));
        }
        for (int k = 0; k < 8; ++k) hangWeed(place_.solid, vec3(at * vec4(rng_.range(0.05f, w), rng_.f() < 0.5f ? 0.42f : high * 0.80f, 0.01f, 1)), rng_.range(0.15f, 0.7f), rng_.range(0.03f, 0.06f), rng_.next());
        const vec4 end = at * vec4(w, 0, 0, 1);
        stop(hinge, {end.x, end.z}, 0.10f);
    }
}

void Barriers::barricade(vec2 a, vec2 b) {
    each({a, b}, [&](vec2, vec2, float yaw, float len) {
        const auto leg = [&](vec2 p) {
            const vec3 top = on(p, 1.12f);
            const vec3 out = vec3(place({0, 0, 0}, yaw) * vec4(0, 0, 0.36f, 0));
            for (float s : {-1.0f, 1.0f}) beam(place_.solid, vec3(on({p.x + s * out.x, p.y + s * out.z}, -0.05f)), top + vec3(0, 0.03f, 0) - s * 0.05f * out, 0.040f, M_WOOD, vec3(0.95f, 0.88f, 0.74f));
            beam(place_.solid, on({p.x - 0.6f * out.x, p.y - 0.6f * out.z}, 0.45f), on({p.x + 0.6f * out.x, p.y + 0.6f * out.z}, 0.45f), 0.022f, M_WOOD, vec3(0.9f, 0.84f, 0.7f));
        };
        const int n = std::max(1, static_cast<int>(std::round(len / 2.3f)));
        for (int k = 0; k <= n; ++k) leg(glm::mix(a, b, (static_cast<float>(k) + (k == 0 ? 0.08f : k == n ? -0.08f : 0.0f)) / static_cast<float>(n)));
        // Two planks, black and white on the slant, as the state paints them.
        const mat4 at = place(on(a), yaw, vec3(1), 0, std::atan2(on(b).y - on(a).y, len));
        for (vec2 y : {vec2(0.98f, 0.24f), vec2(0.60f, 0.20f)}) {
            const int stripes = static_cast<int>(len / 0.30f);
            for (float s : {-1.0f, 1.0f}) {
                place_.solid.add(box({len, y.y, 0.028f}, 0.003f).paint(M_WOOD, vec3(1.25f, 1.22f, 1.12f), 0.3f), at * place({len / 2, y.x, s * 0.045f}));
                for (int k = 0; k < stripes; k += 2) {
                    const float x = len * static_cast<float>(k) / static_cast<float>(stripes), w = len / static_cast<float>(stripes), slant = y.y * 0.9f;
                    Mesh q;
                    const auto p = [&](float px, float py) { return vec3(glm::clamp(px, 0.0f, len), y.x + py, s * 0.0600f); };
                    const vec3 c[] = {p(x, -y.y / 2 + 0.004f), p(x + w, -y.y / 2 + 0.004f), p(x + w + slant, y.y / 2 - 0.004f), p(x + slant, y.y / 2 - 0.004f)};
                    for (vec3 v : c) q.v.push_back({v, {0, 0, s}});
                    q.i = s > 0 ? std::vector<uint32_t>{0, 1, 2, 0, 2, 3} : std::vector<uint32_t>{0, 2, 1, 0, 3, 2};
                    place_.solid.add(q.paint(M_WOOD, vec3(0.06f), 0.3f), at);
                }
            }
        }
        stop(a, b, 0.22f);
    });
}

// ---------------------------------------------------------------- what came down

void Barriers::heap(vec2 at, vec2 half, float high, float yaw) {
    const mat4 turn = place({at.x, 0, at.y}, yaw);
    const auto spot = [&](float x, float z) {
        const vec4 p = turn * vec4(x * half.x, 0, z * half.y, 1);
        return vec2(p.x, p.z);
    };
    const auto swell = [&](float x, float z) { return high * std::max(0.0f, 1 - x * x) * std::max(0.0f, 1 - z * z); };
    // What is under it all: plaster, brick and mud, run together.
    place_.solid.add([&] {
        Mesh m = sheet(26, 26, [&](float u, float v) {
            const float x = 2 * u - 1, z = 1 - 2 * v;
            const vec2 p = spot(x, z);
            return on(p, 0.72f * swell(x, z) * (0.8f + 0.5f * noise3(vec3(p * 2.1f, 4))) + 0.05f * noise3(vec3(p * 7.0f, 2)) - 0.10f);
        });
        return m.paint(M_SILT, vec3(0.62f, 0.58f, 0.52f), 0.8f);
    }());
    const float area = half.x * half.y;
    for (int k = 0; k < static_cast<int>(26 * area) + 14; ++k) {
        const float x = rng_.range(-0.95f, 0.95f), z = rng_.range(-0.95f, 0.95f), h = swell(x, z);
        const vec2 p = spot(x, z);
        const mat4 lie = place(on(p, h * rng_.range(0.45f, 1.0f) + 0.02f), rng_.range(0, 6.28f), vec3(1), rng_.range(-0.35f, 0.35f), rng_.range(-0.45f, 0.45f));
        const float what = rng_.f();
        if (what < 0.45f) place_.solid.add(stoneBlock({rng_.range(0.7f, 2.2f), 0.028f, rng_.range(0.11f, 0.17f)}, 0.15f, 0.006f, rng_.next(), 6).paint(M_WOOD, kGrayWood * rng_.range(0.4f, 1.0f), 0.7f), lie);
        else if (what < 0.62f) place_.solid.add(stoneBlock({rng_.range(1.2f, 2.8f), 0.16f, 0.055f}, 0.15f, 0.008f, rng_.next(), 7).paint(M_WOOD, kDarkWood * rng_.range(0.7f, 1.3f), 0.7f), lie);
        else if (what < 0.86f) place_.solid.add(stoneBlock({0.205f, 0.06f, 0.10f}, 0.2f, 0.006f, rng_.next(), 4).paint(M_STONE, vec3(0.62f, 0.28f, 0.20f) * rng_.range(0.6f, 1.1f), 0.6f), lie);
        else place_.solid.add(stoneBlock(vec3(0.3f, 0.2f, 0.28f) * rng_.range(0.6f, 1.6f), 0.4f, 0.05f, rng_.next(), 5).paint(M_STONE, vec3(rng_.range(0.5f, 0.9f)), 0.6f), lie);
    }
    // A few of the long ones stand up out of it.
    for (int k = 0; k < static_cast<int>(2 * area) + 4; ++k) {
        const vec2 p = spot(rng_.range(-0.8f, 0.8f), rng_.range(-0.7f, 0.7f));
        const vec3 foot = on(p, -0.1f), go = glm::normalize(vec3(rng_.range(-1, 1), rng_.range(0.35f, 1.3f), rng_.range(-1, 1)));
        beam(place_.solid, foot, foot + go * rng_.range(1.3f, 2.5f) * std::max(0.7f, high), 0.042f, M_WOOD, kDarkWood * rng_.range(0.8f, 1.3f));
        hangWeed(place_.solid, foot + go * rng_.range(0.7f, 1.3f), rng_.range(0.2f, 0.7f), 0.05f, rng_.next());
    }
    for (int i = 0; i <= static_cast<int>(half.x / 0.25f); ++i)
        for (int j = 0; j <= static_cast<int>(half.y / 0.25f); ++j) {
            const float x = -0.8f + 1.6f * static_cast<float>(i) / std::max(1.0f, std::floor(half.x / 0.25f)), z = -0.8f + 1.6f * static_cast<float>(j) / std::max(1.0f, std::floor(half.y / 0.25f));
            const vec2 p = spot(x, z);
            place_.pillars.push_back({p.x, p.y, 0.26f});
        }
}

void Barriers::fallen(vec2 foot, vec2 top, float r) {
    const vec3 a = on(foot, r * 0.9f), b = on(top, r * 0.7f), d = b - a;
    // It came up with its roots, and lies on its broken boughs.
    drownedTree(place_.solid, a, glm::normalize(d), r, glm::length(d) * 0.55f, 4, rng_.next());
    for (int k = 0; k < 11; ++k) {
        const float t = static_cast<float>(k) * 2 * PI / 11 + rng_.range(-0.2f, 0.2f);
        const vec3 back = -glm::normalize(d), u = glm::normalize(glm::cross(back, vec3(0, 1, 0))), v = glm::cross(u, back);
        const vec3 out = glm::normalize(u * std::cos(t) + v * std::sin(t) + back * rng_.range(0.0f, 0.5f));
        const float len = r * rng_.range(2.2f, 4.0f);
        place_.solid.add(tube({a, a + out * len * 0.4f + back * 0.05f, a + out * len * 0.8f + vec3(0, rng_.range(-0.08f, 0.08f), 0), a + out * len}, {r * 0.45f, r * 0.28f, r * 0.14f, r * 0.04f}, 7).paint(M_BARK, vec3(0.6f), 0.5f));
    }
    for (int k = 0; k < 16; ++k) hangWeed(place_.solid, glm::mix(a, b, rng_.f()) + vec3(rng_.range(-1, 1) * r * 0.8f, r * 0.5f, 0), rng_.range(0.2f, 0.6f), 0.06f, rng_.next());
    stop(foot, top, r + 0.12f);
}
