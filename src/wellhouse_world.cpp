#include "wellhouse_world.h"

#include <algorithm>
#include <cmath>

#include <glm/gtc/matrix_transform.hpp>

#include "barriers.h"
#include "furniture.h"
#include "ruins.h"
#include "told.h"
#include "util.h"
#include "valley.h"

using glm::mat4;
using glm::vec2;
using glm::vec3;
using glm::vec4;

namespace {
constexpr float PI = 3.14159265f;

// A point in the room: angle 0 is the door, a quarter turn is +x.
vec3 polar(float angle, float r, float y = 0) { return {std::sin(angle) * r, y, std::cos(angle) * r}; }

// Where the child lies: middle, and the direction along the wall.
const float kRestAngle = -PI * 0.61f;
vec3 restPoint(float along, float out, float y) {
    const vec3 c = polar(kRestAngle, 2.42f);
    const vec3 r = glm::normalize(vec3(c.x, 0, c.z)), t(r.z, 0, -r.x);
    return c + t * along + r * out + vec3(0, y, 0);
}

vec3 bezier(vec3 a, vec3 b, vec3 c, float t) {
    return a * (1 - t) * (1 - t) + b * 2.0f * t * (1 - t) + c * t * t;
}
// How far from the middle the fields end, on the left (-1) and on the right.
float edgeX(float side, float z) { return 10.7f + 0.45f * std::sin(z * 0.11f + side); }
}  // namespace

// ---------------------------------------------------------------- heightmaps



void World::buildGround() {
    ground.lo = {-16, -32};
    ground.hi = {16, 48};
    ground.w = 1600;
    ground.h = 4000;
    ground.data.resize(static_cast<size_t>(ground.w) * ground.h);
    rows(ground.h, [this](int y) {
        for (int x = 0; x < ground.w; ++x) {
            const vec2 p = ground.lo + (vec2(x, y) + 0.5f) * ground.cell();
            const float broad = broadGround(p);
            const float lumps = fbm(vec3(p.x * 1.7f, 11, p.y * 1.7f), 4);
            const float fine = fbm(vec3(p.x * 9, 23, p.y * 9), 3);
            const float pool = ss(0.02f, -0.16f, lumps + 0.35f * fbm(vec3(p.x * 0.5f, 5, p.y * 0.5f), 2));
            // Standing water lies flat: the lumps go out of it.
            const float h = broad + 0.075f * std::max(lumps, -0.09f) + 0.012f * fine * (1 - pool);
            ground.data[static_cast<size_t>(y) * ground.w + x] = {h, glm::clamp(0.35f + 0.65f * pool, 0.0f, 1.0f)};
        }
    });
    // Howard Pask, going out.
    bool left = false;
    for (float z = 40.2f; z > 4.1f; z -= 0.64f, left = !left) {
        const float yaw = std::atan2(pathX(z) - pathX(z - 0.6f), 0.6f);
        ground.boot({pathX(z) * ss(4, 9, z), z}, yaw + 0.06f * noise3(vec3(z)), left, 0.034f, 0.95f);
    }

    silt.lo = {-4, -4};
    silt.hi = {4, 4};
    silt.w = silt.h = 1024;
    silt.data.resize(1024 * 1024);
    rows(silt.h, [this](int y) {
        for (int x = 0; x < silt.w; ++x) {
            const vec2 p = silt.lo + (vec2(x, y) + 0.5f) * silt.cell();
            const float r = glm::length(p);
            float h = 0.012f * fbm(vec3(p.x * 1.1f, 2, p.y * 1.1f), 3) + 0.0022f * fbm(vec3(p.x * 14, 8, p.y * 14), 3);
            h += 0.05f * ss(2.55f, 3.05f, r) + 0.035f * ss(1.1f, 0.85f, r);  // it creeps up the walls and the curb
            // The channel from the overflow: smooth, a little wider than a child's shoulders.
            float best = 9, along = 0;
            const vec3 a(0, 0, -3.3f), b(-0.25f, 0, -1.75f), c = restPoint(0.15f, -0.25f, 0);
            vec2 from(a.x, a.z);
            for (int k = 1; k <= 24; ++k) {
                const vec3 q = bezier(a, b, c, k / 24.0f);
                const vec2 to(q.x, q.z), way = to - from;
                const float t = glm::clamp(glm::dot(p - from, way) / glm::dot(way, way), 0.0f, 1.0f), off = glm::length(p - from - way * t);
                if (off < best) best = off, along = (static_cast<float>(k - 1) + t) / 24.0f;
                from = to;
            }
            const float width = 0.17f + 0.015f * std::sin(along * 21.0f);
            const float in = 1 - ss(width * 0.55f, width, best);
            h = h * (1 - 0.8f * in) - 0.030f * in + 0.014f * std::exp(-std::pow((best - width * 1.12f) / 0.035f, 2.0f));
            silt.data[static_cast<size_t>(y) * silt.w + x] = {h, 0.30f + 0.25f * in};
        }
    });
    // Howard inside: in from the door, to her, to the box, and back to where he sat.
    auto track = [this](std::vector<vec2> way) {
        bool l = false;
        for (size_t k = 0; k + 1 < way.size(); ++k) {
            const vec2 d = way[k + 1] - way[k];
            const int steps = std::max(1, static_cast<int>(glm::length(d) / 0.52f));
            for (int s = 0; s < steps; ++s, l = !l)
                silt.boot(way[k] + d * (static_cast<float>(s) / steps), std::atan2(-d.x, -d.y), l, 0.016f);
        }
    };
    track({{0.05f, 3.5f}, {-0.35f, 2.2f}, {-1.35f, 1.25f}, {-1.55f, 0.15f}});
    track({{-0.2f, 2.35f}, {1.1f, 1.75f}, {1.8f, 0.8f}});
    track({{1.75f, 1.0f}, {0.6f, 2.0f}, {-1.0f, 1.65f}, {-1.45f, 0.75f}});

    const float s = 0.25f;
    const int nx = static_cast<int>(72 / s), nz = static_cast<int>(100 / s);
    terrain = sheet(nz, nx, [&](float u, float v) {
        const vec2 p(-36 + v * 72, -42 + u * 100);
        return vec3(p.x, ground.contains(p) ? ground.height(p) : broadGround(p), p.y);
    });
    // Leave a hole where the house stands: it has its own floor.
    std::vector<uint32_t> kept;
    for (size_t k = 0; k < terrain.i.size(); k += 3) {
        const vec3 c = (terrain.v[terrain.i[k]].p + terrain.v[terrain.i[k + 1]].p + terrain.v[terrain.i[k + 2]].p) / 3.0f;
        if (std::abs(c.x) > kHouse - 0.3f || std::abs(c.z) > kHouse - 0.3f)
            kept.insert(kept.end(), {terrain.i[k], terrain.i[k + 1], terrain.i[k + 2]});
    }
    terrain.i = kept;
    terrain.paint(M_MUD);
    tintGround(terrain, kShore);
    horizon = farGround(valley(), {-36, -42, 36, 58});

    floor = sheet(300, 300, [&](float u, float v) {
        const vec2 p(-3.7f + v * 7.4f, -3.7f + u * 7.4f);
        return vec3(p.x, silt.height(p), p.y);
    });
    floor.paint(M_MUD, vec3(1.12f, 1.1f, 1.06f));
}

// ---------------------------------------------------------------- the house

void World::buildHouse() {
    Rng rng(41);
    const float slotHalf = 0.178f, slotTop = 0.27f;  // the overflow, fourteen inches by ten

    // Inner wall: coursed field stone around the ring, leaving out the door and the overflow.
    float y = -0.05f;
    int course = 0;
    while (y < kCeiling + 0.05f) {
        const float h = course == 0 ? slotTop + 0.05f : rng.range(0.20f, 0.31f);
        float a = rng.range(0, 0.1f);
        const float end = a + 2 * PI;
        while (a < end - 0.02f) {
            float len = rng.range(0.26f, 0.62f) / kRoom;
            if (end - a - len < 0.07f) len = end - a;
            const float mid = a + len / 2;
            const vec3 c = polar(mid, kRoom);
            const float half = len * kRoom / 2;
            const bool door = c.z > 0 && std::abs(c.x) < kDoorHalf + half + 0.05f && y < kDoorTop - 0.08f;
            const bool slot = c.z < 0 && std::abs(c.x) < slotHalf + half + 0.02f && y + 0.01f < slotTop;
            if (!door && !slot) {
                const float sink = rng.range(-0.035f, 0.03f);
                Mesh s = stoneBlock({len * kRoom * 1.02f - 0.012f, h - 0.012f, 0.36f}, 0.34f, 0.045f, rng.next(), 6);
                const float g = rng.range(0.72f, 1.12f);
                s.paint(M_STONE, vec3(g, g * rng.range(0.96f, 1.0f), g * rng.range(0.9f, 0.98f)),
                        glm::clamp(0.75f - y * 0.28f + rng.range(-0.15f, 0.15f), 0.0f, 1.0f));
                solid.add(s, place(polar(mid, kRoom + 0.18f + sink, y + h / 2), mid, vec3(1), rng.range(-.02f, .02f),
                                   rng.range(-.02f, .02f)));
            }
            a += len;
        }
        y += h;
        ++course;
    }
    // Mortar behind the stones, open at the same two places.
    Mesh back = sheet(180, 24, [&](float u, float v) { return polar(u * 2 * PI, kRoom + 0.11f, -0.1f + v * 2.6f); });
    std::vector<uint32_t> kept;
    for (size_t k = 0; k < back.i.size(); k += 3) {
        const vec3 c = (back.v[back.i[k]].p + back.v[back.i[k + 1]].p + back.v[back.i[k + 2]].p) / 3.0f;
        if (c.z > 0 && std::abs(c.x) < kDoorHalf && c.y < kDoorTop) continue;
        if (c.z < 0 && std::abs(c.x) < slotHalf + 0.05f && c.y < slotTop + 0.05f) continue;
        kept.insert(kept.end(), {back.i[k], back.i[k + 1], back.i[k + 2]});
    }
    back.i = kept;
    solid.add(back.paint(M_SILT, vec3(0.45f), 0.6f));

    // Door jambs and lintel, dressed stone right through the wall.
    for (float side : {-1.0f, 1.0f}) {
        float jy = -0.1f;
        for (int k = 0; k < 6; ++k) {
            const float h = 0.36f;
            Mesh s = stoneBlock({0.42f, h - 0.012f, 1.16f}, 0.16f, 0.022f, rng.next(), 7);
            const float g = rng.range(0.85f, 1.05f);
            solid.add(s.paint(M_STONE, vec3(g), 0.6f - 0.07f * k), place({side * (kDoorHalf + 0.21f), jy + h / 2, 3.42f}));
            jy += h;
        }
    }
    solid.add(stoneBlock({2.1f, 0.34f, 1.2f}, 0.14f, 0.025f, 77, 9).paint(M_STONE, vec3(0.95f), 0.3f),
              place({0, kDoorTop + 0.16f, 3.42f}));
    solid.add(stoneBlock({1.15f, 0.16f, 1.1f}, 0.2f, 0.02f, 78, 8).paint(M_STONE, vec3(0.8f), 0.9f), place({0, -0.045f, 3.45f}));

    // The overflow: four dressed slabs and a dark throat running out under the wall.
    const float zs = -(kRoom + 0.42f);
    solid.add(stoneBlock({0.74f, 0.13f, 0.95f}, 0.2f, 0.012f, 81, 7).paint(M_STONE, vec3(0.9f), 0.7f), place({0, slotTop + 0.065f, zs}));
    for (float side : {-1.0f, 1.0f})
        solid.add(stoneBlock({0.2f, slotTop + 0.1f, 0.95f}, 0.2f, 0.012f, side > 0 ? 82 : 83, 7).paint(M_STONE, vec3(0.85f), 0.85f),
                  place({side * (slotHalf + 0.1f), slotTop / 2 - 0.03f, zs}));
    solid.add(box({0.5f, 0.6f, 0.1f}).paint(M_VOID), place({0, 0.1f, -3.98f}));

    // Outer walls: a square of rougher, bigger stones.
    for (int side = 0; side < 4; ++side) {
        const float yaw = side * PI / 2;
        const mat4 turn = glm::rotate(mat4(1), yaw, vec3(0, 1, 0));
        solid.add(box({kHouse * 2 - 0.35f, side == 0 ? 0.5f : 3.0f, 0.1f}).paint(M_SILT, vec3(0.4f), 0.5f),
                  turn * place({0, side == 0 ? 2.5f : 1.35f, kHouse - 0.32f}));
        if (side == 0)
            for (float s : {-1.0f, 1.0f})
                solid.add(box({kHouse - 0.6f, 3.0f, 0.1f}).paint(M_SILT, vec3(0.4f), 0.5f), place({s * (kHouse / 2 + 0.36f), 1.3f, kHouse - 0.32f}));
        float wy = -0.25f;
        while (wy < 2.75f) {
            const float h = rng.range(0.26f, 0.42f);
            float x = -kHouse - 0.02f;
            while (x < kHouse) {
                float len = rng.range(0.35f, 0.95f);
                if (kHouse - x - len < 0.25f) len = kHouse - x;
                const float mid = x + len / 2;
                const bool door = side == 0 && std::abs(mid) < kDoorHalf + 0.12f + len / 2 && wy < kDoorTop + 0.2f;
                if (!door) {
                    const float g = rng.range(0.6f, 1.0f);
                    Mesh s = stoneBlock({len - 0.015f, h - 0.015f, 0.5f}, 0.38f, 0.06f, rng.next(), 6);
                    s.paint(M_STONE, vec3(g, g, g * 0.95f), glm::clamp(0.95f - wy * 0.2f, 0.f, 1.f));
                    solid.add(s, turn * place({mid, wy + h / 2, kHouse - 0.24f + rng.range(-0.04f, 0.05f)}));
                }
                x += len;
            }
            wy += h;
        }
    }

    // Ceiling: heavy beams and planks, black with water.
    for (int k = 0; k < 7; ++k) {
        const float z = -2.7f + 0.9f * k;
        solid.add(stoneBlock({7.0f, 0.24f, 0.22f}, 0.25f, 0.02f, 200 + k, 14).paint(M_WOOD, vec3(rng.range(0.6f, 0.85f)), 0.8f),
                  place({0, kCeiling + 0.1f, z}, rng.range(-0.012f, 0.012f)));
    }
    for (int k = 0; k < 28; ++k)
        solid.add(stoneBlock({0.255f, 0.05f, 7.2f}, 0.2f, 0.008f, 300 + k, 6).paint(M_WOOD, vec3(rng.range(0.45f, 0.7f)), 0.7f),
                  place({-3.5f + 0.262f * k, kCeiling + 0.25f, 0}));
    // Roof: a low stone hip, slabs on slabs.
    solid.add(box({7.7f, 0.12f, 7.7f}).paint(M_STONE, vec3(0.5f), 0.8f), place({0, 2.72f, 0}));
    for (int ring = 0; ring < 6; ++ring) {
        const float r = kHouse + 0.18f - ring * 0.72f, ry = 2.82f + ring * 0.17f;
        for (int side = 0; side < 4; ++side) {
            const mat4 turn = glm::rotate(mat4(1), side * PI / 2, vec3(0, 1, 0));
            for (float x = -r; x < r - 0.05f;) {
                float len = std::min(rng.range(0.5f, 1.0f), r - x);
                Mesh s = stoneBlock({len, 0.1f, 0.95f}, 0.3f, 0.03f, rng.next(), 5);
                const float g = rng.range(0.5f, 0.8f);
                solid.add(s.paint(M_STONE, vec3(g, g, g * 1.04f), 0.9f), turn * place({x + len / 2, ry, r - 0.42f}, 0, vec3(1), 0.23f));
                x += len;
            }
        }
    }

    // The iron door, standing open.
    {
        Mesh d;
        d.add(box({1.04f, 2.0f, 0.05f}, 0.008f).paint(M_IRON, vec3(1), 0.4f), place({0.52f, 1.0f, 0}));
        for (float ry : {0.25f, 1.0f, 1.75f}) d.add(box({1.02f, 0.1f, 0.03f}, 0.006f).paint(M_IRON, vec3(0.8f), 0.4f), place({0.52f, ry, 0.035f}));
        for (float ry : {0.25f, 1.0f, 1.75f})
            for (int k = 0; k < 6; ++k)
                d.add(lathe({{0.0f, 0.02f}, {0.012f, 0.016f}, {0.02f, 0.0f}}, 8).paint(M_IRON, vec3(0.9f), 0.4f),
                      place({0.1f + 0.17f * k, ry, 0.048f}, 0, vec3(1), PI / 2));
        d.add(tube({{0.9f, 0.9f, 0.02f}, {0.9f, 0.9f, 0.11f}, {0.9f, 1.12f, 0.11f}, {0.9f, 1.12f, 0.02f}}, {0.012f}, 8).paint(M_IRON, vec3(0.7f)));
        // Torn lead still hanging in the frame's edge.
        for (float ry : {0.5f, 1.35f}) d.add(box({0.03f, 0.16f, 0.09f}, 0.005f).paint(M_LEAD), place({1.05f, ry, 0}, 0, vec3(1), 0, 0.1f));
        solid.add(d, place({-kDoorHalf - 0.02f, 0.03f, kHouse + 0.12f}, -1.95f));
        for (float t : {0.2f, 0.6f, 1.0f}) {
            const float a = -1.95f;
            pillars.push_back({-kDoorHalf - 0.02f + std::cos(a) * t, kHouse + 0.12f - std::sin(a) * t, 0.08f});
        }
    }
    for (float ry : {0.3f, 1.0f, 1.75f})
        solid.add(tube({{-kDoorHalf - 0.02f, ry - 0.07f, kHouse + 0.12f}, {-kDoorHalf - 0.02f, ry + 0.07f, kHouse + 0.12f}}, {0.026f}, 10).paint(M_IRON));

    // Pondweed, hung where the water left it.
    auto hang = [&](vec3 from, float len, float width, uint32_t seed) {
        std::vector<vec3> path;
        for (int k = 0; k <= 8; ++k) {
            const float t = k / 8.0f;
            path.push_back(from + vec3(0.05f * noise3(vec3(t * 2, seed, 1)), -len * t, 0.05f * noise3(vec3(t * 2, seed, 2))));
        }
        const float g = 0.7f + 0.3f * noise3(vec3(seed, 0, 0));
        solid.add(ribbon(path, width, vec3(std::cos(static_cast<float>(seed)), 0, std::sin(static_cast<float>(seed))), seed).paint(M_WEED, vec3(g), 0.9f));
    };
    for (int k = 0; k < 90; ++k) {
        const float a = rng.range(0, 2 * PI), r = std::sqrt(rng.f()) * 2.8f;
        const int beam = rng.next() % 7;
        vec3 p = polar(a, r);
        p.z = -2.7f + 0.9f * beam + rng.range(-0.1f, 0.1f);
        if (glm::length(vec2(p.x, p.z)) > 2.85f) continue;
        hang({p.x, kCeiling + 0.02f, p.z}, rng.range(0.08f, 0.42f), rng.range(0.012f, 0.03f), 500 + k);
    }
    for (int k = 0; k < 46; ++k) {  // and lime, a tooth at a time
        const float len = 0.03f + 0.13f * std::pow(rng.f(), 2.0f);
        const vec3 p(rng.range(-2.4f, 2.4f), kCeiling + 0.005f, -2.7f + 0.9f * static_cast<float>(rng.next() % 7) + rng.range(-0.08f, 0.08f));
        if (glm::length(vec2(p.x, p.z)) > 2.8f) continue;
        solid.add(tube({p + vec3(0, 0.02f, 0), p - vec3(0, len * 0.4f, 0), p - vec3(0.002f, len, 0)}, {0.013f, 0.006f, 0.0015f}, 7).paint(M_STONE, vec3(1.30f, 1.24f, 1.06f), 0.9f));
    }
    for (int k = 0; k < 260; ++k) {
        const int side = rng.next() % 4;
        const vec3 p = vec3(glm::rotate(mat4(1), side * PI / 2, vec3(0, 1, 0)) *
                            glm::vec4(rng.range(-4.1f, 4.1f), 2.86f, kHouse + 0.26f, 1));
        hang(p, rng.range(0.15f, 0.95f) * (side == 0 && std::abs(p.x) < 0.7f ? 0.5f : 1.0f), rng.range(0.015f, 0.045f), 700 + k);
    }
}

// ---------------------------------------------------------------- what is in the room

void World::buildContents() {
    Rng rng(97);
    // The well: two courses and a worn cap, around something that gives nothing back.
    // Its stones are cut to the circle, wider at the outside.
    auto cut = [](Mesh m, float radius) {
        for (Vertex& v : m.v) {
            const float turn = v.p.x / radius, r = radius + v.p.z;
            v.p.x = r * std::sin(turn), v.p.z = r * std::cos(turn) - radius;
        }
        return m.smooth();
    };
    for (int c = 0; c < 2; ++c)
        for (int k = 0; k < 13; ++k) {
            const float a = (k + 0.5f * c) * 2 * PI / 13;
            const float g = rng.range(0.75f, 1.0f);
            solid.add(cut(stoneBlock({0.360f, 0.27f, 0.26f}, 0.3f, 0.025f, rng.next(), 9), 0.76f).paint(M_STONE, vec3(g), 0.75f),
                      place(polar(a, 0.76f, 0.13f + 0.265f * c), a));
        }
    Mesh cap;
    for (int k = 0; k < 11; ++k) {
        const float a = k * 2 * PI / 11;
        const float g = rng.range(0.9f, 1.1f);
        cap.add(cut(stoneBlock({0.436f, 0.11f, 0.33f}, 0.30f, 0.011f, rng.next(), 13), 0.77f).paint(M_STONE, vec3(g), 0.55f), place(polar(a, 0.77f, 0.585f), a));
    }
    solid.add(cap);
    solid.add(lathe({{0.63f, 0.62f}, {0.625f, 0.4f}, {0.62f, 0.33f}}, 48).paint(M_STONE, vec3(0.35f), 1.0f));
    solid.add(sheet(40, 2, [](float u, float v) { return polar(u * 2 * PI, v * 0.66f, 0.36f); }).paint(M_VOID));
    pillars.push_back({0, 0, 0.93f});

    // Canvas over a small shape. It stays vague on purpose, and nothing ever lifts it.
    auto mound = [](float a, float o) {  // a: along the wall, o: outward, meters
        const float body = std::exp(-std::pow(o / 0.19f, 2.0f)) * ss(0.62f, 0.38f, std::abs(a));
        return 0.215f * body * (0.82f + 0.18f * std::cos(a * 5.0f + 0.6f));
    };
    // Howard's overcoat on top of the canvas, collar toward the door. Once over somebody, and once over nobody.
    const auto cover = [&](float full, bool canvas_, bool coat_) {
        Mesh all;
        const auto canvas = [&](float a, float o) {
            const float m = full * mound(a, o);
            const float edge = std::max(std::abs(a) / 0.86f, std::abs(o) / 0.5f);
            const float folds = 0.020f * fbm(vec3(a * 3.2f, o * 7.5f, 3), 4) + 0.014f * std::abs(noise3(vec3(a * 2.0f + o * 5, o * 2.0f - a * 3, 9)));
            return 0.018f + m + folds * (0.5f + 1.4f * ss(0.02f, 0.12f, m)) * ss(1.05f, 0.8f, edge) - 0.02f * ss(0.9f, 1.05f, edge);
        };
        if (canvas_) {
            Mesh cloth = sheet(150, 96, [&](float u, float v) {
                const float a = (u - 0.5f) * 1.78f + 0.03f * noise3(vec3(v * 4, 1, 5)), o = (v - 0.5f) * 1.04f + 0.03f * noise3(vec3(u * 5, 2, 5));
                return restPoint(a, o, canvas(a, o));
            });
            all.add(cloth.paint(M_CANVAS, vec3(1), 0.35f));
        }
        if (!coat_) return all;
        const auto coat = [&](float a, float o) {
            return canvas(a, o) + 0.014f + 0.016f * fbm(vec3(a * 4 + 9, o * 5, 1), 3) +
                   0.014f * std::exp(-std::pow((o - 0.02f + 0.02f * std::sin(a * 6)) / 0.012f, 2.0f));
        };
        Mesh wool = sheet(120, 90, [&](float u, float v) {
            const float taper = 0.30f + 0.10f * u;
            const float a = 0.52f - u * 0.98f, o = (v - 0.5f) * 2 * taper + 0.05f * u;
            const float lip = ss(0.0f, 0.05f, std::min(u, 1 - u)) * ss(0.0f, 0.05f, std::min(v, 1 - v));
            return restPoint(a, o, coat(a, o) - 0.022f * (1 - lip));
        });
        all.add(wool.paint(M_WOOL, vec3(1), 0.2f));
        for (float s : {-1.0f, 1.0f}) {  // sleeves, and a turned-up collar
            std::vector<vec3> arm;
            for (int k = 0; k <= 14; ++k) {
                const float t = k / 14.0f;
                const float a = 0.42f - 0.55f * t, o = s * (0.25f + 0.17f * std::sin(t * 2.2f)) + 0.02f;
                arm.push_back(restPoint(a, o, coat(a, o) + 0.022f));
            }
            Mesh m = tube(arm, {0.062f, 0.066f, 0.064f, 0.062f, 0.06f, 0.058f, 0.057f, 0.056f, 0.055f, 0.054f, 0.053f, 0.052f, 0.051f, 0.05f, 0.05f}, 14);
            for (Vertex& x : m.v) x.p.y = std::max(x.p.y - 0.018f + 0.012f * fbm(x.p * 14.0f, 2), 0.012f);
            all.add(m.smooth().paint(M_WOOL, vec3(0.94f), 0.2f));
        }
        Mesh collar = sheet(40, 10, [&](float u, float v) {
            const float o = (u - 0.5f) * 0.36f, a = 0.50f - 0.09f * v + 0.05f * std::cos(o * 9);
            return restPoint(a, o, coat(a, o) + 0.012f + 0.035f * std::sin(v * PI) + 0.006f * noise3(vec3(u * 8, v * 3, 4)));
        });
        all.add(collar.paint(M_WOOL, vec3(0.8f), 0.1f));
        return all;
    };
    props[Covered] = cover(1, true, true);
    props[Bare] = cover(0, true, false);
    props[Laid] = cover(0, false, true);
    coat = restPoint(0, 0, 0.2f);
    const vec3 rest = restPoint(0, 0, 0);
    for (float a : {-0.6f, -0.2f, 0.2f, 0.6f}) {
        const vec3 p = restPoint(a, 0.0f, 0);
        pillars.push_back({p.x, p.z, 0.48f});
    }

    // Lantern, burnt out.
    const vec3 lan = restPoint(0.95f, -0.22f, 0.0f);
    {
        Mesh l;
        l.add(lathe({{0, 0.0f}, {0.085f, 0.0f}, {0.092f, 0.012f}, {0.09f, 0.055f}, {0.05f, 0.075f}, {0.042f, 0.09f}}, 24).paint(M_PAINT, vec3(0.35f, 0.12f, 0.08f), 0.3f));
        l.add(lathe({{0.038f, 0.09f}, {0.055f, 0.115f}, {0.06f, 0.15f}, {0.05f, 0.19f}, {0.036f, 0.215f}}, 24).paint(M_GLASS, vec3(0.5f)));
        l.add(lathe({{0.045f, 0.213f}, {0.05f, 0.222f}, {0.034f, 0.25f}, {0.032f, 0.275f}, {0.045f, 0.28f}, {0.0f, 0.295f}}, 24).paint(M_IRON, vec3(0.8f), 0.2f));
        for (float s : {-1.0f, 1.0f})
            l.add(tube({{s * 0.08f, 0.045f, 0}, {s * 0.1f, 0.1f, 0}, {s * 0.098f, 0.2f, 0}, {s * 0.045f, 0.255f, 0}}, {0.007f}, 8).paint(M_IRON, vec3(0.7f)));
        std::vector<vec3> bail;
        for (int k = 0; k <= 12; ++k) bail.push_back({0.1f * std::cos(k * PI / 12), 0.2f + 0.02f * std::sin(k * PI / 12), 0.12f * std::sin(k * PI / 12)});
        l.add(tube(bail, {0.0025f}, 6).paint(M_IRON));
        solid.add(l, place(lan + vec3(0, silt.height({lan.x, lan.z}), 0), 0.7f));
    }

    // Sandal: left foot, buckled, very small.
    const vec3 san = restPoint(0.38f, -0.62f, 0);
    solid.add(sandal(true), place(san + vec3(0, silt.height({san.x, san.z}) + 0.004f, 0), 2.3f, vec3(1.05f), 0.03f, 0.05f));

    // Blue sweater, folded on the curb.
    const float sa = 0.62f;
    const vec3 swe = polar(sa, 0.775f, 0.645f);
    sweater = swe + vec3(0, 0.05f, 0);
    {
        Mesh s = surface([](vec3 p) {
            float d = 1;
            for (int k = 0; k < 4; ++k) {
                const vec3 c(0.004f * std::sin(k * 2.1f), 0.012f + 0.019f * k, 0.003f * std::cos(k * 1.7f));
                const float sag = 0.007f * (p.x * p.x + p.z * p.z) / 0.012f;
                d = std::min(d, sdRoundBox(p - c + vec3(0, sag, 0), {0.128f - 0.003f * k, 0.0098f, 0.10f - 0.004f * k}, 0.0095f));
            }
            // Neck of the garment, a soft ring on top.
            const vec3 q = p - vec3(0.03f, 0.083f - 0.004f, 0.02f);
            const float ring = glm::length(vec2(glm::length(vec2(q.x, q.z * 1.4f)) - 0.043f, q.y)) - 0.008f;
            d = smin(d, ring, 0.008f);
            return d + 0.0016f * noise3(p * 60.0f);
        }, {-0.15f, -0.012f, -0.13f}, {0.15f, 0.105f, 0.13f}, 0.0042f);
        props[Sweater].add(s.paint(M_KNIT, vec3(1), 0.0f), place(swe, sa + 0.18f));
        props[Sweater].add(sheet(6, 3, [](float u, float v) { return vec3(0.012f + u * 0.04f, 0.0825f + 0.002f * std::sin(u * 3), -0.006f - v * 0.014f); })
                      .paint(M_CANVAS, vec3(2.2f, 2.1f, 1.9f)), place(swe, sa + 0.18f));
    }

    // The strip of lead, dropped by the door.
    const vec3 lead(0.82f, 0, 2.28f);
    {
        std::vector<vec3> way;
        for (int k = 0; k <= 26; ++k) {
            const float t = k / 26.0f;
            way.push_back({(t - 0.5f) * 0.62f, 0.012f + 0.07f * std::pow(std::abs(t - 0.45f) * 1.7f, 3.0f), 0.07f * std::sin(t * 4.0f)});
        }
        Mesh s = sheet(26, 6, [&](float u, float v) {
            const vec3 p = way[static_cast<int>(u * 26 + 0.5f)];
            return p + vec3(0, 0.004f * std::cos(v * 9), (v - 0.5f) * 0.075f);
        });
        const float hy = silt.height({lead.x, lead.z});
        solid.add(s.paint(M_LEAD, vec3(1), 0.1f), place(lead + vec3(0, hy, 0), 0.5f));
        Decal d;
        d.text = "OCT 7 1928";
        d.transform = place(lead + vec3(0, hy + 0.0195f, 0.012f), 0.5f, vec3(1), -PI / 2);
        d.height = 0.03f;
        d.color = vec3(0.05f);
        decals.push_back(d);
    }

    // The document box and its padlock.
    const vec3 bx = polar(PI * 0.46f, 2.35f);
    {
        const vec3 drab(0.20f, 0.23f, 0.19f);
        Mesh b;
        b.add(::box({0.46f, 0.012f, 0.31f}, 0.004f).paint(M_PAINT, drab, 0.2f), place({0, 0.006f, 0}));
        for (float s : {-1.0f, 1.0f}) {
            b.add(::box({0.46f, 0.2f, 0.008f}, 0.003f).paint(M_PAINT, drab, 0.2f), place({0, 0.1f, s * 0.151f}));
            b.add(::box({0.008f, 0.2f, 0.31f}, 0.003f).paint(M_PAINT, drab, 0.2f), place({s * 0.226f, 0.1f, 0}));
        }
        const float hy = silt.height({bx.x, bx.z});
        const mat4 at = place({bx.x, hy - 0.006f, bx.z}, PI * 0.46f + PI + 0.16f);
        solid.add(b, at);
        boxAt = at;
        papers = bx + vec3(0, 0.14f, 0);
        // The lid, about its hinge at the back, and the lock that Pask put on it.
        const vec3 back(0, 0.200f, -0.158f);
        lidHinge = at * place(back);
        Mesh& l = props[BoxLid];
        l.add(::box({0.475f, 0.045f, 0.325f}, 0.01f).paint(M_PAINT, vec3(0.23f, 0.26f, 0.21f), 0.2f), place(vec3(0, 0.222f, 0) - back));
        l.add(::box({0.05f, 0.07f, 0.012f}, 0.004f).paint(M_IRON, vec3(0.9f)), place(vec3(0, 0.185f, 0.163f) - back));
        std::vector<vec3> grip;
        for (int k = 0; k <= 10; ++k) grip.push_back(vec3(0.06f * std::cos(k * PI / 10), 0.245f + 0.03f * std::sin(k * PI / 10), 0) - back);
        l.add(tube(grip, {0.005f}, 8).paint(M_IRON));
        Mesh& p = props[Padlock];  // in the box's own space
        p.add(::box({0.046f, 0.05f, 0.02f}, 0.006f).paint(M_LEAD, vec3(1.8f, 1.5f, 0.9f)), place({0, 0.125f, 0.178f}));
        p.add(tube({{-0.014f, 0.148f, 0.178f}, {-0.014f, 0.172f, 0.178f}, {-0.008f, 0.182f, 0.178f}, {0.008f, 0.182f, 0.178f}, {0.014f, 0.172f, 0.178f}, {0.014f, 0.148f, 0.178f}}, {0.0035f}, 8).paint(M_LEAD, vec3(1.9f)));
        for (int k = 0; k < 3; ++k)
            props[Papers].add(sheet(8, 8, [&](float u, float v) { return vec3((u - 0.5f) * 0.20f, 0.030f + 0.012f * k + 0.010f * std::sin(u * 3 + k) * v, (0.5f - v) * 0.26f); }).paint(M_PAPER, vec3(0.95f - 0.08f * k, 0.90f - 0.10f * k, 0.78f - 0.14f * k)), place({-0.05f + 0.05f * k, 0, 0}, 0.12f * k));
        Decal d;
        d.text = "H. PASK";
        d.transform = at * place({-0.165f, 0.035f, 0.1565f});
        d.height = 0.026f;
        d.color = vec3(0.62f, 0.6f, 0.5f);
        decals.push_back(d);
    }
    pillars.push_back({bx.x, bx.z, 0.28f});

    // Every one of them cut a letter or two in the rim, and most of them a year.
    const struct { int stone; float along, out, tall, turn; const char* cut; Face hand; } marks[] = {
        {0, -0.10f, -0.01f, 0.048f, 0.05f, "A.M. 1804", Face::Smith}, {1, -0.06f, 0.04f, 0.040f, -0.06f, "T H", Face::Jim}, {1, 0.02f, -0.07f, 0.034f, 0.04f, "1831", Face::Teacher}, {3, -0.11f, 0.03f, 0.036f, 0.02f, "Jos. M.", Face::Sister},
        {3, -0.05f, -0.08f, 0.030f, -0.03f, "and Harry", Face::Sister}, {4, -0.08f, 0.0f, 0.052f, 0.08f, "E F", Face::Smith}, {5, -0.12f, 0.02f, 0.038f, -0.04f, "R. H. 1877", Face::Teacher}, {6, -0.07f, 0.05f, 0.036f, 0.05f, "ABEL", Face::Jim},
        {7, -0.10f, -0.02f, 0.034f, -0.05f, "S. P. 1862", Face::Smith}, {8, -0.04f, 0.03f, 0.046f, 0.03f, "M F", Face::Sister}, {8, -0.09f, -0.07f, 0.030f, 0.01f, "Oct 7 1928", Face::Jim}, {9, -0.09f, 0.01f, 0.036f, -0.02f, "L.C. 1919", Face::Jim}, {10, -0.05f, 0.02f, 0.044f, 0.07f, "W T", Face::Teacher}};
    for (const auto& m : marks) {
        const float a = m.stone * 2 * PI / 11;
        const mat4 stone = place(polar(a, 0.77f), a);
        const vec3 mid(stone * vec4(m.along + 0.05f, 0, m.out, 1));
        float top = 0;
        for (const Vertex& v : cap.v)
            if (glm::distance(vec2(v.p.x, v.p.z), vec2(mid.x, mid.z)) < 0.055f) top = std::max(top, v.p.y);
        const mat4 rim = stone * place({m.along, top + 0.0006f, m.out}, m.turn, vec3(1), -PI / 2);
        decals.push_back({m.cut, rim, m.tall * 1.35f, vec3(0.012f, 0.011f, 0.009f), m.hand});
    }
    // The cup, on its chain, for whoever was thirsty.
    {
        const float a = -0.92f;
        const vec3 ring = polar(a, 0.945f, 0.50f), out = polar(a, 1.0f);
        solid.add(ball(0.020f, 10).paint(M_IRON, vec3(0.8f), 0.5f), place(ring));
        std::vector<vec3> links;
        for (int k = 0; k <= 12; ++k) links.push_back(ring + out * (0.020f + 0.010f * std::sin(k * 1.0f)) - vec3(0, 0.024f * k, 0));
        for (size_t k = 0; k + 1 < links.size(); ++k) solid.add(tube({links[k], links[k + 1]}, {k % 2 ? 0.0075f : 0.0045f}, 6).paint(M_IRON, vec3(0.9f, 0.7f, 0.55f), 0.5f));
        solid.add(lathe({{0.036f, 0.0f}, {0.040f, -0.004f}, {0.036f, -0.075f}, {0.0f, -0.078f}, {0.0f, -0.072f}, {0.032f, -0.070f}, {0.036f, 0.0f}}, 24).paint(M_STEEL, vec3(0.40f, 0.35f, 0.28f), 0.5f), place(links.back() + out * 0.045f, a, vec3(1), 0.25f, 0.3f));
    }
    // A stave pail that let go of its hoops, two stones out of the wall, and rings where lanterns hung.
    const auto lies = [&](float a, float r, float up) { const vec3 p = polar(a, r); return p + vec3(0, silt.height({p.x, p.z}) + up, 0); };
    for (int k = 0; k < 11; ++k) {
        const float t = k * 2 * PI / 11 + 0.1f, lean = k > 6 ? 0.75f + 0.55f * std::abs(std::sin(k * 5.0f)) : 0.10f + 0.05f * std::sin(k * 3.0f);
        solid.add(stoneBlock({0.078f, 0.30f, 0.016f}, 0.3f, 0.003f, 880 + k, 5).paint(M_WOOD, vec3(0.62f, 0.55f, 0.45f), 0.6f), place(lies(2.12f, 2.42f, -0.03f)) * place({0.135f * std::sin(t), 0, 0.135f * std::cos(t)}, t, vec3(1), lean) * place({0, 0.15f, 0}));
    }
    for (float y : {0.05f, 0.012f}) {
        std::vector<vec3> hoop;
        for (int k = 0; k <= 28; ++k) hoop.push_back({(0.152f + y * 0.4f) * std::cos(k * PI / 14), 0.006f * std::sin(k * 0.9f), (0.152f + y * 0.4f) * std::sin(k * PI / 14)});
        solid.add(tube(hoop, {0.0065f}, 6).paint(M_IRON, vec3(0.9f, 0.65f, 0.5f), 0.5f), place(lies(2.12f, 2.40f + y, y), 0, vec3(1), y));
    }
    solid.add(stoneBlock({0.44f, 0.25f, 0.30f}, 0.34f, 0.045f, 890, 7).paint(M_STONE, vec3(0.86f), 0.8f), place(lies(2.52f, 2.55f, 0.03f), 0.7f, vec3(1), 0.12f, 0.2f));
    solid.add(stoneBlock({0.30f, 0.20f, 0.26f}, 0.34f, 0.040f, 891, 6).paint(M_STONE, vec3(0.78f), 0.8f), place(lies(2.36f, 2.70f, 0.02f), 2.1f, vec3(1), -0.2f, 0.1f));
    for (float a : {0.95f, 2.45f, -1.15f, -2.75f}) {
        const vec3 p = polar(a, kRoom - 0.01f, 1.78f), in = -polar(a, 1.0f);
        solid.add(tube({p, p + in * 0.085f}, {0.014f}, 8).paint(M_IRON, vec3(0.8f), 0.5f));
        std::vector<vec3> hoop;
        const vec3 side = glm::cross(in, vec3(0, 1, 0));
        for (int k = 0; k <= 22; ++k) hoop.push_back(p + in * 0.080f + (side * std::sin(k * PI / 11) - vec3(0, 1, 0) * (1 - std::cos(k * PI / 11))) * 0.062f);
        solid.add(tube(hoop, {0.0085f}, 7, false).paint(M_IRON, vec3(0.9f, 0.7f, 0.55f), 0.5f));
    }
    // Where the water stood, and for how long: a pale line for every dry summer, slime under it, lime out of the joints.
    for (Vertex& v : solid.v) {
        const float r = glm::length(vec2(v.p.x, v.p.z));
        if (static_cast<int>(v.material) != M_STONE || r > kRoom + 0.12f || r < kRoom - 0.12f || v.p.y > kCeiling + 0.1f) continue;
        const float a = std::atan2(v.p.x, v.p.z), n = noise3(v.p * 2.2f + 31.0f), f = noise3(v.p * 9.0f + 5.0f);
        const float run = noise3(vec3(a * 9.0f, v.p.y * 0.45f, 7)), y = v.p.y + 0.05f * n;
        vec3 c(v.tint);
        c *= glm::mix(vec3(1), vec3(0.50f, 0.58f, 0.36f), 0.85f * ss(0.95f, 0.10f, y + 0.25f * n));
        c = glm::mix(c, c * vec3(0.42f, 0.36f, 0.30f), 0.75f * ss(0.16f, 0.44f, run) * ss(2.3f, 1.2f, v.p.y + 0.6f * n));
        float line = 0;
        for (float at : {1.12f, 1.31f, 1.38f, 1.66f}) line = std::max(line, std::exp(-std::pow((y - at) / 0.016f, 2.0f)));
        c = glm::mix(c, vec3(1.25f, 1.20f, 1.05f), 0.50f * line * (0.6f + 0.6f * f));
        c = glm::mix(c, vec3(1.30f, 1.24f, 1.08f), 0.55f * ss(0.30f, 0.52f, noise3(vec3(a * 15.0f + 3, v.p.y * 0.6f, 21))) * ss(1.2f, 2.1f, v.p.y));
        v.tint = vec4(c, v.tint.a);
    }
    // Things in here worth looking at.
    auto inside = [&](const char* id, vec3 at, float size, float reach, vec3 eye) {
        things.push_back({id, at, size, reach, eye, true, true});
    };
    inside("canvas", rest + vec3(0, 0.2f, 0), 0.42f, 2.0f, restPoint(0.1f, -1.15f, 0.85f));
    inside("lantern", lan + vec3(0, 0.14f, 0), 0.17f, 1.9f, lan + vec3(0.45f, 0.65f, 0.45f));
    inside("sandal", san + vec3(0, 0.03f, 0), 0.17f, 1.9f, san + vec3(0.30f, 0.42f, 0.22f));
    inside("sweater", swe + vec3(0, 0.05f, 0), 0.2f, 1.9f, polar(sa + 0.06f, 1.22f, 1.12f));
    inside("lead", lead + vec3(0, 0.03f, 0), 0.24f, 2.0f, lead + vec3(-0.12f, 0.75f, 0.42f));
    inside("box", bx + vec3(0, 0.14f, 0), 0.26f, 2.0f, polar(PI * 0.44f, 1.5f, 0.8f));
    inside("overflow", {0, 0.13f, -2.95f}, 0.30f, 2.1f, {0.12f, 0.62f, -1.75f});
    inside("well", {0, 0.4f, 0}, 0.42f, 1.8f, vec3(0));
    things.back().lean = false;
    inside("floor", {-0.55f, 0.0f, -1.75f}, 0.75f, 2.6f, vec3(0));
    things.back().lean = false;
}

// ---------------------------------------------------------------- outside

Valley World::valley() const {
    return {[this](vec2 p) { return ground.contains(p) ? groundAt(p) : broadGround(p); }, {-134, -164}, {134, 52}, {-11.2f, -31, 11.2f, 44}, kShore, -58};
}

void World::buildOutside() {
    Rng rng(7);
    auto gy = [&](float x, float z) { return groundAt({x, z}); };

    // The dam: poured lifts of concrete, leaning away, gone in the fog before it ends.
    solid.add(sheet(60, 40, [](float u, float v) {
        const float x = -130 + v * 260, y = -1.5f + u * 46;
        return vec3(x, y, 44.6f + y * 0.16f + 0.05f * noise3(vec3(x * 0.4f, y * 0.4f, 0)));
    }).paint(M_CONCRETE, vec3(1), 0.55f));
    for (int k = 0; k < 24; ++k)
        solid.add(::box({260, 0.07f, 0.12f}).paint(M_CONCRETE, vec3(0.5f), 0.9f), place({0, 1.0f + k * 1.8f, 44.55f + (1.0f + k * 1.8f) * 0.16f}));
    stairTop = damStair(solid, {0, 0, 0}, groundAt({2.4f, 42.5f}), true);

    // Howard's telephone line.
    std::vector<vec3> poles;
    for (vec2 p : {vec2(3.4f, 40.0f), vec2(3.0f, 33), vec2(3.5f, 25.5f), vec2(2.8f, 18), vec2(3.2f, 11.5f), vec2(2.35f, 6.0f),
                   vec2(5.6f, 0.5f), vec2(3.9f, -8), vec2(3.3f, -16), vec2(3.0f, -24.5f)}) {
        const float h = p.y == 6.0f ? 1.72f : rng.range(1.5f, 1.75f);
        const vec3 foot(p.x, gy(p.x, p.y), p.y);
        const vec3 top = foot + vec3(rng.range(-0.06f, 0.06f), h, rng.range(-0.06f, 0.06f));
        solid.add(tube({foot - vec3(0, 0.3f, 0), glm::mix(foot, top, 0.5f) + vec3(0.01f), top}, {0.047f, 0.043f, 0.038f}, 9).paint(M_WOOD, vec3(0.95f), 0.4f));
        solid.add(lathe({{0.0f, 0.07f}, {0.018f, 0.06f}, {0.024f, 0.04f}, {0.014f, 0.03f}, {0.024f, 0.02f}, {0.016f, 0.0f}}, 12).paint(M_GLASS, vec3(1.2f, 1.5f, 1.4f)), place(top));
        poles.push_back(top + vec3(0, 0.03f, 0));
        pillars.push_back({p.x, p.y, 0.07f});
    }
    for (size_t k = 0; k + 1 < poles.size(); ++k) {
        std::vector<vec3> wire;
        for (int s = 0; s <= 14; ++s) {
            const float t = s / 14.0f;
            wire.push_back(glm::mix(poles[k], poles[k + 1], t) - vec3(0, 0.34f * 4 * t * (1 - t), 0));
        }
        solid.add(tube(wire, {0.004f}, 5).paint(M_LEATHER, vec3(0.3f)));
        if (k % 2 == 0) {
            const vec3 p = wire[5 + k % 4];
            solid.add(ribbon({p, p - vec3(0.01f, 0.12f, 0), p - vec3(0, 0.26f, 0.02f), p - vec3(0.02f, 0.4f, 0)}, 0.03f, {1, 0, 0}, 40 + k).paint(M_WEED, vec3(0.9f), 0.9f));
        }
    }
    // The set itself, in its leather case on a plank.
    {
        const vec3 foot(2.35f, gy(2.35f, 6.0f), 6.0f);
        const mat4 at = place(foot + vec3(0, 1.12f, 0.09f), 0.25f);
        Mesh t;
        t.add(stoneBlock({0.36f, 0.03f, 0.24f}, 0.3f, 0.004f, 5, 6).paint(M_WOOD, vec3(1.1f), 0.3f), place({0, -0.016f, 0.03f}));
        fieldTelephone(t, t);
        std::vector<vec3> lead;
        for (int k = 0; k <= 10; ++k) lead.push_back({0.02f + 0.02f * std::sin(k * 0.9f), 0.02f + k * 0.056f, -0.075f});
        t.add(tube(lead, {0.003f}, 5).paint(M_LEATHER, vec3(0.3f)));
        solid.add(t, at);
        phone = vec3(at * glm::vec4(0, 0.17f, 0.05f, 1));
        pillars.push_back({2.35f, 6.05f, 0.2f});
    }

    // Boulders, drowned trees, the stumps of walls.
    for (int k = 0; k < 230; ++k) {
        const float x = rng.range(-24, 24), z = rng.range(-36, 43);
        if (std::abs(x - pathX(z)) < 2.0f || (std::abs(x) < 5 && std::abs(z) < 5) || (std::abs(x - 3.2f) < 0.6f)) continue;
        const float s = 0.07f + 0.5f * std::pow(rng.f(), 4.0f);
        const float g = rng.range(0.55f, 0.95f);
        Mesh m = stoneBlock(vec3(s * rng.range(1, 1.7f), s * rng.range(0.6f, 1), s * rng.range(1, 1.5f)), 0.75f, s * 0.25f, rng.next(), s > 0.3f ? 7 : 4);
        const vec2 q(x, z);
        const float base = ground.contains(q) ? groundAt(q) : broadGround(q);
        solid.add(m.paint(M_STONE, vec3(g), 0.75f), place({x, base + s * (s > 0.42f ? 0.32f : 0.12f), z}, rng.range(0, 6)));
        if (s > 0.42f) pillars.push_back({x, z, s * 0.6f});
    }
    // Two farms met here: a stone wall down one side of the way, wire down the other, and the gate of Main Street at the top.
    {
        Barriers bars(*this, 61);
        const auto edge = [](float side, float from, float to) {
            Barriers::Way way;
            const int n = std::max(1, static_cast<int>(std::abs(to - from) / 3));
            for (int k = 0; k <= n; ++k) {
                const float z = glm::mix(from, to, static_cast<float>(k) / static_cast<float>(n));
                way.push_back({side * edgeX(side, z), z});
            }
            return way;
        };
        const float gate = pathX(kNorth);
        bars.wall(edge(-1, 43.2f, 14), 1.0f, true), bars.wire(edge(-1, 13.6f, -8)), bars.wall(edge(-1, -8.4f, kNorth), 1.0f, true);
        bars.wire(edge(1, 43.2f, 20)), bars.wall(edge(1, 19.6f, 1), 1.0f, true), bars.wire(edge(1, 0.6f, kNorth));
        bars.wall({{gate - 2.0f, kNorth}, {-10.6f, kNorth}}, 1.05f, true);
        bars.wall({{gate + 2.0f, kNorth}, {10.6f, kNorth}}, 1.05f, true);
        bars.ironGate({gate - 1.56f, kNorth}, {gate + 1.56f, kNorth}, 1.80f, 1.75f);
    }
    std::function<void(vec3, vec3, float, float, int, uint32_t)> branch = [&](vec3 p, vec3 dir, float r, float len, int depth, uint32_t seed) {
        Rng b(seed);
        std::vector<vec3> way{p};
        std::vector<float> rad{r};
        for (int k = 1; k <= 5; ++k) {
            dir = glm::normalize(dir + 0.22f * vec3(b.range(-1, 1), b.range(-0.6f, 0.7f), b.range(-1, 1)));
            p += dir * len / 5.0f;
            way.push_back(p);
            rad.push_back(r * (1 - 0.13f * k));
        }
        Mesh m = tube(way, rad, depth > 1 ? 9 : 5);
        solid.add(m.paint(M_WOOD, vec3(0.5f), 0.7f));
        if (b.f() < 0.6f)
            solid.add(ribbon({way[3], way[3] - vec3(0.02f, 0.3f, 0), way[3] - vec3(0, 0.6f, 0.03f), way[3] - vec3(0.03f, 0.95f, 0)}, 0.05f, {1, 0, 0}, seed).paint(M_WEED, vec3(0.8f), 0.9f));
        if (depth == 0) return;
        const int kids = 2 + (b.next() % 2);
        for (int k = 0; k < kids; ++k) {
            const vec3 d = glm::normalize(dir + 1.1f * vec3(b.range(-1, 1), b.range(-0.2f, 0.7f), b.range(-1, 1)));
            branch(way[3 + (k % 3)], d, r * 0.5f, len * b.range(0.55f, 0.8f), depth - 1, b.next());
        }
    };
    int seed = 60;
    for (vec2 p : {vec2(-6.4f, 31), vec2(7.6f, 27), vec2(-8.3f, 9.5f), vec2(8.2f, 13), vec2(-7.2f, -9), vec2(7.0f, -14), vec2(-5.4f, -22), vec2(-13.5f, 20), vec2(14, 2)}) {
        const float base = groundAt(p) - 0.2f;
        branch({p.x, base, p.y}, glm::normalize(vec3(0.15f * noise3(vec3(p, 1)), 1, 0.15f * noise3(vec3(p, 2)))), 0.17f, 2.3f, 3, seed++);
        pillars.push_back({p.x, p.y, 0.25f});
    }
    for (int k = 0; k < 420; ++k) {  // weed lying where it dropped
        const float x = rng.range(-12, 12), z = rng.range(-30, 42), a = rng.range(0, 6.28f), len = rng.range(0.25f, 0.8f);
        if (std::abs(x) < 4.4f && std::abs(z) < 4.4f) continue;
        std::vector<vec3> way;
        for (int s = 0; s <= 6; ++s) {
            const float t = s / 6.0f - 0.5f, aa = a + 1.4f * noise3(vec3(k, t * 2, 0));
            const float px = x + std::cos(aa) * t * len, pz = z + std::sin(aa) * t * len;
            way.push_back({px, groundAt({px, pz}) + 0.008f + 0.012f * rng.f(), pz});
        }
        solid.add(ribbon(way, rng.range(0.015f, 0.04f), {-std::sin(a), 0, std::cos(a)}, 9000 + k).paint(M_WEED, vec3(rng.range(0.6f, 1.0f)), 0.95f));
    }
    for (int k = 0; k < 130; ++k) {
        const float x = rng.range(-6, 6), z = rng.range(-26, 41);
        if (std::abs(x) < 4.4f && std::abs(z) < 4.4f) continue;
        solid.add(musselShell(rng.range(0.05f, 0.09f)).paint(M_SHELL, vec3(rng.range(0.7f, 1.1f)), 0.6f), place({x, groundAt({x, z}) - 0.006f, z}, rng.range(0, 6), vec3(1), rng.range(-0.3f, 0.3f), rng.range(-0.4f, 0.4f)));
    }
    // Two gateposts and a fallen board where Main Street begins.
    for (float s : {-1.0f, 1.0f}) {
        const float x = s * 1.75f + pathX(kNorth), base = gy(x, kNorth);
        solid.add(stoneBlock({0.34f, 2.1f, 0.34f}, 0.2f, 0.03f, 610 + static_cast<int>(s), 9).paint(M_STONE, vec3(0.95f), 0.5f), place({x, base + 0.75f, kNorth}, 0.1f * s, vec3(1), 0, 0.03f * s));
        pillars.push_back({x, kNorth, 0.27f});
    }
    {
        const float x = 1.75f + pathX(kNorth), base = gy(x, kNorth);
        const mat4 at = place({x - 0.02f, base + 1.35f, kNorth + 0.2f}, 0.0f, vec3(1), 0, -0.09f);
        solid.add(stoneBlock({1.1f, 0.2f, 0.03f}, 0.2f, 0.006f, 620, 8).paint(M_WOOD, vec3(1.25f), 0.3f), at);
        decals.push_back({"MAIN STREET", at * place({-0.46f, -0.05f, 0.021f}), 0.115f, vec3(0.03f)});
    }
    blocks.push_back({-40, 44.1f, 40, 60});
    blocks.push_back({2.4f, 42.35f, 5.6f, 60});  // the stair he came down

    things.push_back({"prints", {pathX(36.4f), gy(pathX(36.4f), 36.4f), 36.4f}, 1.0f, 3.2f, {}, false, false});
    things.push_back({"door", {-1.0f, 1.1f, 4.75f}, 0.6f, 2.4f, {}, false, false});
    things.push_back({"phone", phone, 0.34f, 2.0f, phone + vec3(0.14f, 0.13f, 0.62f), true, false});
    things.push_back({"stair", {3.6f, gy(3, 41) + 1.1f, 42.6f}, 1.3f, 4.0f, {}, false, false});
}

// ---------------------------------------------------------------- one of the Told

void World::buildFigure() {
    figure = told("well").mesh;
    // Thirty yards off; then by the corner; then behind you while you are on the telephone.
    auto facing = [](float x, float z) { return std::atan2(-x, -z); };
    const std::pair<size_t, const char*> names[] = {{OldMan, "oldman"}, {OldWoman, "oldwoman"}, {Wife, "wife"}, {Bowler, "bowler"}, {Tall, "tall"}, {Small, "small"}};
    for (const auto& [who, name] : names) {
        props[who] = told(name).mesh;
        props[who + kFarOff] = told(std::string(name) + "-far").mesh;
    }
    props[Walter] = told("walt").mesh;  // no hat
    people.push_back(Figure::load("walt"));
    // The water in the well, if it should ever come up as far as this.
    props[Brim] = sheet(120, 40, [](float u, float v) {
        const vec3 p = polar(u * 2 * PI, v * 0.635f);
        return p + vec3(0, 0.0045f * noise3(p * 9.0f) + 0.0022f * noise3(p * 21.0f + 4.0f), 0);
    }).paint(M_ENAMEL, vec3(0.012f, 0.014f, 0.015f), 1.0f);
    // One piece of a lamp seen in water, a meter across. It takes several to make a lamp.
    props[Shine] = lathe({{0.0f, 0.004f}, {0.35f, 0.004f}, {0.5f, 0.0f}}, 22).paint(M_GLOW, vec3(1.0f, 0.94f, 0.80f), 0.42f);
    // A coat against his chest, from above: the shoulder of it, and the folds.
    Mesh wool = sheet(110, 70, [](float u, float v) {
        const float x = (u - 0.5f) * 1.10f, a = (v - 0.12f) * 2.5f;
        const float round = 0.150f + 0.030f * std::cos(x * 5.0f) + 0.030f * ss(0.15f, 0.45f, x);
        vec3 p(x, round * std::cos(a) - 0.05f * x * x, -round * 1.15f * std::sin(a));
        const vec3 q(x * 3.4f, a * 2.2f, 2);
        return p * (1.0f + 0.14f * fbm(q, 4)) + vec3(0, 0.020f * std::abs(noise3(vec3(x * 7 + a * 3, a * 2, 8))), 0);
    });
    props[Bundle].add(wool.paint(M_WOOL, vec3(1), 0.25f));
    Mesh lapel = sheet(40, 12, [](float u, float v) {
        const float x = 0.12f + 0.30f * u;
        return vec3(x, 0.160f - 0.05f * x + 0.026f * std::sin(v * PI) + 0.008f * noise3(vec3(u * 6, v * 3, 1)), 0.02f - 0.10f * v - 0.05f * u);
    });
    props[Bundle].add(lapel.paint(M_WOOL, vec3(0.78f), 0.15f));

    figureSpots = {{-6.2f, 19.0f, facing(-6.2f, 19.0f)}, {-2.6f, 9.4f, facing(-2.6f, 9.4f)}, {0.7f, 8.3f, facing(0.7f, 8.3f)}};
}

// ---------------------------------------------------------------- queries

void World::asFound(View& v) const {
    v.props.push_back({Covered, mat4(1)});
    v.props.push_back({Sweater, mat4(1)});
    v.props.push_back({BoxLid, lidHinge});
    v.props.push_back({Padlock, boxAt});
}

void World::build() {
    props.resize(FarOff + kFarOff);
    start = {0.6f, 0, 40.4f};
    key = vec4(glm::normalize(vec3(0.55f, 0.385f, -0.77f)), 0);  // last quarter, up since midnight
    const vec3 middle(0, 0, -4);
    keyView = glm::ortho(-52.0f, 52.0f, -34.0f, 34.0f, 1.0f, 220.0f) * glm::lookAt(middle + vec3(key) * 110.0f, middle, vec3(0, 1, 0));
    buildGround();
    buildHouse();
    buildContents();
    buildOutside();
    buildFigure();
    buildScenery();
}

bool World::indoors(vec3 p) {
    return glm::length(vec2(p.x, p.z)) < kRoom + 0.1f || (std::abs(p.x) < kDoorHalf && p.z > 0 && p.z < kHouse - 0.2f);
}

float World::groundAt(vec2 p) const {
    if (std::abs(p.x) < kDoorHalf + 0.1f && p.y > 2.9f && p.y < 4.02f) return 0.035f;
    if (glm::length(p) < kRoom + 0.1f) return silt.height(p);
    return ground.contains(p) ? ground.height(p) : broadGround(p);
}

vec2 World::walk(vec2 from, vec2 to, float r) const {
    vec2 p = to;
    // Ease a walker who is nearly lined up into the doorway instead of stopping them on the jamb.
    const float near = kDoorHalf - r - 0.08f, dz = from.y - to.y;
    if (std::abs(p.x) > near && std::abs(p.x) < 0.85f && dz > 0 && from.y > kHouse && from.y < kHouse + r + 0.7f)
        p.x -= std::copysign(std::min(std::abs(p.x) - near, dz * 1.3f), p.x);
    for (int pass = 0; pass < 3; ++pass) {
        p = around(p, r);
        // The house: a round room, a doorway through the wall, and the outside of a square.
        const float out = kHouse + r, in = kRoom - r - 0.02f, gap = kDoorHalf - r - 0.02f;
        const bool room = glm::length(p) <= in, doorway = std::abs(p.x) <= gap && p.y > 0;
        if (std::abs(p.x) < out && std::abs(p.y) < out && !room && !doorway) {
            const bool cameInside = glm::length(from) <= in + 0.01f;
            const bool cameThrough = std::abs(from.x) <= gap + 0.01f && from.y > 0 && from.y < out + 0.01f;
            vec2 best = from;
            float bd = 1e9f;
            auto offer = [&](vec2 q) {
                const float d = glm::length(q - p);
                if (d < bd) bd = d, best = q;
            };
            if (cameInside) offer(p * (in / std::max(glm::length(p), 1e-4f)));
            if (cameThrough) offer({glm::clamp(p.x, -gap, gap), p.y});
            if (!cameInside && !cameThrough) {
                offer({p.x < 0 ? -out : out, p.y});
                offer({p.x, p.y < 0 ? -out : out});
            }
            p = best;
        }
    }
    p.y = std::max(p.y, kNorth - 3.0f);  // Main Street has him before that
    p.x = glm::clamp(p.x, -edgeX(-1, p.y) + r, edgeX(1, p.y) - r);  // the fences, in case a boulder should shove him through one
    return p;
}

Hit World::cast(vec3 o, vec3 d) const {
    Hit h{60.0f, o + d * 60.0f, -d, vec3(0.1f)};
    auto take = [&](float t, vec3 n, vec3 albedo) {
        if (t > 0.05f && t < h.distance) h = {t, o + d * t, n, albedo};
    };
    const vec3 stone(0.20f, 0.19f, 0.17f), mud(0.10f, 0.085f, 0.07f);
    if (d.y < -1e-3f) {
        float t = (0.0f - o.y) / d.y;
        for (int k = 0; k < 3; ++k) {
            const vec3 p = o + d * t;
            t = (groundAt({p.x, p.z}) - o.y) / d.y;
        }
        take(t, {0, 1, 0}, mud);
    }
    if (indoors(o)) {
        if (d.y > 1e-3f) take((kCeiling - o.y) / d.y, {0, -1, 0}, vec3(0.06f, 0.045f, 0.035f));
        const float a = d.x * d.x + d.z * d.z, b = o.x * d.x + o.z * d.z, c = o.x * o.x + o.z * o.z - kRoom * kRoom;
        const float q = b * b - a * c;
        if (a > 1e-6f && q > 0) {
            const float t = (-b + std::sqrt(q)) / a;
            const vec3 p = o + d * t;
            const bool door = p.z > 0 && std::abs(p.x) < kDoorHalf && p.y < kDoorTop;
            if (!door) take(t, glm::normalize(vec3(-p.x, 0, -p.z)), stone);
        }
        // The curb of the well.
        const float c2 = o.x * o.x + o.z * o.z - 0.86f, q2 = b * b - a * c2;
        if (a > 1e-6f && q2 > 0) {
            const float t = (-b - std::sqrt(q2)) / a;
            const vec3 p = o + d * t;
            if (p.y < 0.64f) take(t, glm::normalize(vec3(p.x, 0, p.z)), stone);
        }
    } else {
        for (int axis = 0; axis < 3; axis += 2)
            for (float s : {-1.0f, 1.0f}) {
                if (d[axis] * s >= -1e-4f) continue;
                const float t = (s * kHouse - o[axis]) / d[axis];
                const vec3 p = o + d * t;
                const int other = 2 - axis;
                if (std::abs(p[other]) < kHouse && p.y < 2.9f && !(axis == 2 && s > 0 && std::abs(p.x) < kDoorHalf && p.y < kDoorTop)) {
                    vec3 n(0);
                    n[axis] = s;
                    take(t, n, stone);
                }
            }
        if (d.z > 1e-3f) take((44.6f - o.z) / d.z, {0, 0, -1}, vec3(0.22f));
    }
    return h;
}

