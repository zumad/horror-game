#include "gatehouse_world.h"

#include <algorithm>
#include <cmath>

#include <glm/gtc/matrix_transform.hpp>

#include "clutter.h"
#include "barriers.h"
#include "furniture.h"
#include "household.h"
#include "util.h"

using glm::mat4;
using glm::vec2;
using glm::vec3;
using glm::vec4;

namespace {
constexpr float PI = 3.14159265f, kHigh = GatehousePlace::kHigh, kXin = GatehousePlace::kX, kZin = GatehousePlace::kZ;
const vec3 kOne(1), kBlack(0.012f), kBrass(0.95f, 0.70f, 0.32f), kChrome(0.33f, 0.34f, 0.36f);
const vec3 kCream(0.66f, 0.61f, 0.45f), kGreen(0.125f, 0.165f, 0.125f), kDoorPaint(0.050f, 0.070f, 0.052f), kWood(0.58f, 0.56f, 0.52f);
const vec3 kLeak(1.05f, 0, -1.35f);  // where the roof has let go

vec3 at(const mat4& m, vec3 p) { return vec3(m * vec4(p, 1)); }

// How far a point is up the hill that closes the yard on two sides.
float hill(vec2 p) { return std::max(-6.4f - p.x, p.y - 11.6f - 0.5f * std::max(0.0f, p.x - 8.0f)) + 0.9f * noise3(vec3(p.x * 0.22f, 4, p.y * 0.22f)); }

// A door on its hinge: the origin is the foot of the hinge, the leaf runs along +x.
Mesh boardDoor(float w, float h) {
    Mesh m;
    block(m, {0.004f, 0.01f, -0.022f}, {w - 0.004f, h - 0.006f, 0.022f}, M_PAINT, kDoorPaint * 1.5f, 0.2f);
    for (float s : {-1.0f, 1.0f}) {
        for (vec4 p : {vec4(0.10f, 0.14f, w - 0.10f, 0.86f), vec4(0.10f, 1.02f, w - 0.10f, h - 0.14f)}) {  // two panels
            for (vec4 e : {vec4(p.x, p.y, p.z, p.y + 0.03f), vec4(p.x, p.w - 0.03f, p.z, p.w), vec4(p.x, p.y, p.x + 0.03f, p.w), vec4(p.z - 0.03f, p.y, p.z, p.w)})
                block(m, {e.x, e.y, s * 0.026f - 0.005f}, {e.z, e.w, s * 0.026f + 0.005f}, M_PAINT, kDoorPaint * 1.3f, 0.2f);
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
    block(m, {0.004f, 0.01f, -0.020f}, {w - 0.004f, h - 0.006f, 0.020f}, M_PAINT, gray * 1.7f, 0.05f);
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
    glows = {{{-1.1f, 0.35f, 3.4f}, vec3(0.10f), true, -1}};

    buildCar();
    buildGround();
    buildHouse();
    buildRoom();
    buildDesk();
    buildClutter();
    buildYard();

    // Nothing burns in here: what there is comes in from the lamp outside, and off the fog in the windows.
    light.name = "gatehouse";
    light.lo = {-kX - 0.0137f, -0.0137f, -kZ - 0.0737f};
    light.hi = {kX + 0.0137f, kHigh + 0.0137f, kZ + 0.0737f};
    light.sky = vec3(0.090f, 0.108f, 0.135f);
    grime = 1;
    light.lay(*this, [](Vertex& v) {
        const int m = static_cast<int>(v.material);
        const float a = noise3(v.p * 0.9f + 23.0f), b = noise3(v.p * 3.1f + 7.0f), c = noise3(v.p * 9.0f + 1.0f);
        const float leak = glm::length(vec2(v.p.x - kLeak.x, (v.p.z - kLeak.z) * 1.2f)) + 0.18f * b + 0.14f * a;
        if (m == M_PLASTER) {  // a house that stands on a wall with a lake behind it is never dry
            const float run = noise3(vec3(v.p.x * 7, 0.35f * v.p.y, v.p.z * 7)), corner = std::min(kXin - std::abs(v.p.x), kZin - std::abs(v.p.z));
            float dark = 0.16f + 0.28f * a + 0.17f * b + 0.05f * c + 0.25f * ss(1.6f, 2.6f, v.p.y) + 0.45f * ss(1.75f, 0.75f, glm::length(v.p - vec3(2.1f, 2.3f, 1.8f)));  // and the stove smokes
            if (v.n.y < -0.5f) dark += 0.55f * ss(0.72f, 0.66f, leak) * ss(0.44f, 0.64f, leak) + 0.32f * ss(0.40f, 0.36f, leak) * ss(0.20f, 0.34f, leak) + 0.20f * ss(0.7f, 0.4f, leak);
            else if (v.p.z < 0) dark += 0.55f * ss(0.55f, 0.15f, std::abs(v.p.x - kLeak.x) + 0.3f * run) * ss(1.7f, 0.4f, kHigh - v.p.y + 0.5f * run) + 0.45f * ss(0.25f, 0.0f, std::abs(std::abs(v.p.x - 0.70f) - 0.62f) + 0.12f * run) * ss(0.2f, 0.95f, v.p.y) * ss(1.3f, 0.7f, v.p.y);
            v.tint *= vec4(glm::mix(vec3(1), vec3(0.36f, 0.25f, 0.13f), glm::clamp(dark, 0.0f, 0.9f)), 1);
            // Mold, up out of the corners.
            const float mold = ss(0.10f, 0.55f, 0.55f * ss(0.55f, 0.0f, v.p.y + 0.35f * b) + 0.50f * ss(0.45f, 0.0f, corner + 0.25f * b) * ss(1.7f, 0.3f, v.p.y + 0.4f * a) + 0.35f * c + 0.15f * noise3(v.p * 27.0f));
            v.tint *= vec4(glm::mix(vec3(1), vec3(0.12f, 0.13f, 0.09f), 0.80f * mold), 1);
        } else if (m == M_CONCRETE && v.p.y < 0.004f && v.n.y > 0.5f) {  // mud, in from the door and round the desk
            const vec2 p(v.p.x, v.p.z);
            float d = 9;
            const vec2 way[] = {{-1.1f, 2.3f}, {-0.9f, 0.9f}, {0.45f, -0.6f}, {-0.9f, 0.6f}, {-1.45f, -2.2f}};
            for (int k = 0; k < 4; ++k) {
                const vec2 e = way[k + 1] - way[k];
                d = std::min(d, glm::distance(p, way[k] + e * glm::clamp(glm::dot(p - way[k], e) / glm::dot(e, e), 0.0f, 1.0f)));
            }
            const float mud = ss(0.48f, 0.08f, d + 0.22f * b + 0.10f * c), wet = std::max(ss(0.60f, 0.35f, leak), 0.8f * ss(1.0f, 0.2f, glm::length(p - vec2(-1.1f, 2.1f)) + 0.4f * b));
            v.tint = vec4(vec3(v.tint) * glm::mix(vec3(1.05f + 0.25f * c), vec3(0.52f, 0.42f, 0.31f), 0.8f * mud), wet);
        } else if (m == M_VARNISH) {
            v.tint *= vec4(vec3(1 + 0.22f * b + 0.12f * c), 1);
        } else if (m == M_IRON || m == M_LEAD) {
            const float rust = ss(0.05f, 0.55f, b + 0.5f * c);
            v.tint *= vec4(glm::mix(vec3(1), vec3(1.25f, 0.72f, 0.42f), 0.55f * rust), 1);
        }
    });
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
        // How near he can come to it, across the wire.
        const float off = glm::length(glm::max(glm::max(vec2(-9.0f, 2.0f) - p, p - vec2(10.0f, 13.0f)), vec2(0)));
        const float broad = tall * rng.range(0.16f, 0.23f);
        solid.add(conifer(tall, broad, rng, off < 1.8f ? 2 : off < 10 ? 1 : 0), place({p.x, kYard + 0.6f * h - 0.3f, p.y}, rng.range(0, 6), vec3(1), rng.range(-0.04f, 0.04f), rng.range(-0.04f, 0.04f)));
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
            if (lo < line) block(solid, p, {q.x, std::min(hi, line), q.z}, M_PLASTER, kGreen, -0.7f);
            if (hi > line) block(solid, {p.x, std::max(lo, line), p.z}, q, M_PLASTER, kCream, -1.0f);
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
    block(solid, {-kX - kWall, -0.4f, -kZ - kWall}, {kX + kWall, 0, kZ + kWall}, M_CONCRETE, vec3(0.62f, 0.58f, 0.52f), 0.05f);
    block(solid, {-kX, kHigh, -kZ}, {kX, kHigh + 0.06f, kZ}, M_PLASTER, kCream * 0.9f, -1.0f);
    for (float z : {-1.1f, 0.35f}) block(solid, {-kX, kHigh - 0.15f, z - 0.07f}, {kX, kHigh, z + 0.07f}, M_VARNISH, kWood * 0.5f);
    // Doorsteps, frames, sills.
    auto frame = [&](const Hole& h, float side) {
        const float z = side * (kZ + 0.15f);
        for (float x : {h.a, h.b - 0.05f}) block(solid, {x, h.lo, z - 0.11f}, {x + 0.05f, h.hi, z + 0.11f}, M_PAINT, kDoorPaint * 1.5f, 0.1f);
        block(solid, {h.a, h.hi - 0.05f, z - 0.11f}, {h.b, h.hi, z + 0.11f}, M_PAINT, kDoorPaint * 1.5f, 0.1f);
        if (h.lo > 0) block(solid, {h.a - 0.06f, h.lo - 0.05f, z - 0.20f}, {h.b + 0.06f, h.lo, z + 0.22f}, M_CONCRETE, vec3(1.1f), 0.5f);
    };
    frame(front, 1);
    frame(pane, 1);
    frame(stair, -1);
    frame(view, -1);
    for (float side : {1.0f, -1.0f}) {  // sashes. The one over the valley is up a hand's width, for the wire
        const Hole& h = side > 0 ? pane : view;
        const float z = side * (kZ + 0.16f), lift = side > 0 ? 0.0f : 0.09f, mid = (h.lo + h.hi) / 2;
        for (float y : {h.lo + lift, mid - 0.02f, h.hi - 0.09f}) block(solid, {h.a + 0.05f, y, z - 0.02f}, {h.b - 0.05f, y + 0.04f, z + 0.02f}, M_PAINT, kDoorPaint * 1.8f, 0.1f);
        for (float x : {h.a + 0.05f, (h.a + h.b) / 2 - 0.012f, h.b - 0.085f}) block(solid, {x, h.lo + lift, z - 0.018f}, {x + 0.03f, h.hi - 0.05f, z + 0.018f}, M_PAINT, kDoorPaint * 1.8f, 0.1f);
    }
    props.resize(Footprints + 1);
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
    block(solid, {kStair0 + 0.10f, kDoorTop + 0.10f, -kZ}, {kStair1 - 0.10f, kDoorTop + 0.24f, -kZ + 0.014f}, M_ENAMEL, vec3(0.52f, 0.48f, 0.38f), -0.5f);
    write("FOOT STAIR", {kStair0 + 0.165f, kDoorTop + 0.143f, -kZ + 0.017f}, 0.062f, vec3(0.02f), 0);

    // The key board. Six hooks, five keys, and a card that was right once.
    const float wx = -kX, by = 1.50f;
    block(solid, {wx, by - 0.12f, -1.74f}, {wx + 0.022f, by + 0.13f, -0.92f}, M_VARNISH, kWood * 0.8f, -0.7f, 0.006f);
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
    block(solid, map - vec3(0.002f, 0.40f, 0.54f), map + vec3(0.002f, 0.40f, 0.54f), M_PAPER, vec3(0.62f, 0.56f, 0.41f));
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
    solid.add(picture("assets/people/lastday.jpg", 0.42f, 0.257f), place(pic + vec3(-0.0050f, 0.025f, 0), -PI / 2));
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
    const vec3 pot = st + vec3(-0.06f, 0.803f, -0.05f), blue(0.028f, 0.036f, 0.050f);
    solid.add(lathe({{0.0f, 0.205f}, {0.012f, 0.200f}, {0.012f, 0.185f}, {0.050f, 0.172f}, {0.054f, 0.160f}, {0.082f, 0.030f}, {0.080f, 0.0f}, {0.0f, 0.0f}}, 24).paint(M_ENAMEL, blue), place(pot));
    rod(solid, {pot + vec3(-0.055f, 0.055f, -0.045f), pot + vec3(-0.095f, 0.105f, -0.080f), pot + vec3(-0.115f, 0.155f, -0.095f)}, 0.011f, M_ENAMEL, blue);
    rod(solid, {pot + vec3(0.045f, 0.145f, 0.035f), pot + vec3(0.10f, 0.150f, 0.08f), pot + vec3(0.10f, 0.05f, 0.08f), pot + vec3(0.06f, 0.035f, 0.05f)}, 0.006f, M_ENAMEL, kBlack);
    things.push_back({"coffee", pot + vec3(0, 0.10f, 0), 0.20f, 1.8f, {}, false, true});
    pillars.push_back({st.x + 0.05f, st.z + 0.05f, 0.28f});

    // His oilskins, and rolled drawings nobody will unroll again.
    solid.add(::hooks(3, 0.22f), place({0.22f, 1.72f, kZ}, PI));
    solid.add(oilskin(3), place({0.22f, 1.72f, kZ - 0.135f}, PI + 0.06f));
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
    solid.add(box({0.330f, 0.014f, 0.220f}, 0.004f).paint(M_PAPER, vec3(0.50f, 0.47f, 0.38f)), news * place({0, 0.007f, 0}));
    lay("record", at(news, {0, 0.0142f, 0}), -0.16f, 0.324f, 0.003f);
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
    solid.add(lathe({{0.036f, 0.085f}, {0.039f, 0.085f}, {0.040f, 0.0f}, {0.0f, 0.0f}, {0.0f, 0.02f}, {0.035f, 0.022f}, {0.036f, 0.085f}}, 22).paint(M_ENAMEL, vec3(0.46f, 0.43f, 0.36f)), place({0.93f, top, -1.86f}));
    solid.add(lathe({{0.034f, 0.095f}, {0.036f, 0.095f}, {0.036f, 0.0f}, {0.0f, 0.0f}}, 18).paint(M_IRON, vec3(1.2f)), place({0.52f, top, -2.06f}));
    for (int k = 0; k < 6; ++k) rod(solid, {{0.52f + rng.range(-0.02f, 0.02f), top + 0.01f, -2.06f + rng.range(-0.02f, 0.02f)}, {0.52f + rng.range(-0.05f, 0.05f), top + rng.range(0.14f, 0.18f), -2.06f + rng.range(-0.04f, 0.05f)}}, 0.0035f, M_ENAMEL, k % 2 ? vec3(0.55f, 0.36f, 0.03f) : vec3(0.35f, 0.03f, 0.02f), 0, 6);
    solid.add(chair(false), place({0.52f, 0, -0.98f}, 0.5f));
    pillars.push_back({0.52f, -0.98f, 0.24f});
}

void GatehousePlace::buildClutter() {
    Rng rng(909);
    const vec3 under(0.32f, 0.29f, 0.235f), rust(0.42f, 0.27f, 0.13f), damp(0.50f, 0.44f, 0.33f);
    stain(Stain::Peeling, {-kX + 0.001f, 2.08f, -1.55f}, PI / 2, {0.85f, 0.75f}, under);
    stain(Stain::Peeling, {-kX + 0.001f, 0.60f, -0.42f}, PI / 2, {0.50f, 0.70f}, under * 0.85f);
    stain(Stain::Peeling, {-kX + 0.001f, 0.34f, 1.35f}, PI / 2, {0.75f, 0.50f}, under * 0.85f);
    stain(Stain::Peeling, {-0.42f, 2.16f, -kZ + 0.001f}, 0, {0.95f, 0.70f}, under);
    stain(Stain::Peeling, {-0.62f, 0.62f, -kZ + 0.001f}, 0, {0.45f, 0.75f}, under * 0.85f);
    stain(Stain::Peeling, {kX - 0.001f, 0.52f, 0.42f}, -PI / 2, {0.65f, 0.85f}, under * 0.85f);
    stain(Stain::Peeling, {kX - 0.001f, 2.18f, 0.05f}, -PI / 2, {0.85f, 0.60f}, under);
    stain(Stain::Peeling, {kX - 0.001f, 0.70f, -1.20f}, -PI / 2, {0.42f, 0.55f}, under * 0.85f);
    stain(Stain::Peeling, {1.05f, 0.45f, kZ - 0.001f}, PI, {0.75f, 0.80f}, under * 0.85f);
    ceilingStain(Stain::Peeling, {kLeak.x, kHigh - 0.001f, kLeak.z + 0.5f}, 0.7f, {1.10f, 0.90f}, under * 0.85f);
    ceilingStain(Stain::Leak, {kLeak.x, kHigh - 0.0015f, kLeak.z + 0.35f}, 0.3f, {1.8f, 1.4f}, rust);
    ceilingStain(Stain::Leak, {-1.1f, kHigh - 0.0015f, 0.9f}, 1.8f, {1.2f, 1.0f}, damp);
    stain(Stain::Runs, {kLeak.x, kHigh - 0.80f, -kZ + 0.0015f}, 0, {1.5f, 1.6f}, rust);
    stain(Stain::Runs, {0.70f, 0.52f, -kZ + 0.0015f}, 0, {1.5f, 0.95f}, damp);
    stain(Stain::Runs, {kX - 0.0015f, 1.85f, 1.75f}, -PI / 2, {0.9f, 1.4f}, damp);
    stain(Stain::Runs, {-kX + 0.0015f, 1.75f, 0.2f}, PI / 2, {1.8f, 1.5f}, damp);
    // A pail and what has not gone into it.
    const vec3 pail(1.86f, 0, -1.20f);
    solid.add(lathe({{0.105f, 0.0f}, {0.140f, 0.25f}, {0.146f, 0.255f}, {0.137f, 0.25f}, {0.102f, 0.008f}, {0.0f, 0.008f}}, 30).paint(M_STEEL, vec3(0.50f, 0.48f, 0.44f)), place(pail));
    solid.add(lathe({{0.130f, 0.19f}, {0.0f, 0.19f}}, 30).paint(M_ENAMEL, vec3(0.030f, 0.026f, 0.018f)), place(pail));
    pillars.push_back({pail.x, pail.z, 0.14f});

    // Coal, by the stove, and the shovel for it.
    const vec3 scuttle(1.52f, 0, 1.92f);
    solid.add(lathe({{0.10f, 0.0f}, {0.145f, 0.22f}, {0.17f, 0.29f}, {0.165f, 0.29f}, {0.140f, 0.22f}, {0.095f, 0.008f}, {0.0f, 0.008f}}, 26).paint(M_IRON, vec3(0.7f)), place(scuttle, 0, {1.15f, 1, 0.95f}));
    for (int k = 0; k < 34; ++k) {
        const float a = rng.range(0, 6.28f), r = std::sqrt(rng.f()) * (k < 24 ? 0.115f : 0.42f), size = rng.range(0.018f, 0.048f);
        solid.add(stoneBlock(vec3(size, size * 0.7f, size * 0.9f), 0.3f, size * 0.12f, 900 + static_cast<uint32_t>(k), 3).paint(M_LEAD, vec3(0.035f)), place(scuttle + vec3(r * std::cos(a), k < 24 ? 0.21f + 0.03f * rng.f() : size * 0.25f, r * std::sin(a) * (k < 24 ? 1.0f : 0.45f) - (k < 24 ? 0.0f : 0.15f)), rng.range(0, 6)));
    }
    rod(solid, {scuttle + vec3(-0.16f, 0.02f, 0.10f), scuttle + vec3(-0.12f, 0.62f, 0.22f)}, 0.009f, M_IRON, vec3(0.8f));
    solid.add(sheet(8, 6, [](float u, float v) { return vec3((u - 0.5f) * 0.11f, 0.14f * v, 0.02f * std::pow(2 * u - 1, 2.0f)); }).smooth().paint(M_IRON, vec3(0.8f)), place(scuttle + vec3(-0.17f, 0.0f, 0.08f), 0.3f, kOne, 0.15f));
    pillars.push_back({scuttle.x, scuttle.z, 0.18f});
    // Ash that missed the pan.
    solid.add(sheet(12, 12, [](float u, float v) {
        const float a = 2 * PI * v, r = 0.30f * u * (0.8f + 0.3f * noise3(vec3(2 * std::cos(a), 2 * std::sin(a), 5)));
        return vec3(r * std::cos(a), 0.0012f + 0.008f * (1 - u) * (0.6f + 0.5f * noise3(vec3(u * 5, std::cos(a) * 3, std::sin(a) * 3))), r * std::sin(a));
    }).smooth().paint(M_CONCRETE, vec3(0.62f, 0.60f, 0.57f), -1.0f), place({1.74f, 0, 1.44f}));

    solid.add(boots(vec3(0.050f, 0.048f, 0.044f), 4), place({0.24f, 0, 1.98f}, PI - 0.3f));
    // A shelf: tins, a lantern's chimney, oil. And cartons of whatever the state sends.
    const float sy = 1.86f;
    block(solid, {-kX, sy - 0.022f, 0.92f}, {-kX + 0.24f, sy, 1.96f}, M_WOOD, vec3(0.75f), 0, 0.003f);
    for (float z : {1.08f, 1.80f}) rod(solid, {{-kX + 0.01f, sy - 0.20f, z}, {-kX + 0.01f, sy - 0.03f, z}, {-kX + 0.21f, sy - 0.025f, z}, {-kX + 0.01f, sy - 0.20f, z}}, 0.007f, M_IRON, vec3(0.8f));
    const vec3 labels[] = {{0.24f, 0.05f, 0.03f}, {0.34f, 0.27f, 0.12f}, {0.07f, 0.12f, 0.10f}, {0.30f, 0.26f, 0.20f}};
    for (int k = 0; k < 7; ++k) solid.add(can(rng.range(0.034f, 0.052f), rng.range(0.08f, 0.15f), labels[k % 4]), place({-kX + 0.12f + rng.range(-0.03f, 0.03f), sy, 1.00f + 0.125f * static_cast<float>(k)}, rng.range(0, 6)));
    solid.add(rag(vec3(0.42f, 0.35f, 0.26f), 45, 0.30f), place({-kX + 0.17f, sy + 0.002f, 1.86f}, 0.4f));
    solid.add(carton({0.42f, 0.30f, 0.34f}, 46), place({-2.22f, 0, 1.18f}, PI / 2 + 0.12f));
    solid.add(newspaper(47), place({-2.22f, 0.312f, 1.17f}, 1.1f));
    blocks.push_back({-kX, 0.90f, -1.88f, kZ});
    // What the job hangs on its walls: a warning, a section, two charts, a notice he signed himself.
    pin("careful", {-0.36f, 1.80f, kZ}, PI, 0.36f, 0.010f, 0.02f);
    pin("dam-section", {1.93f, 1.62f, -kZ}, 0, 0.86f, 0.012f, -0.01f);
    pin("drawdown", {-2.20f, 1.56f, -kZ}, 0, 0.32f, 0.008f, 0.015f);
    pin("valley-chart", {-2.02f, 1.58f, kZ}, PI, 0.62f, 0.012f, -0.012f);
    pin("level-chart", {-kX, 1.60f, -0.21f}, PI / 2, 0.66f, 0.014f, 0.01f);
    things.push_back({"chart", {-kX, 1.60f, -0.21f}, 0.30f, 1.7f, {-kX + 0.52f, 1.60f, -0.21f}, true, true});
    things.push_back({"depths", {-2.02f, 1.58f, kZ}, 0.36f, 1.8f, {-2.02f, 1.58f, kZ - 0.72f}, true, true});
    // The water, as told by two dials. It stands at nothing.
    for (int k = 0; k < 2; ++k) {
        const vec3 dial(-0.72f + 0.33f * k, 1.36f, -kZ + 0.045f);
        solid.add(gauge(k ? 0.085f : 0.115f, k ? 0.31f : 0.015f), place(dial));
        rod(solid, {dial + vec3(0, -0.09f, 0), {dial.x, 0.72f + 0.10f * k, dial.z}, {dial.x, 0.30f, dial.z}, {dial.x, 0, dial.z}}, 0.014f, M_LEAD, kBrass * 0.5f, 0, 10);
        solid.add(::handwheel(0.055f, 5, vec3(0.20f, 0.035f, 0.025f)), place({dial.x, 0.94f, dial.z + 0.045f}));
        for (float y : {0.40f, 1.12f}) block(solid, {dial.x - 0.035f, y, -kZ}, {dial.x + 0.035f, y + 0.025f, dial.z + 0.017f}, M_IRON, vec3(0.7f));
    }
    // He has been sleeping here.
    solid.add(cot(12, vec3(0.13f, 0.135f, 0.11f)), place({2.10f, 0, 0.06f}));
    blocks.push_back({1.74f, -0.92f, kX, 1.36f});
    block(solid, {2.16f, 0, 1.08f}, {2.46f, 0.36f, 1.36f}, M_WOOD, vec3(0.85f), 0, 0.006f);
    solid.add(crockery(1, 5), place({2.30f, 0.36f, 1.21f}, 0.7f));
    solid.add(books(0.10f, 0.19f, 71), place({2.19f, 0.36f, 1.30f}) * place({0, 0, 0}, 0, vec3(1), -PI / 2));
    // And working, up to Tuesday.
    solid.add(toolbox(9), place({-2.24f, 0, -0.10f}, PI / 2 + 0.12f));
    solid.add(coil(0.17f, 5, 0.011f, 6), place({-2.20f, 0, -0.62f}));
    solid.add(shovel(), place({-2.37f, 0.02f, 2.02f}, 2.5f, vec3(1), -0.13f));
    solid.add(sack(vec3(0.95f, 0.86f, 0.66f), 7), place({-2.12f, 0, 1.76f}, 1.3f));
    blocks.push_back({-kX, -0.42f, -2.08f, 0.20f});
    solid.add(extinguisher(), place({-0.42f, 1.05f, kZ - 0.002f}, PI));
    solid.add(flyPaper(48), place({-0.35f, kHigh - 0.15f, 0.35f}));
    // His desk, the way a man leaves it who means to come back after supper.
    const float top = kDesk;
    solid.add(ashtray(49, 9), place({1.07f, top, -1.62f}));
    solid.add(smokes(50), place({0.98f, top, -1.55f}, 0.9f));
    solid.add(papers(18, 51), place({0.24f, top, -1.66f}, 0.22f));
    solid.add(crumbs(0.5f, 0.3f, 50, 52), place({0.86f, top + 0.0005f, -1.66f}));
    for (vec2 p : {vec2(0.82f, -1.92f), vec2(1.02f, -1.80f), vec2(0.90f, -1.79f)}) solid.add(lathe({{0.0355f, 0.0f}, {0.0370f, 0.0007f}, {0.0388f, 0.0f}}, 36).paint(M_ENAMEL, vec3(0.035f, 0.018f, 0.009f), -1.0f), place({p.x, top, p.y}));
    solid.add(crumpled(53), place({1.72f, 0, -1.52f}));
    solid.add(crumpled(54), place({-0.16f, 0, -1.72f}));
    solid.add(papers(5, 55), place({0.15f, 0.001f, -1.18f}, 0.8f));
    solid.add(cigarette(true, 5), place({-0.55f, 0.001f, 0.62f}, 1.0f));
    solid.add(cigarette(true, 8), place({-0.68f, 0.001f, 1.12f}, 2.6f));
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
    // What a house that is worked in has on the outside of it.
    const float face = kZ + kWall;
    rod(solid, {{-3.25f, 2.655f, kZ + 0.775f}, {3.25f, 2.63f, kZ + 0.775f}}, 0.058f, M_IRON, vec3(0.62f, 0.60f, 0.55f), 0.6f, 12);  // the gutter, and where it goes
    rod(solid, {{-2.66f, 2.64f, kZ + 0.76f}, {-2.66f, 2.48f, kZ + 0.62f}, {-2.66f, 2.36f, face + 0.055f}, {-2.66f, 1.2f, face + 0.055f}, {-2.67f, 0.06f, face + 0.060f}, {-2.68f, -0.06f, face + 0.16f}}, 0.042f, M_IRON, vec3(0.62f, 0.60f, 0.55f), 0.6f, 12);
    for (float y : {0.45f, 1.95f}) block(solid, {-2.72f, y, face}, {-2.60f, y + 0.03f, face + 0.105f}, M_IRON, vec3(0.7f), 0.5f);
    block(solid, {2.02f, 1.24f, face}, {2.32f, 1.68f, face + 0.13f}, M_ENAMEL, vec3(0.16f, 0.17f, 0.16f), 0.5f, 0.010f);  // the meter
    solid.add(gauge(0.085f, 0.4f), place({2.17f, 1.52f, face + 0.128f}));
    rod(solid, {{2.10f, 1.67f, face + 0.05f}, {2.10f, 2.50f, face + 0.05f}, {2.12f, 2.62f, face + 0.08f}}, 0.013f, M_IRON, vec3(0.8f), 0.5f);
    rod(solid, {{2.24f, 1.25f, face + 0.05f}, {2.24f, -0.2f, face + 0.05f}}, 0.013f, M_IRON, vec3(0.8f), 0.5f);
    tin("tin-no-bathing", place({-2.10f, 1.52f, face}, 0, vec3(1), 0, 0.025f), 0.46f);
    {  // coal
        const vec3 lo(1.78f, kYard - 0.05f, face), hi(2.74f, 0.48f, face + 0.62f);
        for (int k = 0; k < 4; ++k) {
            const float y0 = lo.y + 0.165f * k, y1 = y0 + 0.155f, tone = rng.range(0.45f, 0.75f);
            block(solid, {lo.x, y0, hi.z - 0.025f}, {hi.x, y1, hi.z}, M_WOOD, vec3(tone), 0.55f, 0.004f);
            for (float x : {lo.x, hi.x - 0.025f}) block(solid, {x, y0, lo.z}, {x + 0.025f, y1, hi.z - 0.026f}, M_WOOD, vec3(tone * 0.9f), 0.55f, 0.004f);
        }
        for (int k = 0; k < 6; ++k) solid.add(box({0.170f, 0.024f, 0.74f}, 0.004f).paint(M_WOOD, vec3(rng.range(0.42f, 0.72f)), 0.7f), place({lo.x + 0.03f + 0.18f * k, 0.585f + rng.range(-0.004f, 0.004f), face + 0.335f}, 0, vec3(1), 0.26f));
        for (int k = 0; k < 40; ++k) {
            const float s = rng.range(0.02f, 0.055f);
            solid.add(stoneBlock(vec3(s, s * 0.7f, s * 0.9f), 0.3f, s * 0.12f, 1400 + k, 3).paint(M_LEAD, vec3(0.035f), 0.7f), place({rng.range(1.7f, 2.9f), kYard + 0.01f, hi.z + rng.range(0.02f, 0.45f) * rng.f()}, rng.range(0, 6)));
        }
        blocks.push_back({lo.x - 0.04f, face, hi.x + 0.04f, hi.z + 0.05f});
    }
    solid.add(shovel(), place({2.86f, kYard + 0.03f, face + 0.30f}, 0.25f, vec3(1), -0.22f));
    {  // the stand that works the gates, two hundred feet down. Its wheel is chained
        const vec3 foot(3.75f, kYard, 3.02f);
        solid.add(lathe({{0.0f, 0.93f}, {0.045f, 0.93f}, {0.070f, 0.90f}, {0.110f, 0.87f}, {0.110f, 0.74f}, {0.075f, 0.70f}, {0.085f, 0.45f}, {0.125f, 0.12f}, {0.21f, 0.06f}, {0.22f, 0.0f}}, 30).paint(M_PAINT, vec3(0.075f, 0.105f, 0.085f), 0.6f), place(foot));
        solid.add(::handwheel(0.30f, 6, vec3(0.19f, 0.040f, 0.028f)), place(foot + vec3(0, 1.0f, 0), 0.3f, vec3(1), -PI / 2));
        rod(solid, {foot + vec3(0, 0.95f, 0), foot + vec3(0, 1.42f, 0)}, 0.022f, M_STEEL, vec3(0.35f, 0.33f, 0.30f), 0.5f, 10);
        std::vector<vec3> chain;
        for (int k = 0; k <= 30; ++k) chain.push_back(foot + vec3(0.24f * std::cos(1.0f + 0.05f * k) * (1 - 0.017f * k), 1.0f - 0.024f * k + 0.010f * std::sin(k * 2.1f), 0.24f * std::sin(1.0f + 0.05f * k) * (1 - 0.013f * k)));
        rod(solid, chain, 0.009f, M_IRON, vec3(0.9f, 0.7f, 0.5f), 0.4f, 6);
        solid.add(box({0.20f, 0.075f, 0.006f}, 0.002f).paint(M_ENAMEL, vec3(0.50f, 0.48f, 0.41f), 0.4f), place(foot + vec3(0, 0.805f, 0.113f)));
        decals.push_back({"SLUICE No. 1", place(foot + vec3(-0.082f, 0.792f, 0.1175f)), 0.024f, vec3(0.02f)});
        pillars.push_back({foot.x, foot.z, 0.24f});
    }
    {  // a ring, for all the good it would be
        const vec3 mid(5.35f, 0.46f, face + 0.075f);
        std::vector<vec3> way;
        for (int k = 0; k <= 48; ++k) way.push_back(mid + vec3(0.27f * std::cos(k * PI / 24), 0.27f * std::sin(k * PI / 24), 0));
        Mesh ring = tube(way, {0.062f}, 14).paint(M_CANVAS, vec3(1.35f, 1.28f, 1.08f), 0.5f);
        for (Vertex& v : ring.v) {
            const vec2 q(v.p.x - mid.x, v.p.y - mid.y);
            const float quarter = std::abs(std::remainder(std::atan2(q.y, q.x) - PI / 4, PI / 2));
            v.tint = vec4(glm::mix(vec3(v.tint), vec3(0.42f, 0.10f, 0.06f), ss(0.24f, 0.22f, quarter)) * (0.8f + 0.35f * noise3(v.p * 9.0f)) * (1 - 0.35f * ss(0.1f, -0.25f, q.y)), v.tint.a);
        }
        solid.add(ring);
        rod(solid, {mid + vec3(0, 0.33f, -0.075f), mid + vec3(0, 0.34f, 0.02f), mid + vec3(0, 0.37f, 0.03f)}, 0.010f, M_IRON, vec3(0.8f), 0.4f);
        std::vector<vec3> line;
        for (int k = 0; k <= 64; ++k) line.push_back(mid + vec3((0.345f + 0.018f * std::cos(k * PI / 8)) * std::cos(k * PI / 32), (0.345f + 0.018f * std::cos(k * PI / 8)) * std::sin(k * PI / 32), 0.01f));
        rod(solid, line, 0.007f, M_CANVAS, vec3(0.9f, 0.75f, 0.5f), 0.4f, 5);
    }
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

    // The company's fence along the foot of the hill, and its gate, which he shut behind him.
    {
        Barriers bars(*this, 67);
        bars.wire({{-6.15f, 2.7f}, {-6.25f, 10.6f}, {-4.9f, 11.35f}, {9.3f, 11.35f}}, 1.75f, "KEEP OUT  M.D.W.S.");
        bars.wire({{-3.1f, 2.62f}, {-6.15f, 2.7f}}, 1.75f);
        bars.pipeGate({9.55f, 8.05f}, {9.55f, 2.75f});
        bars.pipeGate({9.55f, 8.75f}, {9.55f, 11.2f});
        pillars.push_back({9.55f, 8.4f, 0.30f});
    }

    // Where a walker cannot go.
    const float w = kWall;
    for (vec4 b : {vec4(-12, kZ, kDoor0 + 0.05f, kZ + w), vec4(kDoor1 - 0.05f, kZ, 64, kZ + w), vec4(-kX - w, -kZ - w, -kX, kZ + w), vec4(kX, -kZ - w, kX + w, kZ + w),
                   vec4(-kX - w, -9, kStair0 + 0.05f, -kZ), vec4(kStair1 - 0.05f, -9, kX + w, -kZ)}) blocks.push_back(b);
}

void GatehousePlace::buildCar() {
    const vec3 where(4.55f, kYard - 0.015f, 6.35f);
    car = place(where, std::atan2(-0.80f, -0.60f));
    Sedan parts = sedan();
    solid.add(parts.body, car);
    props.resize(Footprints + 1);
    props[Lenses] = parts.lenses;
    props[CarDoor] = parts.door;
    props[Footprints].add(footprints(41, vec3(0.045f, 0.036f, 0.028f)), place({-0.40f, 0.7612f, -0.20f}, -PI / 2, vec3(1.25f)));
    seat = at(car, {0.36f, 1.315f, 0.0f});
    headlights = at(car, {0, 0.86f, 2.62f});
    beside = at(car, {1.45f, 0, 0.10f});
    beside.y = 0;
    decals.push_back({"MASS 57", car * place({-0.095f, 0.565f, -2.605f}, PI) * place({-0.19f, 0.02f, 0.0f}), 0.030f, vec3(0.5f)});
    things.push_back({"sandal", at(car, {-0.30f, 0.47f, 0.255f}), 0.60f, 2.1f, at(car, {-0.50f, 1.17f, 0.20f}), true, false});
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
