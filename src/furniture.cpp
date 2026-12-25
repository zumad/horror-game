#include "furniture.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include <glm/gtc/matrix_transform.hpp>
#include <stb_image.h>

#include "assets.h"
#include "util.h"

using glm::mat4;
using glm::vec2;
using glm::vec3;
using glm::vec4;

namespace {
constexpr float PI = 3.14159265f;
const vec3 kBlack(0.012f), kChrome(0.33f, 0.34f, 0.36f);
}  // namespace

void block(Mesh& m, vec3 lo, vec3 hi, Material mat, vec3 tint, float wet, float bevel) {
    const vec3 d = hi - lo;
    m.add(box(d, bevel).paint(mat, tint, wet).grain(d.y > 1.5f * std::max(d.x, d.z) ? Mesh::Up : d.z > 1.5f * std::max(d.x, d.y) ? Mesh::Deep : Mesh::Across), place((lo + hi) * 0.5f));
}
void rod(Mesh& m, std::vector<vec3> way, float r, Material mat, vec3 tint, float wet, int sides) {
    m.add(tube(way, {r}, sides).paint(mat, tint, wet));
}
Mesh picture(const std::string& name, float w, float h, int across) {
    const std::string file = asset(name);
    int wide = 0, high = 0, n = 0;
    unsigned char* data = stbi_load_from_memory(reinterpret_cast<const unsigned char*>(file.data()), static_cast<int>(file.size()), &wide, &high, &n, 1);
    if (!data) throw std::runtime_error("cannot read " + name);
    const int down = static_cast<int>(static_cast<float>(across) * h / w);
    Mesh m = sheet(down, across, [=](float u, float v) { return vec3((v - 0.5f) * w, (u - 0.5f) * h, 0); });
    m.paint(M_PAPER);
    for (Vertex& v : m.v) {  // the average of a few dots of it, on old paper
        const int x = static_cast<int>((v.p.x / w + 0.5f) * static_cast<float>(wide)), y = static_cast<int>((0.5f - v.p.y / h) * static_cast<float>(high)), r = std::max(1, wide / across / 2);
        float sum = 0, count = 0;
        for (int b = std::max(0, y - r); b <= std::min(high - 1, y + r); ++b)
            for (int a = std::max(0, x - r); a <= std::min(wide - 1, x + r); ++a) sum += static_cast<float>(data[b * wide + a]) / 255, count += 1;
        const float t = std::pow(sum / std::max(count, 1.0f), 2.2f);
        v.tint = vec4(vec3(0.020f, 0.016f, 0.012f) + vec3(0.78f, 0.70f, 0.55f) * t, 0);
    }
    stbi_image_free(data);
    return m;
}
Mesh ball(float r, int sides) {
    std::vector<vec2> p;
    for (int k = 0; k <= 8; ++k) p.push_back({r * std::sin(k * PI / 8), r * std::cos(k * PI / 8)});
    return lathe(p, sides);
}
Mesh sandal(bool left) {
    // Made as the right one, x toward the big toe, and turned over for the left.
    const auto step = [](float a, float b, float v) { return glm::smoothstep(a, b, v); };
    const auto middle = [=](float z) { return 0.007f * step(-0.01f, 0.085f, z) - 0.002f * step(0.03f, -0.03f, z); };
    const auto wide = [=](float z) { return 0.0255f - 0.003f * std::exp(-std::pow((z + 0.012f) / 0.02f, 2.0f)) + 0.0085f * step(-0.01f, 0.04f, z); };
    const auto outline = [=](vec3 p) {
        const float w = wide(p.z);
        return glm::length(vec2(p.x - middle(p.z), std::max(std::abs(p.z) - (0.086f - w), 0.0f))) - w;
    };
    const auto last = [=](vec3 p) {  // the foot that is not in it
        const float high = 0.021f + 0.026f * step(0.085f, 0.0f, p.z), w = std::max(wide(p.z) * std::sqrt(std::max(1 - std::pow(std::max(p.z - 0.045f, 0.0f) / 0.0405f, 2.0f), 0.002f)), 0.002f);
        const float r = std::pow(std::pow(std::abs(p.x - middle(p.z)) / w, 2.5f) + std::pow(std::max(p.y - 0.010f, 0.0f) / high, 2.5f), 0.4f);
        return (r - 1) * std::min(w, high);
    };
    constexpr float kSole = 0.0105f;
    Mesh m = surface([=](vec3 p) {
        const float d = outline(p), x = p.x - middle(p.z), skin = std::abs(last(p)) - 0.0012f, over = kSole - 0.002f - p.y;
        const float sole = std::max(d - 0.0015f, std::abs(p.y - 0.0045f) - 0.0045f), heel = std::max({d - 0.0005f, std::abs(p.y - 0.001f) - 0.007f, p.z + 0.036f});
        const float inner = std::max(d + 0.0015f, std::abs(p.y - 0.0092f) - 0.0013f);
        float toe = std::max({skin, 0.030f - 0.55f * std::abs(x) - p.z, over, d + 0.0002f});
        for (int k = 0; k < 4; ++k) {  // leaves cut in it
            const float t = static_cast<float>(k) - 1.5f, turn = 0.24f * t;
            vec2 q(x - 0.0088f * t, p.z - (0.052f - 0.0016f * t * t));
            q = {q.x * std::cos(turn) - q.y * std::sin(turn), q.x * std::sin(turn) + q.y * std::cos(turn)};
            toe = std::max(toe, 0.0024f * std::clamp(1.0f - q.y * 40, 0.4f, 1.4f) - glm::length(vec2(q.x, std::max(std::abs(q.y) - 0.006f, 0.0f))));
        }
        const float bar = std::max({skin, std::abs(x) - 0.0052f, std::abs(p.z - 0.008f) - 0.025f, 0.025f - p.y});
        const float strap = std::max({std::abs(last(p) - 0.0010f) - 0.0013f, std::abs(p.z + 0.018f + 0.10f * (p.y - 0.03f)) - 0.0052f, over});
        const float top = 0.024f + 0.018f * step(-0.018f, -0.055f, p.z) + 0.002f * std::cos(x * 90);
        const float back = std::max({std::abs(d + 0.0012f - 0.05f * (p.y - 0.01f) * step(-0.05f, -0.08f, p.z)) - 0.0012f, p.z + 0.006f - 0.35f * (0.024f - p.y), p.y - top, over});
        return std::min({sole, heel, inner, toe, bar, strap, back});
    }, {-0.045f, -0.009f, -0.092f}, {0.050f, 0.064f, 0.092f}, 0.00125f);
    const vec3 hide(0.74f, 0.37f, 0.20f);
    m.paint(M_LEATHER, hide, 0.1f);
    for (Vertex& v : m.v) {
        const float d = outline(v.p), worn = 0.5f + 0.5f * noise3(v.p * 60.0f), fine = 0.5f + 0.5f * noise3(v.p * 210.0f + 5.0f);
        vec3 c = hide * (0.75f + 0.5f * worn);
        if (v.p.y < 0.0088f && (d > -0.0006f || v.n.y < -0.5f)) {  // crepe, gray with walking
            c = glm::mix(vec3(2.3f, 1.75f, 1.05f), vec3(0.75f, 0.62f, 0.48f), glm::clamp(0.25f + 0.9f * fine + 40 * (0.004f - v.p.y), 0.0f, 1.0f));
        } else if (v.p.y < 0.0112f) {  // inside: paler, and dark where a heel and five toes were
            const float heel = std::exp(-glm::dot(vec2(v.p.x, v.p.z + 0.060f), vec2(v.p.x, v.p.z + 0.060f)) * 4200), ball = std::exp(-glm::dot(vec2(v.p.x - 0.004f, v.p.z - 0.032f), vec2(v.p.x - 0.004f, v.p.z - 0.032f)) * 2600);
            c = vec3(1.45f, 0.95f, 0.58f) * (0.8f + 0.3f * worn) * (1 - 0.55f * std::max(heel, ball));
        } else {  // scuffed at the toe, and pale along its cut edges
            c = glm::mix(c, vec3(1.7f, 1.2f, 0.8f), 0.75f * step(0.060f, 0.082f, v.p.z) * step(0.45f, 0.75f, 0.6f * fine + 0.4f * worn));
        }
        v.tint = vec4(c, v.tint.a);
    }
    // The buckle, and the end of the strap through it.
    const vec3 at(-0.0262f, 0.030f, -0.018f);
    std::vector<vec3> frame;
    for (const vec2 q : {vec2(-0.0068f, -0.0055f), {0.0068f, -0.0055f}, {0.0068f, 0.0055f}, {-0.0068f, 0.0055f}, {-0.0068f, -0.0055f}}) frame.push_back(at + vec3(-0.0012f + 0.25f * q.y, q.y, q.x));
    m.add(tube(frame, {0.0009f}, 6).paint(M_CHROME, vec3(0.75f, 0.72f, 0.62f)));
    m.add(tube({at + vec3(-0.0026f, -0.0050f, 0), at + vec3(-0.0010f, 0.0062f, 0)}, {0.0007f}, 5).paint(M_CHROME, vec3(0.75f, 0.72f, 0.62f)));
    if (left) {
        for (Vertex& v : m.v) v.p.x = -v.p.x, v.n.x = -v.n.x;
        for (size_t k = 0; k + 2 < m.i.size(); k += 3) std::swap(m.i[k + 1], m.i[k + 2]);
    }
    return m;
}

Mesh sheetOfPaper(float w, float d, vec3 tint) { return box({w, 0.0012f, d}).paint(M_PAPER, tint); }

Mesh cushion(vec3 size, float round, float puff) {
    return sculpt([=](vec3 p) {
        return sdRoundBox(p, size * 0.5f, round) - puff * std::max(0.0f, 1 - 4 * p.x * p.x / (size.x * size.x)) * std::max(0.0f, 1 - 4 * p.y * p.y / (size.y * size.y));
    }, -size * 0.5f - vec3(0.02f + puff), size * 0.5f + vec3(0.02f + puff), 0.012f);
}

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

Mesh footprints(uint32_t seed, vec3 tint, float wet) {
    Mesh m;
    Rng rng(seed);
    // What is wet, told apart by how far a point is from any of it. The edges have run a little.
    const auto print = [&](vec2 at, float turn, bool shod) {
        const float out = shod ? -1.0f : 1.0f;  // the left is the one with the sandal
        const auto off = [=](vec2 p) {
            const auto oval = [&](vec2 c, vec2 r) { return (glm::length((p - c) / r) - 1) * std::min(r.x, r.y); };
            float d = std::min(oval({0, 0.062f}, {0.019f, 0.022f}), oval({0.002f * out, -0.030f}, {0.027f, 0.030f}));
            if (shod) return std::min(oval({0, -0.022f}, {0.030f, 0.054f}), oval({0, 0.066f}, {0.024f, 0.026f}));
            d = std::min(d, oval({0.013f * out, 0.018f}, {0.009f, 0.040f}));  // the outside edge of it. The arch stays dry
            for (int k = 0; k < 5; ++k) d = std::min(d, oval({(-0.020f + 0.0105f * k) * out, -0.074f + 0.0022f * k * k}, vec2(k ? 0.0048f : 0.0082f, k ? 0.0058f : 0.0095f)));
            return d;
        };
        constexpr int nx = 44, nz = 92;
        Mesh s = sheet(nz, nx, [&](float u, float v) { return vec3((v - 0.5f) * 0.10f, 0, (u - 0.5f) * 0.22f); });
        std::vector<uint32_t> kept;
        for (size_t k = 0; k < s.i.size(); k += 3) {
            const vec3 c = (s.v[s.i[k]].p + s.v[s.i[k + 1]].p + s.v[s.i[k + 2]].p) / 3.0f;
            if (off({c.x, c.z}) + 0.0030f * noise3(vec3(c.x * 160, c.z * 160, static_cast<float>(seed))) < 0.0015f) kept.insert(kept.end(), {s.i[k], s.i[k + 1], s.i[k + 2]});
        }
        s.i = std::move(kept);
        m.add(s, place({at.x, 0, at.y}, turn));
    };
    print({-0.052f, 0.085f}, 0.10f, true);
    print({0.050f, -0.085f}, -0.08f, false);
    for (int k = 0; k < 7; ++k) m.add(lathe({{0.0f, 0.0002f}, {1.0f, 0.0f}}, 12), place({rng.range(-0.13f, 0.13f), 0, rng.range(-0.18f, 0.20f)}, 0, vec3(rng.range(0.003f, 0.009f), 1, rng.range(0.003f, 0.009f))));
    return m.paint(M_ENAMEL, tint, wet);
}

void fieldTelephone(Mesh& t, Mesh& receiver) {
    t.add(box({0.21f, 0.22f, 0.10f}, 0.014f).paint(M_CANVAS, vec3(0.130f, 0.155f, 0.085f), 0.15f), place({0, 0.11f, 0.02f}));
    t.add(box({0.215f, 0.075f, 0.108f}, 0.012f).paint(M_CANVAS, vec3(0.105f, 0.128f, 0.070f), 0.15f), place({0, 0.2f, 0.022f}));
    t.add(box({0.024f, 0.045f, 0.006f}, 0.002f).paint(M_LEAD, vec3(1.6f, 1.4f, 0.9f)), place({0, 0.158f, 0.078f}));
    t.add(tube({{0.105f, 0.09f, 0.02f}, {0.125f, 0.09f, 0.02f}, {0.128f, 0.13f, 0.02f}, {0.150f, 0.13f, 0.02f}}, {0.005f, 0.005f, 0.005f, 0.008f}, 8).paint(M_LEAD, vec3(1.3f)));
    t.add(tube({{-0.1f, 0.2f, 0.0f}, {-0.07f, 0.36f, -0.05f}, {0.0f, 0.42f, -0.075f}, {0.07f, 0.36f, -0.05f}, {0.1f, 0.2f, 0.0f}}, {0.006f}, 6).paint(M_LEATHER, vec3(0.6f)));
    // The handset lies across the top.
    receiver.add(tube({{-0.085f, 0.268f, 0.02f}, {-0.04f, 0.285f, 0.02f}, {0.04f, 0.285f, 0.02f}, {0.085f, 0.268f, 0.02f}}, {0.012f, 0.0135f, 0.0135f, 0.012f}, 10).paint(M_PAINT, vec3(0.03f)));
    for (float s : {-1.0f, 1.0f})
        receiver.add(lathe({{0.0f, 0.0f}, {0.026f, 0.002f}, {0.029f, 0.012f}, {0.02f, 0.03f}, {0.012f, 0.036f}}, 16).paint(M_PAINT, vec3(0.03f)), place({s * 0.088f, 0.24f, 0.02f}, 0, vec3(1), 0, -s * 0.2f));
}

Mesh coat(Coat kind, vec3 cloth, uint32_t seed) {
    // By the loop in its collar: the shoulders fall in, the sleeves hang, and the weight of the wool makes the folds.
    const bool child = kind == Coat::Child || kind == Coat::Plaid;
    const float hem = kind == Coat::Plaid ? 0.86f : child ? 1.02f : 1.12f, n = static_cast<float>(seed) * 1.7f, over = child ? 0.030f : 0.012f;
    const auto triangle = [](vec2 p, vec2 a, vec2 b, vec2 c) {  // how far in (below nothing) or out of it
        const auto edge = [&](vec2 u, vec2 v) { return glm::dot(p - u, glm::normalize(vec2(v.y - u.y, u.x - v.x))); };
        return std::max({edge(a, b), edge(b, c), edge(c, a)});
    };
    const auto lapel = [=](vec3 p) {
        const vec2 q(std::abs(p.x), p.y);
        return child ? 1.0f : std::min(triangle(q, {0.004f, -0.415f}, {0.092f, -0.215f}, {0.022f, -0.075f}), triangle(q, {0.050f, -0.185f}, {0.108f, -0.180f}, {0.045f, -0.070f}));
    };
    const auto front = [=](vec3 p) { return p.x - over - 0.014f * ss(0.5f, hem, -p.y) * std::sin(p.y * 9.0f + n); };  // where one side lies over the other
    const auto flap = [=](vec3 p) {
        const vec2 q(std::abs(p.x) - 0.105f, p.y + 0.655f - 0.10f * (std::abs(p.x) - 0.105f));
        return std::max(std::abs(q.x) - 0.056f, std::abs(q.y) - 0.026f);
    };
    const auto wool = [=](vec3 p) {
        const float down = -p.y, s = p.x < 0 ? -1.0f : 1.0f;
        const float wide = 0.066f + 0.104f * ss(0.03f, 0.27f, down) + (child ? 0.090f : 0.058f) * ss(0.42f, hem, down), deep = 0.040f + 0.040f * ss(0.04f, 0.36f, down) + 0.026f * ss(0.6f, hem, down);
        // Below, it falls in pipes. Above, everything pulls toward the hook.
        const float falls = ss(0.36f, hem, down), wave = std::sin(p.x * 47.0f + 2.6f * noise3(vec3(p.x * 5, p.y * 1.1f, n)) + n) + 0.4f * std::sin(p.x * 96.0f + 2 * p.y + n);
        const float pull = std::sin(std::atan2(p.x, down + 0.05f) * 21.0f + n) * ss(0.10f, 0.20f, down) * ss(0.62f, 0.34f, down);
        const float fold = 0.013f * falls * wave * (p.z > 0 ? 1.0f : 0.4f) + 0.0045f * pull + 0.008f * noise3(p * vec3(8, 4, 8) + n);
        const vec2 q(p.x / wide, p.z / deep);
        const float body = std::max({(glm::length(vec2(std::pow(std::abs(q.x), 1.30f), q.y)) - 1) * deep * 0.72f + fold, -down + 0.050f, down - hem + 0.012f * noise3(vec3(p.x * 6, n, 5)) + 0.25f * fold});
        const vec3 a(0.075f * s, -0.120f, 0), b((0.176f + 0.004f * s) * s, -0.255f, 0.006f), c((0.232f + 0.012f * s) * s, -0.57f, 0.022f), d((0.226f - 0.012f * s) * s, -0.83f - 0.018f * s, 0.044f);
        const vec3 r = p + vec3(0, 0, 0.008f * std::sin(p.y * 52.0f + 4.0f * noise3(p * 6.0f + n)) * ss(0.36f, 0.52f, down) * ss(0.80f, 0.62f, down));  // a sleeve remembers the elbow
        const float cuff = child ? 0.0f : 0.006f * ss(0.002f, -0.002f, 0.765f + 0.018f * s - down), end = 0.835f + 0.018f * s;
        const float arm = std::min({sdCapsule(r, a, b, 0.040f, 0.060f), sdCapsule(r, b, c, 0.060f, 0.052f), sdCapsule(r, c, d, 0.052f, 0.055f)}) - cuff;
        const float sleeve = std::max(std::max(arm, down - end), -std::max(arm + 0.012f, end - 0.045f - down));  // and there is nobody in it
        float all = smin(body, sleeve, 0.003f + 0.022f * ss(0.40f, 0.20f, down));
        // The collar, standing at the back and turned down over itself.
        const float t = down - 0.016f, ring = std::abs(glm::length(vec2(p.x / (0.058f + 0.40f * t), p.z / (0.044f + 0.34f * t))) - 1) * 0.052f - 0.0085f;
        const float open = p.z > 0 ? 0.010f + (child ? 0.10f : 0.42f) * t - std::abs(p.x) : -1.0f;
        all = smin(all, std::max({ring, open, down - (child ? 0.118f : 0.098f) - 0.012f * ss(0, 0.05f, p.z), -down + 0.008f}), 0.004f);
        if (p.z > 0 && all < 0.03f) {
            all -= 0.0085f * ss(0.002f, -0.003f, lapel(p)) + 0.0065f * ss(0.002f, -0.002f, flap(p)) * (sleeve > body ? 1.0f : 0.0f);
            if (down > (child ? 0.12f : 0.40f)) all -= 0.0090f * ss(0.002f, -0.002f, front(p)) * ss(-0.13f, -0.02f, front(p)) * (sleeve > body ? 1.0f : 0.0f);
            if (kind == Coat::Plaid) all -= 0.007f * ss(0.024f, 0.020f, std::abs(down - 0.545f)) * (sleeve > body ? 1.0f : 0.0f);  // a belt
        }
        return all;
    };
    Mesh m = sculpt(wool, {-0.33f, -1.17f, -0.13f}, {0.33f, 0.01f, 0.16f}, 0.0088f).smooth();
    m.paint(kind == Coat::Canvas ? M_CANVAS : M_WOOL, cloth);
    // Seams are darker than cloth: dust, and shade no lamp gets into.
    const auto line = [](float d) { return std::exp(-(d / 0.0065f) * (d / 0.0065f)); };
    for (Vertex& v : m.v) {
        const vec3 p = v.p;
        vec3 tint = cloth * (0.92f + 0.22f * noise3(p * 6.0f + n));
        const float across = 0.21f + 0.02f * (p.x > 0 ? 1.0f : -1.0f);
        if (kind == Coat::Plaid) {
            const auto band = [](float x, float every, float wide) { return std::abs(x / every - std::floor(x / every) - 0.5f) < 0.5f * wide / every ? 1.0f : 0.0f; };
            const float a = band(p.x + 0.006f * noise3(p * 8.0f), 0.105f, 0.050f), b = band(p.y, 0.105f, 0.050f);
            tint = glm::mix(tint, vec3(0.055f, 0.050f, 0.050f), 0.42f * a + 0.42f * b);
            if (p.z > 0 && std::abs(-p.y - 0.545f) < 0.022f && std::abs(p.x) < across) tint = vec3(0.05f, 0.04f, 0.035f);
        }
        if (p.z > 0) {
            float dark = std::max(0.6f * line(flap(p)), 0.9f * line(lapel(p)));
            if (-p.y > (child ? 0.12f : 0.40f) && std::abs(p.x) < 0.15f) dark = std::max(dark, 0.95f * line(front(p) - 0.003f));
            tint *= 1 - 0.75f * dark;
        }
        tint *= 1 - 0.35f * ss(hem - 0.16f, hem, -p.y + 0.05f * noise3(p * 14.0f + n));  // what the hem has been through
        v.tint = vec4(glm::max(tint, vec3(0.008f)), v.tint.a);
    }
    // Buttons, wherever the cloth is just there.
    const auto button = [&](float x, float y, float r) {
        float z = 0.155f;
        while (z > 0 && wool({x, y, z}) > 0.0005f) z -= 0.0015f;
        m.add(lathe({{0.0f, 0.0052f}, {0.55f * r, 0.0050f}, {0.75f * r, 0.0064f}, {0.95f * r, 0.0056f}, {r, 0.0025f}, {0.9f * r, 0.0f}}, 14).paint(M_ENAMEL, child ? vec3(0.06f, 0.05f, 0.045f) : vec3(0.045f, 0.028f, 0.018f), 0.15f), place({x, y, z}, 0, vec3(1), PI / 2 - 0.05f));
    };
    for (int k = 0; k < (child ? 4 : 3); ++k) {
        const float y = (child ? -0.21f : -0.45f) - 0.135f * static_cast<float>(k);
        if (kind == Coat::Plaid && k == 3) break;
        button(over - 0.020f, y, child ? 0.015f : 0.0125f);
        if (kind == Coat::Child) button(over - 0.095f, y, 0.015f);
    }
    if (kind == Coat::Plaid) block(m, {-0.024f, -0.567f, 0.088f}, {0.020f, -0.523f, 0.104f}, M_IRON, vec3(0.45f, 0.42f, 0.36f), 0.2f, 0.003f);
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

Mesh conifer(float tall, float wide, Rng& rng, int near) {
    Rng own(rng.next());
    for (int k = 0; k < 4; ++k) rng.next();
    Mesh tree;
    tree.add(tube({{0, 0, 0}, {own.range(-0.01f, 0.01f) * tall, tall * 0.6f, own.range(-0.01f, 0.01f) * tall}, {0, tall * 0.99f, 0}}, {tall * 0.013f, tall * 0.008f, tall * 0.001f}, near ? 9 : 4, false));
    // Boughs all the way up it, sagging, no two the same length. A few have died back.
    const int whorls = near == 2 ? 30 : near ? 22 : 15, each = near ? 7 : 6;
    const auto tri = [&](vec3 a, vec3 b, vec3 c, vec3 up) {
        for (vec3 p : {a, b, c}) tree.i.push_back(static_cast<uint32_t>(tree.v.size())), tree.v.push_back({p, up});
    };
    for (int s = 0; s < whorls; ++s) {
        const float a = (static_cast<float>(s) + own.f() * 0.6f) / static_cast<float>(whorls), y = tall * (0.10f + 0.88f * a), r = wide * 1.12f * std::pow(1.02f - a, 0.85f) * own.range(0.72f, 1.10f), turn = own.range(0, 6.28f);
        for (int b = 0; b < each; ++b) {
            const float way = turn + 6.283f * (static_cast<float>(b) + own.range(-0.3f, 0.3f)) / static_cast<float>(each), len = r * own.range(0.45f, 1.15f), sag = own.range(0.15f, 0.55f);
            if (own.f() < 0.08f) continue;
            const vec3 out(std::cos(way), 0, std::sin(way)), side(-out.z, 0, out.x), root(0, y + 0.04f * tall * (1 - a), 0), up = glm::normalize(vec3(0, 1, 0) + out * 0.5f);
            // It leaves the trunk level, hangs, and lifts a little again at the very end.
            const auto on = [&](float t) { return root + out * (len * t) + vec3(0, len * (0.10f * t - sag * t * t * (1.25f - 0.25f * t) + 0.06f * t * t * t), 0); };
            if (!near) {
                const vec3 mid = root + out * len * 0.55f + vec3(0, 0.02f * len, 0), tip = root + out * len + vec3(0, -sag * len, 0), drop(0, sag * len * 0.6f, 0);
                tri(root, mid - side * len * 0.42f - drop, tip, up), tri(root, tip, mid + side * len * 0.42f - drop, up);
                continue;
            }
            const int n = near == 2 ? std::max(5, static_cast<int>(len * 11)) : 5;
            if (own.f() < 0.07f * (1.2f - a)) {  // bare wood
                tri(on(0) - vec3(0, 0.012f, 0), on(0) + vec3(0, 0.012f, 0), on(0.8f), side);
                continue;
            }
            tri(on(0) - side * 0.016f, on(0) + side * 0.016f, on(1), up), tri(on(0) - vec3(0, 0.014f, 0), on(0) + vec3(0, 0.014f, 0), on(0.9f), side);
            for (int k = 0; k <= n; ++k)
                for (float e : {-1.0f, 1.0f}) {
                    const float t = 0.12f + 0.88f * (static_cast<float>(k) + own.range(-0.3f, 0.3f)) / static_cast<float>(n), wide_ = std::sin(PI * std::pow(glm::clamp(t, 0.0f, 1.0f), 0.62f)) * 0.42f + 0.05f;
                    const float l = len * wide_ * own.range(0.65f, 1.2f);
                    const vec3 from = on(std::min(t, 1.0f)), go = glm::normalize(out * own.range(0.55f, 1.0f) + side * e + vec3(0, own.range(-0.55f, -0.05f), 0)), tip = from + go * l;
                    const vec3 broad = glm::normalize(glm::cross(go, up)), hang(0, -own.range(0.02f, 0.10f) * l, 0);
                    const float w = near == 2 ? std::min(0.030f + 0.05f * l, 0.05f) : 0.10f * l + 0.02f;
                    const vec3 belly = glm::mix(from, tip, 0.45f) + hang;
                    tri(from, belly - broad * w, tip, up), tri(from, tip, belly + broad * w, up);
                    if (near < 2) continue;
                    // What grows out of that, and the needles on it.
                    for (float at : {0.35f, 0.68f})
                        for (float f : {-1.0f, 1.0f}) {
                            const vec3 q = glm::mix(from, tip, at) + hang * 0.8f;
                            tri(q - go * 0.016f, q + go * 0.016f, q + glm::normalize(go * 0.9f + broad * f + vec3(0, -0.25f, 0)) * l * (0.62f - 0.5f * at) * own.range(0.7f, 1.2f), up);
                        }
                }
        }
    }
    return tree.paint(M_WEED, vec3(0.30f, 0.42f, 0.30f), 0.2f);
}

// A black Ford of 1949, nose at +z, wheels on y = 0. Tudor, one owner, not washed.
