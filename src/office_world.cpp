#include "office_world.h"

#include <algorithm>
#include <cmath>

#include <glm/gtc/matrix_transform.hpp>

using glm::mat4;
using glm::vec2;
using glm::vec3;
using glm::vec4;

namespace {
constexpr float PI = 3.14159265f;
const vec3 kWall(0.62f, 0.66f, 0.56f), kTrim(0.85f, 0.80f, 0.74f), kSteel(0.10f, 0.135f, 0.115f), kBlack(0.012f), kBrass(1.5f, 1.12f, 0.5f);

// A box from corner to corner.
void block(Mesh& m, vec3 lo, vec3 hi, Material mat, vec3 tint = vec3(1), float wet = 0, float bevel = 0) {
    m.add(box(hi - lo, bevel).paint(mat, tint, wet), place((lo + hi) * 0.5f));
}
void rod(Mesh& m, std::vector<vec3> way, float r, Material mat, vec3 tint = vec3(1), float wet = 0, int sides = 8) {
    m.add(tube(way, {r}, sides).paint(mat, tint, wet));
}
Mesh ball(float r, int sides = 14) {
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

// The desk telephone of 1957: black, heavy, a dial with ten holes. Faces +z.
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

Mesh bottle() {
    Mesh m = lathe({{0.0f, 0.300f}, {0.0135f, 0.300f}, {0.0145f, 0.288f}, {0.0130f, 0.280f}, {0.0135f, 0.222f}, {0.024f, 0.196f}, {0.0385f, 0.172f}, {0.0400f, 0.155f}, {0.0400f, 0.008f}, {0.036f, 0.0f}, {0.0f, 0.0f}}, 26).paint(M_ENAMEL, vec3(0.085f, 0.030f, 0.008f));
    m.add(lathe({{0.0406f, 0.132f}, {0.0406f, 0.050f}}, 26).paint(M_PAPER, vec3(0.80f, 0.70f, 0.48f)));
    m.add(lathe({{0.0409f, 0.112f}, {0.0409f, 0.092f}}, 26).paint(M_PAPER, vec3(0.30f, 0.05f, 0.04f)));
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
Mesh coat() {
    return sheet(60, 24, [](float u, float v) {
        const float a = u * 2 * PI, fold = 0.022f * std::sin(a * 7) * v + 0.012f * std::sin(a * 13 + 2) * v;
        const float r = glm::mix(0.030f, 0.17f, std::min(1.0f, v * 5)) + 0.05f * v + fold;
        return vec3(r * std::cos(a) * 1.05f, -1.12f * v + 0.03f * std::sin(a * 2), r * std::sin(a) * 0.62f);
    }).smooth().paint(M_CANVAS, vec3(0.75f, 0.66f, 0.50f));
}
}  // namespace

void OfficePlace::build() {
    air = Air::Room;
    start = {0.85f, 0.10f, 1.75f};
    window = {-1.0f, 0.80f, 1.0f, 2.30f};
    windowZ = -3.06f;
    key = {0.95f, 3.3f, -12.7f, 1};
    keySize = 2048;
    keyView = glm::perspective(0.32f, 1.0f, 6.0f, 22.0f) * glm::lookAt(vec3(key), vec3(0, 1.55f, -3), vec3(0, 1, 0));
    glows = {
        {{0.95f, 3.2f, -12.3f}, vec3(0.50f), true},              // the sign on its own wall
        {{-0.5f, 0.9f, 1.9f}, vec3(0.10f), true},              // what the stripes throw back into the room
        {{0.1f, 1.7f, -2.5f}, {0.075f, 0.090f, 0.125f}},        // the street, through the blinds
        {{-0.9f, 1.7f, 2.65f}, {0.14f, 0.066f, 0.022f}},       // the hall, through the frosted glass
        {{-3.2f, -3.5f, -12.0f}, {1.6f, 1.05f, 0.55f}},         // a street lamp, two floors down
    };
    buildRoom();
    buildStreet();
    buildFurniture();
    buildDesk();
}

void OfficePlace::buildRoom() {
    Rng rng(1140);
    // Boards.
    for (float z = -kZ; z < kZ; z += 0.105f) {
        float x = -kX - rng.range(0, 1.6f);
        while (x < kX) {
            const float len = rng.range(1.4f, 2.6f), g = rng.range(0.65f, 1.10f);
            block(solid, {std::max(x, -kX), -0.05f, z}, {std::min(x + len - 0.003f, kX), rng.range(-0.0012f, 0.0012f), z + 0.102f}, M_VARNISH, vec3(g, g * 0.95f, g * 0.88f));
            x += len;
        }
    }
    // Plaster above, panels below.
    auto wall = [&](vec3 lo, vec3 hi) { block(solid, lo, hi, M_PLASTER, kWall); };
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
    block(solid, {-kX - t, kHigh, -kZ - t}, {kX + t, kHigh + 0.1f, kZ + t}, M_PLASTER, vec3(0.75f, 0.73f, 0.66f));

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
        const bool bent = k > 17 && k < 22;
        solid.add(sheet(24, 2, [&](float u, float v) {
            const float x = glm::mix(left, right, u), w = (v - 0.5f) * 0.048f;
            const float dent = bent ? (k < 20 ? -0.018f : 0.020f) * std::exp(-std::pow((x - 0.38f) / 0.10f, 2.0f)) : 0.0f;
            const float tilt = 0.30f + (bent ? 0.3f * std::exp(-std::pow((x - 0.38f) / 0.13f, 2.0f)) : 0.0f) + 0.02f * std::sin(k * 2.3f);
            return vec3(x, y + dent - w * std::sin(tilt) + 0.0035f * std::cos(v * PI - PI / 2) + 0.003f * std::sin(u * 3 + k), bz + w * std::cos(tilt));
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
        Mesh p = sheet(20, 20, [&](float u, float v) { return vec3(glm::mix(lo.x, hi.x, u), glm::mix(lo.y, hi.y, v), dz + 0.02f); });
        p.paint(M_GLOW);
        for (Vertex& x : p.v) {
            // One bulb down the hall, and the rippled glass it comes through.
            const float r = glm::length(vec2(x.p.x + 0.72f, (x.p.y - 2.0f) * 0.8f)), l = bright * (0.16f + 0.84f * std::exp(-r * r * 1.7f)) * (0.93f + 0.07f * noise3(x.p * 30.0f));
            x.tint = vec4(vec3(1.0f, 0.43f, 0.10f) * l, 0.14f);
        }
        solid.add(p);
    };
    pane({d0 + 0.13f, 0.98f}, {d1 - 0.13f, 1.90f}, 0.80f);
    pane({d0, 2.12f}, {d1, 2.56f}, 0.95f);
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
        wax({{f.x, f.y - 0.10f}, {f.x, 0.30f}, {f.x - 0.03f, 0.18f}}, color);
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
    solid.add(ball(0.15f, 24).paint(M_ENAMEL, vec3(0.62f, 0.60f, 0.52f)), place({0, 2.42f, 0.2f}, 0, {1, 0.8f, 1}));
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
        for (float z : {-2.86f, -2.80f}) rod(solid, {{x, 0.09f, z}, {x, 0.62f, z}}, 0.017f, M_ENAMEL, vec3(0.42f, 0.38f, 0.28f));
        for (float y : {0.10f, 0.62f}) solid.add(ball(0.030f, 10).paint(M_ENAMEL, vec3(0.42f, 0.38f, 0.28f)), place({x, y, -2.83f}, 0, {0.95f, 0.9f, 1.9f}));
    }
    rod(solid, {{0.25f, 0.10f, -2.83f}, {0.40f, 0.10f, -2.83f}, {0.40f, 0, -2.83f}}, 0.014f, M_IRON);
    blocks.push_back({-1.0f, -3.0f, 1.0f, -2.72f});

    // The filing cabinet, and the notebooks he cannot account for.
    const vec3 cab(-2.33f, 0, -2.42f);
    block(solid, cab + vec3(-0.24f, 0.02f, -0.34f), cab + vec3(0.24f, 1.32f, 0.34f), M_ENAMEL, kSteel * 1.5f, 0, 0.008f);
    for (int k = 0; k < 4; ++k) {
        const float y = 0.06f + k * 0.315f, pull = k == 2 ? 0.05f : 0.0f;
        block(solid, cab + vec3(-0.215f, y, 0.33f), cab + vec3(0.215f, y + 0.295f, 0.352f + pull), M_ENAMEL, kSteel * 1.9f, 0, 0.006f);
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
    const vec3 hide(0.62f, 0.55f, 0.50f);
    auto cushion = [&](vec3 c, vec3 size, float roll = 0) { solid.add(box(size, 0.05f).paint(M_LEATHER, hide * rng.range(0.9f, 1.1f), 0.25f), place(c, 0, vec3(1), 0, roll)); };
    cushion({-2.12f, 0.20f, 0.95f}, {0.86f, 0.24f, 1.86f});
    for (float z : {0.38f, 0.95f, 1.52f}) {
        cushion({-2.06f, 0.38f, z}, {0.74f, 0.15f, 0.565f});
        cushion({-2.40f, 0.64f, z}, {0.20f, 0.46f, 0.565f}, 0.18f);
    }
    for (float z : {-0.02f, 1.92f}) cushion({-2.12f, 0.42f, z}, {0.86f, 0.46f, 0.17f});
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
    solid.add(sheet(24, 32, [](float u, float v) {
        return vec3(-1.35f + 2.7f * u, 0.008f + 0.002f * noise3(vec3(u * 20, v * 20, 0)), -1.75f + 2.9f * v);
    }).smooth().paint(M_WOOL, vec3(1.0f, 0.42f, 0.34f)));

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

void OfficePlace::buildDesk() {
    Rng rng(200);
    const vec3 wood(0.95f, 0.85f, 0.78f);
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
    solid.add(lathe({{0.0f, 0.030f}, {0.030f, 0.028f}, {0.070f, 0.016f}, {0.078f, 0.0f}, {0.0f, 0.0f}}, 26).paint(M_ENAMEL, vec3(0.018f, 0.055f, 0.036f)), place(foot));
    rod(solid, {foot, foot + vec3(0.005f, 0.22f, 0.005f), foot + vec3(0.05f, 0.40f, 0.05f), foot + vec3(0.15f, 0.475f, 0.14f), head + vec3(-0.01f, 0.055f, -0.01f)}, 0.0075f, M_LEAD, kBrass);
    const mat4 shade = place(head, 0.82f, vec3(1), 0.10f);
    solid.add(lathe({{0.0f, 0.075f}, {0.026f, 0.072f}, {0.040f, 0.050f}, {0.088f, 0.010f}, {0.118f, -0.050f}, {0.121f, -0.050f}}, 32).paint(M_ENAMEL, vec3(0.018f, 0.055f, 0.036f)), shade);
    solid.add(lathe({{0.116f, -0.0495f}, {0.085f, 0.007f}, {0.038f, 0.045f}, {0.0f, 0.060f}}, 32).paint(M_GLOW, vec3(1.0f, 0.72f, 0.40f), 0.22f), shade);
    solid.add(ball(0.026f).paint(M_GLOW, vec3(1.0f, 0.86f, 0.62f), 0.5f), shade * place({0, -0.004f, 0}));
    bulb = vec3(shade * vec4(0, -0.02f, 0, 1));
    bulbAim = glm::normalize(vec3(shade * vec4(0, -1, 0, 0)));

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
    solid.add(bottle(), place(whiskey, 0.6f));
    solid.add(lathe({{0.034f, 0.086f}, {0.036f, 0.086f}, {0.032f, 0.004f}, {0.0f, 0.0f}}, 22).paint(M_GLASS, vec3(1.6f)), place(glass));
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
    solid.add(sheetOfPaper(0.040f, 0.055f, vec3(0.20f, 0.17f, 0.14f)), fold * place({0.050f, 0.0155f, 0}, 0, vec3(1), 0, 0.10f));
    solid.add(lathe({{0.0f, 0.0006f}, {0.0085f, 0.0f}}, 12).paint(M_PAPER, vec3(0.55f, 0.47f, 0.38f)), fold * place({0.050f, 0.0163f, -0.008f}));
    const vec3 photo = vec3(fold * vec4(0.05f, 0.015f, 0, 1));
    things.push_back({"photo", photo, 0.14f, 1.9f, photo + vec3(0.02f, 0.42f, 0.18f), true, true});

    // The rest of an evening.
    const vec3 tray(0.18f, top, -1.42f);
    solid.add(lathe({{0.0f, 0.007f}, {0.046f, 0.008f}, {0.056f, 0.026f}, {0.062f, 0.024f}, {0.056f, 0.0f}, {0.0f, 0.0f}}, 24).paint(M_ENAMEL, vec3(0.05f, 0.045f, 0.04f)), place(tray));
    for (int k = 0; k < 7; ++k) {
        const float a = rng.range(0, 6.28f), r = rng.range(0.005f, 0.030f);
        const vec3 p = tray + vec3(r * std::cos(a), 0.012f + 0.002f * k, r * std::sin(a)), d(0.013f * std::cos(a * 3), 0.002f, 0.013f * std::sin(a * 3));
        rod(solid, {p - d, p + d}, 0.0036f, M_PAPER, vec3(0.85f, 0.80f, 0.70f), 0, 7);
    }
    const vec3 lit = tray + vec3(0.050f, 0.028f, 0.018f), tip = tray + vec3(0.004f, 0.020f, 0.006f);
    rod(solid, {lit, tip}, 0.0037f, M_PAPER, vec3(0.95f, 0.93f, 0.90f), 0, 8);
    rod(solid, {tip, tip + (tip - lit) * 0.07f}, 0.0036f, M_GLOW, vec3(1.0f, 0.22f, 0.05f), 0.30f, 8);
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
