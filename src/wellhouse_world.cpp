#include "wellhouse_world.h"

#include <algorithm>
#include <cmath>
#include <thread>

#include <glm/gtc/matrix_transform.hpp>

using glm::mat4;
using glm::vec2;
using glm::vec3;

namespace {
constexpr float PI = 3.14159265f;

float ss(float a, float b, float x) { return glm::smoothstep(a, b, x); }

// A point in the room: angle 0 is the door, a quarter turn is +x.
vec3 polar(float angle, float r, float y = 0) { return {std::sin(angle) * r, y, std::cos(angle) * r}; }

}  // namespace
float pathX(float z) { return 0.55f * std::sin(z * 0.16f) + 0.6f * ss(20, 40, z); }
namespace {

template <class F>
void rows(int n, F f) {
    const int threads = std::max(1u, std::min(8u, std::thread::hardware_concurrency()));
    std::vector<std::thread> pool;
    for (int t = 0; t < threads; ++t)
        pool.emplace_back([=] {
            for (int y = t; y < n; y += threads) f(y);
        });
    for (auto& t : pool) t.join();
}

}  // namespace
float broadGround(vec2 p) {
    float h = 0.14f * fbm(vec3(p.x * 0.22f, 3.0f, p.y * 0.22f), 3);
    h += -0.42f * ss(9, 27, p.y);                          // down to the dam
    h += 0.02f * std::max(0.0f, -6.0f - p.y);              // up toward Main Street
    h += 0.09f * std::pow(std::abs(p.x) / 11.0f, 2.0f);    // banks either side
    // Past the walls the valley climbs: banks to the ridge on both sides, and Main Street uphill to the north.
    const float side = std::max(0.0f, std::abs(p.x) - 13.0f), up = std::max(0.0f, -31.0f - p.y);
    h += 0.0030f * side * side * ss(0, 30, side) + 0.05f * side + 0.075f * up;
    h += 0.9f * fbm(vec3(p.x * 0.05f, 9, p.y * 0.05f), 3) * ss(0, 25, std::max(side, up));
    h -= 0.05f * std::exp(-std::pow((p.x - pathX(p.y)) / 0.9f, 2.0f)) * ss(4, 8, std::abs(p.y));
    const float d = std::max(std::abs(p.x), std::abs(p.y));
    return h * ss(3.6f, 6.5f, d);
}
namespace {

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
}  // namespace

// ---------------------------------------------------------------- heightmaps

float Heightmap::height(vec2 p) const {
    const vec2 g = glm::clamp((p - lo) / (hi - lo), 0.0f, 1.0f) * vec2(w, h) - 0.5f;
    const int x = glm::clamp(static_cast<int>(std::floor(g.x)), 0, w - 2);
    const int y = glm::clamp(static_cast<int>(std::floor(g.y)), 0, h - 2);
    const vec2 f = glm::clamp(g - vec2(x, y), 0.0f, 1.0f);
    auto at = [&](int a, int b) { return data[static_cast<size_t>(b) * w + a].x; };
    return glm::mix(glm::mix(at(x, y), at(x + 1, y), f.x), glm::mix(at(x, y + 1), at(x + 1, y + 1), f.x), f.y);
}

glm::ivec4 Heightmap::boot(vec2 at, float yaw, bool left, float depth) {
    const vec2 fwd(-std::sin(yaw), -std::cos(yaw)), right(-fwd.y, fwd.x);
    const vec2 mid = at + right * (left ? -0.09f : 0.09f);
    const vec2 size = (hi - lo) / vec2(w, h);
    glm::ivec4 box(glm::floor((mid - 0.24f - lo) / size), glm::ceil((mid + 0.24f - lo) / size));
    box = glm::clamp(box, glm::ivec4(0), glm::ivec4(w, h, w, h));
    for (int y = box.y; y < box.w; ++y)
        for (int x = box.x; x < box.z; ++x) {
            const vec2 d = lo + (vec2(x, y) + 0.5f) * size - mid;
            const float u = glm::dot(d, fwd), v = glm::dot(d, right) * (left ? 1.0f : -1.0f);
            // Two ellipses, sole and heel, joined by a narrow waist.
            const float sole = glm::length(vec2((u - 0.055f) / 0.105f, (v + 0.004f) / 0.052f)) - 1.0f;
            const float heel = glm::length(vec2((u + 0.105f) / 0.047f, v / 0.040f)) - 1.0f;
            const float s = smin(sole * 0.06f, heel * 0.04f, 0.022f);
            const float press = 1.0f - ss(-0.012f, 0.006f, s);
            const float rim = std::exp(-std::pow((s - 0.016f) / 0.010f, 2.0f));
            const float tread = heel * 0.04f < sole * 0.06f ? 0.0f : 0.12f * ss(0.2f, 0.8f, std::sin(u * 190.0f));
            glm::vec2& c = data[static_cast<size_t>(y) * w + x];
            c.x += depth * (-press * (1.0f - tread) + 0.28f * rim);
            c.y = std::max(c.y, press * glm::clamp(depth * 22.0f, 0.0f, 0.95f));
        }
    return box;
}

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
        ground.boot({pathX(z) * ss(4, 9, z), z}, yaw + 0.06f * noise3(vec3(z)), left, 0.034f);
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
            for (int k = 0; k <= 24; ++k) {
                const vec3 q = bezier(a, b, c, k / 24.0f);
                const float d = glm::length(p - vec2(q.x, q.z));
                if (d < best) best = d, along = k / 24.0f;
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
    horizon = sheet(84, 104, [](float u, float v) {
        const vec2 p(-130 + v * 260, -160 + u * 210);
        const bool under = std::abs(p.x) < 33 && p.y > -39 && p.y < 57;  // the near ground lies over it here
        return vec3(p.x, broadGround(p) - (under ? 0.6f : 0.0f), p.y);
    });
    horizon.paint(M_MUD);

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
        for (Vertex& v : m.v) v.p.x *= (radius + v.p.z) / radius;
        return m.smooth();
    };
    for (int c = 0; c < 2; ++c)
        for (int k = 0; k < 13; ++k) {
            const float a = (k + 0.5f * c) * 2 * PI / 13;
            const float g = rng.range(0.75f, 1.0f);
            solid.add(cut(stoneBlock({0.360f, 0.27f, 0.26f}, 0.3f, 0.025f, rng.next(), 6), 0.76f).paint(M_STONE, vec3(g), 0.75f),
                      place(polar(a, 0.76f, 0.13f + 0.265f * c), a));
        }
    for (int k = 0; k < 11; ++k) {
        const float a = k * 2 * PI / 11;
        const float g = rng.range(0.9f, 1.1f);
        solid.add(cut(stoneBlock({0.428f, 0.11f, 0.33f}, 0.35f, 0.014f, rng.next(), 7), 0.77f).paint(M_STONE, vec3(g), 0.55f), place(polar(a, 0.77f, 0.585f), a));
    }
    solid.add(lathe({{0.63f, 0.62f}, {0.625f, 0.4f}, {0.62f, 0.33f}}, 48).paint(M_STONE, vec3(0.35f), 1.0f));
    solid.add(sheet(40, 2, [](float u, float v) { return polar(u * 2 * PI, v * 0.66f, 0.36f); }).paint(M_VOID));
    pillars.push_back({0, 0, 0.93f});

    // Canvas over a small shape. It stays vague on purpose, and nothing ever lifts it.
    auto mound = [](float a, float o) {  // a: along the wall, o: outward, meters
        const float body = std::exp(-std::pow(o / 0.19f, 2.0f)) * ss(0.62f, 0.38f, std::abs(a));
        return 0.215f * body * (0.82f + 0.18f * std::cos(a * 5.0f + 0.6f));
    };
    auto canvas = [&](float a, float o) {
        const float m = mound(a, o);
        const float edge = std::max(std::abs(a) / 0.86f, std::abs(o) / 0.5f);
        const float folds = 0.020f * fbm(vec3(a * 3.2f, o * 7.5f, 3), 4) + 0.014f * std::abs(noise3(vec3(a * 2.0f + o * 5, o * 2.0f - a * 3, 9)));
        return 0.018f + m + folds * (0.5f + 1.4f * ss(0.02f, 0.12f, m)) * ss(1.05f, 0.8f, edge) - 0.02f * ss(0.9f, 1.05f, edge);
    };
    Mesh cloth = sheet(150, 96, [&](float u, float v) {
        const float a = (u - 0.5f) * 1.78f + 0.03f * noise3(vec3(v * 4, 1, 5)), o = (v - 0.5f) * 1.04f + 0.03f * noise3(vec3(u * 5, 2, 5));
        return restPoint(a, o, canvas(a, o));
    });
    solid.add(cloth.paint(M_CANVAS, vec3(1), 0.35f));
    // Howard's overcoat on top, collar toward the door.
    auto coat = [&](float a, float o) {
        return canvas(a, o) + 0.014f + 0.016f * fbm(vec3(a * 4 + 9, o * 5, 1), 3) +
               0.014f * std::exp(-std::pow((o - 0.02f + 0.02f * std::sin(a * 6)) / 0.012f, 2.0f));
    };
    Mesh wool = sheet(120, 90, [&](float u, float v) {
        const float taper = 0.30f + 0.10f * u;
        const float a = 0.52f - u * 0.98f, o = (v - 0.5f) * 2 * taper + 0.05f * u;
        const float lip = ss(0.0f, 0.05f, std::min(u, 1 - u)) * ss(0.0f, 0.05f, std::min(v, 1 - v));
        return restPoint(a, o, coat(a, o) - 0.022f * (1 - lip));
    });
    solid.add(wool.paint(M_WOOL, vec3(1), 0.2f));
    for (float s : {-1.0f, 1.0f}) {  // sleeves, and a turned-up collar
        std::vector<vec3> arm;
        for (int k = 0; k <= 14; ++k) {
            const float t = k / 14.0f;
            const float a = 0.42f - 0.55f * t, o = s * (0.25f + 0.17f * std::sin(t * 2.2f)) + 0.02f;
            arm.push_back(restPoint(a, o, coat(a, o) + 0.022f));
        }
        Mesh m = tube(arm, {0.062f, 0.066f, 0.064f, 0.062f, 0.06f, 0.058f, 0.057f, 0.056f, 0.055f, 0.054f, 0.053f, 0.052f, 0.051f, 0.05f, 0.05f}, 14);
        for (Vertex& x : m.v) x.p.y = std::max(x.p.y - 0.018f + 0.012f * fbm(x.p * 14.0f, 2), 0.012f);
        solid.add(m.smooth().paint(M_WOOL, vec3(0.94f), 0.2f));
    }
    Mesh collar = sheet(40, 10, [&](float u, float v) {
        const float o = (u - 0.5f) * 0.36f, a = 0.50f - 0.09f * v + 0.05f * std::cos(o * 9);
        return restPoint(a, o, coat(a, o) + 0.012f + 0.035f * std::sin(v * PI) + 0.006f * noise3(vec3(u * 8, v * 3, 4)));
    });
    solid.add(collar.paint(M_WOOL, vec3(0.8f), 0.1f));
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
    {
        auto outline = [](vec3 p) {  // the sole, as a distance in the plane
            const float x = p.x - 0.010f * std::sin(p.z * 16.0f);
            const float w = 0.031f + 0.007f * ss(-0.02f, 0.05f, p.z) - 0.005f * ss(-0.02f, -0.07f, p.z);
            return glm::length(vec2(x, std::max(std::abs(p.z) - (0.085f - w), 0.0f))) - w;
        };
        Mesh s = surface([&](vec3 p) {
            const float d = outline(p);
            const float sole = std::max(d, std::abs(p.y - 0.008f) - 0.006f) - 0.002f;
            const float heel = std::max({d + 0.002f, std::abs(p.y - 0.002f) - 0.008f, p.z + 0.045f});
            // Upper: a shell over the toes and around the heel, cut away between.
            const float arch = 0.034f - 0.35f * std::max(0.0f, p.z - 0.03f);
            const float dome = glm::length(vec3(p.x / 0.036f, (p.y - 0.01f) / arch, 1)) - 1.4142f;
            float toe = std::max({std::abs(dome) * 0.026f - 0.0018f, d - 0.001f, 0.012f - p.z, 0.008f - p.y});
            toe = std::max(toe, 0.010f - glm::length(vec2(p.x, p.z - 0.045f)));  // the cut-out
            const float back = std::max({std::abs(d + 0.002f) - 0.0018f, p.z + 0.035f, p.y - 0.045f, 0.008f - p.y});
            const float strap = std::max(std::abs(glm::length(vec2(p.x / 0.035f, (p.y - 0.012f) / 0.044f)) - 1.0f) * 0.035f - 0.0016f,
                                         std::max(std::abs(p.z + 0.022f) - 0.007f, 0.012f - p.y));
            return std::min({sole, heel, toe, back, strap});
        }, {-0.05f, -0.012f, -0.1f}, {0.05f, 0.07f, 0.1f}, 0.0021f);
        s.paint(M_LEATHER, vec3(1.0f), 0.15f);
        Mesh buckle = tube({{0.036f, 0.018f, -0.03f}, {0.039f, 0.032f, -0.03f}, {0.039f, 0.032f, -0.014f}, {0.036f, 0.018f, -0.014f}, {0.036f, 0.018f, -0.03f}}, {0.0013f}, 6);
        s.add(buckle.paint(M_LEAD, vec3(1.7f)));
        solid.add(s, place(san + vec3(0, silt.height({san.x, san.z}) + 0.004f, 0), 2.3f, vec3(1), 0.03f, 0.05f));
    }

    // Blue sweater, folded on the curb.
    const float sa = 0.62f;
    const vec3 swe = polar(sa, 0.775f, 0.645f);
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
        solid.add(s.paint(M_KNIT, vec3(1), 0.0f), place(swe, sa + 0.18f));
        solid.add(sheet(6, 3, [](float u, float v) { return vec3(0.012f + u * 0.04f, 0.0825f + 0.002f * std::sin(u * 3), -0.006f - v * 0.014f); })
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
        Mesh b;
        b.add(box({0.46f, 0.2f, 0.31f}, 0.012f).paint(M_PAINT, vec3(0.20f, 0.23f, 0.19f), 0.2f), place({0, 0.1f, 0}));
        b.add(box({0.475f, 0.045f, 0.325f}, 0.01f).paint(M_PAINT, vec3(0.23f, 0.26f, 0.21f), 0.2f), place({0, 0.222f, 0}));
        b.add(box({0.05f, 0.07f, 0.012f}, 0.004f).paint(M_IRON, vec3(0.9f)), place({0, 0.185f, 0.163f}));
        b.add(box({0.046f, 0.05f, 0.02f}, 0.006f).paint(M_LEAD, vec3(1.8f, 1.5f, 0.9f)), place({0, 0.125f, 0.178f}));
        b.add(tube({{-0.014f, 0.148f, 0.178f}, {-0.014f, 0.172f, 0.178f}, {-0.008f, 0.182f, 0.178f}, {0.008f, 0.182f, 0.178f}, {0.014f, 0.172f, 0.178f}, {0.014f, 0.148f, 0.178f}}, {0.0035f}, 8).paint(M_LEAD, vec3(1.9f)));
        std::vector<vec3> grip;
        for (int k = 0; k <= 10; ++k) grip.push_back({0.06f * std::cos(k * PI / 10), 0.245f + 0.03f * std::sin(k * PI / 10), 0});
        b.add(tube(grip, {0.005f}, 8).paint(M_IRON));
        const float hy = silt.height({bx.x, bx.z});
        const mat4 at = place({bx.x, hy - 0.006f, bx.z}, PI * 0.46f + PI + 0.16f);
        solid.add(b, at);
        Decal d;
        d.text = "H. PASK";
        d.transform = at * place({-0.165f, 0.035f, 0.1565f});
        d.height = 0.026f;
        d.color = vec3(0.62f, 0.6f, 0.5f);
        decals.push_back(d);
    }
    pillars.push_back({bx.x, bx.z, 0.28f});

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

void World::buildOutside() {
    Rng rng(7);
    auto gy = [&](float x, float z) { return groundAt({x, z}); };

    // The dam: poured lifts of concrete, leaning away, gone in the fog before it ends.
    solid.add(sheet(60, 40, [](float u, float v) {
        const float x = -130 + v * 260, y = -1.5f + u * 46;
        return vec3(x, y, 44.6f + y * 0.16f + 0.05f * noise3(vec3(x * 0.4f, y * 0.4f, 0)));
    }).paint(M_CONCRETE, vec3(1), 0.55f));
    for (int k = 0; k < 14; ++k)
        solid.add(box({260, 0.07f, 0.12f}).paint(M_CONCRETE, vec3(0.5f), 0.9f), place({0, 1.0f + k * 1.8f, 44.55f + (1.0f + k * 1.8f) * 0.16f}));
    // The foot stair, going up along the face.
    for (int k = 0; k < 46; ++k)
        solid.add(stoneBlock({0.36f, 0.24f, 1.3f}, 0.1f, 0.012f, 900 + k, 4).paint(M_CONCRETE, vec3(0.9f), 0.8f),
                  place({2.4f + k * 0.3f, gy(2.4f, 42.5f) + 0.06f + k * 0.2f, 42.9f}));
    for (int r = 0; r < 2; ++r)
        solid.add(tube({{2.3f, gy(2.4f, 42.5f) + 0.6f + 0.45f * r, 42.3f}, {15.9f, gy(2.4f, 42.5f) + 9.67f + 0.45f * r, 42.3f}}, {0.022f}, 8).paint(M_IRON, vec3(0.8f), 0.6f));
    for (int k = 0; k < 9; ++k) {
        const float x = 2.3f + k * 1.5f, by = gy(2.4f, 42.5f) + (x - 2.3f) * 0.667f;
        solid.add(tube({{x, by - 0.1f, 42.3f}, {x, by + 1.07f, 42.3f}}, {0.02f}, 8).paint(M_IRON, vec3(0.8f), 0.6f));
    }
    lamp = {7.5f, 31.0f, 47.0f};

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
        t.add(box({0.21f, 0.22f, 0.10f}, 0.014f).paint(M_LEATHER, vec3(0.75f), 0.15f), place({0, 0.11f, 0.02f}));
        t.add(box({0.215f, 0.075f, 0.108f}, 0.012f).paint(M_LEATHER, vec3(0.62f), 0.15f), place({0, 0.2f, 0.022f}));
        t.add(box({0.024f, 0.045f, 0.006f}, 0.002f).paint(M_LEAD, vec3(1.6f, 1.4f, 0.9f)), place({0, 0.158f, 0.078f}));
        // Handset across the top, crank at the side, strap over the pole.
        t.add(tube({{-0.085f, 0.268f, 0.02f}, {-0.04f, 0.285f, 0.02f}, {0.04f, 0.285f, 0.02f}, {0.085f, 0.268f, 0.02f}}, {0.012f, 0.0135f, 0.0135f, 0.012f}, 10).paint(M_PAINT, vec3(0.03f)));
        for (float s : {-1.0f, 1.0f})
            t.add(lathe({{0.0f, 0.0f}, {0.026f, 0.002f}, {0.029f, 0.012f}, {0.02f, 0.03f}, {0.012f, 0.036f}}, 16).paint(M_PAINT, vec3(0.03f)), place({s * 0.088f, 0.24f, 0.02f}, 0, vec3(1), 0, -s * 0.2f));
        t.add(tube({{0.105f, 0.09f, 0.02f}, {0.125f, 0.09f, 0.02f}, {0.128f, 0.13f, 0.02f}, {0.150f, 0.13f, 0.02f}}, {0.005f, 0.005f, 0.005f, 0.008f}, 8).paint(M_LEAD, vec3(1.3f)));
        t.add(tube({{-0.1f, 0.2f, 0.0f}, {-0.07f, 0.36f, -0.05f}, {0.0f, 0.42f, -0.075f}, {0.07f, 0.36f, -0.05f}, {0.1f, 0.2f, 0.0f}}, {0.006f}, 6).paint(M_LEATHER, vec3(0.6f)));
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
        solid.add(m.paint(M_STONE, vec3(g), 0.75f), place({x, base + s * 0.12f, z}, rng.range(0, 6)));
        if (s > 0.3f) pillars.push_back({x, z, s * 0.6f});
    }
    for (float side : {-1.0f, 1.0f})
        for (float z = -34; z < 42; z += 0.42f) {
            const float x = side * (11.6f + 0.9f * std::sin(z * 0.11f + side));
            const float tall = ss(-0.35f, 0.3f, noise3(vec3(z * 0.17f, side, 0)));
            for (int c = 0; c < static_cast<int>(1 + tall * 3.6f); ++c) {
                const float g = rng.range(0.55f, 0.9f);
                solid.add(stoneBlock({rng.range(0.4f, 0.65f), 0.27f, rng.range(0.36f, 0.55f)}, 0.5f, 0.07f, rng.next(), 5).paint(M_STONE, vec3(g), 0.7f),
                          place({x + rng.range(-0.06f, 0.06f), groundAt({x, z}) + 0.08f + 0.24f * c, z}, rng.range(-0.3f, 0.3f), vec3(1), 0, rng.range(-0.1f, 0.1f)));
            }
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
    blocks.push_back({-40, 42.0f, 40, 60});

    things.push_back({"prints", {pathX(36.4f), gy(pathX(36.4f), 36.4f), 36.4f}, 1.0f, 3.2f, {}, false, false});
    things.push_back({"door", {-1.0f, 1.1f, 4.75f}, 0.6f, 2.4f, {}, false, false});
    things.push_back({"phone", phone, 0.34f, 2.0f, phone + vec3(0.14f, 0.13f, 0.62f), true, false});
    things.push_back({"stair", {3.6f, gy(3, 41) + 1.1f, 42.6f}, 1.3f, 4.0f, {}, false, false});
}

// ---------------------------------------------------------------- one of the Told

void World::buildFigure() {
    // A person's height and a person's shoulders, and nothing else you could swear to.
    auto body = [](vec3 p) {
        const float sway = 0.03f * std::sin(p.y * 2.0f);
        p.x -= sway;
        float d = sdCapsule(p, {0, 0.05f, 0}, {0, 0.95f, 0.01f}, 0.27f, 0.155f);                      // skirts of mud
        d = smin(d, sdCapsule(p, {0, 0.9f, 0}, {0, 1.33f, 0.0f}, 0.15f, 0.165f), 0.12f);              // trunk
        d = smin(d, sdCapsule(p, {-0.17f, 1.41f, 0}, {0.17f, 1.43f, 0}, 0.085f, 0.085f), 0.12f);      // shoulders
        for (float s : {-1.0f, 1.0f})
            d = smin(d, sdCapsule(p, {s * 0.215f, 1.38f, 0}, {s * 0.225f, 0.78f, 0.05f}, 0.062f, 0.05f), 0.05f);
        d = smin(d, sdCapsule(p, {0, 1.45f, 0}, {0.025f, 1.56f, 0.025f}, 0.062f, 0.06f), 0.05f);      // neck
        const vec3 h = p - vec3(0.045f, 1.67f, 0.045f);                                              // head, tilted to listen
        d = smin(d, (glm::length(h / vec3(0.088f, 0.122f, 0.105f)) - 1.0f) * 0.09f, 0.045f);
        d += 0.030f * fbm(p * vec3(5, 2.2f, 5) + 4.0f, 3);         // slumped, run downward
        d += 0.010f * fbm(p * vec3(24, 9, 24), 3);
        return d;
    };
    Mesh m = surface(body, {-0.5f, -0.05f, -0.45f}, {0.5f, 1.9f, 0.5f}, 0.016f);
    m.paint(M_SILT, vec3(0.40f, 0.37f, 0.32f), 0.35f);
    for (Vertex& x : m.v) x.tint.a = glm::clamp(0.75f - 0.35f * x.p.y + 0.3f * fbm(x.p * 6.0f, 2), 0.0f, 1.0f);
    const Mesh skin = m;

    auto normal = [&](vec3 p) {
        const float e = 0.004f;
        return glm::normalize(vec3(body(p + vec3(e, 0, 0)) - body(p - vec3(e, 0, 0)), body(p + vec3(0, e, 0)) - body(p - vec3(0, e, 0)),
                                   body(p + vec3(0, 0, e)) - body(p - vec3(0, 0, e))));
    };
    Rng rng(1928);
    // Shells down the front, like buttons, and a scatter of others.
    for (int k = 0; k < 46; ++k) {
        vec3 p;
        if (k < 9) {
            p = {0.012f * noise3(vec3(k, 1, 1)), 1.36f - 0.115f * k, 0.6f};
        } else {
            const float a = rng.range(0, 2 * PI);
            p = {0.6f * std::sin(a), rng.range(0.1f, 1.62f), 0.6f * std::cos(a)};
        }
        const vec3 dir = glm::normalize(vec3(-p.x, 0, -p.z));
        for (int s = 0; s < 80; ++s) p += dir * (body(p) * 0.6f);
        const vec3 n = normal(p);
        const vec3 t = glm::normalize(glm::cross(n, std::abs(n.y) < 0.9f ? vec3(0, 1, 0) : vec3(1, 0, 0)));
        const vec3 b = glm::cross(n, t);
        const float spin = k < 9 ? rng.range(-0.5f, 0.5f) : rng.range(0, 6.28f), len = k < 9 ? rng.range(0.062f, 0.078f) : rng.range(0.045f, 0.095f);
        const vec3 z = t * std::cos(spin) + b * std::sin(spin);
        const mat4 at(glm::vec4(glm::cross(n, z), 0), glm::vec4(n, 0), glm::vec4(z, 0), glm::vec4(p - n * 0.004f - z * len * 0.5f, 1));
        m.add(musselShell(len).paint(M_SHELL, vec3(rng.range(1.1f, 1.8f)), 0.35f), at);
    }
    // Weed over the head and shoulders, clinging as it hangs.
    for (int k = 0; k < 120; ++k) {
        const float a = rng.range(0, 2 * PI);
        const bool head = k < 60;
        vec3 p = head ? vec3(0.045f + 0.05f * std::sin(a), 1.80f, 0.045f + 0.05f * std::cos(a))
                      : vec3(rng.range(-0.24f, 0.24f), 1.53f, rng.range(-0.06f, 0.06f));
        for (int s = 0; s < 30; ++s) p.y -= std::max(body(p) * 0.6f, 0.001f);
        std::vector<vec3> way;
        const int steps = 7 + rng.next() % 16;
        for (int s = 0; s < steps; ++s) {
            way.push_back(p);
            vec3 n = normal(p);
            vec3 down = vec3(0.12f * noise3(vec3(k, s * 0.4f, 0)), -1, 0.12f * noise3(vec3(k, s * 0.4f, 5)));
            if (s < 5) down += 0.5f * vec3(std::sin(a), 0, std::cos(a));
            down -= n * glm::dot(down, n) * 0.9f;
            p += glm::normalize(down) * 0.038f;
            p -= normal(p) * (body(p) - 0.007f);
        }
        m.add(ribbon(way, rng.range(0.010f, 0.026f), glm::cross(normal(way[0]), vec3(0, 1, 0.01f)), 3000 + k).paint(M_WEED, vec3(rng.range(0.6f, 1.05f)), 0.85f));
    }
    figure = m;
    // Thirty yards off; then by the corner; then behind you while you are on the telephone.
    auto facing = [](float x, float z) { return std::atan2(-x, -z); };
    figureSpots = {{-6.2f, 19.0f, facing(-6.2f, 19.0f)}, {-2.6f, 9.4f, facing(-2.6f, 9.4f)}, {0.7f, 8.3f, facing(0.7f, 8.3f)}};
}

// ---------------------------------------------------------------- queries

void World::build() {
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
        for (const vec3& c : pillars) {
            const vec2 d = p - vec2(c.x, c.y);
            const float l = glm::length(d), need = c.z + r;
            if (l < need) p = vec2(c.x, c.y) + (l > 1e-4f ? d / l : vec2(1, 0)) * need;
        }
        for (const glm::vec4& b : blocks) {
            if (p.x > b.x - r && p.x < b.z + r && p.y > b.y - r && p.y < b.w + r) {
                const float px[4] = {p.x - (b.x - r), (b.z + r) - p.x, p.y - (b.y - r), (b.w + r) - p.y};
                const int k = static_cast<int>(std::min_element(px, px + 4) - px);
                if (k == 0) p.x = b.x - r;
                if (k == 1) p.x = b.z + r;
                if (k == 2) p.y = b.y - r;
                if (k == 3) p.y = b.w + r;
            }
        }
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
    p.x = glm::clamp(p.x, -10.2f, 10.2f);
    p.y = std::max(p.y, kNorth - 3.0f);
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

const Thing* World::thing(const std::string& id) const {
    for (const Thing& t : things)
        if (t.id == id) return &t;
    return nullptr;
}
