#include "office_world.h"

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

namespace {
constexpr float PI = 3.14159265f;
const vec3 kOne(1), kWall(0.60f, 0.62f, 0.50f), kTrim(0.50f, 0.52f, 0.52f), kSteel(0.11f, 0.13f, 0.105f), kBlack(0.012f), kBrass(0.95f, 0.70f, 0.32f);
const vec3 kLeak(-1.75f, 0, 1.9f);  // where the bathroom upstairs comes through

Mesh rye() {
    Mesh m = lathe({{0.0f, 0.300f}, {0.0135f, 0.300f}, {0.0145f, 0.288f}, {0.0130f, 0.280f}, {0.0135f, 0.222f}, {0.024f, 0.196f}, {0.0385f, 0.172f}, {0.0400f, 0.155f}, {0.0400f, 0.008f}, {0.036f, 0.0f}, {0.0f, 0.0f}}, 26).paint(M_ENAMEL, vec3(0.085f, 0.030f, 0.008f));
    // The label, scuffed, and what is printed on it.
    Mesh label = sheet(64, 26, [](float u, float v) { const float a = (u - 0.5f) * 4.4f, y = 0.044f + 0.092f * v; return vec3(0.0406f * std::sin(a), y, 0.0406f * std::cos(a)); }).paint(M_PAPER);
    for (Vertex& v : label.v) {
        const float a = std::atan2(v.p.x, v.p.z), y = v.p.y - 0.044f, edge = std::min({y, 0.092f - y, (2.2f - std::abs(a)) * 0.04f});
        vec3 c(0.50f, 0.41f, 0.25f);
        if (std::abs(a) < 0.95f && std::abs(y - 0.060f) < 0.0095f) c = vec3(0.13f, 0.045f, 0.03f);                                  // the name
        if (std::abs(a) < 0.6f && (std::abs(y - 0.038f) < 0.0018f || std::abs(y - 0.028f) < 0.0018f || std::abs(y - 0.018f) < 0.0018f)) c = vec3(0.20f, 0.15f, 0.10f);
        if (std::abs(edge - 0.006f) < 0.0014f) c = vec3(0.26f, 0.13f, 0.06f);
        v.tint = vec4(c * (0.80f + 0.35f * noise3(v.p * 55.0f)) * (edge < 0.004f ? 0.75f : 1.0f), -0.4f);
    }
    m.add(label);
    return m;
}

Mesh hat() {
    Mesh m = sheet(44, 18, [](float u, float v) {
        const float a = u * 2 * PI, c = std::cos(a), s = std::sin(a);
        // From the crown's middle out to the edge of the brim.
        float r, y;
        if (v < 0.35f) r = 0.080f * v / 0.35f, y = 0.108f - 0.030f * (1 - v / 0.35f);
        else if (v < 0.65f) r = 0.080f + 0.018f * (v - 0.35f) / 0.30f, y = 0.108f * (1 - (v - 0.35f) / 0.30f);
        else r = 0.098f + 0.062f * (v - 0.65f) / 0.35f, y = 0.012f * std::pow((v - 0.65f) / 0.35f, 2.0f) * (c > 0 ? -1.6f * c + 0.6f : 1.4f);
        const float pinch = 1 - 0.20f * std::exp(-std::pow((a - 0.55f) / 0.35f, 2.0f)) - 0.20f * std::exp(-std::pow((a - 2 * PI + 0.55f) / 0.35f, 2.0f));
        if (v < 0.6f) r *= pinch;
        return vec3(r * c * 1.16f, y, r * s);
    }).smooth().paint(M_WOOL, vec3(1.1f, 1.0f, 0.9f));
    m.add(lathe({{0.0985f, 0.034f}, {0.1005f, 0.006f}}, 40).paint(M_WOOL, vec3(0.25f)), place({0, 0, 0}, 0, {1.17f, 1, 1.01f}));
    return m;
}
}  // namespace

void OfficePlace::build() {
    air = Air::Room;
    start = {0.85f, 0.10f, 1.75f};
    window = {-1.0f, 0.80f, 1.0f, 2.30f};
    windowZ = -3.06f;
    key = {0.95f, 2.62f, -12.7f, 1};  // the lower half of the sign: its light reaches the hat on the far wall
    keySize = 2048;
    keyView = glm::perspective(0.32f, 1.0f, 6.0f, 22.0f) * glm::lookAt(vec3(key), vec3(0, 1.55f, -3), vec3(0, 1, 0));
    keySoft = 0.013f;
    glows = {
        {{0.95f, 3.2f, -12.3f}, vec3(0.50f), true},              // the sign on its own wall
        {{-3.2f, -3.5f, -12.0f}, {1.6f, 1.05f, 0.55f}},         // a street lamp, two floors down
    };
    buildRoom();
    buildStreet();
    buildFurniture();
    buildClutter();
    buildDesk();

    light.name = "office";
    light.lo = {-kX - 0.0137f, -0.0137f, -kZ - 0.0737f};
    light.hi = {kX + 0.8637f, kHigh + 0.0137f, kZ + 0.0937f};
    light.sky = vec3(0.055f, 0.066f, 0.092f);  // the street, through the blinds
    // The lamp on the desk, and the hall through the frosted glass.
    light.bulbs = {{bulb, 0.026f, lampLight, true}, {{-0.80f, 1.75f, kZ + 0.42f}, 0.22f, vec3(1.0f, 0.55f, 0.24f) * 0.55f}};
    grime = 1;
    light.lay(*this, [](Vertex& v) {
        const int m = static_cast<int>(v.material);
        const float a = noise3(v.p * 0.9f + 13.0f), b = noise3(v.p * 3.1f + 2.0f), c = noise3(v.p * 9.0f + 5.0f);
        const float leak = glm::length(vec2(v.p.x - kLeak.x, (v.p.z - kLeak.z) * 1.2f)) + 0.18f * b + 0.14f * a;
        if (m == M_PLASTER) {  // nine years of two packs a day
            float dark = 0.34f * ss(0.9f, 2.8f, v.p.y) + 0.26f * a + 0.15f * b + 0.05f * c;
            const float top = kHigh - v.p.y, run = noise3(vec3(v.p.x * 7, 0.35f * v.p.y, v.p.z * 7));
            if (v.n.y < -0.5f) dark += 0.60f * ss(0.72f, 0.66f, leak) * ss(0.44f, 0.64f, leak) + 0.32f * ss(0.40f, 0.36f, leak) * ss(0.20f, 0.34f, leak) + 0.20f * ss(0.7f, 0.4f, leak);
            else if (v.p.x < -kX + 0.05f) dark += 0.75f * ss(1.0f, 0.55f, std::abs(v.p.z - kLeak.z) + 0.3f * run) * ss(2.0f, 0.4f, top + 0.5f * run);
            else if (v.p.z < -kZ + 0.05f) dark += 0.60f * ss(0.30f, 0.0f, std::abs(std::abs(v.p.x) - 0.98f) + 0.12f * run) * ss(0.35f, 0.95f, v.p.y) * ss(1.25f, 0.6f, v.p.y);  // rain that gets in at the sill
            // Where something hung for years, before he moved in.
            if (v.p.x > kX - 0.05f && std::abs(v.p.z + 1.62f) < 0.26f && std::abs(v.p.y - 1.72f) < 0.20f) dark -= 0.34f;
            v.tint *= vec4(glm::mix(vec3(1), vec3(0.33f, 0.215f, 0.10f), glm::clamp(dark, 0.0f, 0.92f)), 1);
        } else if (m == M_VARNISH && v.p.y < 0.004f && v.n.y > 0.5f) {  // the way from the door to the chair, down to the wood
            const vec2 p(v.p.x, v.p.z);
            float d = 9;
            const vec2 way[] = {{-0.9f, 2.9f}, {-1.05f, 1.6f}, {-1.25f, 0.1f}, {-1.22f, -1.5f}, {-0.5f, -2.2f}, {0.4f, -2.2f}};
            for (int k = 0; k < 5; ++k) {
                const vec2 e = way[k + 1] - way[k];
                d = std::min(d, glm::distance(p, way[k] + e * glm::clamp(glm::dot(p - way[k], e) / glm::dot(e, e), 0.0f, 1.0f)));
            }
            const float worn = ss(0.42f, 0.10f, d + 0.16f * b);
            v.tint = vec4(vec3(v.tint) * glm::mix(vec3(0.62f), vec3(1.45f, 1.55f, 1.60f), worn) * (1 + 0.2f * c), 0.5f * ss(0.55f, 0.25f, leak));
        } else if (m == M_ENAMEL && v.p.x < -1.9f && v.p.z < -1.6f) {  // the cabinet: rust from the bottom, bare steel where it is handled
            const float rust = ss(0.62f, 0.90f, 0.5f + 0.5f * noise3(v.p * 17.0f) + 0.30f * ss(0.25f, 0.0f, v.p.y) + 0.10f * b), hand = ss(0.10f, 0.02f, std::abs(v.p.x + 2.33f)) * ss(0.25f, 0.55f, 0.5f + 0.5f * c);
            v.tint = vec4(glm::mix(glm::mix(vec3(v.tint) * (1 + 0.3f * b), vec3(0.20f, 0.10f, 0.045f), 0.85f * rust), vec3(0.26f, 0.26f, 0.24f), 0.35f * hand), v.tint.a);
        } else if (m == M_VARNISH) {
            v.tint *= vec4(vec3(1 + 0.22f * b + 0.12f * c), 1);
        }
    });
}

void OfficePlace::buildRoom() {
    Rng rng(1140);
    // Boards.
    for (float z = -kZ; z < kZ; z += 0.105f) {
        float x = -kX - rng.range(0, 1.6f);
        while (x < kX) {
            const float len = rng.range(1.4f, 2.6f), g = rng.range(0.65f, 1.10f);
            block(solid, {std::max(x, -kX), -0.05f, z}, {std::min(x + len - 0.003f, kX), rng.range(-0.0012f, 0.0012f), z + 0.102f}, M_VARNISH, vec3(0.72f, 0.74f, 0.74f) * g);
            x += len;
        }
    }
    // Plaster above, panels below.
    auto wall = [&](vec3 lo, vec3 hi) { block(solid, lo, hi, M_PLASTER, kWall, -1.0f); };
    const float t = 0.2f;
    wall({-kX - t, 0, -kZ - t}, {window.x, kHigh, -kZ});
    wall({window.z, 0, -kZ - t}, {kX + t, kHigh, -kZ});
    wall({window.x, 0, -kZ - t}, {window.z, window.y, -kZ});
    wall({window.x, window.w, -kZ - t}, {window.z, kHigh, -kZ});
    wall({-kX - t, 0, -kZ}, {-kX, kHigh, kZ});
    const float c0 = 0.55f, c1 = 1.35f;  // the closet
    wall({kX, 0, -kZ}, {kX + t, kHigh, c0});
    wall({kX, 0, c1}, {kX + t, kHigh, kZ});
    wall({kX, 2.05f, c0}, {kX + t, kHigh, c1});
    const float d0 = -1.35f, d1 = -0.45f;  // the door
    wall({-kX - t, 0, kZ}, {d0, kHigh, kZ + t});
    wall({d1, 0, kZ}, {kX + t, kHigh, kZ + t});
    wall({d0, 2.56f, kZ}, {d1, kHigh, kZ + t});
    block(solid, {-kX - t, kHigh, -kZ - t}, {kX + t, kHigh + 0.1f, kZ + t}, M_PLASTER, vec3(0.72f, 0.69f, 0.58f), -1.0f);

    auto along = [&](vec2 a, vec2 b, vec2 n) {  // baseboard, wainscot, rails. n points into the room
        const float len = glm::distance(a, b);
        const vec2 u = (b - a) / len;
        auto strip = [&](float s0, float s1, float y0, float y1, float out, vec3 tint) {
            const vec2 p = a + u * s0, q = a + u * s1 + n * out;
            block(solid, {std::min(p.x, q.x), y0, std::min(p.y, q.y)}, {std::max(p.x, q.x), y1, std::max(p.y, q.y)}, M_VARNISH, tint);
        };
        strip(0, len, 0, 0.16f, 0.024f, kTrim * 0.8f);
        strip(0, len, 0.16f, 0.92f, 0.010f, kTrim * 0.62f);
        strip(0, len, 0.92f, 0.97f, 0.034f, kTrim * 0.9f);
        strip(0, len, 2.44f, 2.48f, 0.022f, kTrim * 0.8f);
        const int n1 = std::max(1, static_cast<int>(len / 0.52f));
        for (int k = 0; k <= n1; ++k) {
            const float s = std::clamp(len * k / n1, 0.035f, len - 0.035f);
            strip(s - 0.035f, s + 0.035f, 0.16f, 0.92f, 0.020f, kTrim * 0.8f);
        }
        strip(0, len, 0.84f, 0.92f, 0.020f, kTrim * 0.8f);
    };
    along({-kX, -kZ}, {-kX, kZ}, {1, 0});
    along({kX, -kZ}, {kX, c0 - 0.08f}, {-1, 0});
    along({kX, c1 + 0.08f}, {kX, kZ}, {-1, 0});
    along({-kX, kZ}, {d0 - 0.09f, kZ}, {0, -1});
    along({d1 + 0.09f, kZ}, {kX, kZ}, {0, -1});
    along({-kX, -kZ}, {window.x - 0.08f, -kZ}, {0, 1});
    along({window.z + 0.08f, -kZ}, {kX, -kZ}, {0, 1});

    auto frame = [&](vec3 lo, vec3 hi, float w) {  // casing around an opening in a z wall
        block(solid, {lo.x - w, lo.y, lo.z}, {lo.x, hi.y + w, hi.z}, M_VARNISH, kTrim);
        block(solid, {hi.x, lo.y, lo.z}, {hi.x + w, hi.y + w, hi.z}, M_VARNISH, kTrim);
        block(solid, {lo.x, hi.y, lo.z}, {hi.x, hi.y + w, hi.z}, M_VARNISH, kTrim);
    };
    // The window: two sashes, a sill, blinds that have been bent by a finger.
    frame({window.x, window.y, -kZ}, {window.z, window.w, -kZ + 0.03f}, 0.08f);
    block(solid, {window.x - 0.12f, window.y - 0.04f, -kZ - 0.02f}, {window.z + 0.12f, window.y, -kZ + 0.10f}, M_VARNISH, kTrim);
    const float mid = 1.55f, zs = -3.10f;
    for (float y : {window.y, mid - 0.02f, window.w - 0.045f}) block(solid, {window.x, y, zs}, {window.z, y + 0.045f, zs + 0.035f}, M_VARNISH, kTrim * 0.7f);
    for (float x : {window.x, -0.012f, window.z - 0.045f}) block(solid, {x, window.y, zs}, {x + (x == -0.012f ? 0.024f : 0.045f), window.w, zs + 0.035f}, M_VARNISH, kTrim * 0.7f);
    const float bz = -2.945f, left = window.x + 0.01f, right = window.z - 0.01f;
    block(solid, {left, window.w - 0.05f, bz - 0.03f}, {right, window.w, bz + 0.03f}, M_ENAMEL, vec3(0.45f, 0.43f, 0.38f));
    for (int k = 0; k < 33; ++k) {
        const float y = window.y + 0.03f + k * 0.0435f;
        const bool bent = k > 17 && k < 22, loose = k == 8;  // one has come off its tape
        solid.add(sheet(24, 2, [&](float u, float v) {
            const float x = glm::mix(left, right, u), w = (v - 0.5f) * 0.048f;
            const float dent = bent ? (k < 20 ? -0.018f : 0.020f) * std::exp(-std::pow((x - 0.38f) / 0.10f, 2.0f)) : 0.0f;
            const float tilt = 0.30f + (bent ? 0.3f * std::exp(-std::pow((x - 0.38f) / 0.13f, 2.0f)) : 0.0f) + 0.02f * std::sin(k * 2.3f);
            return vec3(x, y + dent - (loose ? 0.036f * ss(-0.72f, 1.0f, x) + 0.012f * u : 0.0f) - w * std::sin(tilt) + 0.0035f * std::cos(v * PI - PI / 2) + 0.003f * std::sin(u * 3 + k), bz + w * std::cos(tilt));
        }).paint(M_ENAMEL, vec3(0.45f, 0.43f, 0.38f)));
    }
    for (float x : {-0.72f, 0.0f, 0.72f})
        for (float z : {bz - 0.026f, bz + 0.026f}) block(solid, {x - 0.008f, window.y + 0.02f, z - 0.0008f}, {x + 0.008f, window.w, z + 0.0008f}, M_CANVAS, vec3(1.2f));
    rod(solid, {{0.90f, window.w - 0.05f, bz + 0.04f}, {0.905f, 1.35f, bz + 0.045f}, {0.90f, 1.02f, bz + 0.04f}}, 0.0025f, M_CANVAS, vec3(1.3f), 0, 5);

    // The door, with his name on the other side of the glass.
    frame({d0, 0, kZ - 0.03f}, {d1, 2.56f, kZ}, 0.09f);
    const float dz = kZ + 0.03f;
    block(solid, {d0, 2.05f, kZ - 0.01f}, {d1, 2.12f, kZ + 0.12f}, M_VARNISH, kTrim);
    for (float x : {d0, d1 - 0.13f}) block(solid, {x, 0.01f, dz}, {x + 0.13f, 2.045f, dz + 0.045f}, M_VARNISH, kTrim * 0.9f);
    for (vec2 y : {vec2(0.01f, 0.24f), vec2(0.86f, 0.98f), vec2(1.90f, 2.045f)}) block(solid, {d0 + 0.13f, y.x, dz}, {d1 - 0.13f, y.y, dz + 0.045f}, M_VARNISH, kTrim * 0.9f);
    block(solid, {d0 + 0.13f, 0.24f, dz + 0.014f}, {d1 - 0.13f, 0.86f, dz + 0.030f}, M_VARNISH, kTrim * 0.7f);
    auto pane = [&](vec2 lo, vec2 hi, float bright) {
        Mesh p = sheet(36, 36, [&](float u, float v) { return vec3(glm::mix(lo.x, hi.x, u), glm::mix(lo.y, hi.y, v), dz + 0.02f); });
        p.paint(M_GLOW);
        for (Vertex& x : p.v) {
            // One bulb down the hall, and the rippled glass it comes through.
            const float r = glm::length(vec2(x.p.x + 0.72f, (x.p.y - 2.0f) * 0.8f)), l = bright * (0.16f + 0.84f * std::exp(-r * r * 1.7f)) * (0.93f + 0.07f * noise3(x.p * 30.0f));
            const float dirty = 1 - 0.45f * ss(0.25f, 0.75f, 0.5f + 0.5f * noise3(vec3(x.p.x * 9, x.p.y * 1.7f, 3)) + 0.35f * ss(lo.y + 0.25f, lo.y, x.p.y));
            x.tint = vec4(vec3(1.0f, 0.46f, 0.13f) * l * dirty, 0.14f);
        }
        solid.add(p);
    };
    pane({d0 + 0.13f, 0.98f}, {d1 - 0.13f, 1.90f}, 0.42f);
    pane({d0, 2.12f}, {d1, 2.56f}, 0.50f);
    solid.add(ball(0.030f, 18).paint(M_LEAD, kBrass), place({d0 + 0.065f, 0.95f, dz - 0.055f}, 0, {1, 1, 0.8f}));
    rod(solid, {{d0 + 0.065f, 0.95f, dz - 0.05f}, {d0 + 0.065f, 0.95f, dz + 0.01f}}, 0.012f, M_LEAD, kBrass);
    decals.push_back({"W. DUNNING", glm::translate(mat4(1), {-1.185f, 1.50f, dz + 0.008f}), 0.060f, vec3(0.012f)});
    decals.push_back({"INVESTIGATIONS", glm::translate(mat4(1), {-1.185f, 1.40f, dz + 0.008f}), 0.043f, vec3(0.012f)});

    things.push_back({"door", {0.5f * (d0 + d1), 1.15f, kZ - 0.05f}, 0.55f, 1.7f, {}, false, true});

    // The closet stands open. The drawing is on the inside of its door.
    block(solid, {kX + t, 0, c0 - 0.3f}, {kX + 0.85f, 2.1f, c0 - 0.28f}, M_PLASTER, kWall * 0.7f);
    block(solid, {kX + t, 0, c1 + 0.28f}, {kX + 0.85f, 2.1f, c1 + 0.3f}, M_PLASTER, kWall * 0.7f);
    block(solid, {kX + 0.83f, 0, c0 - 0.3f}, {kX + 0.85f, 2.1f, c1 + 0.3f}, M_PLASTER, kWall * 0.7f);
    block(solid, {kX, 2.08f, c0 - 0.3f}, {kX + 0.85f, 2.1f, c1 + 0.3f}, M_PLASTER, kWall * 0.7f);
    block(solid, {kX, -0.05f, c0 - 0.3f}, {kX + 0.85f, 0, c1 + 0.3f}, M_VARNISH, kTrim * 0.6f);
    rod(solid, {{kX + 0.42f, 1.80f, c0 - 0.28f}, {kX + 0.42f, 1.80f, c1 + 0.28f}}, 0.014f, M_VARNISH, kTrim);
    for (float z : {0.72f, 0.98f, 1.20f}) solid.add(coat(), place({kX + 0.42f, 1.72f, z}, PI / 2 + 0.2f * z, {0.85f, z > 1 ? 0.75f : 0.95f, 0.8f}));
    const mat4 leaf = place({kX - 0.02f, 0.01f, c1}, PI / 2 + 0.10f);  // hinged at the far edge, thrown back into the room
    Mesh door;
    block(door, {-0.02f, 0, -0.79f}, {0.02f, 2.03f, 0}, M_VARNISH, kTrim * 0.85f);
    for (vec4 p : {vec4(-0.70f, 0.20f, -0.09f, 0.88f), vec4(-0.70f, 1.04f, -0.09f, 1.90f)})
        for (float s : {-1.0f, 1.0f}) {
            block(door, {s * 0.026f - 0.004f, p.y, p.x}, {s * 0.026f + 0.004f, p.w, p.x + 0.035f}, M_VARNISH, kTrim * 0.7f);
            block(door, {s * 0.026f - 0.004f, p.y, p.z - 0.035f}, {s * 0.026f + 0.004f, p.w, p.z}, M_VARNISH, kTrim * 0.7f);
            block(door, {s * 0.026f - 0.004f, p.y, p.x}, {s * 0.026f + 0.004f, p.y + 0.035f, p.z}, M_VARNISH, kTrim * 0.7f);
            block(door, {s * 0.026f - 0.004f, p.w - 0.035f, p.x}, {s * 0.026f + 0.004f, p.w, p.z}, M_VARNISH, kTrim * 0.7f);
        }
    for (float s : {-1.0f, 1.0f}) door.add(ball(0.026f).paint(M_LEAD, kBrass), place({s * 0.055f, 0.96f, -0.74f}));
    // Crayon on butcher paper, four pieces of tape.
    block(door, {0.022f, 1.28f, -0.60f}, {0.0235f, 1.56f, -0.20f}, M_PAPER, vec3(0.95f, 0.92f, 0.85f));
    const auto wax = [&](std::vector<vec2> way, vec3 color, float r = 0.0032f) {
        std::vector<vec3> p;
        for (vec2 q : way) p.push_back({0.0237f, 1.28f + q.y * 0.28f, -0.20f - q.x * 0.40f});
        door.add(tube(p, {r}, 4).paint(M_PAPER, color));
    };
    wax({{0.05f, 0.18f}, {0.3f, 0.16f}, {0.6f, 0.19f}, {0.95f, 0.17f}}, {0.10f, 0.32f, 0.08f}, 0.005f);
    wax({{0.60f, 0.18f}, {0.60f, 0.52f}, {0.75f, 0.74f}, {0.90f, 0.52f}, {0.90f, 0.18f}}, {0.45f, 0.08f, 0.06f});
    for (vec3 f : {vec3(0.14f, 0.62f, 0), vec3(0.30f, 0.56f, 0), vec3(0.45f, 0.40f, 1)}) {
        const vec3 color = f.z > 0 ? vec3(0.08f, 0.16f, 0.55f) : vec3(0.05f);
        wax({{f.x, f.y - 0.08f}, {f.x, 0.30f}, {f.x - 0.03f, 0.18f}}, color);
        wax({{f.x, 0.30f}, {f.x + 0.03f, 0.18f}}, color);
        wax({{f.x - 0.05f, f.y - 0.20f}, {f.x + 0.05f, f.y - 0.18f}}, color);
        for (int k = 0; k < 5; ++k) wax({{f.x - 0.035f, f.y - 0.07f + 0.03f * k}, {f.x + 0.035f, f.y - 0.05f + 0.03f * k}}, vec3(0.12f, 0.10f, 0.11f), 0.004f);  // no faces
    }
    for (vec2 q : {vec2(-0.60f, 1.56f), vec2(-0.20f, 1.56f), vec2(-0.60f, 1.28f), vec2(-0.20f, 1.28f)}) block(door, {0.0236f, q.y - 0.018f, q.x - 0.022f}, {0.0244f, q.y + 0.018f, q.x + 0.022f}, M_PAPER, vec3(0.75f, 0.62f, 0.32f));
    solid.add(door, leaf);
    const vec3 drawing = vec3(leaf * vec4(0.024f, 1.42f, -0.40f, 1)), out = glm::normalize(vec3(leaf * vec4(1, 0, 0, 0)));
    things.push_back({"drawing", drawing, 0.30f, 1.9f, drawing + out * 0.62f + vec3(0, 0.03f, 0), true, true});
    for (float s : {0.1f, 0.3f, 0.5f, 0.7f}) {
        const vec3 p = vec3(leaf * vec4(0, 0, -s, 1));
        pillars.push_back({p.x, p.z, 0.05f});
    }
    // A lamp overhead that has not been switched on.
    rod(solid, {{0, kHigh, 0.2f}, {0, 2.52f, 0.2f}}, 0.010f, M_LEAD, kBrass);
    Mesh globe = ball(0.15f, 26).paint(M_ENAMEL, vec3(0.44f, 0.42f, 0.34f), -1.0f);
    for (Vertex& v : globe.v) v.tint *= vec4(vec3(1 - 0.75f * ss(-0.03f, -0.15f, v.p.y + 0.03f * noise3(v.p * 20.0f))), 1);
    solid.add(globe, place({0, 2.42f, 0.2f}, 0, {1, 0.8f, 1}));
    solid.add(lathe({{0.0f, 0.03f}, {0.07f, 0.02f}, {0.08f, 0.0f}}, 20).paint(M_LEAD, kBrass), place({0, 2.53f, 0.2f}));
}

void OfficePlace::buildStreet() {
    Rng rng(57);
    // The other side: brick, windows, one or two people still up.
    const float z = -13.8f;
    block(solid, {-15, -9, z - 0.4f}, {15, 7.6f, z}, M_STONE, vec3(0.42f, 0.24f, 0.19f), 0.6f);
    block(solid, {-15, 7.4f, z - 0.4f}, {15, 7.9f, z + 0.5f}, M_CONCRETE, vec3(0.5f), 0.6f);
    for (int row = -3; row < 3; ++row)
        for (int k = -6; k <= 6; ++k) {
            const float x = k * 2.05f + 0.35f, y = row * 2.55f + 0.7f;
            const bool lit = (row == 0 && k == -3) || (row == 1 && k == 4) || (row == -1 && k == -1);
            Mesh pane = box({1.0f, 1.55f, 0.04f});
            if (lit) pane.paint(M_GLOW, vec3(0.95f, 0.62f, 0.28f) * rng.range(0.6f, 1.0f), 0.11f);
            else pane.paint(M_GLASS, vec3(0.6f), 0.5f);
            solid.add(pane, place({x, y, z + 0.02f}));
            block(solid, {x - 0.62f, y - 0.92f, z}, {x + 0.62f, y - 0.80f, z + 0.16f}, M_CONCRETE, vec3(0.6f), 0.6f);
            block(solid, {x - 0.58f, y + 0.78f, z}, {x + 0.58f, y + 0.98f, z + 0.08f}, M_CONCRETE, vec3(0.5f), 0.6f);
            block(solid, {x - 0.5f, y - 0.03f, z + 0.02f}, {x + 0.5f, y + 0.03f, z + 0.07f}, M_IRON, vec3(0.5f));
            if (lit) block(solid, {x - 0.5f, y + 0.25f, z + 0.045f}, {x + 0.5f, y + 0.775f, z + 0.05f}, M_CANVAS, vec3(0.9f, 0.7f, 0.4f));
        }
    // HOTEL, letter over letter.
    const float sx = 0.95f, sz = -12.95f, h = 0.74f, w = 0.50f;
    block(solid, {sx - 0.50f, 1.05f, sz - 0.22f}, {sx + 0.50f, 5.55f, sz - 0.06f}, M_PAINT, vec3(0.05f, 0.05f, 0.055f), 0.6f);
    for (float y : {1.4f, 5.2f}) rod(solid, {{sx, y, sz - 0.2f}, {sx, y, z}}, 0.05f, M_IRON);
    const std::vector<std::vector<vec2>> letters[5] = {
        {{{0, 0}, {0, 1}}, {{1, 0}, {1, 1}}, {{0, 0.5f}, {1, 0.5f}}},
        {{{0.5f, 0}, {0.12f, 0.1f}, {0, 0.35f}, {0, 0.65f}, {0.12f, 0.9f}, {0.5f, 1}, {0.88f, 0.9f}, {1, 0.65f}, {1, 0.35f}, {0.88f, 0.1f}, {0.5f, 0}}},
        {{{0, 1}, {1, 1}}, {{0.5f, 1}, {0.5f, 0}}},
        {{{1, 1}, {0, 1}, {0, 0}, {1, 0}}, {{0, 0.5f}, {0.8f, 0.5f}}},
        {{{0, 1}, {0, 0}, {1, 0}}},
    };
    for (int k = 0; k < 5; ++k)
        for (const auto& stroke : letters[k]) {
            std::vector<vec3> way;
            for (vec2 p : stroke) way.push_back({sx + (p.x - 0.5f) * w, 4.63f - k * 0.86f + p.y * h, sz});
            solid.add(tube(way, {0.034f}, 8).paint(M_GLOW, vec3(1.0f), 1.0f));
        }
    // Our own fire escape, and the wires.
    for (float x : {-1.9f, -1.5f}) rod(solid, {{x, -3, -3.7f}, {x, 4, -3.7f}}, 0.018f, M_IRON, vec3(0.7f), 0.8f);
    for (float y = -2.8f; y < 4; y += 0.3f) rod(solid, {{-1.9f, y, -3.7f}, {-1.5f, y, -3.7f}}, 0.011f, M_IRON, vec3(0.7f), 0.8f);
    for (float y : {3.9f, 4.2f}) rod(solid, {{-14, y + 0.7f, -9.5f}, {-5, y, -9}, {5, y - 0.1f, -8.6f}, {14, y + 0.6f, -8.2f}}, 0.014f, M_LEATHER, vec3(0.2f));
}

void OfficePlace::buildFurniture() {
    Rng rng(39);
    // A radiator, under the window like all of them.
    for (int k = 0; k < 15; ++k) {
        const float x = -0.62f + k * 0.062f;
        for (float z : {-2.86f, -2.80f}) rod(solid, {{x, 0.09f, z}, {x, 0.62f, z}}, 0.017f, M_PAINT, vec3(0.40f, 0.36f, 0.27f));
        for (float y : {0.10f, 0.62f}) solid.add(ball(0.030f, 10).paint(M_PAINT, vec3(0.40f, 0.36f, 0.27f)), place({x, y, -2.83f}, 0, {0.95f, 0.9f, 1.9f}));
    }
    rod(solid, {{0.25f, 0.10f, -2.83f}, {0.40f, 0.10f, -2.83f}, {0.40f, 0, -2.83f}}, 0.014f, M_IRON);
    blocks.push_back({-1.0f, -3.0f, 1.0f, -2.72f});

    // The filing cabinet, and the notebooks he cannot account for.
    const vec3 cab(-2.33f, 0, -2.42f);
    block(solid, cab + vec3(-0.24f, 0.02f, -0.34f), cab + vec3(0.24f, 1.32f, 0.34f), M_ENAMEL, kSteel * 1.5f, -0.4f, 0.008f);
    for (int k = 0; k < 4; ++k) {
        const float y = 0.06f + k * 0.315f, pull = k == 2 ? 0.05f : k == 1 ? 0.16f : 0.0f;
        block(solid, cab + vec3(-0.215f, y, 0.33f), cab + vec3(0.215f, y + 0.295f, 0.352f + pull), M_ENAMEL, kSteel * 1.9f, -0.4f, 0.006f);
        rod(solid, {cab + vec3(-0.06f, y + 0.12f, 0.35f + pull), cab + vec3(-0.05f, y + 0.12f, 0.375f + pull), cab + vec3(0.05f, y + 0.12f, 0.375f + pull), cab + vec3(0.06f, y + 0.12f, 0.35f + pull)}, 0.006f, M_LEAD, kBrass);
        block(solid, cab + vec3(-0.045f, y + 0.18f, 0.350f + pull), cab + vec3(0.045f, y + 0.225f, 0.356f + pull), M_PAPER, vec3(0.8f, 0.75f, 0.6f));
    }
    blocks.push_back({cab.x - 0.3f, cab.z - 0.6f, cab.x + 0.26f, cab.z + 0.40f});
    float y = 1.325f;
    for (int k = 0; k < 11; ++k) {
        const mat4 at = place({cab.x + 0.03f + rng.range(-0.012f, 0.012f), y, cab.z + 0.06f + rng.range(-0.012f, 0.012f)}, rng.range(-0.16f, 0.16f));
        solid.add(box({0.125f, 0.012f, 0.19f}).paint(M_PAPER, vec3(0.86f, 0.82f, 0.70f)), at * place({0, 0.0085f, 0}));
        for (float s : {0.0015f, 0.0155f}) solid.add(box({0.130f, 0.002f, 0.196f}).paint(M_LEATHER, vec3(0.16f)), at * place({0, s, 0}));
        y += 0.0172f;
    }
    things.push_back({"notebooks", {cab.x + 0.03f, y - 0.05f, cab.z + 0.06f}, 0.24f, 1.7f, {}, false, true});

    // He sleeps here more than he says.
    const vec3 hide(0.50f, 0.42f, 0.36f);
    const auto part = [&](vec3 c, vec3 size, float puff, float yaw = 0, float pitch = 0, float roll = 0) {
        Mesh m = cushion(size, std::min(0.06f, 0.45f * std::min(size.x, std::min(size.y, size.z))), puff).paint(M_LEATHER, hide * rng.range(0.85f, 1.1f), 0.12f);
        const float s = rng.range(0, 50);
        for (Vertex& v : m.v) {  // rubbed through along the edges, and gone dark where he lies
            const vec3 q = glm::abs(v.p) / (size * 0.5f);
            const float edge = ss(0.80f, 0.98f, std::max(q.x, std::max(q.y, q.z))) * ss(-0.1f, 0.35f, noise3(v.p * 14.0f + s));
            v.tint *= vec4(glm::mix(vec3(1 + 0.25f * noise3(v.p * 6.0f + s)), vec3(2.0f, 1.75f, 1.5f), 0.7f * edge), 1);
        }
        solid.add(m, place(c, yaw, kOne, pitch, roll));
    };
    part({-2.12f, 0.20f, 0.95f}, {0.84f, 0.22f, 1.84f}, 0);
    for (float z : {0.38f, 0.95f, 1.52f}) {
        part({-2.06f, 0.37f + (z == 0.95f ? -0.018f : 0.0f), z}, {0.555f, 0.74f, 0.13f}, 0.026f, PI / 2 + rng.range(-0.03f, 0.03f), -PI / 2, 0);
        part({-2.41f, 0.64f, z}, {0.555f, 0.47f, 0.15f}, 0.030f, PI / 2, -0.17f + rng.range(-0.03f, 0.03f), 0);
    }
    for (float z : {-0.02f, 1.92f}) part({-2.12f, 0.42f, z}, {0.84f, 0.44f, 0.17f}, 0.008f);
    for (float x : {-2.48f, -1.76f})
        for (float z : {0.06f, 1.84f}) block(solid, {x - 0.025f, 0, z - 0.025f}, {x + 0.025f, 0.10f, z + 0.025f}, M_VARNISH, kTrim * 0.6f);
    // Tape, where it has split.
    solid.add(sheet(8, 3, [](float u, float v) { return vec3((u - 0.5f) * 0.17f, 0.0010f + 0.0015f * std::sin(u * 14), (0.5f - v) * 0.048f); }).smooth().paint(M_VINYL, vec3(0.05f)), place({-1.98f, 0.455f, 0.86f}, 0.5f));
    solid.add(sheet(30, 30, [](float u, float v) {
        const float x = -2.44f + 0.80f * u, z = 0.35f + 0.95f * v;
        const float drop = u > 0.86f ? (u - 0.86f) * 3.0f : 0.0f;
        return vec3(x - drop * 0.18f, 0.472f + 0.020f * noise3(vec3(u * 5, v * 6, 1)) + 0.010f * noise3(vec3(u * 13, v * 11, 4)) - drop * 0.7f + (u < 0.12f ? (0.12f - u) * 1.6f : 0.0f), z);
    }).smooth().paint(M_WOOL, vec3(1.6f, 1.5f, 1.2f)));
    solid.add(box({0.40f, 0.13f, 0.52f}, 0.055f).paint(M_CANVAS, vec3(1.9f, 1.85f, 1.8f)), place({-2.14f, 0.52f, 1.52f}, 0.2f, vec3(1), 0, 0.12f));
    blocks.push_back({-2.6f, -0.11f, -1.66f, 2.02f});

    const vec3 desk(-0.12f, 0, -2.10f);
    solid.add(chair(true), place(desk, PI + 0.5f));
    pillars.push_back({desk.x, desk.z, 0.27f});
    solid.add(chair(false), place({0.62f, 0, 0.28f}, 0.35f));
    pillars.push_back({0.62f, 0.28f, 0.24f});
    // A rug that was somebody's good one.
    Mesh rug = sheet(110, 118, [](float u, float v) {
        const float x = -1.35f + 2.7f * u, z = -1.75f + 2.9f * v, rim = std::min(std::min(u, 1 - u) * 2.7f, std::min(v, 1 - v) * 2.9f);
        const float ruck = 0.030f * std::exp(-std::pow((z - 0.62f - 0.35f * (x + 0.5f)) / 0.035f, 2.0f)) * ss(-1.30f, -1.0f, x) * ss(0.25f, -0.3f, x);  // where the chair caught it
        return vec3(x, 0.007f + 0.002f * noise3(vec3(u * 20, v * 20, 0)) + ruck + 0.007f * ss(0.07f, 0.0f, rim) * std::max(0.0f, noise3(vec3(u * 7, v * 7, 2))), z + 0.02f * noise3(vec3(u * 3, v * 3, 7)));
    }).smooth().paint(M_WOOL, vec3(1));
    for (Vertex& v : rug.v) {
        const float x = v.p.x / 1.35f, z = (v.p.z + 0.30f) / 1.45f, rim = std::min(1.35f * (1 - std::abs(x)), 1.45f * (1 - std::abs(z)));
        const float vine = std::sin(v.p.x * 21) * std::sin(v.p.z * 21) + 0.6f * std::sin((v.p.x + v.p.z) * 14), star = std::abs(x) * 1.2f + std::abs(z);
        vec3 c = rim < 0.05f ? vec3(0.55f, 0.46f, 0.30f) : rim < 0.30f ? (vine > 0.55f ? vec3(0.80f, 0.62f, 0.36f) : vec3(0.14f, 0.16f, 0.22f)) : rim < 0.34f ? vec3(0.75f, 0.62f, 0.40f)
               : star < 0.42f                                     ? (vine > 0.5f ? vec3(0.62f, 0.44f, 0.25f) : vec3(0.15f, 0.17f, 0.23f)) : vine > 0.75f ? vec3(0.62f, 0.42f, 0.24f) : vec3(0.46f, 0.12f, 0.085f);
        const float worn = glm::clamp(0.55f * ss(0.6f, 0.0f, glm::length(vec2(v.p.x + 1.0f, (v.p.z - 0.4f) * 0.45f))) + 0.4f * ss(0.7f, 0.1f, glm::length(vec2(v.p.x - 0.6f, v.p.z - 0.2f))) + 0.45f * noise3(v.p * 2.7f) + 0.2f, 0.0f, 1.0f);
        v.tint = vec4(glm::mix(c * 2.4f, vec3(1.10f, 0.95f, 0.74f), 0.70f * worn) * (0.85f + 0.3f * noise3(v.p * 11.0f)), 0);
    }
    solid.add(rug);

    // By the door: a stand, a raincoat, a hat.
    const vec3 stand(0.30f, 0, 2.62f);
    solid.add(lathe({{0.0f, 1.80f}, {0.022f, 1.78f}, {0.014f, 1.74f}, {0.020f, 1.40f}, {0.022f, 0.70f}, {0.030f, 0.34f}, {0.020f, 0.30f}, {0.026f, 0.10f}, {0.0f, 0.08f}}, 14).paint(M_VARNISH, kTrim), place(stand));
    for (int k = 0; k < 3; ++k) {
        const float a = k * 2 * PI / 3 + 0.5f;
        rod(solid, {stand + vec3(0, 0.26f, 0), stand + vec3(0.14f * std::cos(a), 0.13f, 0.14f * std::sin(a)), stand + vec3(0.24f * std::cos(a), 0.015f, 0.24f * std::sin(a))}, 0.015f, M_VARNISH, kTrim);
    }
    for (int k = 0; k < 4; ++k) {
        const float a = k * PI / 2 + 0.2f;
        rod(solid, {stand + vec3(0, 1.62f, 0), stand + vec3(0.09f * std::cos(a), 1.60f, 0.09f * std::sin(a)), stand + vec3(0.13f * std::cos(a), 1.69f, 0.13f * std::sin(a))}, 0.009f, M_VARNISH, kTrim);
    }
    solid.add(coat(), place(stand + vec3(0.13f * std::cos(0.2f), 1.64f, 0.05f), 0.3f));
    figure.add(hat());  // it is the one thing in the room that goes with him
    hatAt = stand + vec3(0, 1.72f, 0);
    things.push_back({"hat", stand + vec3(0, 1.76f, 0), 0.40f, 1.9f, {}, false, true});
    pillars.push_back({stand.x + 0.06f, stand.z, 0.24f});

    // On the walls: twenty to twelve, November, and a license.
    const vec3 clock(0.55f, 2.20f, kZ - 0.03f);
    solid.add(lathe({{0.0f, 0.0f}, {0.150f, 0.0f}, {0.150f, 0.012f}, {0.168f, 0.018f}, {0.172f, -0.02f}}, 34).paint(M_VARNISH, kTrim), place(clock, 0, vec3(1), -PI / 2));
    solid.add(lathe({{0.0f, 0.004f}, {0.149f, 0.004f}}, 34).paint(M_PAPER, vec3(0.80f, 0.75f, 0.62f)), place(clock, 0, vec3(1), -PI / 2));
    for (int k = 0; k < 12; ++k) {
        const float a = k * PI / 6, r = k % 3 ? 0.012f : 0.022f;
        rod(solid, {clock + vec3(std::sin(a) * 0.138f, std::cos(a) * 0.138f, -0.006f), clock + vec3(std::sin(a) * (0.138f - r), std::cos(a) * (0.138f - r), -0.006f)}, 0.0025f, M_ENAMEL, kBlack, 0, 4);
    }
    // Seen from in front the numbers run toward -x.
    const float minute = -40.0f / 60 * 2 * PI, hour = -(11 + 40.0f / 60) / 12 * 2 * PI;
    rod(solid, {clock + vec3(0, 0, -0.009f), clock + vec3(std::sin(minute) * 0.118f, std::cos(minute) * 0.118f, -0.009f)}, 0.0030f, M_ENAMEL, kBlack, 0, 4);
    rod(solid, {clock + vec3(0, 0, -0.011f), clock + vec3(std::sin(hour) * 0.078f, std::cos(hour) * 0.078f, -0.011f)}, 0.0042f, M_ENAMEL, kBlack, 0, 4);

    auto hang = [&](vec3 c, float w, float h, vec3 n, bool framed) {  // on an x wall, n its normal
        const float s = n.x;
        block(solid, {c.x - 0.004f, c.y - h / 2, c.z - w / 2}, {c.x + 0.004f, c.y + h / 2, c.z + w / 2}, M_PAPER, vec3(0.88f, 0.84f, 0.72f));
        if (!framed) return;
        for (float e : {-1.0f, 1.0f}) {
            block(solid, {c.x - 0.012f, c.y + e * h / 2 - 0.013f, c.z - w / 2 - 0.013f}, {c.x + 0.012f, c.y + e * h / 2 + 0.013f, c.z + w / 2 + 0.013f}, M_VARNISH, vec3(0.4f));
            block(solid, {c.x - 0.012f, c.y - h / 2, c.z + e * w / 2 - 0.013f}, {c.x + 0.012f, c.y + h / 2, c.z + e * w / 2 + 0.013f}, M_VARNISH, vec3(0.4f));
        }
        (void)s;
    };
    auto write = [&](const std::string& s, vec3 at, float h, vec3 color, float yaw) { decals.push_back({s, glm::translate(mat4(1), at) * glm::rotate(mat4(1), yaw, vec3(0, 1, 0)), h, color}); };
    hang({kX - 0.012f, 1.55f, -0.55f}, 0.34f, 0.46f, {-1, 0, 0}, false);
    const float cx = kX - 0.018f;
    write("NOVEMBER", {cx, 1.70f, -0.690f}, 0.034f, vec3(0.35f, 0.04f, 0.03f), -PI / 2);
    write("1957", {cx, 1.655f, -0.605f}, 0.026f, vec3(0.35f, 0.04f, 0.03f), -PI / 2);
    int day = 1;
    for (int row = 0; row < 5; ++row)
        for (int col = row == 0 ? 5 : 0; col < 7 && day <= 30; ++col, ++day)  // the 1st was a Friday
            write(std::to_string(day), {cx, 1.605f - row * 0.050f, -0.700f + col * 0.044f}, 0.016f, vec3(0.03f), -PI / 2);
    hang({-kX + 0.014f, 1.62f, -1.05f}, 0.36f, 0.28f, {1, 0, 0}, true);
    write("COMMONWEALTH OF MASSACHUSETTS", {-kX + 0.021f, 1.70f, -0.895f}, 0.011f, vec3(0.03f), PI / 2);
    write("PRIVATE DETECTIVE", {-kX + 0.021f, 1.64f, -0.935f}, 0.015f, vec3(0.03f), PI / 2);
    write("Walter Dunning", {-kX + 0.021f, 1.59f, -0.950f}, 0.015f, vec3(0.05f, 0.05f, 0.15f), PI / 2);
}

void OfficePlace::buildClutter() {
    Rng rng(808);
    // The walls let go of their paint, most of it where the water comes in.
    const vec3 under(0.33f, 0.295f, 0.235f), rust(0.42f, 0.27f, 0.13f), tar(0.52f, 0.43f, 0.29f);
    stain(Stain::Peeling, {-kX + 0.001f, 2.02f, 1.92f}, PI / 2, {0.95f, 1.25f}, under);
    stain(Stain::Peeling, {-kX + 0.001f, 1.86f, -1.95f}, PI / 2, {0.55f, 0.42f}, under);
    stain(Stain::Peeling, {1.38f, 1.24f, -kZ + 0.001f}, 0, {0.75f, 0.50f}, under);
    stain(Stain::Peeling, {-1.30f, 1.34f, -kZ + 0.001f}, 0, {0.42f, 0.62f}, under);
    stain(Stain::Peeling, {kX - 0.001f, 2.26f, -2.55f}, -PI / 2, {0.85f, 0.95f}, under);
    stain(Stain::Peeling, {1.72f, 1.95f, kZ - 0.001f}, PI, {0.55f, 0.75f}, under);
    ceilingStain(Stain::Peeling, {kLeak.x + 0.1f, kHigh - 0.001f, kLeak.z - 0.1f}, 0.4f, {1.15f, 0.95f}, under * 0.8f);
    ceilingStain(Stain::Leak, {kLeak.x + 0.15f, kHigh - 0.0015f, kLeak.z}, 0.9f, {1.9f, 1.6f}, rust);
    ceilingStain(Stain::Leak, {1.35f, kHigh - 0.0015f, -1.6f}, 2.1f, {1.1f, 0.9f}, tar);
    ceilingStain(Stain::Hands, {0.2f, kHigh - 0.0015f, -0.9f}, 0, {2.6f, 2.2f}, tar);  // a man smokes under it
    stain(Stain::Runs, {-kX + 0.0015f, 1.72f, 1.8f}, PI / 2, {1.5f, 1.9f}, rust);
    stain(Stain::Runs, {0.55f, 0.44f, -kZ + 0.0115f}, 0, {1.3f, 0.75f}, tar);
    stain(Stain::Runs, {kX - 0.0015f, 2.05f, -1.2f}, -PI / 2, {1.6f, 1.2f}, tar);
    // A pail under it.
    solid.add(lathe({{0.105f, 0.0f}, {0.140f, 0.25f}, {0.146f, 0.255f}, {0.137f, 0.25f}, {0.102f, 0.008f}, {0.0f, 0.008f}}, 30).paint(M_STEEL, vec3(0.62f, 0.60f, 0.55f)), place({kLeak.x + 0.42f, 0, kLeak.z + 0.52f}));
    solid.add(lathe({{0.118f, 0.10f}, {0.0f, 0.10f}}, 30).paint(M_ENAMEL, vec3(0.035f, 0.028f, 0.018f)), place({kLeak.x + 0.42f, 0, kLeak.z + 0.52f}));
    pillars.push_back({kLeak.x + 0.42f, kLeak.z + 0.52f, 0.14f});

    // Steam to the floors above, wrapped by somebody and never looked at again.
    const vec3 riser(kX - 0.10f, 0, -kZ + 0.10f);
    rod(solid, {riser, riser + vec3(0, kHigh, 0)}, 0.034f, M_PAINT, vec3(0.40f, 0.36f, 0.27f), 0, 18);
    for (float y : {0.70f, 0.98f, 1.24f}) {
        Mesh wrap = tube({riser + vec3(0, y, 0), riser + vec3(0.002f, y + 0.12f, 0.001f), riser + vec3(0, y + 0.25f, 0)}, {0.052f, 0.056f, 0.053f}, 22).paint(M_CANVAS, vec3(0.95f, 0.88f, 0.72f));
        for (Vertex& v : wrap.v) v.p += v.n * 0.004f * noise3(v.p * 40.0f);
        solid.add(wrap.smooth());
    }
    for (float y : {0.02f, 2.86f}) solid.add(lathe({{0.036f, 0.012f}, {0.062f, 0.008f}, {0.066f, 0.0f}}, 24).paint(M_STEEL, vec3(0.6f, 0.52f, 0.42f)), place(riser + vec3(0, y, 0)));

    // A basin, in the corner. It is why the rent is what it is.
    const vec3 basin(kX - 0.02f, 0.80f, -2.12f);
    Mesh bowl = sculpt([](vec3 p) {
        const float half = std::max(0.0f, sdRoundBox(p - vec3(-0.19f, -0.075f, 0), {0.19f, 0.085f, 0.24f}, 0.05f));
        const float out = half > 0 ? half : sdRoundBox(p - vec3(-0.19f, -0.075f, 0), {0.19f, 0.085f, 0.24f}, 0.05f), in = glm::length((p - vec3(-0.215f, 0.035f, 0)) * vec3(1.0f, 1.25f, 0.80f)) - 0.155f;
        return std::min(smax(out, -in, 0.015f), sdRoundBox(p - vec3(-0.012f, 0.07f, 0), {0.012f, 0.10f, 0.24f}, 0.008f));
    }, {-0.41f, -0.19f, -0.27f}, {0.02f, 0.20f, 0.27f}, 0.0105f).paint(M_ENAMEL, vec3(0.56f, 0.54f, 0.46f));
    for (Vertex& v : bowl.v) {
        const float tap = ss(0.045f, 0.0f, std::abs(v.p.z - 0.09f) + 0.012f * noise3(v.p * 60.0f)) * ss(-0.17f, -0.02f, v.p.x) * ss(-0.20f, 0.0f, v.p.y + 0.1f), ring = ss(0.03f, 0.0f, std::abs(v.p.y + 0.055f + 0.012f * noise3(v.p * 9.0f)));
        v.tint *= vec4(glm::mix(vec3(1 + 0.12f * noise3(v.p * 12.0f)), vec3(0.42f, 0.21f, 0.08f), glm::clamp(0.85f * tap + 0.5f * ring, 0.0f, 0.9f)), 1);
    }
    solid.add(bowl, place(basin));
    for (float z : {-0.09f, 0.09f}) {
        rod(solid, {basin + vec3(-0.02f, 0.085f, z), basin + vec3(-0.085f, 0.10f, z), basin + vec3(-0.125f, 0.085f, z), basin + vec3(-0.128f, 0.055f, z)}, 0.0105f, M_STEEL, vec3(0.75f, 0.68f, 0.55f), 0, 12);
        for (float a : {0.3f, 0.3f + PI / 2}) rod(solid, {basin + vec3(-0.06f + 0.026f * std::cos(a), 0.140f, z + 0.026f * std::sin(a)), basin + vec3(-0.06f - 0.026f * std::cos(a), 0.140f, z - 0.026f * std::sin(a))}, 0.0055f, M_STEEL, vec3(0.7f, 0.62f, 0.5f));
        rod(solid, {basin + vec3(-0.06f, 0.10f, z), basin + vec3(-0.06f, 0.14f, z)}, 0.007f, M_STEEL, vec3(0.7f, 0.62f, 0.5f));
        rod(solid, {basin + vec3(-0.05f, -0.14f, z * 1.6f), basin + vec3(-0.05f, -0.80f, z * 1.6f)}, 0.011f, M_PAINT, vec3(0.40f, 0.36f, 0.27f), 0, 10);
    }
    rod(solid, {basin + vec3(-0.215f, -0.15f, 0), basin + vec3(-0.215f, -0.30f, 0), basin + vec3(-0.19f, -0.36f, 0), basin + vec3(-0.15f, -0.36f, 0), basin + vec3(-0.12f, -0.30f, 0), basin + vec3(-0.08f, -0.27f, 0), basin + vec3(0.0f, -0.27f, 0)}, 0.021f, M_STEEL, vec3(0.42f, 0.36f, 0.28f), 0, 14);
    stain(Stain::Runs, {kX - 0.0115f, 0.54f, -2.10f}, -PI / 2, {0.50f, 0.55f}, rust);
    solid.add(rag(vec3(0.50f, 0.46f, 0.38f), 31, 0.24f), place({basin.x - 0.20f, basin.y + 0.012f, basin.z - 0.21f}, 0.3f));
    blocks.push_back({kX - 0.46f, basin.z - 0.28f, kX, basin.z + 0.28f});

    // What the cabinet will not take.
    const auto box_ = [&](vec3 at, vec3 size, uint32_t seed, float yaw) { solid.add(carton(size, seed), place(at, yaw)); };
    box_({2.30f, 0, -0.95f}, {0.40f, 0.29f, 0.34f}, 41, -PI / 2 + 0.08f);
    box_({2.33f, 0.305f, -0.97f}, {0.38f, 0.27f, 0.32f}, 42, -PI / 2 - 0.10f);
    box_({2.27f, 0, -0.42f}, {0.44f, 0.30f, 0.35f}, 43, -PI / 2 + 0.22f);
    solid.add(papers(26, 51), place({2.25f, 0.312f, -0.44f}, 0.5f));
    solid.add(papers(14, 52, vec3(0.62f, 0.52f, 0.36f)), place({1.88f, 0.002f, -0.72f}, 1.2f));
    solid.add(newspaper(53), place({1.86f, 0.045f, -0.70f}, -0.4f));
    blocks.push_back({2.03f, -1.20f, kX, -0.18f});
    float y = 0;
    for (int k = 0; k < 9; ++k) {  // newspapers, by the couch
        solid.add(newspaper(60 + static_cast<uint32_t>(k)), place({-2.20f + rng.range(-0.02f, 0.02f), y, 2.38f + rng.range(-0.02f, 0.02f)}, PI / 2 + rng.range(-0.25f, 0.25f)));
        y += 0.024f;
    }
    lay("courier", {-2.20f, y - 0.024f + 0.0180f, 2.38f}, PI / 2 + 0.1f, 0.300f, 0.004f);
    pillars.push_back({-2.25f, 2.38f, 0.17f});
    // The pull of the open drawer, and what sticks out of it.
    for (int k = 0; k < 15; ++k) {
        const float z = -2.42f + 0.352f + 0.012f + 0.0095f * static_cast<float>(k), up = rng.range(-0.012f, 0.020f);
        solid.add(sheet(6, 4, [=](float u, float v) { return vec3((u - 0.5f) * 0.36f, v * 0.21f + up * (0.4f + u), 0.004f * noise3(vec3(u * 3, v * 2, static_cast<float>(k)))); }).smooth().paint(M_PAPER, vec3(0.58f, 0.46f, 0.28f) * rng.range(0.7f, 1.1f)), place({-2.33f, 0.44f, z}, rng.range(-0.02f, 0.02f), kOne, rng.range(-0.05f, 0.05f)));
    }

    // Beside the desk: a bin that was full on Monday.
    const vec3 bin(1.16f, 0, -1.32f);
    solid.add(lathe({{0.115f, 0.0f}, {0.150f, 0.30f}, {0.155f, 0.302f}, {0.147f, 0.30f}, {0.112f, 0.006f}, {0.0f, 0.006f}}, 30).paint(M_STEEL, vec3(0.30f, 0.29f, 0.26f)), place(bin));
    for (int k = 0; k < 16; ++k) {
        const float a = rng.range(0, 6.28f), r = std::sqrt(rng.f()) * 0.105f;
        solid.add(crumpled(70 + static_cast<uint32_t>(k)), place(bin + vec3(r * std::cos(a), 0.20f + 0.012f * static_cast<float>(k) * (1 - r * 5), r * std::sin(a)), rng.range(0, 6)));
    }
    for (vec2 p : {vec2(1.42f, -1.12f), vec2(1.05f, -1.02f), vec2(1.48f, -1.50f), vec2(1.30f, -0.80f), vec2(-0.55f, -0.35f)}) solid.add(crumpled(static_cast<uint32_t>(90 + p.x * 9)), place({p.x, 0.0f, p.y}, p.x * 9));
    const Mesh dead = rye();
    solid.add(dead, place(bin + vec3(0.03f, 0.10f, 0.05f), 0.4f, kOne, 0.42f, 0.25f));
    pillars.push_back({bin.x, bin.z, 0.16f});
    solid.add(dead, place({-1.60f, 0.040f, 0.34f}, 0.5f, kOne, PI / 2 - 0.02f));  // and one under the edge of the couch
    solid.add(ashtray(9, 11, vec3(0.10f, 0.10f, 0.09f)), place({-1.52f, 0.003f, 1.18f}));

    // A board over the couch. Everybody on it was found.
    const vec3 board(-kX + 0.014f, 1.62f, 0.78f);
    solid.add(box({0.86f, 0.58f, 0.014f}).paint(M_CONCRETE, vec3(0.80f, 0.50f, 0.27f), -1.0f), place(board, PI / 2));
    for (float e : {-1.0f, 1.0f}) {
        solid.add(box({0.90f, 0.030f, 0.024f}, 0.003f).paint(M_VARNISH, kTrim * 0.8f), place(board + vec3(0.004f, e * 0.29f, 0), PI / 2));
        solid.add(box({0.030f, 0.60f, 0.024f}, 0.003f).paint(M_VARNISH, kTrim * 0.8f), place(board + vec3(0.004f, 0, e * 0.435f), PI / 2));
    }
    const auto pinned = [&](const char* name, float right, float up, float wide, float curl, float tilt) {  // right and up from the middle of it, meters
        const vec3 at = board + vec3(0.0085f, up, -right);
        const float high = pin(name, at, PI / 2, wide, curl, tilt);
        solid.add(ball(0.0045f, 8).paint(M_ENAMEL, std::abs(tilt) > 0.03f ? vec3(0.35f, 0.03f, 0.025f) : vec3(0.5f, 0.4f, 0.1f)), place(at, PI / 2, kOne, 0, tilt) * place({0, high * 0.45f, 0.004f}));
    };
    pinned("clip-finder", 0.03f, 0.185f, 0.205f, 0.010f, 0.012f);
    pinned("clip-boy", -0.310f, 0.130f, 0.150f, 0.014f, -0.05f);
    pinned("clip-girl", 0.315f, -0.105f, 0.160f, 0.012f, 0.035f);
    pinned("clip-clerk", -0.095f, -0.015f, 0.145f, 0.016f, 0.02f);
    pinned("index-card", 0.115f, 0.035f, 0.115f, 0.006f, -0.06f);
    pinned("found-p51", 0.215f, 0.125f, 0.085f, 0.008f, 0.07f);
    pinned("found-p54", 0.355f, 0.150f, 0.090f, 0.010f, -0.03f);
    pinned("found-p55", -0.350f, -0.105f, 0.085f, 0.007f, 0.02f);
    pinned("found-p56", -0.225f, -0.170f, 0.090f, 0.010f, -0.08f);
    pinned("found-p52", -0.050f, -0.185f, 0.080f, 0.006f, 0.05f);
    // One of them has been taken down. The cork behind it is not so brown, and the pin is still in.
    const vec3 gone = board + vec3(0.0072f, -0.115f, -0.105f);
    solid.add(box({0.082f, 0.106f, 0.0012f}).paint(M_CONCRETE, vec3(1.35f, 0.98f, 0.62f), -1.0f), place(gone, PI / 2, kOne, 0, 0.03f));
    solid.add(ball(0.0045f, 8).paint(M_ENAMEL, vec3(0.35f, 0.03f, 0.025f)), place(gone + vec3(0.003f, 0.047f, 0)));

    things.push_back({"board", board, 0.46f, 1.7f, board + vec3(0.60f, 0.01f, 0), true, true});

    // The Commonwealth, over the cabinet. It was up when he took the room, or he thinks it was.
    pin("map-1955", {-1.80f, 1.90f, -kZ + 0.002f}, 0, 1.02f, 0.016f, 0.008f);
    for (float x : {-2.29f, -1.80f, -1.31f}) solid.add(ball(0.0055f, 8).paint(M_LEAD, kBrass), place({x, 2.225f, -kZ + 0.005f}));
    things.push_back({"wallmap", {-1.80f, 1.90f, -kZ}, 0.50f, 2.2f, {-1.80f, 1.89f, -kZ + 0.74f}, true, true});
    pin("terms", {-0.02f, 1.61f, kZ - 0.002f}, PI, 0.27f, 0.006f, -0.015f);
    pin("boxing", {1.62f, 1.60f, kZ - 0.002f}, PI, 0.40f, 0.030f, 0.02f);
    lay("final-notice", {-0.55f, kDesk + 0.003f, -0.82f}, 0.55f, 0.150f, 0.010f);

    // A bookcase, for the look of the thing, and what has ended up on it.
    const mat4 shelf = place({-kX + 0.036f, 0, -1.14f}, PI / 2);
    solid.add(bookcase(1.06f, 0.98f, 3, 5), shelf);
    blocks.push_back({-kX, -1.70f, -kX + 0.34f, -0.58f});
    solid.add(fan(), shelf * place({0.33f, 1.006f, 0.125f}, 0.35f));
    solid.add(hotplate(), shelf * place({-0.34f, 1.006f, 0.130f}, -0.06f));
    solid.add(percolator(vec3(0.60f, 0.58f, 0.54f)), shelf * place({-0.34f, 1.080f, 0.130f}, 0.8f));
    solid.add(books(0.20f, 0.23f, 31), shelf * place({-0.11f, 1.006f, 0.20f}));
    solid.add(can(0.040f, 0.12f, vec3(0.36f, 0.08f, 0.05f)), shelf * place({-0.185f, 1.006f, 0.20f}));
    solid.add(suitcase({0.62f, 0.19f, 0.40f}, vec3(0.46f, 0.30f, 0.18f), 3), place({2.18f, 0, 0.13f}, -PI / 2 + 0.06f));  // half packed since the spring
    blocks.push_back({1.94f, -0.20f, kX, 0.46f});

    // Over the basin. He shaves by it, and that is all he uses it for.
    solid.add(mirror(0.30f, 0.40f), place({kX - 0.001f, 1.50f, basin.z}, -PI / 2, kOne, 0.05f));
    block(solid, {kX - 0.11f, 1.215f, basin.z - 0.24f}, {kX, 1.227f, basin.z + 0.24f}, M_ENAMEL, vec3(0.40f, 0.42f, 0.38f), 0, 0.003f);
    solid.add(lathe({{0.0f, 0.075f}, {0.031f, 0.075f}, {0.033f, 0.0f}, {0.0f, 0.0f}}, 20).paint(M_ENAMEL, vec3(0.42f, 0.38f, 0.30f)), place({kX - 0.055f, 1.227f, basin.z - 0.15f}));  // a mug, a brush, a razor
    rod(solid, {{kX - 0.055f, 1.26f, basin.z - 0.145f}, {kX - 0.045f, 1.335f, basin.z - 0.125f}}, 0.010f, M_VARNISH, vec3(0.45f), 0, 9);
    solid.add(bottle(0.13f, vec3(0.05f, 0.09f, 0.06f), vec3(0.45f, 0.42f, 0.30f), 0.4f), place({kX - 0.055f, 1.227f, basin.z + 0.02f}));
    solid.add(bottle(0.10f, vec3(0.10f, 0.05f, 0.02f), vec3(0.50f, 0.48f, 0.40f), 0.7f), place({kX - 0.050f, 1.227f, basin.z + 0.10f}));
    rod(solid, {{kX - 0.07f, 1.231f, basin.z - 0.09f}, {kX - 0.04f, 1.231f, basin.z - 0.035f}}, 0.0045f, M_STEEL, vec3(0.7f), 0, 7);

    // A switch by the door, black round the edges from ten years of hands.
    solid.add(box({0.070f, 0.115f, 0.008f}, 0.003f).paint(M_ENAMEL, vec3(0.30f, 0.25f, 0.17f)), place({-0.24f, 1.22f, kZ - 0.005f}));
    rod(solid, {{-0.24f, 1.22f, kZ - 0.008f}, {-0.24f, 1.21f, kZ - 0.024f}}, 0.0042f, M_ENAMEL, vec3(0.2f, 0.16f, 0.1f));
}

void OfficePlace::buildDesk() {
    Rng rng(200);
    const vec3 wood(0.62f, 0.60f, 0.56f);
    const float top = kDesk, front = -0.72f, back = -1.58f;
    block(solid, {-0.90f, top - 0.045f, back}, {0.90f, top, front}, M_VARNISH, wood, 0, 0.012f);
    for (float s : {-1.0f, 1.0f}) {
        const float x = s * 0.64f;
        block(solid, {x - 0.21f, 0.05f, back + 0.05f}, {x + 0.21f, top - 0.045f, front - 0.05f}, M_VARNISH, wood * 0.8f);
        block(solid, {x - 0.23f, 0, back + 0.03f}, {x + 0.23f, 0.06f, front - 0.03f}, M_VARNISH, wood * 0.6f);
        for (int k = 0; k < 3; ++k) {
            const float y = 0.10f + k * 0.205f, out = s > 0 && k == 2 ? 0.30f : 0.0f;
            if (out > 0) {
                block(solid, {x - 0.18f, y, back + 0.02f}, {x + 0.18f, y + 0.18f, back + 0.06f}, M_VOID);
                block(solid, {x - 0.175f, y + 0.02f, back + 0.06f - out}, {x + 0.175f, y + 0.03f, back + 0.06f}, M_VARNISH, wood * 0.7f);
                for (float e : {-1.0f, 1.0f}) block(solid, {x + e * 0.170f - 0.006f, y + 0.02f, back + 0.06f - out}, {x + e * 0.170f + 0.006f, y + 0.15f, back + 0.06f}, M_VARNISH, wood * 0.7f);
            }
            block(solid, {x - 0.185f, y, back + 0.035f - out}, {x + 0.185f, y + 0.185f, back + 0.055f - out}, M_VARNISH, wood, 0, 0.006f);
            solid.add(ball(0.014f, 12).paint(M_LEAD, kBrass), place({x, y + 0.095f, back + 0.022f - out}));
        }
    }
    block(solid, {-0.44f, 0.12f, front - 0.10f}, {0.44f, top - 0.045f, front - 0.08f}, M_VARNISH, wood * 0.75f);
    blocks.push_back({-0.92f, back - 0.02f, 0.92f, front + 0.02f});
    blocks.push_back({0.44f, back - 0.28f, 0.84f, back});

    // In the drawer, face down.
    const vec3 cite(0.64f, 0.555f, back - 0.10f);
    solid.add(box({0.27f, 0.014f, 0.205f}, 0.004f).paint(M_VARNISH, vec3(0.5f)), place(cite, 0.08f));
    solid.add(box({0.235f, 0.004f, 0.17f}).paint(M_PAPER, vec3(0.42f, 0.32f, 0.20f)), place(cite + vec3(0, 0.0075f, 0), 0.08f));
    rod(solid, {cite + vec3(-0.11f, 0.010f, -0.03f), cite + vec3(0, 0.014f, -0.055f), cite + vec3(0.11f, 0.010f, -0.045f)}, 0.0012f, M_LEAD, kBrass, 0, 4);
    things.push_back({"citation", cite, 0.24f, 1.5f, cite + vec3(0.02f, 0.62f, -0.16f), true, true});

    // The lamp.
    const vec3 foot(-0.62f, top, -1.36f), head(-0.36f, top + 0.40f, -1.12f);
    solid.add(lathe({{0.0f, 0.030f}, {0.030f, 0.028f}, {0.070f, 0.016f}, {0.078f, 0.0f}, {0.0f, 0.0f}}, 26).paint(M_ENAMEL, vec3(0.020f, 0.046f, 0.032f)), place(foot));
    rod(solid, {foot, foot + vec3(0.005f, 0.22f, 0.005f), foot + vec3(0.05f, 0.40f, 0.05f), foot + vec3(0.15f, 0.475f, 0.14f), head + vec3(-0.01f, 0.055f, -0.01f)}, 0.0075f, M_LEAD, kBrass);
    const mat4 shade = place(head, 0.82f, vec3(1), 0.10f);
    solid.add(lathe({{0.121f, -0.050f}, {0.118f, -0.047f}, {0.088f, 0.010f}, {0.040f, 0.050f}, {0.026f, 0.072f}, {0.0f, 0.075f}}, 32).paint(M_ENAMEL, vec3(0.020f, 0.046f, 0.032f)), shade);
    solid.add(lathe({{0.116f, -0.0495f}, {0.085f, 0.007f}, {0.038f, 0.045f}, {0.0f, 0.060f}}, 32).paint(M_GLOW, vec3(1.0f, 0.72f, 0.40f), 0.22f), shade);
    solid.add(ball(0.026f).paint(M_GLOW, vec3(1.0f, 0.86f, 0.62f), 0.5f), shade * place({0, -0.004f, 0}));
    bulb = vec3(shade * vec4(0, -0.02f, 0, 1));
    bulbAim = glm::normalize(vec3(shade * vec4(0, -1, 0, 0)));
    lampLight = vec3(1.0f, 0.62f, 0.31f) * 0.60f;

    solid.add(box({0.62f, 0.004f, 0.42f}).paint(M_CANVAS, vec3(0.35f, 0.50f, 0.38f)), place({-0.08f, top + 0.002f, -1.14f}));

    const mat4 set = place({0.46f, top, -1.16f}, 2.75f);
    Mesh base, receiver;
    telephone(base, receiver);
    solid.add(base, set);
    cradle = set;
    phone = vec3(set * vec4(0, 0.10f, 0, 1));
    std::vector<vec3> cord;
    for (int k = 0; k <= 90; ++k) {
        const float u = k / 90.0f, a = u * 2 * PI * 13;
        const vec3 p = glm::mix(vec3(-0.095f, 0.122f, -0.03f), vec3(-0.085f, 0.012f, 0.02f), u) + vec3(-0.055f * std::sin(u * PI), -0.035f * std::sin(u * PI) - 0.02f * std::sin(u * PI), 0);
        cord.push_back(p + 0.0055f * vec3(std::cos(a), std::sin(a), std::sin(a) * 0.4f));
    }
    rod(receiver, cord, 0.0017f, M_ENAMEL, kBlack, 0, 5);
    props.push_back(receiver);
    rod(solid, {vec3(set * vec4(0, 0.01f, -0.11f, 1)), {0.62f, top + 0.004f, -0.90f}, {0.80f, top + 0.004f, -0.74f}, {0.83f, top - 0.05f, -0.71f}, {0.84f, 0.02f, -0.70f}, {1.9f, 0.012f, -0.9f}, {2.57f, 0.02f, -1.1f}}, 0.0032f, M_ENAMEL, kBlack, 0, 6);
    things.push_back({"phone", phone, 0.30f, 1.9f, {}, false, true});

    const vec3 whiskey(-0.30f, top, -1.44f), glass(-0.175f, top, -1.40f);
    solid.add(rye(), place(whiskey, 0.6f));
    solid.add(lathe({{0.034f, 0.086f}, {0.036f, 0.086f}, {0.032f, 0.004f}, {0.0f, 0.0f}}, 22).paint(M_ENAMEL, vec3(0.085f, 0.090f, 0.080f)), place(glass));
    solid.add(lathe({{0.033f, 0.030f}, {0.0f, 0.030f}}, 22).paint(M_ENAMEL, vec3(0.16f, 0.06f, 0.012f)), place(glass));
    things.push_back({"bottle", whiskey + vec3(0.03f, 0.15f, 0), 0.20f, 1.9f, {}, false, true});

    // Lorraine's letter, and what it came in.
    const mat4 page = place({-0.30f, top + 0.0055f, -1.03f}, 0.16f);
    solid.add(sheetOfPaper(0.150f, 0.215f, vec3(1.0f, 0.98f, 0.94f)), page);
    for (int k = 0; k < 9; ++k) {
        std::vector<vec3> line;
        const float z = -0.085f + k * 0.018f, len = k == 8 ? 0.05f : rng.range(0.105f, 0.125f);
        for (int q = 0; q <= 16; ++q) line.push_back(vec3(page * vec4(-0.062f + len * q / 16, 0.0008f, z + 0.0026f * std::sin(q * 2.7f + k), 1)));
        rod(solid, line, 0.0005f, M_PAPER, vec3(0.03f, 0.04f, 0.14f), 0, 3);
    }
    solid.add(sheetOfPaper(0.165f, 0.095f, vec3(0.88f, 0.92f, 0.96f)), place({-0.47f, top + 0.005f, -0.93f}, -0.35f));
    things.push_back({"letter", {-0.30f, top, -1.03f}, 0.17f, 1.9f, {-0.27f, top + 0.52f, -0.80f}, true, true});

    // His wallet, open at a school photograph.
    const mat4 fold = place({-0.02f, top + 0.004f, -0.88f}, -0.22f);
    for (float s : {-1.0f, 1.0f}) solid.add(box({0.098f, 0.007f, 0.092f}, 0.003f).paint(M_LEATHER, vec3(0.55f)), fold * place({s * 0.050f, 0.005f, 0}, 0, vec3(1), 0, s * 0.10f));
    solid.add(sheetOfPaper(0.052f, 0.070f, vec3(0.75f, 0.68f, 0.56f)), fold * place({0.050f, 0.0145f, 0}, 0, vec3(1), 0, 0.10f));
    solid.add(picture("assets/people/girl.jpg", 0.042f, 0.057f, 56), fold * place({0.050f, 0.0155f, 0}, 0, vec3(1), 0, 0.10f) * place({}, 0, vec3(1), -PI / 2));
    const vec3 photo = vec3(fold * vec4(0.05f, 0.015f, 0, 1));
    things.push_back({"photo", photo, 0.14f, 1.9f, photo + vec3(0.02f, 0.42f, 0.18f), true, true});

    // The rest of an evening.
    const vec3 tray(0.18f, top, -1.42f);
    solid.add(ashtray(3, 13, vec3(0.05f, 0.045f, 0.04f)), place(tray, 0.6f));
    const vec3 lit = tray + vec3(0.050f, 0.033f, 0.018f), tip = tray + vec3(0.008f, 0.024f, 0.006f);
    rod(solid, {lit, tip}, 0.0037f, M_PAPER, vec3(0.95f, 0.93f, 0.90f), 0, 8);
    rod(solid, {tip, tip + (tip - lit) * 0.07f}, 0.0036f, M_GLOW, vec3(1.0f, 0.22f, 0.05f), 0.30f, 8);
    solid.add(smokes(5), place({0.33f, top, -1.44f}, 0.7f));
    solid.add(papers(34, 11), place({0.70f, top, -1.40f}, 0.12f));
    solid.add(papers(9, 12, vec3(0.62f, 0.52f, 0.36f)), place({0.70f, top + 0.036f, -1.39f}, -0.25f));
    solid.add(papers(16, 13), place({-0.76f, top, -0.92f}, 0.35f));
    solid.add(newspaper(14), place({0.60f, top, -0.86f}, -0.30f));
    lay("courier", {0.60f, top + 0.0178f, -0.86f}, -0.30f, 0.300f, 0.003f);
    things.push_back({"courier", {0.60f, top + 0.02f, -0.86f}, 0.15f, 1.7f, {0.63f, top + 0.27f, -0.76f}, true, true});
    solid.add(crumpled(15), place({0.27f, top, -0.80f}));
    solid.add(crumbs(0.7f, 0.4f, 60, 16), place({0.12f, top + 0.0005f, -1.25f}));
    // Coffee, from some morning.
    const vec3 cup(-0.55f, top, -1.18f);
    solid.add(lathe({{0.0f, 0.004f}, {0.030f, 0.0f}, {0.038f, 0.010f}, {0.041f, 0.085f}, {0.0385f, 0.088f}, {0.0365f, 0.084f}, {0.035f, 0.012f}, {0.0f, 0.010f}}, 28).paint(M_ENAMEL, vec3(0.42f, 0.40f, 0.33f)), place(cup));
    solid.add(lathe({{0.0362f, 0.036f}, {0.0f, 0.036f}}, 24).paint(M_ENAMEL, vec3(0.012f, 0.007f, 0.004f)), place(cup));
    rod(solid, {cup + vec3(-0.038f, 0.070f, 0.010f), cup + vec3(-0.064f, 0.062f, 0.014f), cup + vec3(-0.064f, 0.032f, 0.014f), cup + vec3(-0.038f, 0.022f, 0.010f)}, 0.0052f, M_ENAMEL, vec3(0.42f, 0.40f, 0.33f), 0, 10);
    for (vec3 p : {vec3(-0.43f, -1.27f, 0.7f), vec3(-0.10f, -0.78f, 0.5f), vec3(0.36f, -1.30f, 0.8f), vec3(0.02f, -1.50f, 0.6f), vec3(0.385f, -1.265f, 0.45f)}) stains.push_back({Stain::Cup, place({p.x, top + 0.0006f, p.y}, 9 * p.x, vec3(1), -PI / 2), vec2(0.105f), vec3(1 - 0.75f * p.z, 1 - 0.85f * p.z, 1 - 0.95f * p.z), p.x * 40});
    stains.push_back({Stain::Hands, place({-0.05f, top + 0.0006f, -0.86f}, 0, vec3(1), -PI / 2), vec2(0.9f, 0.26f), vec3(0.55f, 0.50f, 0.45f), 3});  // where his arms go
    // Tonight's notebook and a pencil.
    const mat4 book = place({0.10f, top + 0.004f, -1.14f}, 0.30f);
    solid.add(box({0.128f, 0.012f, 0.194f}, 0.002f).paint(M_LEATHER, vec3(0.16f)), book * place({0, 0.006f, 0}));
    rod(solid, {vec3(book * vec4(-0.05f, 0.0160f, 0.05f, 1)), vec3(book * vec4(0.045f, 0.0160f, -0.075f, 1))}, 0.0036f, M_ENAMEL, vec3(0.55f, 0.30f, 0.03f), 0, 6);
}

vec2 OfficePlace::walk(vec2, vec2 to, float r) const {
    vec2 p = to;
    for (int pass = 0; pass < 4; ++pass) {
        p = around(p, r);
        p = glm::clamp(p, vec2(-kX + r + 0.03f, -kZ + r + 0.03f), vec2(kX - r - 0.03f, kZ - r - 0.03f));
    }
    return p;
}

Hit OfficePlace::cast(vec3 o, vec3 d) const {
    // Only the desk lamp asks: what it lights is the desk.
    const float t = d.y < -1e-3f ? (kDesk - o.y) / d.y : 4.0f;
    return {t, o + d * t, {0, 1, 0}, {0.16f, 0.10f, 0.06f}};
}
