#include "hale_world.h"

#include <algorithm>
#include <cmath>

#include <glm/gtc/matrix_transform.hpp>

#include "clutter.h"
#include "furniture.h"
#include "household.h"
#include "ruins.h"
#include "util.h"

using glm::mat4;
using glm::vec2;
using glm::vec3;
using glm::vec4;
using P = HalePlace;

namespace {
constexpr float PI = 3.14159265f;
const vec3 kPine(0.92f, 0.66f, 0.42f), kOld(0.62f, 0.44f, 0.30f), kIron(0.40f, 0.37f, 0.35f), kLinen(0.78f, 0.73f, 0.62f), kTrim(0.34f, 0.42f, 0.38f);
constexpr float kTableX = 1.52f, kTableZ = 0.36f, kTop = 0.745f, kBedX = -2.58f, kBed0 = -2.22f, kBed1 = -0.62f, kBedTop = 0.50f;
constexpr float kPaneX = 1.86f, kPaneHalf = 0.43f, kPane0 = 0.88f, kPane1 = 1.94f;

// The hill falls away from the door.
float lie(vec2 p) { return -0.36f - 0.085f * std::max(p.y - P::kZ, 0.0f) + 0.10f * noise3(vec3(p * 0.16f, 5)) - 0.004f * p.x * p.x * ss(10, 40, std::abs(p.x)) * 0.2f; }

// A strip of cloth, or of paper, or of nothing much: flat, facing +y, u along x.
Mesh spread(vec2 size, int n, const std::function<float(vec2)>& high) {
    return sheet(n, n, [=](float u, float v) {
        const vec2 q((v - 0.5f) * size.x, (u - 0.5f) * size.y);
        return vec3(q.x, high(q), q.y);
    }).smooth();
}

Mesh plate(float r) { return lathe({{0.0f, 0.004f}, {r * 0.60f, 0.004f}, {r * 0.72f, 0.010f}, {r, 0.019f}, {r * 0.995f, 0.0155f}, {r * 0.66f, 0.0f}, {0.0f, 0.0f}}, 40).paint(M_ENAMEL, vec3(0.80f, 0.78f, 0.70f), 0.35f); }
Mesh mug() {
    Mesh m = lathe({{0.0f, 0.006f}, {0.034f, 0.006f}, {0.037f, 0.092f}, {0.041f, 0.092f}, {0.040f, 0.0f}, {0.0f, 0.0f}}, 28).paint(M_ENAMEL, vec3(0.62f, 0.60f, 0.52f), 0.35f);
    std::vector<vec3> ear;
    for (int k = 0; k <= 10; ++k) ear.push_back({0.039f + 0.026f * std::sin(k * PI / 10), 0.046f + 0.028f * std::cos(k * PI / 10), 0});
    rod(m, ear, 0.0048f, M_ENAMEL, vec3(0.62f, 0.60f, 0.52f), 0.35f, 7);
    return m;
}
// A pillow in its case: two faces sewn round the edge, pulled in between the corners, with the creases the stuffing leaves along
// the seam and the hollow somebody's head has left in the middle.
Mesh pillow(vec2 size, float fat) {
    Mesh m;
    for (float side : {1.0f, -1.0f})
        m.add(sheet(56, 80, [=](float u, float v) {
            const float s = (v * 2 - 1) * -side, t = u * 2 - 1, body = (1 - s * s) * (1 - t * t);
            const vec2 q(size.x / 2 * s * (1 - 0.055f * (1 - t * t)), size.y / 2 * t * (1 - 0.075f * (1 - s * s)));
            const float round = std::atan2(t, s), seam = std::exp(-7.0f * std::pow(body, 0.6f)) * ss(0.0f, 0.10f, body);
            const float crease = 0.55f * std::sin(round * 17 + 5 * noise3(vec3(s * 2, t * 2, side))) + 0.45f * std::sin(round * 31 + 9 * noise3(vec3(s * 3, t * 3, 4 + side)));
            float high = fat / 2 * std::pow(body, 0.40f) + 0.0060f * crease * seam;
            high += (0.016f * (noise3(vec3(q * 9.0f, 3 + side)) - 0.5f) + 0.007f * (noise3(vec3(q.x * 34 + q.y * 12, q.y * 15 - q.x * 9, 7 + side)) - 0.5f)) * ss(0.05f, 0.5f, body);
            if (side > 0) high -= 0.022f * std::exp(-34 * glm::dot(q, q));
            high -= 0.0022f * std::exp(-std::pow((s - 0.80f) * size.x / 2 / 0.0022f, 2.0f)) * ss(0.0f, 0.1f, body);  // the hem of the case
            return vec3(q.x, side * high, q.y);
        }));
    return m;
}
Mesh crock(float r, float tall, vec3 glaze) { return lathe({{0.0f, tall}, {r * 0.70f, tall}, {r * 0.78f, tall * 0.93f}, {r * 0.80f, tall * 0.88f}, {r, tall * 0.70f}, {r * 0.98f, tall * 0.18f}, {r * 0.84f, 0.0f}, {0.0f, 0.0f}}, 32).paint(M_ENAMEL, glaze, 0.3f); }
}  // namespace

void HalePlace::look(const char* id, vec3 at, float size, float reach) { things.push_back({id, at, size, reach, {}, false, true}); }
void HalePlace::lean(const char* id, vec3 at, float size, float reach, vec3 eye) { things.push_back({id, at, size, reach, eye, true, true}); }

mat4 HalePlace::rocked(float back) const {  // it rolls on its rockers
    const vec3 middle(0, 1.25f, 0);
    return place(chairAt, 0.42f) * glm::translate(mat4(1), middle) * glm::rotate(mat4(1), back, vec3(1, 0, 0)) * glm::translate(mat4(1), -middle);
}

vec3 HalePlace::peg(int k) const { return {-0.1215f + 0.027f * static_cast<float>(k), 0.094f, 0.036f}; }

void HalePlace::build() {
    air = Air::Water;
    start = {0.05f, 0, 1.62f};
    houseAt = {0, 1.2f, 0};
    houseHalf = {kX, 1.3f, kZ};
    lamp = {0, 1e4f, 0};
    fire = {0, 0.30f, -2.10f};
    // The fire is the great light in here: it throws the shadows, and they never keep still.
    key = vec4(fire + vec3(0, 0.08f, 0.10f), 2);
    keySize = 2048;
    keySoft = 0.05f;
    keyView = glm::perspective(2.62f, 1.0f, 0.06f, 30.0f) * glm::lookAt(vec3(key), vec3(key) + vec3(0, 0.12f, 1), vec3(0, 1, 0));
    movers = true;
    props.resize(Count);
    panes_ = {{-kPaneX - kPaneHalf, kPane0, -kPaneX + kPaneHalf, kPane1}, {kPaneX - kPaneHalf, kPane0, kPaneX + kPaneHalf, kPane1}};
    buildRoom();
    buildHearth();
    buildTable();
    buildBed();
    buildDoor();
    buildDresser();
    buildThings();
    buildOutside();
    buildLoose();
    glows = {{fire + vec3(0, 0.15f, 0.55f), vec3(0.50f, 0.22f, 0.06f), true, 1}, {wick + vec3(0, 0.05f, -0.15f), vec3(0.16f, 0.095f, 0.035f), false, 1}, {{-kPaneX, 1.4f, kZ + 0.6f}, vec3(0.03f, 0.10f, 0.07f)}};
    shine = {vec3(0.10f, 0.06f, 0.03f), vec3(0.16f, 0.10f, 0.05f), vec3(0.05f, 0.03f, 0.02f), vec4(0, 0, 0, 1)};

    light.name = "hale";
    light.finest = 0.1437f;
    light.closer = 0.6f;
    light.lo = {-kX - 0.0337f, -0.0337f, -kZ - 0.4137f};
    light.hi = {kX + 0.0337f, kHigh + 0.0337f, kZ + 0.0337f};
    light.bulbs = {{wick, 0.022f, vec3(1.0f, 0.60f, 0.25f) * 0.42f}, {{0.62f, 1.545f, kFace + 0.045f}, 0.012f, vec3(1.0f, 0.56f, 0.22f) * 0.07f}, {vec3(key), 0.05f, vec3(1.0f, 0.46f, 0.16f) * 4.0f, true}};
    light.sky = vec3(0.030f, 0.100f, 0.072f);
    grime = 0.55f;
    light.lay(*this, [](Vertex& v) {  // clean, and lived in for a hundred years
        const int m = static_cast<int>(v.material);
        const float a = noise3(v.p * 0.9f + 17.0f), b = noise3(v.p * 3.3f + 9.0f), c = noise3(v.p * 11.0f + 2.0f);
        const float smoke = ss(1.5f, 0.2f, glm::length((v.p - vec3(0, 1.75f, kFace)) * vec3(0.75f, 0.8f, 1.1f)) + 0.3f * b);
        if (m == M_PLASTER) {
            const float corner = std::min(kX - std::abs(v.p.x), kZ - std::abs(v.p.z)), hand = ss(0.9f, 0.2f, std::abs(v.p.y - 1.1f)) * ss(0.35f, 0.1f, std::abs(std::abs(v.p.x) - 0.75f)) * (v.p.z > 0 ? 1.0f : 0.0f);
            const float dark = 0.10f + 0.26f * a + 0.18f * b + 0.10f * c + 0.35f * ss(1.6f, 2.4f, v.p.y + 0.3f * b) + 0.35f * ss(0.45f, 0.0f, corner + 0.2f * b) + 0.75f * smoke + 0.35f * hand;
            v.tint = vec4(vec3(v.tint) * glm::mix(vec3(1), vec3(0.34f, 0.25f, 0.16f), glm::clamp(dark, 0.0f, 0.92f)), -0.5f);
        } else if (m == M_WOOD || m == M_PAPER) {
            const float dark = 0.15f + 0.3f * a + 0.25f * b + 0.15f * c + 0.8f * smoke * (v.p.y > 1.0f ? 1.0f : 0.0f);
            v.tint = vec4(vec3(v.tint) * glm::mix(vec3(1), vec3(0.36f, 0.27f, 0.19f), glm::clamp(dark, 0.0f, 0.9f)), v.tint.a);
        }
        if (v.p.y < 0.02f && v.n.y > 0.5f) {  // scrubbed, and worn pale where feet go: door to hearth to table
            const vec2 q(v.p.x, v.p.z);
            const float path = std::max(ss(0.75f, 0.1f, std::abs(q.x) + 0.2f * b) * ss(-1.7f, -1.0f, q.y), ss(0.8f, 0.2f, glm::distance(q, vec2(0.75f, 0.4f)) + 0.2f * b));
            v.tint = vec4(vec3(v.tint) * glm::mix(0.62f + 0.12f * b, 1.18f, path), v.tint.a);
        }
    });
}

// ---------------------------------------------------------------- the room

void HalePlace::buildRoom() {
    Rng rng(1790);
    // Boards as wide as the trees were.
    for (float x = -kX; x < kX - 0.01f;) {
        const float w = std::min(rng.range(0.24f, 0.44f), kX - x);
        for (float z = -kZ; z < kZ - 0.01f;) {
            const float len = std::min(rng.range(2.0f, 4.7f), kZ - z), g = rng.range(0.74f, 1.0f);
            solid.add(box({w - 0.005f, 0.03f, len - 0.003f}, 0.0025f).paint(M_WOOD, vec3(0.98f, 0.76f, 0.54f) * g, 0.15f).grain(Mesh::Deep), place({x + w / 2, -0.015f + 0.0012f * noise3(vec3(x * 5, z, 3)), z + len / 2}));
            for (float s : {0.05f, len - 0.05f}) solid.add(ball(0.004f, 6).paint(M_IRON, kIron), place({x + w * 0.3f, 0.0005f, z + s}, 0, {1, 0.4f, 1}));
            z += len;
        }
        x += w;
    }
    block(solid, {-kX, -0.10f, -kZ}, {kX, -0.032f, kZ}, M_VOID, vec3(0));
    // Plaster over boards: painted boards as high as a chair, and a rail along the top of them.
    const vec3 plaster(0.86f, 0.80f, 0.66f);
    const auto wainscot = [&](mat4 at, float from, float to) {  // along +x, facing +z
        for (float x = from; x < to - 0.01f;) {
            const float w = std::min(rng.range(0.16f, 0.26f), to - x);
            solid.add(box({w - 0.003f, 0.80f, 0.018f}, 0.003f).paint(M_PAPER, kTrim * rng.range(0.88f, 1.06f), 0.1f).grain(Mesh::Up), at * place({x + w / 2, 0.46f, 0.009f}));
            x += w;
        }
        solid.add(box({to - from, 0.035f, 0.036f}, 0.005f).paint(M_PAPER, kTrim * 0.95f, 0.1f), at * place({(from + to) / 2, 0.875f, 0.018f}));
        solid.add(box({to - from, 0.09f, 0.026f}, 0.004f).paint(M_PAPER, kTrim * 0.85f, 0.1f), at * place({(from + to) / 2, 0.045f, 0.013f}));
    };
    const mat4 left = place({-kX, 0, 0}, PI / 2), right = place({kX, 0, 0}, -PI / 2), back = place({0, 0, -kZ}), front = place({0, 0, kZ}, PI);
    for (const mat4& at : {left, right}) {
        solid.add(box({2 * kZ + 0.1f, kHigh, 0.05f}).paint(M_PLASTER, plaster), at * place({0, kHigh / 2, -0.025f}));
        wainscot(at, -kZ, kZ);
    }
    for (float s : {-1.0f, 1.0f}) solid.add(box({kX - kBreast + 0.04f, kHigh, 0.05f}).paint(M_PLASTER, plaster), back * place({s * (kX + kBreast) / 2, kHigh / 2, -0.025f}));
    wainscot(back, -kX, -kBreast), wainscot(back, kBreast, 1.22f), wainscot(back, 2.06f, kX);
    // The front wall is plaster round three holes.
    const auto fill = [&](float x0, float y0, float x1, float y1) { solid.add(box({x1 - x0, y1 - y0, 0.05f}).paint(M_PLASTER, plaster), place({(x0 + x1) / 2, (y0 + y1) / 2, kZ + 0.025f})); };
    fill(-kX, kDoorTop, kX, kHigh);
    for (float s : {-1.0f, 1.0f}) {
        const float a = s * kPaneX - kPaneHalf, b = s * kPaneX + kPaneHalf;
        const float in = s < 0 ? b : kDoorHalf, out = s < 0 ? -kDoorHalf : a;
        fill(in, 0, out, kDoorTop), fill(s < 0 ? -kX : b, 0, s < 0 ? a : kX, kDoorTop), fill(a, 0, b, kPane0), fill(a, kPane1, b, kDoorTop);
        wainscot(front, s < 0 ? kDoorHalf + 0.11f : -kX, s < 0 ? kX : -kDoorHalf - 0.11f);
        // Deep reveals, a sill to stand a lamp on, twelve panes.
        const float z0 = kZ, z1 = kZ + 0.20f;
        for (float x : {a - 0.02f, b + 0.02f}) block(solid, {x - 0.02f, kPane0, z0}, {x + 0.02f, kPane1, z1}, M_PAPER, kTrim, 0.1f);
        block(solid, {a, kPane1, z0}, {b, kPane1 + 0.03f, z1}, M_PAPER, kTrim, 0.1f);
        block(solid, {a - 0.09f, kPane0 - 0.035f, z0 - 0.17f}, {b + 0.09f, kPane0, z1}, M_PAPER, kTrim * 1.05f, 0.1f, 0.006f);
        for (float x : {a - 0.045f, b + 0.045f}) block(solid, {x - 0.045f, kPane0, z0 - 0.022f}, {x + 0.045f, kPane1 + 0.09f, z0 + 0.002f}, M_PAPER, kTrim, 0.1f, 0.004f);
        block(solid, {a - 0.10f, kPane1, z0 - 0.026f}, {b + 0.10f, kPane1 + 0.10f, z0 + 0.002f}, M_PAPER, kTrim, 0.1f, 0.004f);
        const float mid = (kPane0 + kPane1) / 2, zs = kZ + 0.13f;
        for (float y : {kPane0 + 0.02f, mid, kPane1 - 0.02f}) block(solid, {a, y - 0.02f, zs - 0.018f}, {b, y + 0.02f, zs + 0.018f}, M_PAPER, kTrim, 0.1f, 0.003f);
        for (float x : {a + 0.018f, b - 0.018f}) block(solid, {x - 0.018f, kPane0, zs - 0.018f}, {x + 0.018f, kPane1, zs + 0.018f}, M_PAPER, kTrim, 0.1f, 0.003f);
        for (int k = 1; k < 3; ++k) block(solid, {a + 2 * kPaneHalf * k / 3 - 0.009f, kPane0, zs - 0.012f}, {a + 2 * kPaneHalf * k / 3 + 0.009f, kPane1, zs + 0.012f}, M_PAPER, kTrim, 0.1f);
        for (float y : {(kPane0 + mid) / 2, (mid + kPane1) / 2}) block(solid, {a, y - 0.009f, zs - 0.012f}, {b, y + 0.009f, zs + 0.012f}, M_PAPER, kTrim, 0.1f);
        // A curtain each side, on a string.
        rod(solid, {{a - 0.12f, kPane1 + 0.055f, z0 - 0.045f}, {(a + b) / 2, kPane1 + 0.045f, z0 - 0.045f}, {b + 0.12f, kPane1 + 0.055f, z0 - 0.045f}}, 0.003f, M_CANVAS, vec3(0.6f), 0, 6);
        for (float e : {-1.0f, 1.0f}) {
            const float x = e < 0 ? a - 0.11f : b - 0.13f;
            solid.add(sheet(26, 30, [=](float u, float v) {
                const float fold = std::sin(v * 24 + 2 * noise3(vec3(v * 3, u * 2, e + s))), slack = 0.4f + 0.6f * u;
                return vec3(x + 0.24f * v + 0.01f * noise3(vec3(u * 3, v * 2, e)), kPane1 + 0.05f - (1.10f + 0.006f * fold) * u, z0 - 0.050f + 0.014f * fold * slack);
            }).smooth().paint(M_CLOTH, vec3(0.60f, 0.50f, 0.36f)));
        }
    }
    // Overhead: the joists, black with it, and the boards of the loft.
    for (float x = -2.55f; x < 2.7f; x += 0.85f) solid.add(box({0.12f, 0.15f, 2 * kZ}, 0.008f).paint(M_WOOD, kOld * rng.range(0.55f, 0.7f), 0.1f).grain(Mesh::Deep), place({x, kHigh - 0.075f, 0}));
    solid.add(box({2 * kX, 0.20f, 0.20f}, 0.012f).paint(M_WOOD, kOld * 0.55f, 0.1f).grain(Mesh::Across), place({0, kHigh - 0.10f, 0.20f}));
    for (float z = -kZ; z < kZ - 0.01f;) {
        const float w = std::min(rng.range(0.20f, 0.32f), kZ - z);
        solid.add(box({2 * kX, 0.025f, w - 0.004f}, 0.002f).paint(M_WOOD, kOld * rng.range(0.72f, 0.95f), 0.1f).grain(Mesh::Across), place({0, kHigh + 0.0125f, z + w / 2}));
        z += w;
    }
    // A door to the back kitchen, latched.
    {
        const mat4 at = back * place({1.64f, 0, 0});
        for (int k = 0; k < 4; ++k) solid.add(box({0.178f, 1.84f, 0.022f}, 0.003f).paint(M_PAPER, kTrim * rng.range(0.85f, 1.0f), 0.1f).grain(Mesh::Up), at * place({-0.27f + 0.18f * k, 0.93f, 0.012f}));
        for (float y : {0.42f, 1.46f}) solid.add(box({0.70f, 0.11f, 0.02f}, 0.004f).paint(M_PAPER, kTrim * 0.9f, 0.1f), at * place({0, y, 0.030f}));
        for (float x : {-0.41f, 0.41f}) solid.add(box({0.10f, 1.95f, 0.034f}, 0.004f).paint(M_PAPER, kTrim, 0.1f), at * place({x, 0.975f, 0.017f}));
        solid.add(box({0.94f, 0.11f, 0.036f}, 0.004f).paint(M_PAPER, kTrim, 0.1f), at * place({0, 1.93f, 0.018f}));
        block(solid, {1.34f, 1.00f, -kZ + 0.02f}, {1.37f, 1.14f, -kZ + 0.045f}, M_IRON, kIron, 0.3f, 0.003f);
        rod(solid, {{1.30f, 1.09f, -kZ + 0.05f}, {1.43f, 1.09f, -kZ + 0.05f}}, 0.006f, M_IRON, kIron, 0.3f);
    }
}

void HalePlace::buildHearth() {
    Rng rng(1791);
    // Brick, laid by whoever built the house, and black inside.
    const auto brick = [&](vec3 lo, vec3 hi, int along, float soot) {  // along: which way the long side runs
        int row = 0;
        for (float y = lo.y; y < hi.y - 0.01f; y += 0.068f, ++row) {
            const float a = along == 0 ? lo.x : lo.z, b = along == 0 ? hi.x : hi.z;
            for (float t = a - (row % 2 ? 0.105f : 0.0f); t < b - 0.005f; t += 0.21f) {
                const float u0 = std::max(t, a), u1 = std::min(t + 0.205f, b), y1 = std::min(y + 0.062f, hi.y);
                if (u1 - u0 < 0.02f || y1 - y < 0.015f) continue;
                const float g = rng.range(0.75f, 1.1f), black = glm::clamp(soot * (0.75f + 0.4f * noise3(vec3(t * 2, y * 2, lo.z))), 0.0f, 0.96f);
                const vec3 tint = glm::mix(vec3(0.62f, 0.30f, 0.20f) * g, vec3(0.05f), black);
                const vec3 size = along == 0 ? vec3(u1 - u0, y1 - y, hi.z - lo.z) : vec3(hi.x - lo.x, y1 - y, u1 - u0);
                const vec3 at = along == 0 ? vec3((u0 + u1) / 2, (y + y1) / 2, (lo.z + hi.z) / 2) : vec3((lo.x + hi.x) / 2, (y + y1) / 2, (u0 + u1) / 2);
                solid.add(stoneBlock(size, 0.10f, 0.0025f, rng.next(), 3).paint(M_CONCRETE, tint, 0.0f), glm::translate(mat4(1), at));
            }
        }
    };
    const float deep = -kZ - 0.36f;
    const vec3 mortar(0.34f, 0.30f, 0.25f);
    for (float s : {-1.0f, 1.0f}) {
        const float a = s < 0 ? -kBreast : kHearth, b = s < 0 ? -kHearth : kBreast;
        block(solid, {a + 0.006f, 0, deep}, {b - 0.006f, 1.30f, kFace - 0.006f}, M_CONCRETE, mortar);
        brick({a, 0, kFace - 0.10f}, {b, 1.30f, kFace}, 0, 0.12f);
        brick({s < 0 ? -kHearth - 0.05f : kHearth - 0.004f, 0, deep}, {s < 0 ? -kHearth + 0.004f : kHearth + 0.05f, kArch, kFace - 0.10f}, 2, 0.85f);
        brick({s < 0 ? -kBreast - 0.004f : kBreast - 0.05f, 0, -kZ}, {s < 0 ? -kBreast + 0.05f : kBreast + 0.004f, 1.30f, kFace - 0.10f}, 2, 0.05f);
    }
    brick({-kHearth, 0, deep - 0.05f}, {kHearth, 1.0f, deep}, 0, 1.0f);
    block(solid, {-kHearth - 0.1f, 0, deep - 0.09f}, {kHearth + 0.1f, 1.4f, deep - 0.012f}, M_CONCRETE, vec3(0.03f));
    block(solid, {-kHearth, 0.98f, deep}, {kHearth, 1.3f, kFace - 0.13f}, M_VOID, vec3(0));
    // One timber across the top of it, with the bark long gone, and the shelf over that.
    solid.add(box({2 * kBreast + 0.02f, 0.26f, 0.20f}, 0.016f).paint(M_WOOD, kOld * 0.62f, 0.1f).grain(Mesh::Across), place({0, kArch + 0.13f, kFace - 0.085f}));
    brick({-kHearth, kArch + 0.26f, kFace - 0.10f}, {kHearth, 1.30f, kFace}, 0, 0.3f);
    solid.add(box({2 * kBreast + 0.16f, 0.045f, 0.24f}, 0.008f).paint(M_WOOD, kPine * 0.62f, 0.2f).grain(Mesh::Across), place({0, 1.325f, kFace - 0.02f}));
    block(solid, {-kBreast, 1.345f, -kZ}, {kBreast, kHigh, kFace - 0.03f}, M_PLASTER, vec3(0.84f, 0.78f, 0.64f));
    // Flags in front, where a spark can land.
    for (int k = 0; k < 4; ++k) solid.add(stoneBlock({0.485f, 0.05f, 0.46f}, 0.08f, 0.004f, rng.next(), 6).paint(M_STONE, vec3(rng.range(0.42f, 0.56f)), 0.2f), place({-0.735f + 0.49f * k, -0.010f, kFace + 0.23f}));
    block(solid, {-kHearth, -0.03f, deep}, {kHearth, 0.004f, kFace + 0.01f}, M_CONCRETE, vec3(0.16f, 0.14f, 0.12f));
    solid.add(spread({1.05f, 0.50f}, 40, [](vec2 q) { return 0.006f + 0.045f * std::exp(-9 * q.x * q.x - 26 * q.y * q.y) * (1 + 0.5f * noise3(vec3(q * 14.0f, 1))); }).paint(M_CONCRETE, vec3(0.42f, 0.40f, 0.38f)), place({0, 0, fire.z - 0.06f}));
    // Dogs, logs, and what is left of the ones before.
    for (float s : {-1.0f, 1.0f}) {
        rod(solid, {{0.27f * s, 0.07f, fire.z - 0.20f}, {0.27f * s, 0.09f, fire.z + 0.10f}, {0.27f * s, 0.085f, fire.z + 0.17f}}, 0.010f, M_IRON, kIron, 0.1f);
        rod(solid, {{0.27f * s - 0.05f, 0.005f, fire.z + 0.18f}, {0.27f * s, 0.075f, fire.z + 0.17f}, {0.27f * s + 0.05f, 0.005f, fire.z + 0.18f}}, 0.009f, M_IRON, kIron, 0.1f);
        rod(solid, {{0.27f * s, 0.07f, fire.z + 0.17f}, {0.27f * s, 0.30f, fire.z + 0.175f}}, 0.010f, M_IRON, kIron, 0.1f);
        solid.add(ball(0.022f, 12).paint(M_IRON, kIron), place({0.27f * s, 0.315f, fire.z + 0.175f}));
    }
    const auto log = [&](vec3 a, vec3 b, float r) {
        Mesh m = tube({a, glm::mix(a, b, 0.33f) + vec3(0, 0.008f, 0.004f), glm::mix(a, b, 0.7f), b}, {r, r * 1.05f, r * 0.98f, r * 0.94f}, 14);
        for (Vertex& v : m.v) v.p += v.n * 0.008f * noise3(v.p * 26.0f);
        m.smooth().paint(M_WOOD, vec3(0.16f, 0.12f, 0.10f));
        for (Vertex& v : m.v) {  // still alight along the underside and where they lie together
            const float hot = ss(0.05f, 0.45f, noise3(v.p * 19.0f) - 0.9f * v.n.y - 0.2f) * ss(0.42f, 0.12f, std::abs(v.p.x));
            if (hot > 0.55f) v.material = M_GLOW, v.tint = vec4(1.0f, 0.26f, 0.05f, 0.10f * hot);
        }
        solid.add(m);
    };
    log({-0.40f, 0.145f, fire.z - 0.08f}, {0.38f, 0.150f, fire.z - 0.10f}, 0.058f);
    log({-0.36f, 0.140f, fire.z + 0.07f}, {0.41f, 0.135f, fire.z + 0.05f}, 0.050f);
    log({-0.30f, 0.225f, fire.z + 0.01f}, {0.33f, 0.245f, fire.z - 0.05f}, 0.046f);
    for (int k = 0; k < 230; ++k) {  // embers, most of them under ash already
        const float a = rng.range(0, 2 * PI), r = std::sqrt(rng.f());
        const vec3 p(0.27f * r * std::cos(a), 0, fire.z - 0.03f + 0.10f * r * std::sin(a));
        const float hot = rng.f() * (1.1f - r);
        Mesh m = stoneBlock(vec3(rng.range(0.010f, 0.026f)), 0.6f, 0.005f, rng.next(), 3);
        if (hot > 0.30f) m.paint(M_GLOW, glm::mix(vec3(1.0f, 0.10f, 0.012f), vec3(1.0f, 0.30f, 0.05f), hot), 0.006f + 0.05f * hot * hot);
        else m.paint(M_CONCRETE, vec3(rng.range(0.10f, 0.36f)));
        solid.add(m, place(p + vec3(0, 0.008f + 0.050f * std::exp(-9 * p.x * p.x - 26 * (p.z - fire.z) * (p.z - fire.z)), 0), rng.range(0, 6), vec3(1), rng.range(0, 6)));
    }
    // A crane, and the kettle on it.
    rod(solid, {{-0.58f, 0.10f, fire.z - 0.05f}, {-0.58f, 0.76f, fire.z - 0.05f}, {0.10f, 0.76f, fire.z - 0.02f}}, 0.011f, M_IRON, kIron, 0.1f);
    rod(solid, {{0.02f, 0.76f, fire.z - 0.02f}, {0.02f, 0.68f, fire.z - 0.02f}, {0.035f, 0.665f, fire.z - 0.02f}}, 0.006f, M_IRON, kIron, 0.1f);
    solid.add(lathe({{0.0f, 0.165f}, {0.018f, 0.162f}, {0.016f, 0.148f}, {0.055f, 0.140f}, {0.098f, 0.105f}, {0.108f, 0.055f}, {0.092f, 0.008f}, {0.0f, 0.0f}}, 32).paint(M_IRON, vec3(0.16f), 0.2f), place({0.03f, 0.44f, fire.z - 0.02f}));
    rod(solid, {{0.13f, 0.50f, fire.z - 0.02f}, {0.17f, 0.54f, fire.z - 0.02f}, {0.185f, 0.575f, fire.z - 0.02f}}, 0.011f, M_IRON, vec3(0.16f), 0.2f);
    std::vector<vec3> bail;
    for (int k = 0; k <= 12; ++k) bail.push_back({0.03f + 0.088f * std::cos(k * PI / 12), 0.565f + 0.095f * std::sin(k * PI / 12), fire.z - 0.02f});
    rod(solid, bail, 0.005f, M_IRON, kIron, 0.1f);
    // On the shelf: a clock with nobody to wind it, a candle, and a jug of what grows in October.
    {
        const vec3 at(-0.42f, 1.348f, kFace + 0.04f);
        block(solid, at + vec3(-0.13f, 0, -0.055f), at + vec3(0.13f, 0.035f, 0.065f), M_VARNISH, kOld * 0.7f, 0.3f, 0.006f);
        block(solid, at + vec3(-0.11f, 0.035f, -0.05f), at + vec3(0.11f, 0.33f, 0.05f), M_VARNISH, kOld * 0.75f, 0.3f, 0.006f);
        slab(solid, at + vec3(-0.135f, 0.325f, -0.06f), {0.135f, 0.075f, 0}, {0, 0, 0.12f}, 0.014f, M_VARNISH, kOld * 0.7f, 0.3f);
        slab(solid, at + vec3(0.135f, 0.325f, -0.06f), {-0.135f, 0.075f, 0}, {0, 0, 0.12f}, 0.014f, M_VARNISH, kOld * 0.7f, 0.3f);
        solid.add(lathe({{0.0f, 0.002f}, {0.082f, 0.002f}, {0.088f, 0.006f}, {0.092f, 0.0f}}, 36).paint(M_ENAMEL, vec3(0.70f, 0.66f, 0.52f), 0.2f), glm::translate(mat4(1), at + vec3(0, 0.215f, 0.0505f)) * glm::rotate(mat4(1), PI / 2, vec3(1, 0, 0)));
        for (int k = 0; k < 12; ++k) block(solid, at + vec3(0.070f * std::sin(k * PI / 6) - 0.002f, 0.215f + 0.070f * std::cos(k * PI / 6) - 0.004f, 0.0532f), at + vec3(0.070f * std::sin(k * PI / 6) + 0.002f, 0.215f + 0.070f * std::cos(k * PI / 6) + 0.004f, 0.0540f), M_PAINT, vec3(0.02f));
        rod(solid, {at + vec3(0, 0.215f, 0.0548f), at + vec3(-0.030f, 0.240f, 0.0548f)}, 0.0022f, M_IRON, vec3(0.05f), 0, 6);
        rod(solid, {at + vec3(0, 0.215f, 0.0562f), at + vec3(-0.012f, 0.276f, 0.0562f)}, 0.0017f, M_IRON, vec3(0.05f), 0, 6);
        const vec3 c(0.62f, 1.348f, kFace + 0.045f);
        solid.add(lathe({{0.0f, 0.03f}, {0.016f, 0.03f}, {0.017f, 0.008f}, {0.045f, 0.004f}, {0.050f, 0.010f}, {0.052f, 0.008f}, {0.048f, 0.0f}, {0.0f, 0.0f}}, 28).paint(M_LEAD, vec3(0.9f, 0.68f, 0.32f), 0.3f), place(c));
        solid.add(tube({c + vec3(0, 0.01f, 0), c + vec3(0.001f, 0.158f, 0)}, {0.0105f}, 14).paint(M_PAINT, vec3(0.80f, 0.72f, 0.52f), 0.3f));
        solid.add(lathe({{0.0f, 0.032f}, {0.0032f, 0.016f}, {0.0052f, 0.005f}, {0.0030f, -0.003f}, {0.0f, -0.005f}}, 12).paint(M_GLOW, vec3(1.0f, 0.62f, 0.25f), 0.42f), place(c + vec3(0.001f, 0.172f, 0)));
        solid.add(crock(0.055f, 0.13f, vec3(0.42f, 0.40f, 0.36f)), place({0.18f, 1.348f, kFace + 0.035f}));
        for (int k = 0; k < 16; ++k) {
            const float a = rng.range(0, 2 * PI), out = rng.range(0.02f, 0.11f), up = rng.range(0.16f, 0.30f);
            const vec3 from(0.18f, 1.46f, kFace + 0.035f), to = from + vec3(out * std::cos(a), up, 0.6f * out * std::sin(a));
            rod(solid, {from, glm::mix(from, to, 0.6f) + vec3(0, 0.03f, 0), to}, 0.0014f, M_WOOD, vec3(0.4f, 0.32f, 0.18f), 0, 4);
            solid.add(ball(rng.range(0.006f, 0.013f), 7).paint(M_CLOTH, glm::mix(vec3(0.62f, 0.28f, 0.10f), vec3(0.55f, 0.46f, 0.24f), rng.f())), place(to, 0, {1, 0.7f, 1}));
        }
    }
    // Wood in a box, and the irons against the bricks.
    block(solid, {-1.52f, 0, -2.28f}, {-1.02f, 0.02f, -1.90f}, M_WOOD, kPine * 0.7f);
    for (float x : {-1.52f, -1.02f}) block(solid, {x - 0.01f, 0, -2.28f}, {x + 0.01f, 0.33f, -1.90f}, M_WOOD, kPine * 0.7f, 0, 0.003f);
    for (float z : {-2.28f, -1.90f}) block(solid, {-1.52f, 0, z - 0.01f}, {-1.02f, z < -2 ? 0.42f : 0.28f, z + 0.01f}, M_WOOD, kPine * 0.72f, 0, 0.003f);
    for (int k = 0; k < 9; ++k) {
        Mesh m = tube({{-1.49f, 0, 0}, {-1.05f, 0, 0}}, {rng.range(0.036f, 0.052f)}, 9).paint(M_WOOD, vec3(0.52f, 0.42f, 0.32f) * rng.range(0.7f, 1.1f));
        solid.add(m, place({rng.range(-0.01f, 0.01f), 0.07f + 0.09f * (k / 3), -2.19f + 0.105f * (k % 3) + 0.02f * (k / 3)}, rng.range(-0.06f, 0.06f)));
    }
    blocks.push_back({-1.55f, -2.40f, -1.0f, -1.88f});
    for (int k = 0; k < 2; ++k) rod(solid, {{1.03f + 0.07f * k, 0.01f, kFace + 0.05f}, {1.00f + 0.06f * k, 0.70f, kFace - 0.25f}}, 0.006f, M_IRON, kIron, 0.1f);
    blocks.push_back({-kBreast, -kZ, kBreast, kFace + 0.10f});
    boxes_.push_back({{-kBreast, 0, -kZ}, {kBreast, kHigh, kFace}, vec3(0.22f, 0.14f, 0.10f)});
    look("fire", fire + vec3(0, 0.1f, 0.25f), 0.45f, 2.3f);
}

void HalePlace::buildTable() {
    const vec3 wood = kPine * 0.72f;
    const float hx = 0.50f, hz = 0.40f;
    for (int k = 0; k < 4; ++k) solid.add(box({2 * hx, 0.028f, 2 * hz / 4 - 0.002f}, 0.004f).paint(M_WOOD, wood * (0.92f + 0.05f * (k % 3)), 0.25f).grain(Mesh::Across), place({kTableX, kTop - 0.014f, kTableZ - hz + hz / 4 + hz / 2 * k}));
    for (float x : {-hx + 0.07f, hx - 0.07f})
        for (float z : {-hz + 0.07f, hz - 0.07f}) solid.add(lathe({{0.0f, 0.72f}, {0.030f, 0.72f}, {0.030f, 0.56f}, {0.022f, 0.54f}, {0.029f, 0.48f}, {0.024f, 0.20f}, {0.018f, 0.05f}, {0.023f, 0.0f}, {0.0f, 0.0f}}, 18).paint(M_WOOD, wood * 0.8f, 0.2f), place({kTableX + x, 0, kTableZ + z}));
    for (float z : {-hz + 0.07f, hz - 0.07f}) block(solid, {kTableX - hx + 0.07f, 0.61f, kTableZ + z - 0.01f}, {kTableX + hx - 0.07f, 0.717f, kTableZ + z + 0.01f}, M_WOOD, wood * 0.8f, 0.2f);
    // A runner somebody hemmed.
    solid.add(sheet(60, 24, [](float u, float v) {
        const float x = 1.16f * (u - 0.5f), over = std::max(std::abs(x) - 0.503f, 0.0f), side = x < 0 ? -1.0f : 1.0f;
        const vec2 q(x, 0.34f * (v - 0.5f));
        return vec3(kTableX + (over > 0 ? side * (0.505f + 0.05f * over) : x), kTop + 0.0022f + 0.0009f * noise3(vec3(q * 9.0f, 3)) - over, kTableZ - q.y);
    }).smooth().paint(M_CLOTH, kLinen * 0.85f));
    solid.add(chair(false), place({kTableX, 0, kTableZ - 0.66f}, PI + 0.06f));
    Mesh small = chair(false);  // with a box on it, so that he can reach
    solid.add(small, place({kTableX + 0.03f, 0, kTableZ + 0.68f}, -0.10f));
    solid.add(box({0.30f, 0.09f, 0.26f}, 0.006f).paint(M_WOOD, kPine * 0.6f, 0.1f), place({kTableX + 0.03f, 0.50f, kTableZ + 0.66f}, -0.10f));
    const auto setting = [&](float side, bool his) {
        const float z = kTableZ + side * 0.255f;
        if (!his) solid.add(plate(0.112f), place({kTableX, kTop + 0.003f, z}));
        const auto thing = [&](float dx, bool spoon) {
            Mesh m;
            rod(m, {{0, 0.002f, 0.07f}, {0, 0.005f, 0.0f}, {0, 0.003f, -0.03f}}, 0.0030f, M_STEEL, vec3(0.75f), 0.3f, 6);
            if (spoon) m.add(ball(0.016f, 10).paint(M_STEEL, vec3(0.75f), 0.3f), place({0, 0.004f, -0.048f}, 0, {0.9f, 0.28f, 1.5f}));
            else for (int k = -1; k <= 1; ++k) rod(m, {{0.004f * k, 0.004f, -0.028f}, {0.005f * k, 0.002f, -0.066f}}, 0.0014f, M_STEEL, vec3(0.75f), 0.3f, 5);
            solid.add(m, place({kTableX + dx * -side, kTop + 0.003f, z}, side > 0 ? 0.0f : PI));
        };
        thing(his ? 0.140f : 0.150f, true), thing(his ? -0.140f : -0.150f, false);
        solid.add(mug(), place({kTableX - side * 0.20f, kTop + 0.002f, z - side * 0.11f}, side * 0.8f, vec3(his ? 0.82f : 1.0f)));
    };
    setting(-1, false), setting(1, true);
    plateAt = {kTableX, kTop + 0.003f, kTableZ + 0.255f};
    // Bread, with the end off it.
    solid.add(box({0.36f, 0.018f, 0.20f}, 0.006f).paint(M_WOOD, kPine * 0.85f, 0.1f).grain(Mesh::Across), place({kTableX - 0.27f, kTop + 0.012f, kTableZ - 0.01f}, 0.12f));
    Mesh loaf = sculpt([](vec3 p) {
        const float d = smin(sdEllipsoid(p, {0.125f, 0.062f, 0.062f}), sdRoundBox(p + vec3(0, 0.02f, 0), {0.105f, 0.026f, 0.050f}, 0.02f), 0.02f) + 0.0035f * noise3(p * 34.0f);
        const float cut = 0.006f * std::exp(-std::pow((p.x + 0.5f * p.z) * 30 - std::round((p.x + 0.5f * p.z) * 30 / 1.6f) * 1.6f, 2.0f) * 18) * ss(0.03f, 0.05f, p.y);
        return std::max(d + cut, p.x - 0.082f);
    }, vec3(-0.14f, -0.07f, -0.08f), vec3(0.14f, 0.08f, 0.08f), 0.0042f);
    for (Vertex& v : loaf.v) {
        const bool crumb = v.n.x > 0.9f && v.p.x > 0.075f;
        v.material = M_CONCRETE;
        v.tint = vec4(crumb ? vec3(0.86f, 0.70f, 0.46f) : glm::mix(vec3(0.44f, 0.20f, 0.07f), vec3(0.72f, 0.44f, 0.20f), ss(-0.2f, 0.4f, noise3(v.p * 22.0f) - 6 * v.p.y + 0.2f)), 0.1f);
    }
    solid.add(loaf, place({kTableX - 0.29f, kTop + 0.066f, kTableZ - 0.01f}, 0.12f));
    solid.add(crumbs(0.20f, 0.12f, 26, 5).paint(M_CONCRETE, vec3(0.7f, 0.5f, 0.28f)), place({kTableX - 0.15f, kTop + 0.021f, kTableZ + 0.01f}));
    slab(solid, {kTableX - 0.19f, kTop + 0.024f, kTableZ + 0.075f}, {0.17f, 0, 0.012f}, {0, 0, 0.022f}, 0.0018f, M_STEEL, vec3(0.7f), 0.3f);
    block(solid, {kTableX - 0.02f, kTop + 0.016f, kTableZ + 0.082f}, {kTableX + 0.08f, kTop + 0.030f, kTableZ + 0.106f}, M_WOOD, kOld * 0.6f, 0.2f, 0.004f);
    solid.add(crock(0.05f, 0.085f, vec3(0.46f, 0.42f, 0.34f)), place({kTableX + 0.20f, kTop + 0.002f, kTableZ - 0.03f}));
    Mesh jug = lathe({{0.0f, 0.010f}, {0.044f, 0.012f}, {0.052f, 0.07f}, {0.034f, 0.14f}, {0.040f, 0.175f}, {0.045f, 0.174f}, {0.039f, 0.138f}, {0.058f, 0.068f}, {0.048f, 0.0f}, {0.0f, 0.0f}}, 32).paint(M_ENAMEL, vec3(0.30f, 0.36f, 0.42f), 0.35f);
    std::vector<vec3> ear;
    for (int k = 0; k <= 10; ++k) ear.push_back({0.040f + 0.040f * std::sin(k * PI / 10), 0.105f + 0.058f * std::cos(k * PI / 10), 0});
    rod(jug, ear, 0.006f, M_ENAMEL, vec3(0.30f, 0.36f, 0.42f), 0.35f, 8);
    solid.add(jug, place({kTableX + 0.35f, kTop + 0.002f, kTableZ + 0.04f}, 0.6f));
    blocks.push_back({kTableX - hx - 0.02f, kTableZ - hz - 0.34f, kTableX + hx + 0.02f, kTableZ + hz + 0.36f});
    boxes_.push_back({{kTableX - hx, 0.55f, kTableZ - hz}, {kTableX + hx, kTop, kTableZ + hz}, vec3(0.28f, 0.19f, 0.11f)});
    look("plates", plateAt + vec3(0.05f, 0.02f, 0), 0.26f, 2.0f);
    look("bread", {kTableX - 0.29f, kTop + 0.08f, kTableZ - 0.01f}, 0.17f, 1.9f);
}

void HalePlace::buildBed() {
    Rng rng(1921);
    const float x0 = kBedX - 0.41f, x1 = kBedX + 0.41f;
    for (float z : {kBed0, kBed1}) {
        const float tall = z < -1.5f ? 0.92f : 0.68f;
        for (float x : {x0, x1}) {
            solid.add(lathe({{0.0f, tall + 0.05f}, {0.020f, tall + 0.035f}, {0.024f, tall + 0.012f}, {0.014f, tall - 0.005f}, {0.026f, tall - 0.03f}, {0.026f, 0.0f}, {0.0f, 0.0f}}, 18).paint(M_WOOD, kPine * 0.6f, 0.2f), place({x, 0, z}));
        }
        slab(solid, {x0, 0.36f, z}, {x1 - x0, 0, 0}, {0, tall - 0.42f, 0}, 0.022f, M_WOOD, kPine * 0.62f, 0.2f);
    }
    for (float x : {x0, x1}) slab(solid, {x, 0.24f, kBed0}, {0, 0, kBed1 - kBed0}, {0, 0.13f, 0}, 0.026f, M_WOOD, kPine * 0.6f, 0.2f);
    const float mid = (kBed0 + kBed1) / 2, long_ = kBed1 - kBed0 - 0.06f;
    Mesh ticking = cushion({x1 - x0 - 0.05f, 0.15f, long_}, 0.055f, 0.012f);
    for (Vertex& v : ticking.v) v.p.y += (0.010f * (noise3(vec3(v.p.x * 7, v.p.z * 11, 1)) - 0.5f) + 0.006f * (noise3(vec3(v.p.x * 26 + v.p.z * 14, v.p.z * 12, 6)) - 0.5f)) * ss(0.02f, 0.07f, v.p.y);
    solid.add(ticking.smooth().paint(M_CLOTH, kLinen * 0.60f), place({kBedX, 0.405f, mid}));
    // Whatever his grandfathers wore out, cut in squares.
    const vec3 cloth[] = {{0.42f, 0.12f, 0.09f}, {0.16f, 0.20f, 0.28f}, {0.62f, 0.55f, 0.42f}, {0.30f, 0.24f, 0.17f}, {0.20f, 0.26f, 0.20f}, {0.52f, 0.36f, 0.18f}, {0.12f, 0.12f, 0.14f}};
    const float w = 1.02f, from = kBed0 + 0.50f, deep = kBed1 - 0.02f - from;
    const int nx = 9, nz = 10;
    const auto lay = [&](float u, float v) {  // over the side toward the room, and tucked in by the wall
        const float x = x0 + 0.03f + w * u, over = std::max(x - (x1 - 0.045f), 0.0f), z = from + deep * v;
        const float seam = 0.0035f * std::abs(std::sin(u * nx * PI)) * 1.0f + 0.0035f * std::abs(std::sin(v * nz * PI)) + 0.012f * noise3(vec3(u * 4, v * 5, 2)) + 0.02f * std::exp(-std::pow((v - 0.55f - 0.2f * u) * 6, 2.0f));
        return vec3(over > 0 ? x1 - 0.030f + 0.012f * std::sin(v * 17) * over * 6 + 0.02f * ss(0, 0.05f, over) : x, kBedTop - 0.008f + seam * (over > 0 ? 0.3f : 1.0f) - over, z);
    };
    for (int a = 0; a < nx; ++a)
        for (int b = 1; b < nz; ++b) solid.add(sheet(5, 5, [&](float u, float v) { return lay((static_cast<float>(a) + u) / nx, (static_cast<float>(b) + v) / nz); }).smooth().paint(M_WOOL, cloth[rng.next() % 7] * rng.range(0.8f, 1.15f)));
    // The sheet, turned down over it.
    solid.add(sheet(90, 16, [&](float u, float v) {
        const float pull = 0.5f * std::sin(u * 41 + 6 * noise3(vec3(u * 5, v * 2, 8))) + 0.5f * std::sin(u * 23 + 7 * noise3(vec3(u * 3, v * 2, 9)));
        return lay(u, v * (1.06f + 0.10f * noise3(vec3(u * 6, 0, 5))) / nz) + vec3(0, 0.007f + 0.004f * pull * ss(0.0f, 0.5f, v), 0);
    }).smooth().paint(M_CLOTH, kLinen * 0.66f));
    pillowAt = place({kBedX, kBedTop + 0.050f, kBed0 + 0.225f}, 0.05f, vec3(1), -0.06f);
    boxAt = place({kBedX + 0.01f, kBedTop - 0.012f, kBed0 + 0.235f}, 0.0f);
    blocks.push_back({x0 - 0.1f, kBed0 - 0.2f, x1 + 0.05f, kBed1 + 0.04f});
    boxes_.push_back({{x0, 0, kBed0}, {x1, kBedTop, kBed1}, vec3(0.22f, 0.18f, 0.14f)});
    const vec3 at = vec3(pillowAt * vec4(0, 0.03f, 0, 1));
    lean("bed", at, 0.34f, 2.0f, at + vec3(0.42f, 0.66f, 0.42f));
    // The sampler, on the wall past the end of the bed, where he could see it with his head on the pillow.
    const mat4 hung = place({-kX + 0.012f, 1.42f, 0.02f}, PI / 2, vec3(1), 0, 0.012f);
    solid.add(box({0.50f, 0.42f, 0.014f}, 0.004f).paint(M_WOOD, kOld * 0.6f, 0.2f), hung);
    solid.add(box({0.44f, 0.36f, 0.004f}).paint(M_CANVAS, vec3(0.80f, 0.70f, 0.50f)), hung * place({0, 0, 0.0075f}));
    const char* const rows[] = {"yan 1   tan 2   tethera 3", "methera 4   pip 5", "sethera 6   lethera 7", "hovera 8   dovera 9", "dick 10"};
    for (int k = 0; k < 5; ++k) {
        const std::string s = rows[k];
        decals.push_back({s, hung * place({-0.0088f * static_cast<float>(s.size()), 0.098f - 0.048f * k, 0.0105f}), 0.022f, k % 2 ? vec3(0.10f, 0.13f, 0.22f) : vec3(0.34f, 0.07f, 0.05f)});
    }
    for (int k = 0; k < 22; ++k)  // a border of something with leaves
        for (float s : {-1.0f, 1.0f}) solid.add(ball(0.0046f, 6).paint(M_WOOL, k % 2 ? vec3(0.12f, 0.22f, 0.12f) : vec3(0.40f, 0.10f, 0.08f)), hung * place({-0.205f + 0.0195f * k, s * 0.163f + 0.004f * std::sin(k * 1.3f), 0.0098f}, 0, {1, 1, 0.4f}));
    for (int k = 0; k < 5; ++k) {  // sheep
        const mat4 sheep = hung * place({-0.13f + 0.065f * k, -0.135f, 0.010f}, 0, {1, 1, 0.35f});
        solid.add(ball(0.013f, 9).paint(M_WOOL, k == 4 ? vec3(0.08f) : vec3(0.75f)), sheep * place({0, 0, 0}, 0, {1.4f, 1, 1}));
        solid.add(ball(0.006f, 7).paint(M_WOOL, vec3(0.10f)), sheep * place({0.020f, 0.006f, 0}));
    }
    lean("sampler", {-kX + 0.03f, 1.42f, 0.02f}, 0.30f, 2.3f, {-kX + 0.66f, 1.45f, 0.02f});
}

void HalePlace::buildDoor() {
    Rng rng(1924);
    // The door he came in by. There was one like it in the ruin.
    for (int k = 0; k < 4; ++k) solid.add(box({0.224f, kDoorTop - 0.01f, 0.03f}, 0.004f).paint(M_PAPER, vec3(0.20f, 0.27f, 0.24f) * rng.range(0.9f, 1.05f), 0.15f).grain(Mesh::Up), place({-0.341f + 0.2275f * k, kDoorTop / 2, kZ + 0.055f}));
    for (float y : {0.38f, 1.02f, 1.62f}) solid.add(box({0.88f, 0.13f, 0.024f}, 0.004f).paint(M_PAPER, vec3(0.19f, 0.26f, 0.23f), 0.15f), place({0, y, kZ + 0.030f}));
    rod(solid, {{0.30f, 1.09f, kZ + 0.010f}, {0.49f, 1.09f, kZ + 0.010f}}, 0.0075f, M_IRON, kIron, 0.3f);
    block(solid, {0.31f, 0.96f, kZ + 0.008f}, {0.345f, 1.16f, kZ + 0.018f}, M_IRON, kIron, 0.3f, 0.003f);
    for (float x : {-kDoorHalf - 0.055f, kDoorHalf + 0.055f}) block(solid, {x - 0.055f, 0, kZ - 0.026f}, {x + 0.055f, kDoorTop + 0.02f, kZ + 0.06f}, M_PAPER, kTrim * 1.25f, 0.1f, 0.004f);
    block(solid, {-kDoorHalf - 0.12f, kDoorTop, kZ - 0.030f}, {kDoorHalf + 0.12f, kDoorTop + 0.12f, kZ + 0.05f}, M_PAPER, kTrim * 1.2f, 0.1f, 0.004f);
    look("door", {0.1f, 1.15f, kZ}, 0.42f, 1.5f);
    // One notch a year, on the post, and a word beside the ones that mattered.
    const struct { float y; const char* word; } marks[] = {{0.745f, "yan"}, {0.850f, "tan"}, {0.930f, "tethera"}, {0.995f, "methera"}, {1.055f, "pip"}, {1.110f, "sethera"}, {1.165f, "lethera"}};
    for (const auto& m : marks) {
        block(solid, {-kDoorHalf - 0.108f, m.y - 0.0016f, kZ - 0.0275f}, {-kDoorHalf - 0.060f, m.y + 0.0016f, kZ - 0.0255f}, M_WOOD, vec3(0.95f, 0.72f, 0.46f));
        decals.push_back({m.word, place({-kDoorHalf - 0.004f, m.y + 0.004f, kZ - 0.0272f}, PI), 0.0145f, vec3(0.03f), Face::Edith});
    }
    lean("marks", {-kDoorHalf - 0.055f, 1.04f, kZ - 0.03f}, 0.26f, 1.9f, {-kDoorHalf + 0.10f, 1.16f, kZ - 0.62f});
    // A dog's collar, that nobody has had the heart to put away.
    const vec3 nail(0.86f, 1.46f, kZ);
    rod(solid, {nail + vec3(0, 0, 0.01f), nail + vec3(0, 0.004f, -0.035f)}, 0.0028f, M_IRON, kIron, 0, 6);
    solid.add(sheet(48, 4, [&](float u, float v) {
        const float a = u * 2 * PI;
        return nail + vec3(0.050f * std::sin(a), -0.072f + 0.075f * std::cos(a) - 0.004f * std::sin(2 * a), -0.008f - 0.024f * v);
    }).smooth().paint(M_LEATHER, vec3(0.42f, 0.22f, 0.12f), 0.3f));
    solid.add(sheet(48, 4, [&](float u, float v) {
        const float a = -u * 2 * PI;
        return nail + vec3(0.047f * std::sin(a), -0.072f + 0.072f * std::cos(a) + 0.004f * std::sin(2 * a), -0.008f - 0.024f * v);
    }).smooth().paint(M_LEATHER, vec3(0.30f, 0.16f, 0.09f), 0.1f));
    solid.add(lathe({{0.0f, 0.0022f}, {0.0185f, 0.0022f}, {0.0195f, 0.0f}}, 24).paint(M_LEAD, vec3(1.1f, 0.82f, 0.38f), 0.3f), glm::translate(mat4(1), nail + vec3(0, -0.170f, -0.0185f)) * glm::rotate(mat4(1), -PI / 2, vec3(1, 0, 0)));
    decals.push_back({"TIGE", place(nail + vec3(0.0128f, -0.1735f, -0.0212f), PI), 0.0085f, vec3(0.03f)});
    lean("collar", nail + vec3(0, -0.12f, -0.02f), 0.22f, 1.9f, nail + vec3(-0.10f, -0.04f, -0.46f));
    // Pegs on the other side: hers, and below them his.
    block(solid, {-1.30f, 1.60f, kZ - 0.022f}, {-0.72f, 1.68f, kZ}, M_PAPER, kTrim * 1.1f, 0.1f, 0.004f);
    for (float x : {-1.22f, -1.01f, -0.80f}) rod(solid, {{x, 1.64f, kZ - 0.01f}, {x, 1.655f, kZ - 0.085f}}, 0.009f, M_WOOD, kPine * 0.6f);
    const Mesh shawl = coat(Coat::Wool, vec3(0.24f, 0.21f, 0.26f), 8);
    solid.add(shawl, place({-1.17f, 1.64f, kZ - 0.075f}, PI, vec3(0.80f, 0.86f, 0.75f)));
    // His is the small one, and it is brushed.
    solid.add(coat(Coat::Child, vec3(0.20f, 0.16f, 0.10f), 12), place({-0.815f, 1.64f, kZ - 0.070f}, PI + 0.06f, vec3(0.56f, 0.60f, 0.62f)));
    solid.add(knitCap(vec3(0.30f, 0.07f, 0.06f), 9), place({-0.80f, 1.652f, kZ - 0.115f}, PI, vec3(0.80f)));
    solid.add(boots(vec3(0.085f, 0.065f, 0.055f), 4), place({-1.16f, 0, kZ - 0.15f}, PI + 0.15f, vec3(0.82f)));
    solid.add(boots(vec3(0.13f, 0.085f, 0.060f), 7), place({-0.80f, 0, kZ - 0.13f}, PI - 0.1f, vec3(0.54f)));
    blocks.push_back({-1.42f, kZ - 0.24f, -0.68f, kZ + 0.1f});
    // One case, packed, with a string round it. There is not a second one.
    {
        const mat4 at = place({1.16f, 0.17f, kZ - 0.155f}, 0.08f, vec3(1), -PI / 2 + 0.10f);
        solid.add(suitcase({0.46f, 0.15f, 0.32f}, vec3(0.23f, 0.135f, 0.075f), 6), at);
        const vec3 tie(1.30f, 0.352f, kZ - 0.17f);
        solid.add(box({0.075f, 0.042f, 0.0012f}).paint(M_PAPER, vec3(0.62f, 0.53f, 0.36f)), place(tie + vec3(-0.02f, -0.075f, -0.078f), PI + 0.1f, vec3(1), 0.1f, 0.25f));
        decals.push_back({"W. Hale", place(tie + vec3(-0.02f, -0.075f, -0.0790f), PI + 0.1f, vec3(1), 0.1f, 0.25f) * place({-0.030f, -0.007f, 0}), 0.019f, vec3(0.03f), Face::Edith});
        rod(solid, {tie + vec3(0, -0.01f, -0.02f), tie + vec3(-0.004f, -0.045f, -0.080f)}, 0.0012f, M_CANVAS, vec3(0.6f), 0, 5);
        blocks.push_back({0.88f, kZ - 0.30f, 1.44f, kZ + 0.1f});
    }
}

void HalePlace::buildDresser() {
    Rng rng(1850);
    const float x1 = kX - 0.02f, x0 = x1 - 0.44f, z0 = -1.88f, z1 = -0.66f;
    const vec3 wood = kPine * 0.58f;
    block(solid, {x0, 0.06f, z0}, {x1, 0.84f, z1}, M_WOOD, wood, 0.2f, 0.005f);
    solid.add(box({0.48f, 0.03f, z1 - z0 + 0.05f}, 0.006f).paint(M_WOOD, wood * 1.15f, 0.25f).grain(Mesh::Deep), place({x0 + 0.21f, 0.855f, (z0 + z1) / 2}));
    for (int k = 0; k < 2; ++k) {
        const float z = z0 + 0.32f + 0.58f * k;
        block(solid, {x0 - 0.014f, 0.66f, z - 0.26f}, {x0, 0.81f, z + 0.26f}, M_WOOD, wood * 1.08f, 0.2f, 0.005f);
        block(solid, {x0 - 0.012f, 0.10f, z - 0.26f}, {x0, 0.62f, z + 0.26f}, M_WOOD, wood * 1.02f, 0.2f, 0.005f);
        for (float y : {0.735f, 0.50f}) solid.add(ball(0.015f, 12).paint(M_WOOD, wood * 0.7f, 0.3f), place({x0 - 0.030f, y, z + (y < 0.6f ? 0.20f : 0.0f)}));
    }
    for (float z : {z0, z1}) slab(solid, {x1 - 0.22f, 0.87f, z}, {0.22f, 0, 0}, {0, 1.05f, 0}, 0.022f, M_WOOD, wood * 0.95f, 0.2f);
    for (float y : {1.20f, 1.52f, 1.90f}) solid.add(box({0.22f, 0.02f, z1 - z0}, 0.003f).paint(M_WOOD, wood, 0.2f).grain(Mesh::Deep), place({x1 - 0.11f, y, (z0 + z1) / 2}));
    slab(solid, {x1 - 0.006f, 0.87f, z0}, {0, 0, z1 - z0}, {0, 1.03f, 0}, 0.012f, M_WOOD, wood * 0.8f, 0.1f);
    for (int k = 0; k < 5; ++k)
        for (float y : {1.21f, 1.53f}) {  // standing up, to be looked at
            if (y > 1.5f && k == 3) continue;
            solid.add(plate(y > 1.5f ? 0.105f : 0.118f), glm::translate(mat4(1), vec3(x1 - 0.055f, y + (y > 1.5f ? 0.104f : 0.117f), z0 + 0.135f + 0.237f * k)) * glm::rotate(mat4(1), PI / 2 - 0.16f, vec3(0, 0, 1)));
        }
    for (int k = 0; k < 4; ++k) solid.add(mug(), place({x1 - 0.15f, 0.871f, z0 + 0.12f + 0.12f * k}, rng.range(0, 6)));
    solid.add(crock(0.095f, 0.24f, vec3(0.50f, 0.46f, 0.38f)), place({x0 + 0.20f, 0.871f, z1 - 0.18f}));
    solid.add(crock(0.070f, 0.17f, vec3(0.30f, 0.19f, 0.11f)), place({x0 + 0.16f, 0.871f, z1 - 0.38f}));
    solid.add(rag(vec3(0.60f, 0.56f, 0.46f), 4, 0.24f), place({x0 + 0.14f, 0.871f, z0 + 0.62f}, 0.6f));
    for (int k = 0; k < 3; ++k) solid.add(crock(0.040f, 0.11f + 0.02f * k, vec3(0.40f, 0.30f, 0.20f)), place({x1 - 0.10f, 1.911f, z0 + 0.3f + 0.26f * k}));
    blocks.push_back({x0 - 0.02f, z0 - 0.02f, kX + 0.2f, z1 + 0.02f});
    boxes_.push_back({{x0, 0, z0}, {x1, 0.87f, z1}, vec3(0.20f, 0.14f, 0.09f)});
}

void HalePlace::buildThings() {
    Rng rng(1926);
    // The lamp in the window, and what it stands on.
    {
        const vec3 at(kPaneX + 0.05f, kPane0, kZ - 0.055f);
        solid.add(lathe({{0.0f, 0.130f}, {0.016f, 0.130f}, {0.020f, 0.118f}, {0.050f, 0.100f}, {0.056f, 0.072f}, {0.040f, 0.040f}, {0.018f, 0.030f}, {0.022f, 0.018f}, {0.058f, 0.008f}, {0.060f, 0.0f}, {0.0f, 0.0f}}, 36).paint(M_LEAD, vec3(0.95f, 0.70f, 0.32f), 0.35f), place(at));
        solid.add(lathe({{0.0f, 0.152f}, {0.010f, 0.152f}, {0.024f, 0.146f}, {0.026f, 0.132f}, {0.0f, 0.130f}}, 24).paint(M_LEAD, vec3(0.75f, 0.55f, 0.25f), 0.3f), place(at));
        solid.add(lathe({{0.0f, 0.062f}, {0.0030f, 0.044f}, {0.0085f, 0.022f}, {0.0105f, 0.010f}, {0.0075f, 0.001f}, {0.0f, 0.0f}}, 16).paint(M_GLOW, vec3(1.0f, 0.64f, 0.27f), 0.48f), place(at + vec3(0, 0.154f, 0)));
        wick = at + vec3(0, 0.176f, 0);
        look("window", {-kPaneX, 1.42f, kZ + 0.05f}, 0.48f, 2.2f);
    }
    // Rags, plaited and wound: a rug to lie on and look at the fire.
    {
        const vec3 rags[] = {{0.36f, 0.12f, 0.10f}, {0.18f, 0.20f, 0.26f}, {0.52f, 0.46f, 0.36f}, {0.24f, 0.20f, 0.15f}, {0.30f, 0.32f, 0.24f}, {0.46f, 0.30f, 0.16f}};
        Mesh m = sheet(120, 96, [](float u, float v) {
            const float a = -u * 2 * PI, r = 0.02f + 0.98f * v, ring = std::abs(std::sin(v * 19 * PI));
            return vec3(0.86f * r * std::cos(a), 0.004f + 0.009f * std::sqrt(ring) * (0.85f + 0.15f * std::sin(a * 60 * r)) * ss(1.0f, 0.985f, v), 0.52f * r * std::sin(a));
        }).smooth().paint(M_WOOL);
        for (Vertex& v : m.v) {
            const float r = glm::length(vec2(v.p.x / 0.86f, v.p.z / 0.52f)), a = std::atan2(v.p.z, v.p.x);
            const int ring = static_cast<int>(glm::clamp((r - 0.02f) / 0.98f, 0.0f, 0.999f) * 19);
            v.tint = vec4(rags[(ring * 5 + (static_cast<int>(3 + 1.6f * a + ring * 0.7f) & 1)) % 6] * (0.8f + 0.3f * noise3(v.p * 9.0f)), 0);
        }
        solid.add(m, place({0.02f, 0, -0.86f}, 0.03f));
    }
    // Her chair, turned to the fire. It has not quite stopped.
    {
        chairAt = {-0.98f, 0, -0.72f};
        Mesh m;
        const vec3 wood = kPine * 0.50f;
        for (float s : {-1.0f, 1.0f}) {
            std::vector<vec3> foot;
            for (int k = 0; k <= 14; ++k) {
                const float z = -0.42f + 0.84f * k / 14;
                foot.push_back({0.22f * s, 0.018f + 0.40f * z * z, z});
            }
            rod(m, foot, 0.014f, M_WOOD, wood, 0.25f);
            rod(m, {{0.22f * s, 0.03f, -0.17f}, {0.20f * s, 0.40f, -0.19f}, {0.235f * s, 0.62f, -0.18f}}, 0.013f, M_WOOD, wood, 0.25f);
            rod(m, {{0.22f * s, 0.04f, 0.20f}, {0.195f * s, 0.40f, 0.19f}, {0.20f * s, 0.75f, 0.25f}, {0.205f * s, 1.10f, 0.34f}}, 0.014f, M_WOOD, wood, 0.25f);
            rod(m, {{0.235f * s, 0.62f, -0.24f}, {0.24f * s, 0.63f, 0.0f}, {0.20f * s, 0.64f, 0.22f}}, 0.016f, M_WOOD, wood, 0.3f);
        }
        m.add(cushion({0.44f, 0.035f, 0.42f}, 0.012f, -0.006f).paint(M_WOOD, wood * 1.1f, 0.3f), place({0, 0.415f, 0}));
        for (float y : {0.98f, 0.62f}) slab(m, {-0.20f, y, 0.225f + 0.28f * (y - 0.62f)}, {0.40f, 0, 0}, {0, 0.10f, 0.022f}, 0.014f, M_WOOD, wood, 0.25f);
        for (int k = -2; k <= 2; ++k) rod(m, {{0.075f * k, 0.42f, 0.185f}, {0.075f * k, 1.0f, 0.325f}}, 0.0065f, M_WOOD, wood, 0.25f);
        m.add(cushion({0.36f, 0.06f, 0.34f}, 0.028f, 0.012f).paint(M_WOOL, vec3(0.28f, 0.12f, 0.10f)), place({0, 0.455f, -0.01f}));
        // A small sock with a needle in it.
        m.add(sculpt([](vec3 p) { return smin(sdCapsule(p, {0, 0, 0}, {0, 0, 0.095f}, 0.024f, 0.022f), sdCapsule(p, {0, 0, 0.0f}, {0.072f, 0, -0.012f}, 0.023f, 0.018f), 0.012f) + 0.0012f * std::sin(p.z * 700) ; }, vec3(-0.03f, -0.03f, -0.045f), vec3(0.10f, 0.03f, 0.125f), 0.004f).paint(M_KNIT, vec3(0.42f, 0.40f, 0.36f)), place({0.03f, 0.500f, -0.03f}, 0.7f, {1, 0.55f, 1}));
        rod(m, {{0.02f, 0.515f, -0.03f}, {0.075f, 0.530f, 0.015f}}, 0.0009f, M_STEEL, vec3(1), 0.4f, 5);
        props[Chair] = m;
        blocks.push_back({chairAt.x - 0.30f, chairAt.z - 0.36f, chairAt.x + 0.30f, chairAt.z + 0.42f});
        look("chair", chairAt + vec3(0, 0.55f, 0), 0.34f, 2.1f);
    }
    // Under the other window: a box for blankets, and on it a truck he was let have for the last night.
    {
        const float x0 = -2.45f, x1 = -1.52f, z0 = kZ - 0.50f, z1 = kZ - 0.05f;
        for (int k = 0; k < 3; ++k) slab(solid, {x0, 0.03f + 0.135f * k, z0}, {x1 - x0, 0, 0}, {0, 0.132f, 0}, 0.02f, M_WOOD, kPine * (0.50f + 0.03f * k), 0.15f);
        for (float x : {x0, x1}) slab(solid, {x, 0.03f, z0}, {0, 0, z1 - z0}, {0, 0.40f, 0}, 0.02f, M_WOOD, kPine * 0.5f, 0.15f);
        solid.add(box({x1 - x0 + 0.05f, 0.026f, z1 - z0 + 0.04f}, 0.005f).paint(M_WOOD, kPine * 0.56f, 0.2f).grain(Mesh::Across), place({(x0 + x1) / 2, 0.448f, (z0 + z1) / 2}));
        blocks.push_back({x0 - 0.02f, z0 - 0.02f, x1 + 0.02f, kZ + 0.1f});
        boxes_.push_back({{x0, 0, z0}, {x1, 0.46f, z1}, vec3(0.20f, 0.14f, 0.09f)});
        const mat4 at = place({-1.92f, 0.461f, kZ - 0.28f}, 0.5f);
        solid.add(box({0.20f, 0.030f, 0.085f}, 0.004f).paint(M_WOOD, vec3(0.50f, 0.14f, 0.10f), 0.2f), at * place({0, 0.042f, 0}));
        solid.add(box({0.060f, 0.060f, 0.078f}, 0.006f).paint(M_WOOD, vec3(0.50f, 0.14f, 0.10f), 0.2f), at * place({0.055f, 0.085f, 0}));
        for (float x : {-0.065f, 0.065f})
            for (float z : {-0.048f, 0.048f}) solid.add(lathe({{0.0f, 0.006f}, {0.021f, 0.006f}, {0.022f, 0.0f}, {0.021f, -0.006f}, {0.0f, -0.006f}}, 20).paint(M_WOOD, kOld * 0.5f, 0.2f), at * place({x, 0.022f, z}, 0, vec3(1), PI / 2));
        for (int k = 0; k < 5; ++k) solid.add(box({0.028f, 0.022f, 0.030f}, 0.003f).paint(M_WOOD, kPine * (0.5f + 0.1f * (k % 3)), 0.1f), at * place({-0.075f + 0.032f * (k % 3), 0.068f + 0.022f * (k / 3), 0.012f * (k % 2) - 0.012f}, 0.3f * k));
    }
    // What goes on along the walls: where they washed, what day it was, and what she meant to plant.
    solid.add(washstand(5), place({-kX + 0.02f, 0, 1.22f}, PI / 2));
    solid.add(mirror(0.26f, 0.34f), place({-kX + 0.004f, 1.52f, 1.24f}, PI / 2));
    blocks.push_back({-kX - 0.2f, 0.80f, -kX + 0.50f, 1.64f});
    boxes_.push_back({{-kX, 0, 0.84f}, {-kX + 0.44f, 0.75f, 1.60f}, vec3(0.20f, 0.14f, 0.09f)});
    pin("october", {-kX + 0.003f, 1.45f, 0.60f}, PI / 2, 0.27f, 0.010f, 0.01f);
    lean("calendar", {-kX + 0.02f, 1.45f, 0.60f}, 0.20f, 2.0f, {-kX + 0.50f, 1.45f, 0.60f});
    pin("seeds", {1.55f, 1.27f, -kZ + 0.0245f}, 0, 0.125f, 0.004f, -0.04f);
    // Her work basket. The wool is the color of the sock.
    {
        const vec3 at(-1.40f, 0, -0.42f);
        solid.add(basket(3), place(at, 0.5f, vec3(0.86f)));
        const vec3 wools[] = {{0.42f, 0.40f, 0.34f}, {0.30f, 0.08f, 0.07f}, {0.12f, 0.15f, 0.22f}};
        for (int k = 0; k < 3; ++k) {
            const vec3 c = at + vec3(-0.07f + 0.075f * k, 0.155f + 0.012f * (k % 2), 0.02f * (k - 1));
            solid.add(ball(0.040f, 14).paint(M_KNIT, wools[k]), place(c));
            for (int t = 0; t < 7; ++t) {
                std::vector<vec3> turn;
                const vec3 axis = glm::normalize(vec3(noise3(vec3(t * 2.3f, k, 1)), noise3(vec3(k, t * 1.7f, 5)), 0.3f)), u = glm::normalize(glm::cross(axis, vec3(0.3f, 1, 0.2f))), w = glm::cross(axis, u);
                for (int j = 0; j <= 16; ++j) turn.push_back(c + 0.0405f * (u * std::cos(j * PI / 8) + w * std::sin(j * PI / 8)));
                solid.add(tube(turn, {0.0022f}, 5, false).paint(M_KNIT, wools[k] * 1.15f));
            }
        }
        for (float s : {-1.0f, 1.0f}) rod(solid, {at + vec3(0.02f, 0.15f, 0.02f), at + vec3(0.09f + 0.05f * s, 0.30f, 0.05f * s)}, 0.0016f, M_STEEL, vec3(0.9f), 0.2f, 6);
        pillars.push_back({at.x, at.z, 0.20f});
    }
    // By the dresser: the churn, a pail, and a sack that has been got at.
    solid.add(churn(), place({2.76f, 0, -0.40f}, 0.4f, vec3(0.92f)));
    solid.add(bucket(vec3(0.42f, 0.42f, 0.40f)), place({2.44f, 0, -0.42f}, 1.1f));
    blocks.push_back({2.26f, -0.66f, kX + 0.2f, -0.20f});
    // A shelf for what there was to read, and a lantern on a nail for the barn.
    {
        const float y = 1.66f, z = kBed1 - 0.55f;
        solid.add(box({0.17f, 0.020f, 0.62f}, 0.003f).paint(M_WOOD, kPine * 0.45f, 0.2f).grain(Mesh::Deep), place({-kX + 0.085f, y, z}));
        for (float s : {-0.26f, 0.26f}) block(solid, {-kX, y - 0.12f, z + s - 0.010f}, {-kX + 0.12f, y - 0.010f, z + s + 0.010f}, M_WOOD, kPine * 0.42f, 0.2f, 0.004f);
        solid.add(books(0.34f, 0.19f, 41), place({-kX + 0.035f, y + 0.011f, z + 0.29f}, PI / 2));
        solid.add(crockery(1, 4), place({-kX + 0.09f, y + 0.010f, z - 0.20f}, 0.4f, vec3(0.7f)));
        rod(solid, {{2.42f, 1.86f, kZ}, {2.42f, 1.868f, kZ - 0.075f}}, 0.004f, M_IRON, kIron, 0, 6);
        solid.add(lantern(vec3(0.16f, 0.15f, 0.14f)), place({2.42f, 1.505f, kZ - 0.085f}, 0.5f));
    }
    // Hung from the beams to dry.
    for (int k = 0; k < 6; ++k) {
        const vec3 at(0.55f + 0.37f * k, kHigh - 0.205f, 0.20f + 0.02f * (k % 2));
        rod(solid, {at + vec3(0, 0.02f, 0), at - vec3(0, 0.07f, 0)}, 0.0016f, M_CANVAS, vec3(0.6f), 0, 5);
        for (int s = 0; s < 16; ++s) {
            const float a = rng.range(0, 2 * PI), out = rng.range(0.02f, 0.07f), len = rng.range(0.16f, 0.30f);
            const vec3 to = at + vec3(out * std::cos(a), -0.07f - len, out * std::sin(a));
            solid.add(ribbon({at - vec3(0, 0.05f, 0), glm::mix(at, to, 0.55f) + vec3(0.004f), to}, rng.range(0.006f, 0.016f), {std::sin(a), 0, -std::cos(a)}, rng.next()).paint(M_WEED, k % 3 == 1 ? vec3(0.62f, 0.44f, 0.26f) : vec3(0.42f, 0.46f, 0.26f)));
        }
    }
    rod(solid, {{2.22f, 0.10f, -kZ + 0.14f}, {2.30f, 1.36f, -kZ + 0.045f}}, 0.011f, M_WOOD, kPine * 0.7f);
    solid.add(lathe({{0.0f, 0.24f}, {0.022f, 0.24f}, {0.035f, 0.15f}, {0.085f, 0.0f}, {0.0f, 0.0f}}, 24).paint(M_CANVAS, vec3(0.62f, 0.48f, 0.26f)), place({2.215f, 0.0f, -kZ + 0.15f}, 0, {1.4f, 1, 0.6f}));
}

// ---------------------------------------------------------------- the lake

void HalePlace::buildOutside() {
    Rng rng(1888);
    terrain = sheet(80, 80, [](float u, float v) {
        const vec2 p(glm::mix(-34.0f, 34.0f, v), glm::mix(kZ + 0.21f, 60.0f, u));
        return vec3(p.x, lie(p), p.y);
    });
    terrain.paint(M_SILT, vec3(0.8f), 0.4f);
    solid.add(stoneBlock({1.5f, 0.24f, 0.60f}, 0.12f, 0.018f, 91, 9).paint(M_STONE, vec3(0.95f), 0.6f), place({0, -0.16f, kZ + 0.52f}));
    for (int k = 0; k < 150; ++k) {  // the road, with weed standing up along both sides of it
        const float z = rng.range(3.4f, 16.0f), side = rng.f() < 0.5f ? -1.0f : 1.0f, x = side * rng.range(1.6f, 5.5f);
        const vec3 p(x, lie({x, z}) - 0.05f, z);
        const float len = rng.range(0.4f, 1.9f), lean = rng.range(0.1f, 0.4f);
        solid.add(ribbon({p, p + vec3(lean * 0.2f, len * 0.35f, 0), p + vec3(lean * 0.6f, len * 0.7f, 0.05f), p + vec3(lean * 1.2f, len, 0.1f)}, rng.range(0.03f, 0.08f), {1, 0, 0}, rng.next()).paint(M_WEED, vec3(0.7f, 0.9f, 0.7f), 0.8f));
    }
    for (vec3 t : {vec3(-4.6f, 9.5f, 0.30f), vec3(5.4f, 12.5f, 0.34f), vec3(-9.0f, 19.0f, 0.38f)}) drownedTree(solid, {t.x, lie({t.x, t.y}) - 0.3f, t.y}, glm::normalize(vec3(rng.range(-0.1f, 0.1f), 1, 0.05f)), t.z, t.z * 8.0f, 4, rng.next());
    // The meetinghouse, from behind, and every lamp in Harken.
    solid.add(house({9.5f, 13.5f, 5.2f, 3.6f, 0.0f, 0.0f, 3, 12.5f, vec3(1.0f)}, 60), place({-2.6f, lie({-2.6f, 40}) - 0.3f, 40}, 0.0f));
    for (vec3 h : {vec3(9, 26, 0.3f), vec3(-14, 34, -0.4f), vec3(16, 44, 0.7f)}) solid.add(house({6.5f, 7.5f, 3.0f, 2.4f, 0.0f, 0.0f, 3, 0, vec3(0.9f)}, 61 + static_cast<uint32_t>(h.y)), place({h.x, lie({h.x, h.y}) - 0.3f, h.y}, h.z));
    for (vec3 w : {vec3(7.6f, 1.6f, 22.2f), vec3(10.2f, 1.6f, 22.0f), vec3(-12.4f, 1.6f, 30.2f), vec3(-15.2f, 1.7f, 30.6f), vec3(-5.0f, 2.6f, 33.2f), vec3(-0.6f, 2.6f, 33.2f), vec3(14.0f, 1.6f, 40), vec3(4.5f, 1.4f, 52), vec3(-9, 1.4f, 55), vec3(9.5f, 1.4f, 58)}) lights.push_back({w.x, lie({w.x, w.z}) + w.y, w.z, 0});
}

// ---------------------------------------------------------------- what moves

void HalePlace::buildLoose() {
    props[Pillow] = pillow({0.55f, 0.36f}, 0.150f).paint(M_CLOTH, kLinen * 0.64f);
    // Made for him, by somebody who made boxes. x: along the pegs; its middle on the bed at the origin.
    const vec3 cherry(0.66f, 0.34f, 0.20f);
    Mesh& b = props[Box];
    const float hx = 0.155f, hz = 0.085f, t = 0.008f, h = 0.080f;
    block(b, {-hx, 0.004f, -hz}, {hx, 0.011f, hz}, M_VARNISH, cherry * 0.8f, 0.3f);
    for (float x : {-hx + t / 2, hx - t / 2}) block(b, {x - t / 2, 0, -hz}, {x + t / 2, h, hz}, M_VARNISH, cherry, 0.3f, 0.0015f);
    for (float z : {-hz + t / 2, hz - t / 2}) block(b, {-hx, 0, z - t / 2}, {hx, h, z + t / 2}, M_VARNISH, cherry * 0.95f, 0.3f, 0.0015f);
    lid = place({0, h, -hz});
    Mesh& l = props[BoxLid];  // hinge at the origin, toward +z
    block(l, {-hx - 0.004f, 0, -0.002f}, {hx + 0.004f, 0.009f, 2 * hz + 0.004f}, M_VARNISH, cherry * 1.05f, 0.35f, 0.002f);
    block(l, {-hx + 0.012f, 0.0088f, hz + 0.024f}, {hx - 0.012f, 0.0094f, hz + 0.048f}, M_VARNISH, cherry * 0.55f, 0.2f);
    Rng rng(6057);
    const int words[3][7] = {{4, 3, 4, 7, 0, 0, 0}, {3, 5, 3, 3, 0, 0, 0}, {3, 3, 2, 3, 2, 2, 0}};
    for (int r = 0; r < 3; ++r) {  // burned in with a hot wire: too small to read from across the bed
        float x = -0.112f + 0.012f * r;
        for (int w : words[r]) {
            std::vector<vec3> way;
            for (int k = 0; k <= w * 2; ++k) way.push_back({x + 0.0046f * k, 0.0092f, 0.030f + 0.020f * r + (k % 2 ? -0.0034f : 0.0030f) * rng.range(0.6f, 1.4f)});
            if (w) rod(l, way, 0.0009f, M_WOOD, vec3(0.05f, 0.03f, 0.02f), 0, 4), x += 0.0046f * w * 2 + 0.011f;
        }
    }
    for (int k = 0; k < kPegs; ++k) props[Peg + static_cast<size_t>(k)] = lathe({{0.0f, 0.0f}, {0.0046f, -0.0007f}, {0.0060f, -0.0030f}, {0.0060f, -0.024f}, {0.0f, -0.024f}}, 14).paint(M_WOOD, kPine * (k % 5 == 4 ? 0.55f : 0.95f), 0.3f);
    // The letter, folded once in it.
    props[Letter] = spread({0.215f, 0.135f}, 14, [](vec2 q) { return 0.016f + 0.006f * std::abs(q.y) * 8 * 0.4f + 0.002f * noise3(vec3(q * 18.0f, 4)); }).paint(M_PAPER, vec3(0.82f, 0.74f, 0.56f));
    Mesh back = props[Letter];
    std::reverse(back.i.begin(), back.i.end());
    for (Vertex& v : back.v) v.n = -v.n;
    props[Letter].add(back);
    props[Plate] = plate(0.098f);
    // The fire: sheets of it, one behind another, that the shader sets alight.
    const struct { float z, wide, tall; } sheets[] = {{-0.095f, 0.36f, 0.54f}, {-0.050f, 0.32f, 0.46f}, {-0.005f, 0.27f, 0.36f}, {0.035f, 0.19f, 0.25f}};
    for (const auto& s : sheets) {
        Mesh m;
        for (vec2 c : {vec2(-1, 0), vec2(1, 0), vec2(1, 1), vec2(-1, 1)}) m.v.push_back({vec3(c.x * s.wide * 1.15f, c.y * s.tall * 1.25f, s.z), vec3(0, 0, 1), vec4(s.wide * 3, s.wide, s.tall, 0), static_cast<float>(M_FLAME)});
        m.i = {0, 1, 2, 0, 2, 3};
        props[Flame].add(m);
    }
    for (size_t which : {static_cast<size_t>(Dust), static_cast<size_t>(Dust2)}) {
        Mesh d;
        Rng fall(static_cast<uint32_t>(500 + which));
        for (int k = 0; k < 420; ++k) {
            const mat4 at = place({fall.range(-kX, kX), fall.range(0.05f, kHigh), fall.range(kFace, kZ)}, fall.range(0, 6), vec3(fall.range(0.0008f, 0.0020f)), fall.range(0, 6), fall.range(0, 6));
            Mesh flake;
            for (vec2 c : {vec2(-1, -0.7f), vec2(1, -0.9f), vec2(0.8f, 0.9f), vec2(-0.7f, 1)}) flake.v.push_back({vec3(c, 0), vec3(0, 0, 1)});
            flake.i = {0, 1, 2, 0, 2, 3};
            d.add(flake.paint(M_CONCRETE, vec3(1.2f, 1.1f, 0.9f), 0), at);
        }
        props[which] = d;
    }
}

// ---------------------------------------------------------------- where he can go

vec2 HalePlace::walk(vec2 from, vec2 to, float r) const {
    const vec2 lo(-kX + r, -kZ + r), hi(kX - r, kZ - r);
    vec2 p = to;
    for (int pass = 0; pass < 3; ++pass) p = glm::clamp(around(p, r), lo, hi);
    return glm::distance(p, around(p, r)) > 0.01f ? from : p;
}

Hit HalePlace::cast(vec3 o, vec3 d) const {
    Hit h{40.0f, o + d * 40.0f, -d, vec3(0.05f)};
    const auto take = [&](float t, vec3 n, vec3 albedo) {
        if (t > 0.05f && t < h.distance) h = {t, o + d * t, n, albedo};
    };
    const vec3 inv = 1.0f / (d + vec3(1e-6f));
    for (const Solid& s : boxes_) {
        const vec3 a = (s.lo - o) * inv, b = (s.hi - o) * inv, n = glm::min(a, b), f = glm::max(a, b);
        const float enter = std::max(n.x, std::max(n.y, n.z)), leave = std::min(f.x, std::min(f.y, f.z));
        if (enter > leave || enter < 0) continue;
        vec3 face(0);
        const int axis = n.x == enter ? 0 : n.y == enter ? 1 : 2;
        face[axis] = d[axis] > 0 ? -1.0f : 1.0f;
        take(enter, face, s.albedo);
    }
    for (int axis = 0; axis < 3; ++axis) {
        const vec3 lo(-kX, 0, -kZ), hi(kX, kHigh, kZ);
        const float t = ((d[axis] > 0 ? hi : lo)[axis] - o[axis]) * inv[axis];
        const vec3 p = o + d * t;
        vec3 n(0);
        n[axis] = d[axis] > 0 ? -1.0f : 1.0f;
        bool out = false;
        if (axis == 2 && d.z > 0)
            for (const vec4& w : panes_) out |= p.x > w.x && p.x < w.z && p.y > w.y && p.y < w.w;
        if (!out) take(t, n, axis == 1 ? vec3(0.26f, 0.18f, 0.11f) : p.y > 0.9f ? vec3(0.42f, 0.36f, 0.27f) : vec3(0.10f, 0.13f, 0.11f));
    }
    return h;
}
