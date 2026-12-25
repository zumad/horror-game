#include "school_world.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <string>
#include <utility>

#include <glm/gtc/matrix_transform.hpp>

#include "clutter.h"
#include "barriers.h"
#include "furniture.h"
#include "household.h"
#include "ruins.h"
#include "util.h"
#include "wellhouse_world.h"

using glm::mat4;
using glm::vec2;
using glm::vec3;
using glm::vec4;
using P = SchoolPlace;

namespace {
constexpr float PI = 3.14159265f;
const vec3 kBrass(1.55f, 1.12f, 0.48f), kIron(0.62f, 0.56f, 0.52f), kOak(0.92f, 0.62f, 0.36f), kChalk(1.35f, 1.35f, 1.30f);
const vec3 kPaint(1.30f, 1.26f, 1.14f);

float bell(float x) { return std::exp(-x * x); }

// The hill, and the shelf the school stands on.
float lie(vec2 p) {
    const float path = 1 - ss(8, 22, std::abs(p.x));
    const float hill = -0.34f - 0.088f * (p.y - 5.2f) - 0.02f * ss(-8, -20, p.y) * (p.y + 8);
    float h = glm::mix(broadGround({p.x * 0.8f, p.y - 90}) - broadGround({0, -90}) - 0.34f - 0.060f * p.y * (1 - ss(18, 50, std::abs(p.x))), hill, path);
    const float off = std::max(std::abs(p.x) - P::kX, std::max(P::kBack - p.y, p.y - P::kFront));
    h = glm::mix(-0.30f, h, ss(0.5f, 3.4f, off));  // cut level for it, a hundred years ago
    return h;
}

// Letters the way a draftsman makes them: single strokes in a box 1 high.
struct Glyph { float wide; std::vector<std::vector<vec2>> strokes; };
const Glyph& glyph(char c) {
    const auto arc = [](vec2 o, vec2 r, float from, float to) {
        std::vector<vec2> out;
        for (int k = 0; k <= 12; ++k) {
            const float a = glm::radians(glm::mix(from, to, k / 12.0f));
            out.push_back(o + r * vec2(std::cos(a), std::sin(a)));
        }
        return out;
    };
    const auto then = [](std::vector<vec2> a, const std::vector<vec2>& b) { return a.insert(a.end(), b.begin(), b.end()), a; };
    static const std::map<char, Glyph> all = {
        {'A', {0.70f, {{{0.0f, 0}, {0.35f, 1}}, {{0.35f, 1}, {0.70f, 0}}, {{0.12f, 0.36f}, {0.58f, 0.36f}}}}},
        {'C', {0.68f, {arc({0.38f, 0.5f}, {0.38f, 0.5f}, 48, 312)}}},
        {'D', {0.66f, {{{0, 0}, {0, 1}}, then(then({{0, 1}}, arc({0.26f, 0.5f}, {0.40f, 0.5f}, 90, -90)), {{0, 0}})}}},
        {'E', {0.54f, {{{0, 1}, {0, 0}}, {{0, 1}, {0.54f, 1}}, {{0, 0.52f}, {0.44f, 0.52f}}, {{0, 0}, {0.54f, 0}}}}},
        {'F', {0.52f, {{{0, 1}, {0, 0}}, {{0, 1}, {0.52f, 1}}, {{0, 0.52f}, {0.42f, 0.52f}}}}},
        {'H', {0.64f, {{{0, 1}, {0, 0}}, {{0.64f, 1}, {0.64f, 0}}, {{0, 0.52f}, {0.64f, 0.52f}}}}},
        {'I', {0.02f, {{{0.01f, 1}, {0.01f, 0}}}}},
        {'J', {0.46f, {then({{0.46f, 1}}, arc({0.23f, 0.24f}, {0.23f, 0.24f}, 0, -170))}}},
        {'K', {0.60f, {{{0, 1}, {0, 0}}, {{0.58f, 1}, {0, 0.36f}}, {{0.20f, 0.58f}, {0.60f, 0}}}}},
        {'L', {0.50f, {{{0, 1}, {0, 0}}, {{0, 0}, {0.50f, 0}}}}},
        {'M', {0.78f, {{{0, 0}, {0, 1}}, {{0, 1}, {0.39f, 0.08f}}, {{0.39f, 0.08f}, {0.78f, 1}}, {{0.78f, 1}, {0.78f, 0}}}}},
        {'N', {0.64f, {{{0, 0}, {0, 1}}, {{0, 1}, {0.64f, 0}}, {{0.64f, 0}, {0.64f, 1}}}}},
        {'O', {0.76f, {arc({0.38f, 0.5f}, {0.38f, 0.5f}, 90, 450)}}},
        {'P', {0.58f, {{{0, 1}, {0, 0}}, then(then({{0, 1}}, arc({0.32f, 0.74f}, {0.26f, 0.26f}, 90, -90)), {{0, 0.48f}})}}},
        {'R', {0.60f, {{{0, 1}, {0, 0}}, then(then({{0, 1}}, arc({0.32f, 0.74f}, {0.26f, 0.26f}, 90, -90)), {{0, 0.48f}}), {{0.28f, 0.48f}, {0.60f, 0}}}}},
        {'S', {0.60f, {then(arc({0.30f, 0.75f}, {0.27f, 0.25f}, 28, 250), arc({0.30f, 0.255f}, {0.30f, 0.255f}, 70, -152))}}},
        {'T', {0.62f, {{{0.31f, 1}, {0.31f, 0}}, {{0, 1}, {0.62f, 1}}}}},
        {'W', {0.96f, {{{0, 1}, {0.24f, 0}}, {{0.24f, 0}, {0.48f, 0.94f}}, {{0.48f, 0.94f}, {0.72f, 0}}, {{0.72f, 0}, {0.96f, 1}}}}},
        {'Y', {0.66f, {{{0, 1}, {0.33f, 0.46f}}, {{0.66f, 1}, {0.33f, 0.46f}}, {{0.33f, 0.46f}, {0.33f, 0}}}}},
    };
    return all.at(c);
}

// The same desk twice: iron that lasted, and wood that did not. The child sits at +z and looks toward -z.
Mesh deskIron(vec3 tint, float wet) {
    Mesh m;
    for (float s : {-1.0f, 1.0f}) {
        const float x = 0.285f * s;
        const auto bar = [&](std::vector<vec2> zy, float r) {
            std::vector<vec3> way;
            for (vec2 q : zy) way.push_back({x, q.y, q.x});
            rod(m, way, r, M_IRON, tint, wet, 7);
        };
        bar({{-0.24f, 0.012f}, {-0.08f, 0.020f}, {0.10f, 0.045f}, {0.40f, 0.045f}, {0.58f, 0.020f}, {0.74f, 0.012f}}, 0.016f);  // along the floor
        bar({{0.02f, 0.04f}, {0.075f, 0.18f}, {0.055f, 0.34f}, {-0.02f, 0.48f}, {-0.05f, 0.60f}}, 0.015f);                    // up to the desk
        bar({{-0.16f, 0.60f}, {-0.05f, 0.595f}, {0.17f, 0.565f}}, 0.013f);
        bar({{-0.15f, 0.59f}, {-0.13f, 0.48f}, {-0.06f, 0.42f}, {0.00f, 0.46f}, {-0.03f, 0.53f}, {-0.075f, 0.50f}}, 0.0085f);  // a curl that holds nothing up
        bar({{0.15f, 0.56f}, {0.14f, 0.46f}, {0.075f, 0.40f}, {0.035f, 0.42f}}, 0.0085f);
        bar({{0.48f, 0.04f}, {0.455f, 0.18f}, {0.50f, 0.30f}, {0.56f, 0.395f}}, 0.015f);                                       // up to the seat
        bar({{0.43f, 0.392f}, {0.56f, 0.398f}, {0.71f, 0.402f}}, 0.012f);
        bar({{0.70f, 0.40f}, {0.755f, 0.55f}, {0.785f, 0.75f}}, 0.012f);
        bar({{0.52f, 0.33f}, {0.60f, 0.28f}, {0.66f, 0.32f}, {0.63f, 0.38f}}, 0.0085f);
    }
    rod(m, {{-0.285f, 0.18f, 0.075f}, {0.285f, 0.18f, 0.075f}}, 0.010f, M_IRON, tint, wet, 7);
    rod(m, {{-0.285f, 0.18f, 0.455f}, {0.285f, 0.18f, 0.455f}}, 0.010f, M_IRON, tint, wet, 7);
    return m;
}
Mesh deskWood() {
    Mesh m;
    const float wet = 0.35f;
    block(m, {-0.32f, 0.598f, -0.215f}, {0.32f, 0.612f, 0.215f}, M_VARNISH, kOak * 0.70f, wet);                 // the bottom of it
    for (float s : {-1.0f, 1.0f}) {
        slab(m, {s * 0.312f, 0.60f, -0.215f}, {0, 0, 0.43f}, {0, 0.075f, 0}, 0.014f, M_VARNISH, kOak * 0.8f, wet);
        slab(m, {s * 0.312f, 0.67f, -0.215f}, {0, 0, 0.09f}, {0, 0.062f, 0}, 0.014f, M_VARNISH, kOak * 0.8f, wet);
    }
    slab(m, {-0.32f, 0.60f, -0.215f}, {0.64f, 0, 0}, {0, 0.132f, 0}, 0.014f, M_VARNISH, kOak * 0.8f, wet);
    slab(m, {-0.32f, 0.60f, 0.215f}, {0.64f, 0, 0}, {0, 0.078f, 0}, 0.014f, M_VARNISH, kOak * 0.8f, wet);
    block(m, {-0.33f, 0.722f, -0.225f}, {0.33f, 0.738f, -0.135f}, M_VARNISH, kOak, wet, 0.003f);               // the ledge, with a well in it
    m.add(lathe({{0.0f, 0.0006f}, {0.016f, 0.0008f}, {0.0195f, 0.0035f}, {0.023f, 0.0035f}, {0.025f, 0.0f}}, 20).paint(M_LEAD, kBrass * 0.7f, 0.3f), place({0.235f, 0.7382f, -0.178f}));
    m.add(lathe({{0.0f, 0.0022f}, {0.0165f, 0.0022f}}, 16).paint(M_ENAMEL, vec3(0.010f, 0.012f, 0.030f), 1.0f), place({0.235f, 0.7382f, -0.178f}));
    rod(m, {{-0.20f, 0.7415f, -0.168f}, {-0.02f, 0.7415f, -0.170f}}, 0.0035f, M_PAINT, vec3(0.55f, 0.12f, 0.07f), 0.3f, 7);
    for (int k = 0; k < 4; ++k) slab(m, {-0.30f, 0.415f + 0.004f * std::abs(1.5f - k), 0.43f + 0.075f * k}, {0.60f, 0, 0}, {0, 0, 0.068f}, 0.016f, M_VARNISH, kOak * 0.85f, wet);
    for (int k = 0; k < 3; ++k) slab(m, {-0.30f, 0.52f + 0.08f * k, 0.752f + 0.012f * k}, {0.60f, 0, 0}, {0, 0.068f, 0.012f}, 0.014f, M_VARNISH, kOak * 0.85f, wet);
    return m;
}
// Hinge at the origin, reaching toward +z and a little down.
Mesh deskLid() {
    Mesh m;
    slab(m, {-0.33f, 0, 0}, {0.66f, 0, 0}, {0, -0.062f, 0.350f}, 0.016f, M_VARNISH, kOak * 1.05f, 0.35f);
    block(m, {-0.32f, -0.076f, 0.336f}, {0.32f, -0.056f, 0.350f}, M_VARNISH, kOak * 0.8f, 0.35f, 0.002f);
    for (float x : {-0.20f, 0.20f}) rod(m, {{x - 0.03f, 0.004f, 0}, {x + 0.03f, 0.004f, 0}}, 0.005f, M_IRON, kIron, 0.3f, 7);
    return m;
}

Mesh potStove(vec3 iron) {
    Mesh m = lathe({{0.0f, 1.02f}, {0.05f, 1.02f}, {0.17f, 0.96f}, {0.185f, 0.92f}, {0.15f, 0.90f}, {0.17f, 0.80f}, {0.215f, 0.62f}, {0.20f, 0.44f}, {0.15f, 0.34f}, {0.20f, 0.30f}, {0.205f, 0.24f}, {0.0f, 0.24f}}, 28).paint(M_IRON, iron, 0.4f);
    for (int k = 0; k < 4; ++k) {
        const float a = k * PI / 2 + PI / 4;
        const vec3 d(std::cos(a), 0, std::sin(a));
        rod(m, {0.14f * d + vec3(0, 0.26f, 0), 0.22f * d + vec3(0, 0.12f, 0), 0.21f * d - vec3(0, 0.02f, 0)}, 0.018f, M_IRON, iron, 0.5f);
    }
    return m;
}

// The hat out of the office, which has come this far.
Mesh fedora() {
    Mesh m = sheet(44, 18, [](float u, float v) {
        const float a = u * 2 * PI, c = std::cos(a), s = std::sin(a);
        float r, y;
        if (v < 0.35f) r = 0.080f * v / 0.35f, y = 0.108f - 0.030f * (1 - v / 0.35f);
        else if (v < 0.65f) r = 0.080f + 0.018f * (v - 0.35f) / 0.30f, y = 0.108f * (1 - (v - 0.35f) / 0.30f);
        else r = 0.098f + 0.062f * (v - 0.65f) / 0.35f, y = 0.012f * std::pow((v - 0.65f) / 0.35f, 2.0f) * (c > 0 ? -1.6f * c + 0.6f : 1.4f);
        const float pinch = 1 - 0.20f * std::exp(-std::pow((a - 0.55f) / 0.35f, 2.0f)) - 0.20f * std::exp(-std::pow((a - 2 * PI + 0.55f) / 0.35f, 2.0f));
        if (v < 0.6f) r *= pinch;
        return vec3(r * c * 1.16f, y, r * s);
    }).smooth().paint(M_WOOL, vec3(1.1f, 1.0f, 0.9f), 0.4f);
    m.add(lathe({{0.0985f, 0.034f}, {0.1005f, 0.006f}}, 40).paint(M_WOOL, vec3(0.25f), 0.4f), place({0, 0, 0}, 0, {1.17f, 1, 1.01f}));
    return m;
}
}  // namespace

void SchoolPlace::look(const char* id, vec3 at, float size, float reach, bool in) { things.push_back({id, at, size, reach, {}, false, in}); }
void SchoolPlace::lean(const char* id, vec3 at, float size, float reach, vec3 eye) { things.push_back({id, at, size, reach, eye, true, true}); }

void SchoolPlace::build() {
    houseAt = {0, 2.0f, (kBack + kFront) / 2};
    houseHalf = {kX, 2.3f, (kFront - kBack) / 2};
    const vec3 middle(0, 0, -1);
    if (high_) {
        air = Air::Water;
        start = {0, 0, 1.6f};
        lamp = {0, 1e4f, 0};
        // Daylight, or something that has learned to look like it, a long way up.
        key = vec4(glm::normalize(vec3(-0.86f, 0.45f, 0.22f)), 0);
        keySize = 2048;
        keyView = glm::ortho(-8.5f, 8.5f, -8.5f, 8.5f, 1.0f, 60.0f) * glm::lookAt(middle + vec3(key) * 30.0f, middle, vec3(0, 1, 0));
        glows = {{{2.62f, 0.55f, -0.42f}, vec3(0.42f, 0.20f, 0.06f)}, {{-4.4f, 2.2f, -2.4f}, vec3(0.05f, 0.16f, 0.11f)}, {{-4.4f, 2.2f, 1.6f}, vec3(0.05f, 0.16f, 0.11f)}};
    } else {
        start = {0.4f, 0, 14.6f};
        houseOpen = 0.55f;
        fogLevel = -1.6f;
        fogThick = 1.1f;
        key = vec4(glm::normalize(vec3(0.80f, 0.50f, 0.36f)), 0);
        keyView = glm::ortho(-34.0f, 34.0f, -24.0f, 24.0f, 1.0f, 200.0f) * glm::lookAt(middle + vec3(key) * 100.0f, middle, vec3(0, 1, 0));
        lamp = {-7, 41, 150};
    }
    movers = true;
    props.resize(Letters);
    buildGround();
    buildHouse();
    buildFront();
    buildDesks();
    buildStove();
    buildPegs();
    buildOutside();
    buildLoose();
    if (!high_) return;  // no roof, no lamps: the night lights the ruin well enough

    light.name = "school";
    light.finest = 0.1931f;
    light.lo = {-kX - 0.0637f, -0.0637f, kBack - 0.0637f};
    light.hi = {kX + 0.0637f, kHigh + 0.0637f, kFront + 0.0637f};
    light.bulbs = {{{2.70f, 0.60f, -0.42f}, 0.07f, vec3(1.0f, 0.42f, 0.12f) * 0.34f}};
    light.sky = vec3(0.055f, 0.200f, 0.145f);  // the whole lake, through three windows
    grime = 0.75f;
    light.lay(*this, [](Vertex& v) {  // kept, but not kept clean
        const int m = static_cast<int>(v.material);
        const float a = noise3(v.p * 0.9f + 31.0f), b = noise3(v.p * 3.1f + 5.0f), c = noise3(v.p * 9.0f + 3.0f);
        if (m == M_PAPER && (std::abs(v.p.x) > kX - 0.06f || v.p.z < kBack + 0.06f || v.p.z > kFront - 0.06f)) {
            const float run = noise3(vec3(v.p.x * 7, 0.4f * v.p.y, v.p.z * 7)), corner = std::min(kX - std::abs(v.p.x), std::min(v.p.z - kBack, kFront - v.p.z));
            const float smoke = ss(1.5f, 0.3f, glm::length((v.p - vec3(kX, 2.0f, -0.42f)) * vec3(1, 0.45f, 1)) + 0.25f * b);
            const float dark = 0.12f + 0.30f * a + 0.18f * b + 0.10f * c + 0.40f * ss(2.3f, 3.3f, v.p.y + 0.5f * run) + 0.45f * smoke;
            const float moss = ss(0.15f, 0.70f, 0.75f * ss(0.75f, 0.0f, v.p.y + 0.45f * run) + 0.45f * ss(0.5f, 0.0f, corner + 0.3f * b) + 0.35f * b + 0.20f * c);
            v.tint = vec4(vec3(v.tint) * glm::mix(vec3(0.90f), vec3(0.32f, 0.26f, 0.17f), glm::clamp(dark, 0.0f, 0.9f)) * glm::mix(vec3(1), vec3(0.20f, 0.25f, 0.13f), 0.85f * moss), -0.6f);
        } else if (v.p.y > 0.5f && v.n.y > 0.6f && m != M_GLOW && m != M_VOID) {  // it snows down here, very slowly
            const float silt = ss(-0.25f, 0.45f, a + 0.6f * b + 0.3f * c);
            v.tint = vec4(glm::mix(vec3(v.tint), vec3(m == M_VARNISH ? 0.60f : 0.40f, m == M_VARNISH ? 0.66f : 0.40f, m == M_VARNISH ? 0.62f : 0.32f), 0.55f * silt), glm::mix(v.tint.a, -0.6f, silt));
        }
    });
}

// ---------------------------------------------------------------- the ground

void SchoolPlace::buildGround() {
    const vec2 lo(-30, -54), size(60, 86);
    const auto open = [&](const Mesh& m) {  // nothing grows up through the floor
        std::vector<uint32_t> kept;
        for (size_t k = 0; k < m.i.size(); k += 3) {
            const vec3 c = (m.v[m.i[k]].p + m.v[m.i[k + 1]].p + m.v[m.i[k + 2]].p) / 3.0f;
            if (std::abs(c.x) > kX || c.z < kBack || c.z > kFront) kept.insert(kept.end(), {m.i[k], m.i[k + 1], m.i[k + 2]});
        }
        return kept;
    };
    if (high_) {
        terrain = sheet(120, 90, [&](float u, float v) {
            const vec2 p = lo + vec2(v, u) * size;
            return vec3(p.x, lie(p) + 0.05f * noise3(vec3(p, 3)), p.y);
        });
        terrain.i = open(terrain);
        terrain.paint(M_SILT, vec3(0.8f), 0.4f);
        return;
    }
    ground.lo = {-9, -22};
    ground.hi = {9, 20};
    ground.w = 720;
    ground.h = 1680;
    ground.data.resize(static_cast<size_t>(ground.w) * ground.h);
    for (int y = 0; y < ground.h; ++y)
        for (int x = 0; x < ground.w; ++x) {
            const vec2 p = ground.lo + (vec2(x, y) + 0.5f) * ground.cell();
            const float road = (1 - ss(2.2f, 3.4f, std::abs(p.x - 6.4f * ss(8.5f, 2.0f, p.y)))) * (1 - 0.0f);
            const float lumps = fbm(vec3(p.x * 1.7f, 61, p.y * 1.7f), 4), fine = fbm(vec3(p.x * 9, 13, p.y * 9), 3);
            float pool = ss(0.04f, -0.16f, lumps + 0.3f * fbm(vec3(p.x * 0.5f, 25, p.y * 0.5f), 2)) * (1 - 0.5f * road);
            const float off = std::max(std::abs(p.x) - kX, std::max(kBack - p.y, p.y - kFront));
            float h = lie(p) + glm::mix(0.075f, 0.032f, road) * std::max(lumps, -0.09f) + 0.011f * fine * (1 - pool);
            h = glm::mix(std::min(h, -0.14f), h, ss(0.1f, 0.9f, off));
            ground.data[static_cast<size_t>(y) * ground.w + x] = {h, glm::clamp(0.35f + 0.65f * pool, 0.0f, 1.0f)};
        }
    // Howard went in. That is the last of his tracks.
    const auto track = [](Heightmap& map, std::vector<vec2> way, float depth, float water) {
        bool left = false;
        for (size_t k = 0; k + 1 < way.size(); ++k) {
            const vec2 d = way[k + 1] - way[k];
            const int steps = std::max(1, static_cast<int>(glm::length(d) / 0.62f));
            for (int s = 0; s < steps; ++s, left = !left) map.boot(way[k] + d * (static_cast<float>(s) / steps), std::atan2(-d.x, -d.y) + 0.06f * noise3(vec3(s, k, 0)), left, depth, water);
        }
    };
    track(ground, {{0.8f, 19}, {0.5f, 12}, {0.1f, 6.2f}}, 0.026f, 0.95f);

    silt.lo = {-kX - 0.1f, kBack - 0.1f};
    silt.hi = {kX + 0.1f, kFront + 0.1f};
    silt.w = 900;
    silt.h = 1162;
    silt.data.resize(static_cast<size_t>(silt.w) * silt.h);
    for (int y = 0; y < silt.h; ++y)
        for (int x = 0; x < silt.w; ++x) {
            const vec2 p = silt.lo + (vec2(x, y) + 0.5f) * silt.cell();
            const float low = fbm(vec3(p.x * 0.8f, 92, p.y * 0.8f), 3), fine = fbm(vec3(p.x * 13, 28, p.y * 13), 3);
            const float wall = std::min(std::min(p.x + kX, kX - p.x), std::min(p.y - kBack, kFront - p.y));
            float h = 0.006f + 0.034f * low + 0.0022f * fine + 0.055f * ss(0.5f, 0.0f, wall) + 0.03f * ss(0.3f, 2.8f, p.x);  // in under the hole in the roof
            h -= 0.02f * bell(p.x / 0.5f) * ss(-2.4f, 3.0f, p.y);  // worn thin up the middle
            silt.data[static_cast<size_t>(y) * silt.w + x] = {h, 0.30f + 0.65f * ss(-0.02f, -0.30f, low - 0.2f * ss(0.5f, 3.0f, p.x))};
        }
    track(silt, {{0.0f, 4.0f}, {0.1f, -1.9f}, {1.05f, -2.7f}, {1.0f, -4.2f}, {0.35f, -4.3f}}, 0.012f, 0);

    const float s = 0.25f;
    terrain = sheet(static_cast<int>(size.y / s), static_cast<int>(size.x / s), [&](float u, float v) {
        const vec2 p = lo + vec2(v, u) * size;
        return vec3(p.x, ground.contains(p) ? ground.height(p) : lie(p), p.y);
    });
    terrain.i = open(terrain);
    terrain.paint(M_MUD);
    tintGround(terrain, valley().shore);
    horizon = farGround(valley(), vec4(lo, lo + size));
    floor = sheet(364, 288, [&](float u, float v) {
        const vec2 p(glm::mix(-kX, kX, v), glm::mix(kBack, kFront, u));
        return vec3(p.x, silt.height(p), p.y);
    });
    floor.paint(M_MUD, vec3(1.12f, 1.1f, 1.06f));
}

// ---------------------------------------------------------------- the house

void SchoolPlace::buildHouse() {
    Rng rng(1884);
    Framed f;
    f.w = 2 * kX, f.d = kFront - kBack, f.high = kHigh, f.peak = 2.4f;
    f.gableFront = true;
    f.paint = high_ ? kPaint : kPaint * 0.95f;
    f.lost = high_ ? 0.0f : 0.15f;
    f.roofLost[0] = high_ ? 0.0f : 0.20f;
    f.roofLost[1] = high_ ? 0.0f : 0.95f;
    f.fresh = high_;
    f.front = {{kX - kDoorHalf, 0.0f, kX + kDoorHalf, kDoorTop}};
    for (float z : {-2.60f, -0.40f, 1.80f}) f.left.push_back({z - 0.55f - kBack, 0.95f, z + 0.55f - kBack, 2.70f});
    f.lined = true;
    const mat4 at = place({-kX, 0, kFront});
    solid.add(framed(f, 84), at);

    block(solid, {-kX, -0.12f, kBack}, {kX, -0.055f, kFront}, M_CONCRETE, vec3(0.15f), 0.6f);
    // Slates, laid dry. The lake has had some of them up.
    for (float z = kBack; z < kFront - 0.01f;) {
        const float deep = std::min(rng.range(0.42f, 0.62f), kFront - z);
        for (float x = -kX; x < kX - 0.01f;) {
            const float wide = std::min(rng.range(0.45f, 0.95f), kX - x), g = rng.range(0.32f, 0.52f);
            const float up = high_ ? 0.0f : 0.012f * noise3(vec3(x * 3, z * 3, 8));
            solid.add(stoneBlock({wide - 0.010f, 0.05f, deep - 0.010f}, 0.05f, 0.003f, rng.next(), 5).paint(M_STONE, vec3(g * 0.92f, g, g * 1.08f), 0.55f), place({x + wide / 2, -0.026f + up, z + deep / 2}, 0, vec3(1), up * 0.8f, up * 0.6f));
            x += wide;
        }
        z += deep;
    }
    // Boards overhead, and the beams that carry them.
    for (float z = kBack + 0.9f; z < kFront; z += 1.45f)
        if (high_ || rng.f() < 0.75f) beam(solid, {-kX, kHigh - 0.08f, z}, {high_ ? kX : rng.range(0.4f, 3.6f), kHigh - (high_ ? 0.08f : 0.16f), z}, 0.075f, M_WOOD, high_ ? kGrayWood * 0.8f : kDarkWood);
    for (int k = 0; k < 51; ++k) {
        const float x = -kX + 0.07f + 0.1415f * k;
        const bool gone = !high_ && noise3(vec3(x * 0.9f, 3, 1)) * 0.8f + x * 0.55f > -0.35f;
        for (float z = kBack; z < kFront - 0.01f;) {
            const float len = std::min(rng.range(1.8f, 3.6f), kFront - z), g = rng.range(0.7f, 1.0f);
            if (!(gone || (!high_ && rng.f() < 0.10f))) solid.add(box({high_ ? 0.1415f : 0.136f, 0.018f, len - (high_ ? 0.001f : 0.006f)}).paint(M_WOOD, (high_ ? vec3(0.95f, 0.95f, 0.85f) : kGrayWood * 0.7f) * g, 0.5f).grain(Mesh::Deep), place({x, kHigh + 0.01f, z + len / 2}));
            z += len;
        }
    }
    // Two steps up to the door.
    if (!high_) {
        solid.add(stoneBlock({1.7f, 0.20f, 0.62f}, 0.12f, 0.018f, 91, 9).paint(M_STONE, vec3(0.95f), 0.6f), place({0, -0.12f, kFront + kWall + 0.30f}));
        solid.add(stoneBlock({2.0f, 0.20f, 0.50f}, 0.12f, 0.018f, 92, 9).paint(M_STONE, vec3(0.85f), 0.65f), place({0.05f, -0.27f, kFront + kWall + 0.80f}));
        // The name of it, over the door, and a little house on the ridge where a bell was.
        const mat4 board = place({0, 2.72f, kFront + 0.225f}, 0, vec3(1), 0, -0.018f);
        solid.add(box({2.9f, 0.42f, 0.04f}, 0.007f).paint(M_WOOD, vec3(0.20f, 0.22f, 0.20f), 0.4f), board);
        decals.push_back({"HARKEN SCHOOL  1861", board * place({-1.24f, -0.065f, 0.022f}), 0.163f, vec3(0.80f, 0.76f, 0.64f)});
        const vec3 b(0, kHigh + 2.45f, kFront - 0.95f);
        for (vec2 c : {vec2(-1, -1), vec2(1, -1), vec2(1, 1), vec2(-1, 1)}) beam(solid, b + vec3(0.48f * c.x, -0.7f, 0.48f * c.y), b + vec3(0.48f * c.x, 1.05f, 0.48f * c.y), 0.055f, M_WOOD, kGrayWood * 0.9f);
        for (float s : {-1.0f, 1.0f}) {
            slab(solid, b + vec3(s * 0.75f, 1.00f, -0.75f), {0, 0, 1.5f}, {-s * 0.76f, 0.62f, 0}, 0.03f, M_WOOD, kDarkWood);
            beam(solid, b + vec3(-0.5f, 1.02f, s * 0.48f), b + vec3(0.5f, 1.02f, s * 0.48f), 0.05f, M_WOOD, kGrayWood * 0.9f);
        }
        look("belfry", b + vec3(0, 0.4f, 0), 0.8f, 8.5f, false);
        look("name", {0, 2.72f, kFront + 0.2f}, 0.8f, 4.5f, false);
    }
    // The door: hinge on the left going in, and it opens inward.
    hinge = place({-kDoorHalf + 0.03f, 0.015f, kFront + 0.05f});
    Mesh d = doorLeaf(2 * kDoorHalf - 0.07f, kDoorTop - 0.04f, high_ ? vec3(0.20f, 0.30f, 0.26f) : vec3(0.18f, 0.24f, 0.21f));
    block(d, {0.86f, 0.90f, -0.035f}, {0.97f, 1.10f, 0.075f}, M_IRON, kIron, 0.5f, 0.004f);
    d.add(ball(0.030f, 14).paint(M_LEAD, kBrass * 0.6f, 0.4f), place({0.93f, 1.04f, 0.115f}));
    d.add(ball(0.030f, 14).paint(M_LEAD, kBrass * 0.6f, 0.4f), place({0.93f, 1.04f, -0.075f}));
    props[Door] = d;
    if (high_) {
        look("door", {0.35f, 1.10f, kFront}, 0.55f, 1.8f);
        look("window", {-kX, 1.8f, -0.40f}, 0.60f, 2.8f);
    } else {
        things.push_back({"schooldoor", {0.2f, 1.05f, kFront + 0.15f}, 0.55f, 2.0f, {}, false, false});
        for (int k = 0; k < 26; ++k) hangWeed(solid, {rng.range(-kX + 0.1f, 1.2f), kHigh - 0.06f, rng.range(kBack + 0.1f, kFront - 0.1f)}, rng.range(0.1f, 0.5f), rng.range(0.012f, 0.032f), rng.next());
        // What came down from up there, along the stove side.
        for (int k = 0; k < 34; ++k) solid.add(box({rng.range(0.4f, 1.9f), 0.022f, 0.13f}).paint(M_WOOD, kGrayWood * rng.range(0.45f, 0.95f), 0.7f), place({rng.range(2.3f, 3.35f), rng.range(0.03f, 0.22f), rng.range(0.6f, 3.6f)}, PI / 2 + rng.range(-0.5f, 0.5f), vec3(1), rng.range(-0.12f, 0.12f), rng.range(-0.12f, 0.12f)));
        for (int k = 0; k < 4; ++k) beam(solid, {rng.range(2.4f, 3.2f), 0.05f, rng.range(0.6f, 1.6f)}, {rng.range(2.7f, 3.5f), rng.range(0.2f, 1.9f), rng.range(2.4f, 4.0f)}, 0.05f, M_WOOD, kDarkWood);
        blocks.push_back({2.25f, 0.70f, kX + 0.2f, kFront + 0.2f});
    }
}

// ---------------------------------------------------------------- the teacher's end

size_t SchoolPlace::chalked(const std::string& text, vec3 at, float high, std::vector<Mesh>* apart) {
    size_t count = 0;
    float x = at.x;
    std::vector<vec3> done;
    for (char c : text) {
        if (c == ' ') {
            x += 0.62f * high;
            continue;
        }
        const Glyph& g = glyph(c);
        Mesh m;
        for (const auto& stroke : g.strokes) {
            std::vector<vec3> way;
            for (size_t k = 0; k + 1 < stroke.size(); ++k)
                for (int s = 0; s < 3; ++s) way.push_back(vec3(glm::mix(stroke[k], stroke[k + 1], s / 3.0f), 0));
            way.push_back(vec3(stroke.back(), 0));
            for (vec3& q : way) q = {x + q.x * high * 0.92f + 0.0011f * noise3(vec3(q.x * 9, q.y * 9, x * 7)), at.y + q.y * high + 0.0011f * noise3(vec3(q.y * 9, x * 5, q.x * 9)), 0};
            m.add(tube(way, {0.0040f}, 6).paint(M_CONCRETE, kChalk * (high_ ? 1.0f : 0.85f), 0.0f), place({0, 0, at.z}, 0, {1, 1, 0.22f}));
        }
        x += (g.wide * 0.92f + 0.22f) * high;
        done.push_back({x - 0.1f * high, at.y + 0.4f * high, at.z + 0.01f});
        if (apart) apart->push_back(m);
        else solid.add(m);
        ++count;
    }
    if (apart) ends.push_back(done);
    return count;
}

void SchoolPlace::buildFront() {
    Rng rng(57);
    const vec3 wood = high_ ? kOak : kGrayWood * 0.75f;
    const Material timber = high_ ? M_VARNISH : M_WOOD;
    const float wet = high_ ? 0.35f : 0.6f;
    // The blackboard, and the same three words over and over.
    {
        const float x0 = -1.62f, x1 = 1.62f, y0 = 0.98f, y1 = 2.30f, z = kBack + 0.012f;
        block(solid, {x0, y0, kBack}, {x1, y1, z + 0.012f}, M_CONCRETE, high_ ? vec3(0.052f, 0.066f, 0.060f) : vec3(0.080f, 0.088f, 0.082f), 0.05f);
        for (float y : {y0, y1}) block(solid, {x0 - 0.07f, y - 0.04f, kBack}, {x1 + 0.07f, y + 0.04f, z + 0.032f}, timber, wood * 0.8f, wet, 0.005f);
        for (float x : {x0, x1}) block(solid, {x - 0.045f, y0, kBack}, {x + 0.045f, y1, z + 0.030f}, timber, wood * 0.8f, wet, 0.005f);
        block(solid, {x0 - 0.07f, y0 - 0.055f, kBack}, {x1 + 0.07f, y0 - 0.035f, kBack + 0.13f}, timber, wood * 0.9f, wet, 0.004f);
        for (int k = 0; k < 5; ++k) rod(solid, {{0.55f + 0.09f * k, y0 - 0.029f, kBack + 0.085f + 0.012f * (k % 3)}, {0.59f + 0.09f * k + 0.01f * (k % 2), y0 - 0.029f, kBack + 0.080f}}, 0.0055f, M_CONCRETE, kChalk, 0, 7);
        block(solid, {1.10f, y0 - 0.035f, kBack + 0.05f}, {1.25f, y0 + 0.000f, kBack + 0.11f}, M_WOOL, vec3(0.7f), 0.3f, 0.004f);
        const float high = 0.092f, on = z + 0.0125f;
        const int rows = 7;
        for (int k = 0; k < rows; ++k) chalked("MY NAME IS", {-1.50f, 2.115f - 0.160f * k, on}, high, nullptr);
        for (int k = 0; k < rows - 1; ++k)
            if (k != 2) chalked("MY NAME IS", {0.10f, 2.115f - 0.160f * k, on}, high, nullptr);
        std::vector<Mesh> letters;
        const float last = 2.115f - 0.160f * (rows - 1);
        for (const char* name : {"HOWARD PASK", "JIM DOLAN", "HARRY METCALF"}) {
            std::vector<size_t> mine;
            const size_t first = props.size() + letters.size(), n = chalked(name, {-0.42f, last, on}, high, &letters);
            for (size_t k = 0; k < n; ++k) mine.push_back(first + k);
            names.push_back(mine);
        }
        props.insert(props.end(), letters.begin(), letters.end());
        if (high_) {
            pin("alphabet", {0, 2.50f, kBack + 0.004f}, 0, 2.60f, 0.004f);
            pin("flag", {0, 2.93f, kBack + 0.010f}, 0, 0.98f, 0.014f, 0.006f);
            solid.add(::clock(0.17f, 11.665f), place({1.62f, 2.86f, kBack + 0.002f}));
            // Pulled down off its roller, as for a lesson.
            const vec3 map(-2.66f, 1.80f, kBack + 0.030f);
            pin("map-1921", map, 0, 1.36f, 0.010f);
            for (float y : {0.475f, -0.462f}) rod(solid, {map + vec3(-0.74f, y, 0.002f), map + vec3(0.74f, y, 0.002f)}, y > 0 ? 0.021f : 0.012f, M_VARNISH, kOak * 0.55f, 0.3f, 12);
            for (float s : {-1.0f, 1.0f}) solid.add(ball(0.022f, 12).paint(M_LEAD, kBrass * 0.7f, 0.3f), place(map + vec3(0.745f * s, 0.475f, 0.002f)));
            rod(solid, {map + vec3(0, -0.47f, 0.004f), map + vec3(0.004f, -0.56f, 0.006f)}, 0.0018f, M_CANVAS, vec3(0.7f), 0, 5);
            solid.add(::lathe({{0.012f, 0.0f}, {0.015f, 0.003f}, {0.012f, 0.006f}}, 14).paint(M_LEAD, kBrass, 0.3f), place(map + vec3(0.004f, -0.575f, 0.004f), 0, vec3(1), PI / 2));
            lean("schoolmap", map, 0.55f, 2.3f, map + vec3(-0.06f, 0.03f, 1.02f));
        } else {
            // What is left of the map is what it was rolled on. The clock ran down at the same time as everything else.
            rod(solid, {{-3.36f, 2.29f, kBack + 0.035f}, {-1.96f, 2.12f, kBack + 0.035f}}, 0.021f, M_WOOD, kDarkWood, 0.6f, 12);
            for (int k = 0; k < 6; ++k) hangWeed(solid, {-3.2f + 0.21f * k, 2.27f - 0.025f * k, kBack + 0.05f}, rng.range(0.06f, 0.40f), rng.range(0.02f, 0.05f), rng.next());
            solid.add(drowned(::clock(0.17f, 11.665f), 4), place({1.62f, 2.86f, kBack + 0.002f}, 0, vec3(1), 0, 0.18f));
            solid.add(drowned(globe(7), 5), place({-1.30f, 0.045f, -3.02f}, 0.8f, vec3(1), PI / 2 - 0.25f));
            // Slates. Six children, and more than six slates.
            for (int k = 0; k < 7; ++k) {
                const mat4 on = place({rng.range(-3.3f, -2.2f), 0.012f + 0.012f * k, rng.range(-4.4f, -3.7f)}, rng.range(0, 6.3f), vec3(1), rng.range(-0.05f, 0.05f), rng.range(-0.05f, 0.05f));
                solid.add(box({0.20f, 0.007f, 0.27f}, 0.001f).paint(M_CONCRETE, vec3(0.070f, 0.074f, 0.080f), 0.5f), on);
                for (float s : {-1.0f, 1.0f}) {
                    solid.add(box({0.018f, 0.012f, 0.30f}, 0.002f).paint(M_WOOD, kDarkWood, 0.6f).grain(Mesh::Deep), on * place({0.102f * s, 0, 0}));
                    solid.add(box({0.20f, 0.012f, 0.018f}, 0.002f).paint(M_WOOD, kDarkWood, 0.6f), on * place({0, 0, 0.140f * s}));
                }
            }
        }
        const vec3 at(-0.25f, last + 0.05f, on), column(-1.08f, 1.70f, on);
        if (high_) lean("chalkboard", at, 0.75f, 1.55f, at + vec3(-0.15f, 0.12f, 0.95f));
        else lean("board", column, 0.75f, 2.4f, column + vec3(0.10f, 0.05f, 1.20f));
        blocks.push_back({x0 - 0.1f, kBack - 0.2f, x1 + 0.1f, kBack + 0.12f});
    }
    // The table. Behind it he sits, and has the watch in front of him.
    const float z0 = kSeatZ + 0.17f, z1 = kSeatZ + 0.87f, half = 0.78f;
    {
        slab(solid, {-half, kTable - 0.017f, z0}, {2 * half, 0, 0}, {0, 0, z1 - z0}, 0.034f, timber, wood, wet);
        for (float x : {-half + 0.06f, half - 0.06f})
            for (float z : {z0 + 0.06f, z1 - 0.06f}) block(solid, {x - 0.032f, 0, z - 0.032f}, {x + 0.032f, kTable - 0.03f, z + 0.032f}, timber, wood * 0.85f, wet, 0.006f);
        slab(solid, {-half + 0.06f, kTable - 0.15f, z0 + 0.05f}, {2 * half - 0.12f, 0, 0}, {0, 0.12f, 0}, 0.02f, timber, wood * 0.85f, wet);
        // Boarded in at the front and the ends, so that thirty children need not look at a teacher's shoes.
        for (int k = 0; k < 4; ++k) {
            const float y = 0.10f + 0.152f * k, g = 0.80f + 0.05f * static_cast<float>(k % 3);
            slab(solid, {-half + 0.06f, y, z1 - 0.05f}, {2 * half - 0.12f, 0, 0}, {0, 0.147f, 0}, 0.02f, timber, wood * g, wet);
            for (float x : {-half + 0.05f, half - 0.05f}) slab(solid, {x, y, z0 + 0.06f}, {0, 0, z1 - z0 - 0.12f}, {0, 0.147f, 0}, 0.02f, timber, wood * g, wet);
        }
        blocks.push_back({-half - 0.02f, z0 - 0.02f, half + 0.02f, z1 + 0.02f});
        pillars.push_back({0, kSeatZ - 0.04f, 0.36f});
        boxes_.push_back({{-half, 0.1f, z0}, {half, kTable, z1}, vec3(0.16f, 0.12f, 0.08f)});
        boxes_.push_back({{-0.27f, 0.3f, kSeatZ - 0.24f}, {0.27f, 1.28f, kSeatZ + 0.10f}, vec3(0.06f, 0.06f, 0.05f)});
        boxes_.push_back({{-0.10f, 1.28f, kSeatZ - 0.14f}, {0.10f, 1.54f, kSeatZ + 0.10f}, vec3(0.30f, 0.22f, 0.17f)});
        Mesh c = chair(false);
        for (Vertex& v : c.v)
            if (!high_) v.material = M_WOOD, v.tint = vec4(kGrayWood * 0.6f, 0.6f);
        solid.add(c, place({0, 0.01f, kSeatZ - 0.10f}, PI));
        // He sits deeper than he was made to: the chair is a hard one.
        Figure howard = Figure::load("howard");
        seat = place({0, 0, kSeatZ});
        eyes = (howard.bones[static_cast<size_t>(howard.bone("eye_l"))].at + howard.bones[static_cast<size_t>(howard.bone("eye_r"))].at) / 2.0f;
        look(high_ ? "teacher" : "howard", vec3(seat * vec4(eyes - vec3(0, 0.12f, 0), 1)), 0.30f, 2.6f);
        people.push_back(std::move(howard));
    }
    // The watch.
    {
        watch = {0.03f, kTable, z1 - 0.17f};
        const mat4 at = place(watch, 0.18f);
        const vec3 steel(0.52f, 0.51f, 0.48f);
        solid.add(lathe({{0.0f, 0.0105f}, {0.0215f, 0.0105f}, {0.0225f, 0.0112f}, {0.0262f, 0.0100f}, {0.0275f, 0.0070f}, {0.0262f, 0.0035f}, {0.018f, 0.0008f}, {0.0f, 0.0f}}, 48).paint(M_LEAD, steel, 0.3f), at);
        // Her picture, as much of it as there is at this size: a collar, a face, a great deal of hair.
        const auto spot = [&](vec2 c, vec2 r, float up, vec3 tint) { solid.add(lathe({{0.0f, 0.0f}, {1.0f, 0.0f}}, 28).paint(M_PAPER, tint, 0.2f), at * glm::translate(mat4(1), vec3(c.x, up, c.y)) * glm::scale(mat4(1), vec3(r.x, 1, r.y))); };
        spot({0, 0}, vec2(0.0212f), 0.0107f, vec3(0.30f, 0.26f, 0.19f));
        spot({0, 0.0145f}, {0.0125f, 0.0052f}, 0.0109f, vec3(0.055f, 0.045f, 0.035f));
        spot({-0.0012f, -0.0010f}, {0.0098f, 0.0112f}, 0.0111f, vec3(0.070f, 0.052f, 0.036f));
        for (float x : {-0.0042f, 0.0042f}) spot({x, 0.0112f}, {0.0044f, 0.0024f}, 0.0113f, vec3(0.50f, 0.45f, 0.35f));
        spot({0, 0.0008f}, {0.0058f, 0.0078f}, 0.0115f, vec3(0.44f, 0.37f, 0.27f));
        rod(solid, {vec3(at * vec4(0, 0.006f, -0.026f, 1)), vec3(at * vec4(0, 0.006f, -0.033f, 1))}, 0.0030f, M_LEAD, steel, 0.3f, 12);
        std::vector<vec3> bow;
        for (int k = 0; k <= 16; ++k) bow.push_back(vec3(at * vec4(0.0075f * std::cos(k * PI / 8), 0.006f, -0.0385f + 0.0060f * std::sin(k * PI / 8), 1)));
        solid.add(tube(bow, {0.0011f}, 6, false).paint(M_LEAD, steel, 0.3f));
        std::vector<vec3> chain;
        for (int k = 0; k <= 30; ++k) chain.push_back(watch + vec3(0.012f * std::sin(k * 0.55f) + 0.006f * k - 0.01f, 0.0018f, -0.046f - 0.030f * std::sin(k * 0.12f) * (1 + 0.3f * std::sin(k * 0.4f))));
        for (int k = 0; k + 1 < static_cast<int>(chain.size()); ++k) {
            const vec3 a = chain[static_cast<size_t>(k)], b = chain[static_cast<size_t>(k) + 1];
            solid.add(lathe({{0.0011f, 0.0f}, {0.0016f, 0.0012f}, {0.0011f, 0.0024f}}, 7).paint(M_LEAD, steel * 0.9f, 0.3f), place(glm::mix(a, b, 0.5f), std::atan2(b.x - a.x, b.z - a.z), {1, 1, 2.6f}));
        }
        watchHinge = at * place({-0.0268f, 0.0095f, 0});
        props[WatchLid] = Mesh().add(lathe({{0.0f, 0.0030f}, {0.012f, 0.0028f}, {0.0225f, 0.0014f}, {0.0265f, 0.0f}, {0.0225f, 0.0004f}, {0.0f, 0.0012f}}, 48).paint(M_LEAD, steel, 0.3f), place({0.0268f, 0.0012f, 0}));
    }
    if (high_) {  // the daybook, a bell nobody has to be told twice by, ink
        const vec3 book(-0.42f, kTable, z1 - 0.26f);
        const mat4 at = place(book, 0.12f);
        block(solid, {0, 0, 0}, {0, 0, 0}, M_VOID);
        solid.add(box({0.46f, 0.008f, 0.32f}, 0.002f).paint(M_LEATHER, vec3(0.30f, 0.10f, 0.08f), 0.3f), at * place({0, 0.004f, 0}));
        for (float s : {-1.0f, 1.0f})
            solid.add(sheet(10, 4, [s](float u, float v) { return vec3(s * (0.004f + 0.214f * u), 0.010f + 0.022f * std::pow(std::max(0.0f, std::sin(PI * std::min(1.0f, 0.12f + 0.88f * u))), 0.6f), (v - 0.5f) * 0.30f * s); }).paint(M_PAPER, vec3(0.92f, 0.88f, 0.76f), 0.15f), at);
        for (float s : {-1.0f, 1.0f})
            for (int k = 0; k < 8; ++k) solid.add(box({0.15f - 0.02f * (k % 3), 0.0006f, 0.0018f}).paint(M_ENAMEL, vec3(0.03f, 0.03f, 0.06f)), at * place({s * 0.11f, 0.0325f, -0.10f + 0.026f * k}));
        lean("daybook", book + vec3(0, 0.03f, 0), 0.24f, 1.9f, book + vec3(0.02f, 0.46f, 0.28f));
        solid.add(lathe({{0.0f, 0.145f}, {0.012f, 0.142f}, {0.015f, 0.12f}, {0.010f, 0.085f}, {0.012f, 0.075f}, {0.030f, 0.066f}, {0.038f, 0.040f}, {0.055f, 0.0f}, {0.052f, 0.0f}}, 24).paint(M_LEAD, kBrass, 0.3f), place({0.52f, kTable, z1 - 0.20f}));
        solid.add(lathe({{0.0f, 0.045f}, {0.014f, 0.045f}, {0.018f, 0.038f}, {0.030f, 0.028f}, {0.034f, 0.0f}, {0.0f, 0.0f}}, 18).paint(M_GLASS, vec3(0.10f, 0.12f, 0.16f), 0.6f), place({0.40f, kTable, z0 + 0.12f}));
        solid.add(globe(7), place({-0.56f, kTable, z0 + 0.16f}, 0.7f));
        solid.add(books(0.17f, 0.23f, 14), place({0.28f, kTable, z0 + 0.10f}, 0));
        // Readers, and what there was of a library, under the light.
        solid.add(bookcase(1.05f, 0.92f, 2, 21), place({-kX + 0.012f, 0, -1.50f}, PI / 2));
        blocks.push_back({-kX - 0.2f, -2.06f, -kX + 0.30f, -0.94f});
        solid.add(lathe({{0.0f, 0.0f}, {0.10f, 0.0f}, {0.135f, 0.27f}, {0.140f, 0.275f}, {0.133f, 0.270f}, {0.098f, 0.012f}, {0.0f, 0.012f}}, 22).paint(M_WOOD, vec3(0.45f, 0.36f, 0.24f), 0.3f), place({1.08f, 0, kSeatZ + 0.02f}));
        for (int k = 0; k < 5; ++k) solid.add(ball(0.045f, 9).paint(M_PAPER, vec3(0.60f, 0.55f, 0.42f)), place({1.08f + 0.045f * std::cos(k * 1.3f), 0.23f + 0.012f * k, kSeatZ + 0.02f + 0.045f * std::sin(k * 1.3f)}, k * 1.0f, {1, 0.8f, 0.9f}));
    } else {
        for (int k = 0; k < 5; ++k) hangWeed(solid, {-half + 0.1f + 0.3f * k, kTable - 0.02f, z1 + 0.012f}, rng.range(0.1f, 0.35f), 0.02f, rng.next());
    }
    // The wall telephone, oak and brass, with its crank.
    {
        const vec3 c(2.28f, 1.46f, kBack);
        phone = c + vec3(0, 0.05f, 0.18f);
        block(solid, c + vec3(-0.115f, -0.29f, 0), c + vec3(0.115f, 0.25f, 0.03f), timber, wood * 0.75f, wet, 0.008f);
        block(solid, c + vec3(-0.095f, -0.16f, 0.03f), c + vec3(0.095f, 0.17f, 0.15f), timber, wood * 0.9f, wet, 0.010f);
        slab(solid, c + vec3(-0.11f, -0.17f, 0.03f), {0.22f, 0, 0}, {0, -0.045f, 0.20f}, 0.014f, timber, wood * 0.9f, wet);
        for (float s : {-1.0f, 1.0f}) solid.add(lathe({{0.0f, 0.030f}, {0.012f, 0.029f}, {0.030f, 0.016f}, {0.036f, 0.0f}}, 24).paint(M_LEAD, kBrass * (high_ ? 1.0f : 0.45f), 0.4f), place(c + vec3(0.042f * s, 0.205f, 0.035f), 0, vec3(1), PI / 2));
        const vec3 mouth = c + vec3(0, 0.035f, 0.15f);
        rod(solid, {mouth, mouth + vec3(0, 0.012f, 0.075f)}, 0.011f, M_IRON, kIron * 0.5f, 0.4f, 10);
        solid.add(lathe({{0.012f, 0.0f}, {0.017f, 0.012f}, {0.036f, 0.040f}, {0.039f, 0.044f}, {0.033f, 0.040f}, {0.010f, 0.012f}}, 24).paint(M_ENAMEL, vec3(0.015f), 0.3f), place(mouth + vec3(0, 0.012f, 0.070f), 0, vec3(1), PI / 2 - 0.12f));
        rod(solid, {c + vec3(0.095f, 0.05f, 0.09f), c + vec3(0.135f, 0.05f, 0.09f), c + vec3(0.135f, -0.01f, 0.11f)}, 0.006f, M_LEAD, kIron, 0.4f);
        solid.add(ball(0.013f, 10).paint(M_WOOD, vec3(0.3f), 0.3f), place(c + vec3(0.155f, -0.012f, 0.11f)));
        const vec3 hook = c + vec3(-0.125f, 0.075f, 0.10f);
        rod(solid, {c + vec3(-0.09f, 0.075f, 0.09f), hook, hook + vec3(-0.022f, 0.002f, 0.018f)}, 0.0055f, M_LEAD, kBrass * 0.6f, 0.4f);
        rod(solid, {c + vec3(-0.09f, -0.08f, 0.09f), c + vec3(-0.12f, -0.22f, 0.12f), c + vec3(-0.135f, -0.36f, 0.13f)}, 0.0045f, M_LEATHER, vec3(0.25f, 0.18f, 0.12f), 0.4f, 6);
        // Hangs from its top; the ear at the bottom.
        props[Receiver] = lathe({{0.0f, 0.016f}, {0.010f, 0.012f}, {0.012f, 0.0f}, {0.017f, -0.010f}, {0.019f, -0.090f}, {0.018f, -0.118f}, {0.031f, -0.140f}, {0.034f, -0.152f}, {0.030f, -0.158f}, {0.0f, -0.155f}}, 24).paint(M_ENAMEL, vec3(0.012f), 0.35f);
        rod(props[Receiver], {{0, -0.13f, -0.016f}, {-0.008f, -0.16f, -0.03f}, {0.0f, -0.23f, -0.02f}}, 0.0045f, M_LEATHER, vec3(0.25f, 0.18f, 0.12f), 0.4f, 6);
        cradle = place(hook + vec3(-0.022f, -0.006f, 0.018f));
        dangling = glm::translate(mat4(1), c + vec3(-0.135f, -0.36f, 0.13f)) * place({0, 0, 0}, 0.4f, vec3(1), PI) * place({0, 0.155f, 0});
        blocks.push_back({c.x - 0.15f, kBack - 0.2f, c.x + 0.17f, kBack + 0.10f});
    }
}

// ---------------------------------------------------------------- the children's end

void SchoolPlace::buildDesks() {
    Rng rng(1928);
    for (int k = 0; k < 6; ++k) {
        const vec3 at((k % 3 - 1) * kColumns, 0, k < 3 ? kFrontRow : kBackRow);
        desks[static_cast<size_t>(k)] = at;
        blocks.push_back({at.x - 0.33f, at.z - 0.24f, at.x + 0.33f, at.z + 0.80f});
        if (!high_) {
            const mat4 stand = place(at + vec3(rng.range(-0.05f, 0.05f), -0.025f, rng.range(-0.05f, 0.05f)), rng.range(-0.12f, 0.12f), vec3(1), rng.range(-0.05f, 0.05f), rng.range(-0.07f, 0.07f));
            solid.add(deskIron(kIron, 0.6f), stand);
            for (int w = 0; w < 9; ++w) {
                const vec3 q = vec3(stand * vec4((w % 2 ? 0.285f : -0.285f), w % 3 ? 0.59f : 0.40f, w % 3 ? rng.range(-0.15f, 0.15f) : rng.range(0.45f, 0.70f), 1));
                hangWeed(solid, q, rng.range(0.08f, 0.32f), rng.range(0.012f, 0.03f), rng.next());
            }
            boxes_.push_back({at + vec3(-0.3f, 0.40f, -0.18f), at + vec3(0.3f, 0.60f, 0.18f), vec3(0.03f)});
            continue;
        }
        solid.add(deskIron(vec3(0.20f), 0.35f), place(at));
        solid.add(deskWood(), place(at));
        boxes_.push_back({at + vec3(-0.32f, 0.60f, -0.22f), at + vec3(0.32f, 0.72f, 0.22f), vec3(0.18f, 0.12f, 0.07f)});
        const char* ids[] = {"desk-annie", "desk-joan", "desk-tom", "desk-hale", "desk-william", "desk-peter"};
        lean(ids[k], at + vec3(0, 0.70f, 0.03f), 0.34f, 1.5f, at + vec3(0.02f, 1.17f, 0.56f));
        // What each of them keeps in there.
        const mat4 in = place(at + vec3(0, 0.612f, 0.02f));
        for (int b = 0; b < 2; ++b)
            solid.add(box({0.15f, 0.018f, 0.21f}, 0.002f).paint(b ? M_LEATHER : M_CANVAS, b ? vec3(0.30f, 0.16f, 0.12f) : vec3(0.30f, 0.38f, 0.34f), 0.3f), in * place({-0.20f + 0.01f * (k % 3) + 0.01f * b, 0.010f + 0.019f * b, 0.02f}, 0.10f * (k % 4) - 0.12f * b));
        if (k == Annie) {
            solid.add(lathe({{0.0f, 0.115f}, {0.011f, 0.115f}, {0.012f, 0.095f}, {0.020f, 0.080f}, {0.0235f, 0.070f}, {0.0235f, 0.0f}, {0.0f, 0.0f}}, 20).paint(M_GLASS, vec3(0.60f, 0.26f, 0.08f), 0.5f), in * place({0.06f, 0.024f, 0.03f}, 0, vec3(1), PI / 2, 0.7f));
            solid.add(sheet(10, 10, [](float u, float v) { return vec3((u - 0.5f) * 0.14f, 0.012f + 0.012f * noise3(vec3(u * 4, v * 4, 2)), (v - 0.5f) * 0.13f); }).paint(M_CLOTH, vec3(0.86f, 0.86f, 0.80f), 0.2f), in * place({0.17f, 0, -0.03f}, 0.4f));
        } else if (k == Joan) {
            solid.add(box({0.20f, 0.008f, 0.15f}, 0.001f).paint(M_CONCRETE, vec3(0.060f, 0.064f, 0.070f), 0.1f), in * place({0.10f, 0.006f, 0.03f}, -0.12f));
            for (float s : {-1.0f, 1.0f}) solid.add(box({0.21f, 0.011f, 0.012f}, 0.002f).paint(M_VARNISH, kOak, 0.3f), in * place({0.10f, 0.006f, 0.03f}, -0.12f) * place({0, 0, s * 0.077f}));
            solid.add(ribbon({{0.02f, 0.016f, -0.02f}, {0.07f, 0.030f, 0.02f}, {0.12f, 0.018f, 0.00f}, {0.17f, 0.028f, 0.05f}, {0.21f, 0.014f, 0.09f}}, 0.022f, {0, 0, 1}, 31).paint(M_CLOTH, vec3(0.55f, 0.07f, 0.09f), 0.2f), in);
        } else if (k == Tom) {
            solid.add(sheet(8, 6, [](float u, float v) { return vec3((u - 0.5f) * 0.16f, 0.010f + 0.05f * std::pow(std::abs(v - 0.5f), 1.2f), (v - 0.5f) * 0.20f); }).paint(M_PAPER, vec3(0.90f, 0.86f, 0.74f), 0.1f), in * place({0.09f, 0, 0.01f}, 0.22f));
            for (int w = 0; w < 5; ++w) solid.add(box({0.11f, 0.0006f, 0.0016f}).paint(M_ENAMEL, vec3(0.03f, 0.03f, 0.07f)), in * place({0.09f, 0.013f + 0.004f * std::abs(w - 2), 0.01f}, 0.22f) * place({0, 0.001f, -0.055f + 0.026f * w}));
        } else if (k == Hale) {
            solid.add(musselShell(0.075f), in * place({0.02f, 0.012f, 0.05f}, 0.9f, vec3(1), 0.2f));
            solid.add(box({0.125f, 0.0014f, 0.085f}).paint(M_PAPER, vec3(0.95f, 0.91f, 0.78f), 0.1f), in * place({0.15f, 0.004f, 0.00f}, -0.20f));
            for (int w = 0; w < 3; ++w) solid.add(box({0.085f, 0.0005f, 0.0024f}).paint(M_ENAMEL, vec3(0.05f, 0.05f, 0.09f)), in * place({0.15f, 0.0052f, 0.0f}, -0.20f) * place({-0.008f, 0, -0.022f + 0.021f * w}));
        } else if (k == William) {
            const mat4 tray = in * place({0.10f, 0.0f, 0.02f}, 0.35f);
            for (float s : {-1.0f, 1.0f}) {
                block(solid, {0, 0, 0}, {0, 0, 0}, M_VOID);
                solid.add(box({0.085f, 0.018f, 0.0015f}).paint(M_PAPER, vec3(0.70f, 0.55f, 0.36f), 0.1f), tray * place({0, 0.010f, s * 0.028f}));
                solid.add(box({0.0015f, 0.018f, 0.056f}).paint(M_PAPER, vec3(0.70f, 0.55f, 0.36f), 0.1f), tray * place({s * 0.042f, 0.010f, 0}));
            }
            solid.add(box({0.085f, 0.0015f, 0.056f}).paint(M_CLOTH, vec3(0.85f), 0.1f), tray * place({0, 0.003f, 0}));
            // Brown, barred, and very tidy, with its feet together.
            Mesh wren = sculpt([](vec3 p) {
                float d = sdEllipsoid(p, {0.021f, 0.0125f, 0.0135f});
                d = smin(d, sdEllipsoid(p - vec3(0.024f, 0.001f, 0), {0.0098f, 0.0088f, 0.0088f}), 0.006f);
                d = smin(d, sdCapsule(p, {0.032f, 0.001f, 0}, {0.044f, 0.000f, 0}, 0.0024f, 0.0006f), 0.002f);
                d = smin(d, sdRoundBox(p - vec3(-0.029f, 0.003f, 0), {0.012f, 0.0012f, 0.0045f}, 0.001f), 0.004f);
                return smin(d, sdEllipsoid(p - vec3(-0.004f, 0.004f, 0.009f), {0.018f, 0.0055f, 0.0055f}), 0.003f);
            }, {-0.05f, -0.02f, -0.022f}, {0.05f, 0.02f, 0.022f}, 0.0016f);
            for (Vertex& v : wren.v) v.material = M_CLOTH, v.tint = vec4(glm::mix(vec3(0.30f, 0.17f, 0.09f), vec3(0.55f, 0.44f, 0.30f), ss(0.002f, -0.008f, v.p.y)) * (1.0f + 0.35f * std::sin(v.p.x * 900)), 0.2f);
            solid.add(wren, tray * place({-0.004f, 0.016f, 0}, 0.06f));
        } else {
            const vec3 glass[] = {{0.10f, 0.25f, 0.55f}, {0.55f, 0.12f, 0.08f}, {0.12f, 0.42f, 0.20f}, {0.70f, 0.55f, 0.20f}, {0.75f, 0.75f, 0.70f}};
            for (int b = 0; b < 13; ++b) solid.add(ball(b == 4 ? 0.0125f : 0.0085f, 14).paint(M_ENAMEL, glass[b % 5], 0.4f), in * place({0.02f + 0.021f * (b % 5) + 0.006f * noise3(vec3(b * 1.7f)), 0.0095f, -0.02f + 0.026f * (b / 5) + 0.006f * noise3(vec3(b * 2.3f, 1, 1))}));
            solid.add(sheet(10, 10, [](float u, float v) { return vec3((u - 0.5f) * 0.12f, 0.006f + 0.010f * noise3(vec3(u * 5, v * 5, 6)), (v - 0.5f) * 0.10f); }).paint(M_LEATHER, vec3(0.45f, 0.30f, 0.20f), 0.2f), in * place({0.20f, 0, 0.09f}, 0.5f));
        }
    }
    if (!high_) look("frames", desks[Joan] + vec3(0, 0.5f, 0.2f), 0.7f, 2.4f);
}

void SchoolPlace::buildStove() {
    const vec3 s(2.95f, 0, -0.42f);
    solid.add(potStove(high_ ? vec3(0.22f, 0.21f, 0.20f) : vec3(0.60f, 0.50f, 0.44f)), high_ ? place(s) : place(s + vec3(0, -0.02f, 0), 0, vec3(1), 0.05f, 0.09f));
    if (high_) solid.add(tube({s + vec3(0, 0.95f, 0), s + vec3(0, kHigh + 0.1f, 0)}, {0.062f}, 18).paint(M_IRON, vec3(0.2f), 0.4f));
    else {
        solid.add(tube({s + vec3(-0.08f, 0.95f, 0.04f), s + vec3(-0.12f, 1.75f, 0.08f)}, {0.062f}, 18, false).paint(M_IRON, vec3(0.6f, 0.45f, 0.38f), 0.5f));
        solid.add(tube({vec3(2.45f, 0.10f, -1.75f), vec3(2.95f, 0.09f, -3.10f)}, {0.062f}, 18, false).paint(M_IRON, vec3(0.6f, 0.45f, 0.38f), 0.5f));
    }
    pillars.push_back({s.x, s.z, 0.27f});
    boxes_.push_back({s + vec3(-0.19f, 0.25f, -0.19f), s + vec3(0.19f, 1.0f, 0.19f), vec3(0.03f)});
    // Its door, on the side toward the room.
    const float x = s.x - 0.185f;
    block(solid, {x - 0.030f, 0.48f, s.z - 0.105f}, {x + 0.02f, 0.74f, s.z + 0.105f}, M_IRON, high_ ? vec3(0.2f) : vec3(0.5f, 0.42f, 0.38f), 0.4f, 0.006f);
    block(solid, {x - 0.0315f, 0.505f, s.z - 0.080f}, {x - 0.025f, 0.715f, s.z + 0.080f}, high_ ? M_GLOW : M_VOID, vec3(0.95f, 0.30f, 0.06f), high_ ? 0.035f : 0.0f);
    if (high_) {
        slab(solid, {x - 0.030f, 0.50f, s.z + 0.105f}, {-0.13f, 0, 0.11f}, {0, 0.22f, 0}, 0.014f, M_IRON, vec3(0.2f), 0.4f);
        for (int k = 0; k < 3; ++k) solid.add(tube({s + vec3(-0.55f, 0.04f + 0.07f * (k == 2), 0.55f + 0.09f * (k % 2)), s + vec3(-0.13f, 0.045f + 0.07f * (k == 2), 0.60f + 0.09f * (k % 2))}, {0.042f}, 10).paint(M_WOOD, vec3(0.6f, 0.45f, 0.35f), 0.4f));
    }
    look(high_ ? "fire" : "stove", {x, 0.72f, s.z}, 0.34f, 2.0f);
}

void SchoolPlace::buildPegs() {
    Rng rng(6);
    const float x = kX - 0.012f, y = 1.52f;
    block(solid, {x - 0.02f, y - 0.05f, -3.55f}, {x, y + 0.05f, -1.45f}, high_ ? M_VARNISH : M_WOOD, high_ ? kOak * 0.7f : kDarkWood, 0.4f, 0.004f);
    const vec3 dyes[] = {{0.55f, 0.18f, 0.14f}, {0.30f, 0.40f, 0.55f}, {0.62f, 0.55f, 0.40f}, {0.34f, 0.36f, 0.28f}, {0.42f, 0.30f, 0.22f}, {0.36f, 0.34f, 0.36f}, {0.18f, 0.20f, 0.26f}};
    for (int k = 0; k < 7; ++k) {
        const vec3 peg(x - 0.02f, y, -3.42f + 0.31f * k);
        rod(solid, {peg, peg + vec3(-0.07f, 0.02f, 0)}, 0.009f, high_ ? M_VARNISH : M_WOOD, high_ ? kOak * 0.8f : kDarkWood, 0.4f);
        if (!high_) {
            if (k == 2 || k == 5) hangWeed(solid, peg + vec3(-0.05f, 0, 0), 0.35f, 0.05f, rng.next());
            continue;
        }
        const float tall = k == 6 ? 0.98f : rng.range(0.58f, 0.74f);
        const Mesh c = coat(k == 6 ? Coat::Wool : k == 1 || k == 4 ? Coat::Plaid : Coat::Child, dyes[k], static_cast<uint32_t>(k) + 3);
        const mat4 hung = place(peg + vec3(-0.085f, 0.01f, 0), -PI / 2 + rng.range(-0.1f, 0.1f));
        solid.add(c, hung * place({}, 0, vec3(k == 6 ? 0.90f : tall * 0.98f, tall, tall * 0.95f)));
        if (k == 0) solid.add(mittens(vec3(0.40f, 0.10f, 0.09f), 2), hung * place({0.01f, 0, 0.055f}, 0.06f));
        if (k == 3) solid.add(scarf(vec3(0.46f, 0.36f, 0.18f), 5), hung * place({0, 0.004f, 0.045f}, 0, {0.8f, 0.72f, 1}));
        if (k == 5) solid.add(knitCap(vec3(0.17f, 0.23f, 0.33f), 4), hung * place({0, 0.012f, 0.060f}, 0.2f, vec3(0.86f)));
    }
    // A shelf over them for dinner pails and hats.
    const float top = 1.80f;
    const auto shelf = [&](float drop) { return place({x - 0.13f, top - drop * 0.5f, -2.50f}, 0, vec3(1), -drop * 0.46f); };
    solid.add(box({0.26f, 0.024f, 2.10f}, 0.003f).paint(high_ ? M_VARNISH : M_WOOD, high_ ? kOak * 0.55f : kDarkWood, 0.4f).grain(Mesh::Deep), shelf(high_ ? 0.0f : 0.34f));
    for (float z : {-3.40f, -2.50f, -1.60f}) {
        if (!high_ && z > -2.0f) continue;
        rod(solid, {{x, top - 0.20f, z}, {x - 0.03f, top - 0.16f, z}, {x - 0.17f, top - 0.022f, z}, {x - 0.23f, top - 0.014f, z}}, 0.007f, M_IRON, kIron * 0.6f, 0.4f, 7);
    }
    if (high_) {
        for (int k = 0; k < 5; ++k) solid.add(pail(k % 2 ? vec3(0.42f, 0.40f, 0.36f) : vec3(0.40f, 0.20f, 0.14f)), place({x - 0.13f + 0.02f * noise3(vec3(k * 3.0f)), top + 0.012f, -3.38f + 0.27f * k}, 0.8f * k + 0.3f, vec3(1.0f + 0.12f * noise3(vec3(k * 5.0f, 1, 1)))));
        solid.add(books(0.30f, 0.21f, 9), place({x - 0.05f, top + 0.012f, -1.93f}, -PI / 2));
    } else {
        for (int k = 0; k < 3; ++k) solid.add(drowned(pail(vec3(0.40f, 0.26f, 0.18f)), static_cast<uint32_t>(k) + 2), place({x - 0.25f - 0.22f * k, 0.03f + 0.05f * (k == 1), -1.85f + 0.36f * k}, 1.1f * k, vec3(1), k == 1 ? PI / 2 : 0.25f));
        solid.add(drowned(boots(vec3(0.10f, 0.08f, 0.07f), 3), 6), place({x - 0.20f, 0, -3.05f}, -PI / 2 + 0.2f, vec3(0.62f)));
    }
    if (high_) {
        look("coats", {x - 0.15f, 1.15f, -2.5f}, 0.75f, 2.2f);
        blocks.push_back({x - 0.28f, -3.65f, x + 0.2f, -1.35f});
        for (int k = 0; k < 6; ++k)  // boots under them, in pairs
            for (float s : {-1.0f, 1.0f}) solid.add(box({0.17f, 0.12f, 0.055f}, 0.022f).paint(M_LEATHER, vec3(0.20f, 0.13f, 0.10f), 0.35f), place({x - 0.13f, 0.061f, -3.42f + 0.31f * k + 0.038f * s}, 0.08f * s));
    }
}

// ---------------------------------------------------------------- outside

Valley SchoolPlace::valley() const {
    return {[this](vec2 p) { return ground.contains(p) ? ground.height(p) : lie(p); }, {-134, -134}, {134, 134}, {-11, -50, 13, 30}, kShore - broadGround({0, -90}) - 0.34f, 32};
}

void SchoolPlace::buildOutside() {
    Rng rng(1861);
    const auto on = [&](float x, float z, float sink = 0) { return vec3(x, (ground.contains({x, z}) ? groundAt({x, z}) : lie({x, z})) - sink, z); };
    if (high_) {  // shapes in the green, and weed that stands up because it can
        for (vec4 t : {vec4(-7.5f, -3.4f, 0.24f, 0.10f), vec4(-8.6f, 1.9f, 0.30f, -0.08f)}) drownedTree(solid, on(t.x, t.y, 0.3f), glm::normalize(vec3(t.w, 1, 0.05f)), t.z, t.z * 8.0f, 4, rng.next());
        for (int k = 0; k < 60; ++k) {
            const vec3 p = on(-rng.range(4.6f, 9.0f), rng.range(-6, 5), 0.05f);
            const float len = rng.range(0.6f, 2.2f), lean = rng.range(0.1f, 0.4f);
            solid.add(ribbon({p, p + vec3(lean * 0.2f, len * 0.35f, 0), p + vec3(lean * 0.6f, len * 0.7f, 0.05f), p + vec3(lean * 1.2f, len, 0.1f)}, rng.range(0.03f, 0.08f), {0, 0, 1}, rng.next()).paint(M_WEED, vec3(0.7f, 0.9f, 0.7f), 0.8f));
        }
        return;
    }
    // The street comes up to the door and bends round the school to the right. The yard had a fence of its own,
    // and an elm has come down over the road he came by.
    Barriers bars(*this, 47);
    bars.fallen({-4.6f, 17.5f}, {5.0f, 17.0f}, 0.42f);
    bars.thorn({{-0.6f, 17.05f}, {5.1f, 16.7f}}, 0.95f);  // its top, and what has grown up through it
    bars.wall({{-5.0f, 18.2f}, {-5.0f, 5.9f}}, 1.05f, true);
    bars.pickets({{-5.2f, 5.6f}, {-9.0f, 5.6f}, {-9.0f, -7.4f}}, vec3(1.05f, 1.02f, 0.94f), 0.12f);
    bars.wire({{-9.0f, -7.8f}, {-8.9f, -14.9f}});
    bars.wall({{5.2f, 18.2f}, {9.4f, 8.6f}, {9.4f, -20.5f}}, 1.05f, true);
    bars.wall({{4.6f, -9.0f}, {4.2f, -20.5f}}, 0.95f);
    bars.rails({{4.0f, -15.0f}, {-8.7f, -15.0f}});
    // A swing with one rope, a pump, a woodpile that never got burned.
    {
        const vec3 p = on(-3.3f, 9.4f), top = p + vec3(0, 2.55f, 0);
        for (float s : {-1.0f, 1.0f})
            for (float z : {-0.75f, 0.75f}) beam(solid, p + vec3(1.25f * s + 0.02f, -0.2f, z), top + vec3(1.2f * s, 0, 0), 0.05f, M_WOOD, kGrayWood * 0.7f);
        beam(solid, top - vec3(1.45f, 0, 0), top + vec3(1.45f, 0, 0), 0.06f, M_WOOD, kGrayWood * 0.7f);
        rod(solid, {top + vec3(-0.45f, 0, 0), top + vec3(-0.44f, -1.95f, 0.02f)}, 0.011f, M_CANVAS, vec3(0.6f), 0.6f, 6);
        rod(solid, {top + vec3(0.05f, 0, 0), top + vec3(0.05f, -0.6f, 0.03f)}, 0.011f, M_CANVAS, vec3(0.6f), 0.6f, 6);
        solid.add(box({0.50f, 0.03f, 0.18f}, 0.004f).paint(M_WOOD, kGrayWood, 0.6f), place(top + vec3(-0.32f, -2.12f, 0.03f), 0.3f, vec3(1), 0, -0.75f));
        for (int k = 0; k < 9; ++k) hangWeed(solid, top + vec3(-1.3f + 0.32f * k, -0.04f, 0), rng.range(0.1f, 0.6f), 0.03f, rng.next());
        for (float s : {-1.0f, 1.0f})
            for (float z : {-0.65f, 0.65f}) pillars.push_back({p.x + 1.25f * s, p.z + z, 0.08f});
        look("swing", top + vec3(-0.3f, -1.6f, 0), 0.7f, 3.2f, false);
        const vec3 q = on(3.6f, 7.2f, 0.1f);
        solid.add(tube({q, q + vec3(0, 1.05f, 0)}, {0.055f}, 12).paint(M_IRON, kIron, 0.5f));
        solid.add(ball(0.075f).paint(M_IRON, kIron, 0.5f), place(q + vec3(0, 1.08f, 0)));
        rod(solid, {q + vec3(0, 0.82f, 0.03f), q + vec3(0, 0.80f, 0.20f), q + vec3(0, 0.70f, 0.24f)}, 0.026f, M_IRON, kIron, 0.5f, 10);
        rod(solid, {q + vec3(0, 1.10f, -0.05f), q + vec3(0, 1.22f, -0.20f), q + vec3(0, 0.75f, -0.46f)}, 0.014f, M_IRON, kIron, 0.5f);
        pillars.push_back({q.x, q.z, 0.14f});
        for (int k = 0; k < 40; ++k) solid.add(tube({vec3(-4.30f, 0, 0), vec3(-3.88f, 0, 0)}, {rng.range(0.045f, 0.075f)}, 8).paint(M_WOOD, kDarkWood * rng.range(0.6f, 1.1f), 0.7f), glm::translate(mat4(1), on(0, 0) * vec3(0, 0, 0) + vec3(0, lie({-4.1f, 0}) + 0.06f + 0.125f * (k / 10), -4.0f + 0.14f * (k % 10) + 0.07f * ((k / 10) % 2))));
        blocks.push_back({-4.6f, -4.3f, -3.7f, -2.5f});
    }
    // Up the hill: the meetinghouse, roofless, with its bell still hung. Down it: what he walked past.
    struct Spot { float x, z, yaw; House h; };
    const Spot town[] = {
        {5.5f, -46, 0.05f, {9.5f, 15.0f, 6.0f, 4.4f, 0.16f, 0.80f, 4, 13.5f}},
        {-13, 24, 1.45f, {6.5f, 8.5f, 3.4f, 2.6f, 0.30f, 0.55f, 3}},
        {15, 30, -1.5f, {6.0f, 7.5f, 3.0f, 2.4f, 0.42f, 0.70f, 3}},
        {-18, -14, 1.2f, {7.0f, 9.0f, 4.2f, 2.8f, 0.34f, 0.60f, 3}},
        {20, -8, -1.4f, {6.0f, 7.0f, 3.0f, 2.6f, 0.45f, 0.60f, 3}},
    };
    uint32_t seed = 1700;
    for (const Spot& s : town) solid.add(house(s.h, ++seed), place(on(s.x, s.z, 0.35f), s.yaw, vec3(1), 0.015f * noise3(vec3(s.x)), 0.03f * noise3(vec3(s.z))));
    for (vec3 c : {vec3(-10, 32, 5.6f), vec3(13, 14, 5.2f), vec3(-14, 2, 5.4f), vec3(15, -26, 5.6f)}) solid.add(chimney(c.z, ++seed, 4), place(on(c.x, c.y, 0.2f), rng.range(0, 6.3f), vec3(1), 0, rng.range(-0.05f, 0.05f)));
    for (vec3 t : {vec3(-7.6f, 14, 0.34f), vec3(-7.0f, -7.5f, 0.38f), vec3(11.6f, 2, 0.34f), vec3(11.4f, -14, 0.36f), vec3(1.0f, -21, 0.32f), vec3(-12, -30, 0.40f), vec3(22, 18, 0.42f), vec3(-24, 10, 0.44f)})
        drownedTree(solid, on(t.x, t.y, 0.3f), glm::normalize(vec3(rng.range(-0.14f, 0.14f), 1, rng.range(-0.14f, 0.14f))), t.z, t.z * 8.0f, 4, rng.next());
    lakeBed(solid, valley(), 1940);
    woods(solid, valley(), 4200, 1929);
    newHarken(solid, lights, valley(), 1936);
    meetinghouse = on(5.5f, -40) + vec3(0, 7, 0);
}

// ---------------------------------------------------------------- what moves

void SchoolPlace::buildLoose() {
    if (!high_) {  // what has come up through the floor by the end of the night, as deep as his ankles, and out over the step
        const auto level = [](float x, float z) {
            const float ripple = 0.0016f * noise3(vec3(x * 5, z * 5, 2)) + 0.0009f * noise3(vec3(x * 17, z * 17, 4));
            return glm::mix(0.075f, -0.012f, ss(kFront - 0.10f, kFront + 0.30f, z)) - 0.16f * ss(kFront + 1.10f, kFront + 1.35f, z) + ripple;
        };
        props[Pool].add(sheet(150, 120, [&](float u, float v) { const float x = glm::mix(-kX, kX, v), z = glm::mix(kBack, kFront - 0.02f, u); return vec3(x, level(x, z), z); }));
        props[Pool].add(sheet(60, 40, [&](float u, float v) {
            const float z = glm::mix(kFront - 0.02f, kFront + 2.0f, u), x = (v - 0.5f) * 2 * (kDoorHalf + 0.25f * ss(kFront + 0.3f, kFront + 1.3f, z) * (1 + 0.5f * noise3(vec3(z * 3, v * 2, 1))));
            return vec3(x, level(x, z), z);
        }));
        props[Pool].smooth().paint(M_ENAMEL, vec3(0.010f, 0.012f, 0.012f), 1);
    }
    props[Lid] = deskLid();
    props[HaleLid] = props[Lid];
    // Two strokes down, two up, and then somebody stopped him.
    const vec2 w[] = {{-0.075f, 0.085f}, {-0.045f, 0.0f}, {-0.012f, 0.080f}, {0.018f, 0.004f}, {0.034f, 0.046f}};
    for (int k = 0; k < 4; ++k) {
        const auto under = [](vec2 q) { return vec3(q.x, -0.0095f - 0.177f * (0.185f + q.y), 0.140f + q.y); };
        rod(props[HaleLid], {under(w[k]), glm::mix(under(w[k]), under(w[k + 1]), 0.5f), under(w[k + 1])}, 0.0032f, M_WOOD, vec3(1.7f, 1.25f, 0.75f), 0, 6);
    }
    props[Chalk] = tube({{0, 0, 0}, {0.012f, -0.012f, 0.055f}}, {0.0055f}, 8).paint(M_CONCRETE, kChalk);
    props[Hat] = fedora();
    // One tongue of the fire, as tall as it is long.
    Mesh tongue;
    for (float turn : {0.0f, 1.2f, 2.3f}) tongue.add(ribbon({{0, 0, 0}, {0.006f, 0.05f, 0}, {-0.004f, 0.11f, 0.004f}, {0.003f, 0.17f, 0}, {0, 0.215f, 0}}, 0.026f, {1, 0, 0}, 77), glm::rotate(mat4(1), turn, vec3(0, 1, 0)));
    for (Vertex& v : tongue.v) {
        const float up = glm::clamp(v.p.y / 0.215f, 0.0f, 1.0f);
        v.p.x *= 1 - 0.9f * up * up, v.p.z *= 1 - 0.9f * up * up;
        v.material = M_GLOW, v.tint = vec4(glm::mix(vec3(1.0f, 0.62f, 0.20f), vec3(1.0f, 0.24f, 0.05f), up), 0.40f - 0.28f * up);
    }
    props[Flame] = tongue;
    if (!high_) return;
    for (size_t which : {static_cast<size_t>(Dust), static_cast<size_t>(Dust2)}) {
        Mesh d;
        Rng rng(static_cast<uint32_t>(400 + which));
        for (int k = 0; k < 1500; ++k) {
            const vec3 p(rng.range(-kX, kX), rng.range(0.05f, kHigh), rng.range(kBack, kFront));
            const float s = rng.range(0.0010f, 0.0030f) * (rng.f() < 0.05f ? 1.8f : 1.0f);
            const mat4 at = place(p, rng.range(0, 6), vec3(s), rng.range(0, 6), rng.range(0, 6));
            Mesh flake;
            for (vec2 c : {vec2(-1, -0.7f), vec2(1, -0.9f), vec2(0.8f, 0.9f), vec2(-0.7f, 1)}) flake.v.push_back({vec3(c, 0), vec3(0, 0, 1)});
            flake.i = {0, 1, 2, 0, 2, 3};
            d.add(flake.paint(M_CONCRETE, vec3(1.2f, 1.25f, 1.05f), 0), at);
        }
        props[which] = d;
    }
}

// ---------------------------------------------------------------- where he can go

float SchoolPlace::groundAt(vec2 p) const {
    if (inside({p.x, 0, p.y}) || (std::abs(p.x) < kDoorHalf && p.y > 0 && p.y < kFront + kWall)) return silt.w ? std::max(silt.height(p), 0.0f) : 0.0f;
    if (!high_ && std::abs(p.x) < 0.95f && p.y > 0 && p.y < kFront + kWall + 0.62f) return -0.02f;
    if (!high_ && std::abs(p.x) < 1.1f && p.y > 0 && p.y < kFront + kWall + 1.06f) return -0.17f;
    return ground.contains(p) ? ground.height(p) : lie(p);
}

vec2 SchoolPlace::walk(vec2 from, vec2 to, float r) const {
    vec2 p = to;
    const float gap = kDoorHalf - r - 0.03f, edge = kFront + kWall + r;
    // Ease a walker who is nearly lined up into the doorway instead of stopping them on the jamb.
    const float off = std::abs(p.x), dz = std::abs(from.y - to.y);
    if (open && off > gap && off < 0.95f && p.y > kFront - r - 0.6f && p.y < edge + 0.7f) p.x -= std::copysign(std::min(off - gap, dz * 1.3f), p.x);
    const vec2 lo(-kX + r, kBack + r), hi(kX - r, kFront - r);
    const auto room = [&](vec2 q) { return q.x >= lo.x - 0.001f && q.x <= hi.x + 0.001f && q.y >= lo.y - 0.001f && q.y <= hi.y + 0.001f; };
    const auto way = [&](vec2 q) { return open && std::abs(q.x) <= gap + 0.001f && q.y > 0 && q.y < edge + 0.001f; };
    const auto house = [&](vec2 q) { return std::abs(q.x) < kX + kWall + r && q.y > kBack - kWall - r && q.y < edge; };
    for (int pass = 0; pass < 3; ++pass) {
        p = around(p, r);
        if (!house(p) || room(p) || way(p)) continue;
        vec2 best = from;
        float least = 1e9f;
        const auto offer = [&](vec2 q) {
            if (const float d = glm::distance(q, p); d < least) least = d, best = q;
        };
        const bool in = room(from), through = way(from);
        if (in) offer(glm::clamp(p, lo, hi));
        if (through) offer({glm::clamp(p.x, -gap, gap), p.y});
        if (!in && !through) {
            offer({p.x < 0 ? -kX - kWall - r : kX + kWall + r, p.y});
            offer({p.x, p.y < 0 ? kBack - kWall - r : edge});
        }
        p = best;
    }
    if (!house(p)) p.y = glm::clamp(p.y, kNorth, south);
    return p;
}

vec2 SchoolPlace::facing(vec3 point) const {
    const Figure& f = people[0];
    const vec3 d = glm::transpose(f.bones[static_cast<size_t>(f.bone("head"))].frame) * (vec3(glm::inverse(seat) * vec4(point, 1)) - eyes);
    return {std::atan2(d.x, d.z), std::atan2(d.y, glm::length(vec2(d.x, d.z)))};
}

Hit SchoolPlace::cast(vec3 o, vec3 d) const {
    Hit h{60.0f, o + d * 60.0f, -d, vec3(0.1f)};
    const auto take = [&](float t, vec3 n, vec3 albedo) {
        if (t > 0.05f && t < h.distance) h = {t, o + d * t, n, albedo};
    };
    float before = 0;
    for (float t = 0.2f; t < 60; t += 0.2f + 0.05f * t) {
        const vec3 p = o + d * t;
        if (p.y < groundAt({p.x, p.z})) {
            float a = before, b = t;
            for (int k = 0; k < 7; ++k) {
                const float m = 0.5f * (a + b);
                const vec3 q = o + d * m;
                (q.y < groundAt({q.x, q.z}) ? b : a) = m;
            }
            take(b, {0, 1, 0}, inside(p) ? vec3(0.11f, 0.10f, 0.09f) : vec3(0.10f, 0.085f, 0.07f));
            break;
        }
        before = t;
    }
    const auto meets = [&](vec3 lo, vec3 hi, float& enter, float& leave) {
        const vec3 inv = 1.0f / (d + vec3(1e-6f)), a = (lo - o) * inv, b = (hi - o) * inv, n = glm::min(a, b), f = glm::max(a, b);
        enter = std::max(n.x, std::max(n.y, n.z)), leave = std::min(f.x, std::min(f.y, f.z));
        return enter <= leave && leave > 0;
    };
    const auto normal = [&](vec3 p, vec3 lo, vec3 hi, float out) {
        const vec3 q = glm::abs((p - (lo + hi) * 0.5f) / ((hi - lo) * 0.5f));
        vec3 n(0);
        const int axis = q.x > q.y && q.x > q.z ? 0 : q.y > q.z ? 1 : 2;
        n[axis] = (p[axis] > (lo[axis] + hi[axis]) / 2 ? 1.0f : -1.0f) * out;
        return n;
    };
    float enter, leave;
    for (const Solid& s : boxes_)
        if (meets(s.lo, s.hi, enter, leave) && enter > 0) take(enter, normal(o + d * enter, s.lo, s.hi, 1), s.albedo);
    const vec3 lo(-kX, -1, kBack), hi(kX, kHigh, kFront);
    if (meets(lo, hi, enter, leave)) {
        const bool in = enter < 0;
        const float t = in ? leave : enter;
        const vec3 p = o + d * t, n = normal(p, lo, hi, in ? -1.0f : 1.0f);
        const bool door = open && std::abs(p.z - kFront) < 0.02f && std::abs(p.x) < kDoorHalf && p.y < kDoorTop;
        bool hole = door || (!high_ && std::abs(n.y) > 0.5f && p.x > -0.6f);
        for (float z : {-2.60f, -0.40f, 1.80f}) hole |= std::abs(p.x + kX) < 0.02f && std::abs(p.z - z) < 0.5f && p.y > 1.0f && p.y < 2.65f;
        const bool board = std::abs(p.z - kBack) < 0.02f && std::abs(p.x) < 1.6f && p.y > 1.0f && p.y < 2.28f;
        if (!hole) take(t, n, board ? vec3(0.02f) : p.y > 1.05f ? vec3(0.30f, 0.28f, 0.22f) : vec3(0.12f, 0.14f, 0.11f));
    }
    return h;
}
