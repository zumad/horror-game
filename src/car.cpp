// The Ford: a black Custom of 1949, slab sides and a bullet in the grille, eight winters old.
#include <algorithm>
#include <cmath>
#include <functional>
#include <initializer_list>
#include <vector>

#include <glm/gtc/matrix_transform.hpp>

#include "furniture.h"
#include "util.h"

using glm::mat4;
using glm::vec2;
using glm::vec3;

namespace {
constexpr float PI = 3.14159265f;
const vec3 kBlack(0.012f), kChrome(0.66f, 0.66f, 0.67f), kInk(0.004f);

vec3 at(const mat4& m, vec3 p) { return vec3(m * glm::vec4(p, 1)); }

// A line through points (z, value), without corners.
float along(float z, std::initializer_list<vec2> way) {
    const vec2* p = way.begin();
    const int n = static_cast<int>(way.size());
    if (z <= p[0].x) return p[0].y;
    for (int k = 0; k + 1 < n; ++k) {
        if (z > p[k + 1].x) continue;
        const float wide = p[k + 1].x - p[k].x, t = (z - p[k].x) / wide;
        const auto lean = [&](int j) {
            if (j == 0 || j == n - 1) return 0.0f;
            const float a = (p[j].y - p[j - 1].y) / (p[j].x - p[j - 1].x), b = (p[j + 1].y - p[j].y) / (p[j + 1].x - p[j].x);
            return a * b <= 0 ? 0.0f : 2 * a * b / (a + b);
        };
        const float t2 = t * t, t3 = t2 * t;
        return (2 * t3 - 3 * t2 + 1) * p[k].y + (t3 - 2 * t2 + t) * wide * lean(k) + (3 * t2 - 2 * t3) * p[k + 1].y + (t3 - t2) * wide * lean(k + 1);
    }
    return p[n - 1].y;
}

float side(float z) { return along(z, {{-2.46f, 0.74f}, {-2.25f, 0.83f}, {-1.6f, 0.895f}, {0.0f, 0.91f}, {1.6f, 0.905f}, {2.2f, 0.87f}, {2.44f, 0.81f}}); }
float belt(float z) { return along(z, {{-2.46f, 0.84f}, {-2.1f, 0.93f}, {-1.3f, 0.985f}, {0.7f, 1.005f}, {1.6f, 0.985f}, {2.2f, 0.945f}, {2.44f, 0.90f}}); }
float hood(float z) { return along(z, {{0.70f, 1.115f}, {1.1f, 1.110f}, {1.7f, 1.075f}, {2.15f, 1.010f}, {2.40f, 0.925f}}); }
float trunk(float z) { return along(z, {{-2.44f, 0.84f}, {-2.25f, 0.955f}, {-1.9f, 1.035f}, {-1.45f, 1.085f}, {-1.05f, 1.105f}}); }
float roof(float z) { return along(z, {{-1.62f, 1.02f}, {-1.38f, 1.235f}, {-1.12f, 1.425f}, {-0.75f, 1.535f}, {-0.25f, 1.570f}, {0.22f, 1.558f}, {0.50f, 1.500f}, {0.92f, 1.120f}, {1.00f, 1.04f}}); }

float slab(vec2 p, vec2 half, float r) {
    const vec2 q = glm::abs(p) - half + r;
    return glm::length(glm::max(q, vec2(0))) + std::min(std::max(q.x, q.y), 0.0f) - r;
}

float over(vec3 p) {  // the roof and what holds it up; less than nothing under it
    const float e = 0.02f, steep = (roof(p.z + e) - roof(p.z - e)) / (2 * e);
    const float top = (p.y - roof(p.z) + 0.035f * std::pow(std::abs(p.x) / 0.62f, 2.4f)) / std::sqrt(1 + steep * steep);
    const float wall = (std::abs(p.x) - (0.755f - 0.27f * (p.y - 1.02f))) * 0.965f;
    return std::max({smax(top, wall, 0.10f), 0.86f - p.y, p.z - 0.99f, -1.60f - p.z});
}

float hull(vec3 p) {
    const float ax = std::abs(p.x), w = side(p.z), b = belt(p.z), low = 0.345f + 0.05f * ss(1.9f, 2.4f, std::abs(p.z));
    // The slab: fullest at the spear, and tucked in under it.
    const float tuck = 0.030f * std::pow((p.y - 0.74f) / 0.35f, 2.0f);
    float d = slab({ax + tuck, p.y - (b + low) / 2}, {w, (b - low) / 2}, 0.105f);
    const float bonnet = std::max(slab({p.x, p.y - (hood(p.z) + 0.6f) / 2}, {along(p.z, {{0.7f, 0.68f}, {1.6f, 0.62f}, {2.4f, 0.55f}}), (hood(p.z) - 0.6f) / 2}, 0.13f), 0.65f - p.z);
    const float lid = std::max(slab({p.x, p.y - (trunk(p.z) + 0.6f) / 2}, {along(p.z, {{-2.4f, 0.54f}, {-1.2f, 0.66f}}), (trunk(p.z) - 0.6f) / 2}, 0.12f), p.z + 0.95f);
    d = smin(d, std::min(bonnet, lid), 0.045f);
    // Both ends are bowed, and roll over at the top.
    d = smax(d, p.z - (2.440f - 0.11f * ax * ax - 0.085f * std::pow(std::max(0.0f, std::abs(p.y - 0.68f) - 0.05f) / 0.25f, 2.0f)), 0.075f);
    d = smax(d, -p.z - (2.470f - 0.10f * ax * ax - 0.13f * std::pow(std::max(0.0f, p.y - 0.62f) / 0.30f, 2.0f)), 0.10f);
    return smin(d, over(p), 0.035f);
}

float glassHoles(vec3 p) {
    const float ax = std::abs(p.x), high = p.y - roof(p.z) + 0.118f;
    // Beside: the door's window, a post, the little one behind it.
    const float door = smax(std::max({-0.225f - p.z, p.z - 0.605f, 1.070f - p.y}), high, 0.03f), quarter = smax(std::max({p.z + 0.315f, -1.15f - p.z, 1.070f - p.y}), high, 0.03f);
    const float beside = std::max(std::min(door, quarter), 0.45f - ax);
    const float lean = 0.27f * (p.y - 1.02f);
    const float front = std::max({1.095f - p.y, p.y - 1.485f, ax - (0.675f - lean), 0.30f - p.z});
    const float rear = std::max({1.165f - p.y, p.y - 1.440f, ax - (0.560f - lean), p.z + 0.95f});
    return std::min({beside, front, rear});
}

float shell(vec3 p) {
    const float ax = std::abs(p.x);
    float d = hull(p);
    const float room = std::min(std::max(over(p) + 0.050f, 0.95f - p.y), sdRoundBox(p - vec3(0, 0.680f, -0.13f), {0.805f, 0.280f, 1.03f}, 0.08f));
    d = std::max(d, -room);
    d = smax(d, -glassHoles(p), 0.012f);
    for (float z : {1.46f, -1.46f}) d = smax(d, -std::max(glm::length(vec2(p.y - 0.36f, p.z - z)) - (z > 0 ? 0.425f : 0.405f), 0.56f - ax), 0.015f);
    // The mouth: wide and low, with the bullet in it.
    d = smax(d, -std::max(slab({p.x, p.y - 0.690f}, {0.635f, 0.120f}, 0.10f), 2.24f - p.z), 0.015f);
    return d;
}

float find(const std::function<float(float)>& f, float out, float in) {  // where a line from outside meets the body
    float a = out, b = in;
    const float step = (in - out) / 90;
    for (int k = 0; k < 90 && f(b = a + step) > 0; ++k) a = b;
    for (int k = 0; k < 14; ++k) (f((a + b) / 2) > 0 ? a : b) = (a + b) / 2;
    return a;
}
vec3 beside(float s, float y, float z, float up = 0) { return {s * (find([&](float x) { return hull({x, y, z}); }, 1.1f, 0.3f) + up), y, z}; }
vec3 above(float x, float z, float up = 0) { return {x, find([&](float y) { return hull({x, y, z}); }, 1.8f, 0.4f) + up, z}; }
vec3 ahead(float s, float x, float y, float up = 0) { return {x, y, s * (find([&](float z) { return hull({x, y, s * z}); }, 2.7f, 1.6f) + up)}; }

void bright(Mesh& m, const std::vector<vec3>& way, float r, float much = 1, int sides = 7) { m.add(tube(way, {r}, sides).paint(M_CHROME, kChrome * much, 0.6f)); }
void seam(Mesh& m, const std::vector<vec3>& way, float r = 0.0045f) { m.add(tube(way, {r}, 5).paint(M_VOID)); }

// Mud up to the sills, road film over that, and rain on everything flat.
void weather(Mesh& m) {
    for (Vertex& v : m.v) {
        if (static_cast<int>(v.material + 0.5f) != M_ENAMEL) continue;
        const float wander = noise3(v.p * 5.0f) * 0.5f + noise3(v.p * 17.0f) * 0.3f, splash = ss(0.78f, 0.36f, v.p.y + 0.16f * wander);
        const float film = 0.16f + 0.20f * noise3(v.p * vec3(3.0f, 9.0f, 3.0f));
        const vec3 mud(0.052f, 0.043f, 0.032f);
        const float much = glm::clamp(0.85f * splash + film * 0.35f, 0.0f, 1.0f);
        vec3 c = glm::mix(vec3(v.tint), mud, much);
        v.tint = glm::vec4(c, glm::mix(v.tint.a, 0.10f, ss(0.15f, 0.8f, much)));
    }
}
}  // namespace

Sedan sedan() {
    Sedan c;
    const vec3 paint(0.0105f, 0.0130f, 0.0155f), cloth(0.105f, 0.090f, 0.072f);
    // The passenger's door is cut out of the same body, along the seam.
    // Up to the gutter, and through the whole thickness of the side: a skin left standing on the body would close it again.
    const auto opening = [](vec3 p) { return std::max({p.x + 0.45f, std::abs(p.z - 0.190f) - 0.445f, 0.415f - p.y, p.y - roof(p.z) + 0.074f}); };
    c.body = sculpt([&](vec3 p) { return std::max(shell(p), -opening(p)); }, {-1.0f, 0.28f, -2.56f}, {1.0f, 1.64f, 2.54f}, 0.0200f).paint(M_ENAMEL, paint, 0.9f);
    c.door = sculpt([&](vec3 p) { return std::max(shell(p), opening(p) + 0.0045f); }, {-1.0f, 0.38f, -0.32f}, {-0.45f, 1.60f, 0.70f}, 0.0170f).paint(M_ENAMEL, paint, 0.9f);
    // Whatever faces the seats is headliner above and door card below.
    for (Mesh* part : {&c.body, &c.door})
        for (Vertex& v : part->v) {
            const vec3 q = v.p + v.n * 0.03f;
            const bool roofed = over(q) < -0.055f && q.y > 1.06f, low = std::abs(q.x) < 0.815f && q.y > 0.42f && q.y < 1.06f && q.z > -1.16f && q.z < 0.90f;
            if ((roofed || low) && over(v.p) < -0.035f + (low ? 1.0f : 0.0f) && hull(v.p) < -0.03f) v.material = M_CLOTH, v.tint = glm::vec4(roofed ? cloth * 0.8f : cloth, 0);
        }
    weather(c.body), weather(c.door);
    Mesh &m = c.body, &d = c.door;

    for (float s : {-1.0f, 1.0f}) {
        Mesh& hung = s < 0 ? d : m;  // what sits on the door goes with it
        for (float z : {1.46f, -1.46f}) {
            // A dark well, so nobody looks through the car; a tire with a tread, a steel wheel, a cap that has lost its shine.
            m.add(lathe({{0.40f, 0.0f}, {0.40f, 0.20f}, {0.0f, 0.20f}}, 26).paint(M_VOID), place({s * 0.86f, 0.40f, z}, 0, vec3(1), 0, s * PI / 2));
            const mat4 hub = place({s * 0.765f, 0.352f, z}, 0, vec3(1), 0, -s * PI / 2);
            m.add(lathe({{0.0f, 0.02f}, {0.195f, 0.02f}, {0.200f, 0.052f}, {0.215f, 0.066f}, {0.245f, 0.082f}, {0.285f, 0.088f}, {0.322f, 0.080f}, {0.340f, 0.062f}, {0.344f, 0.052f}, {0.338f, 0.046f}, {0.352f, 0.042f}, {0.352f, 0.018f}, {0.345f, 0.014f}, {0.352f, 0.010f}, {0.352f, -0.014f}, {0.345f, -0.018f}, {0.352f, -0.022f}, {0.350f, -0.046f}, {0.330f, -0.078f}, {0.20f, -0.08f}}, 46)
                      .paint(M_LEATHER, vec3(0.045f, 0.043f, 0.040f), 0.25f), hub);
            for (int k = 0; k < 46; ++k) {
                const float a = 2 * PI * k / 46;
                for (float y : {0.030f, -0.034f}) m.add(box({0.030f, 0.028f, 0.012f}).paint(M_LEATHER, vec3(0.030f)), hub * place({0.349f * std::cos(a), y, 0.349f * std::sin(a)}, -a + PI / 2 + (y > 0 ? 0.0f : 0.07f)));
            }
            m.add(lathe({{0.200f, 0.050f}, {0.196f, 0.062f}, {0.186f, 0.060f}, {0.176f, 0.036f}, {0.150f, 0.030f}, {0.128f, 0.040f}, {0.0f, 0.040f}}, 40).paint(M_ENAMEL, vec3(0.022f, 0.024f, 0.026f), 0.3f), hub);
            for (int k = 0; k < 12; ++k) {
                const float a = 2 * PI * (k + 0.5f) / 12;
                m.add(box({0.028f, 0.004f, 0.012f}, 0.002f).paint(M_VOID), hub * place({0.163f * std::cos(a), 0.0345f, 0.163f * std::sin(a)}, -a + PI / 2));
            }
            m.add(lathe({{0.0f, 0.074f}, {0.030f, 0.073f}, {0.060f, 0.068f}, {0.064f, 0.064f}, {0.090f, 0.062f}, {0.114f, 0.050f}, {0.122f, 0.036f}}, 40).paint(M_CHROME, kChrome * 0.62f, 0.5f), hub);
            // The arch has a rolled lip.
            std::vector<vec3> lip;
            const float r = z > 0 ? 0.430f : 0.410f;
            for (int k = 0; k <= 26; ++k) {
                const float a = PI * (-0.02f + 1.04f * k / 26), y = 0.36f + r * std::sin(a);
                if (y > 0.40f) lip.push_back(beside(s, y, z + r * std::cos(a), 0.001f));
            }
            m.add(tube(lip, {0.0085f}, 8).paint(M_ENAMEL, paint * 1.1f, 0.5f));
        }
        // The spear along the side, in as many pieces as there are panels.
        const auto spear = [&](Mesh& to, float a, float b) {
            std::vector<vec3> way;
            for (int k = 0; k <= 14; ++k) { const float z = a + (b - a) * k / 14; way.push_back(beside(s, 0.795f + 0.012f * ss(1.2f, 2.3f, z), z, 0.002f)); }
            std::vector<float> r(way.size(), 0.0115f);
            r.front() = r.back() = 0.004f;
            to.add(tube(way, r, 8).paint(M_CHROME, kChrome, 0.6f));
        };
        spear(m, 2.18f, 0.655f), spear(hung, 0.615f, -0.235f), spear(m, -0.275f, -2.08f);
        // Seams: the doors, and where the fenders are bolted on.
        const auto gap = [&](std::vector<vec2> yz) { std::vector<vec3> way; for (size_t k = 0; k + 1 < yz.size(); ++k) for (int j = 0; j < 9; ++j) { const vec2 q = glm::mix(yz[k], yz[k + 1], j / 8.0f); way.push_back(beside(s, q.x, q.y, -0.0015f)); } seam(m, way); };
        if (s > 0) gap({{1.045f, 0.637f}, {0.43f, 0.637f}, {0.412f, 0.61f}, {0.412f, -0.23f}, {0.43f, -0.257f}, {1.045f, -0.257f}});
        gap({{0.985f, 0.90f}, {0.80f, 0.92f}, {0.42f, 0.90f}});
        gap({{0.40f, 0.93f}, {0.40f, -0.95f}});  // the sill
        // A handle with a button, a keyhole under it.
        const vec3 h0 = beside(s, 0.930f, -0.045f), h1 = beside(s, 0.930f, -0.185f);
        hung.add(tube({h0, h0 + vec3(s * 0.030f, 0.002f, -0.010f), h1 + vec3(s * 0.034f, 0.002f, 0.010f), h1 + vec3(s * 0.020f, 0, -0.012f)}, {0.0075f, 0.0095f, 0.0100f, 0.0070f}, 9).paint(M_CHROME, kChrome, 0.6f));
        hung.add(lathe({{0.0f, 0.004f}, {0.011f, 0.003f}, {0.013f, 0.0f}}, 14).paint(M_CHROME, kChrome * 0.8f, 0.5f), place(beside(s, 0.880f, -0.170f), 0, vec3(1), 0, -s * PI / 2));
        // Round the windows: bright strips, a gutter over the doors, the little triangle that turns.
        std::vector<vec3> gutter;
        for (int k = 0; k <= 34; ++k) {
            const float z = 0.86f - 2.16f * k / 34, y = roof(z) - 0.060f;
            if (y > 1.05f) gutter.push_back({s * (0.755f - 0.27f * (y - 1.02f) + 0.006f), y, z});
        }
        m.add(tube(gutter, {0.0085f}, 7).paint(M_ENAMEL, paint * 1.4f, 0.6f));
        const auto sill = [&](Mesh& to, float a, float b) { std::vector<vec3> way; for (int k = 0; k <= 8; ++k) { const float z = glm::mix(a, b, k / 8.0f); way.push_back({s * 0.752f, 1.066f, z}); } bright(to, way, 0.0075f); };
        sill(hung, 0.60f, -0.235f), sill(m, -0.305f, -1.17f);
        const auto post = [&](Mesh& to, float z, float r, float much) { bright(to, {{s * 0.743f, 1.066f, z}, {s * (0.755f - 0.27f * (roof(z) - 0.10f - 1.02f) - 0.010f), roof(z) - 0.095f, z}}, r, much); };
        post(hung, 0.395f, 0.0065f, 1.0f);
        // The frame the glass runs in, and the same round the little window.
        const auto runner = [&](Mesh& to, float front, float back) {
            std::vector<vec3> way;
            const auto put = [&](float y, float z) { way.push_back({s * (0.755f - 0.27f * (y - 1.02f) - 0.026f), y, z}); };
            const auto top = [](float z) { return roof(z) - 0.122f; };
            for (int k = 0; k <= 6; ++k) put(glm::mix(1.060f, top(front) - 0.02f, k / 6.0f), front);
            for (int k = 1; k < 16; ++k) { const float z = glm::mix(front, back, k / 16.0f); put(top(z), z); }
            for (int k = 0; k <= 6; ++k) put(glm::mix(top(back) - 0.02f, 1.060f, k / 6.0f), back);
            to.add(tube(way, {0.0165f}, 9).paint(M_ENAMEL, paint * 1.2f, 0.5f));
        };
        runner(hung, 0.603f, -0.226f), runner(m, -0.318f, -1.140f);
        // Lamps in the ends of the fenders. A bezel, a bowl, and the lens with its ribs.
        const vec3 eye = ahead(1, s * 0.700f, 0.800f);
        const mat4 lamp = place({s * 0.700f, 0.800f, eye.z - 0.012f}, 0, vec3(1), PI / 2);
        m.add(lathe({{0.098f, 0.022f}, {0.103f, 0.030f}, {0.112f, 0.029f}, {0.121f, 0.016f}, {0.124f, -0.03f}, {0.120f, -0.10f}}, 40).paint(M_CHROME, kChrome, 0.7f), lamp);
        m.add(sheet(26, 40, [](float u, float v) { const float a = 2 * PI * v, r = 0.0985f * u, x = r * std::cos(a); return vec3(x, 0.040f - 0.020f * u * u + 0.0012f * std::cos(x * 2 * PI / 0.0125f), r * std::sin(a)); }).paint(M_ENAMEL, vec3(0.20f, 0.205f, 0.20f), 0.9f), lamp);
        c.lenses.add(lathe({{0.0f, 0.044f}, {0.055f, 0.039f}, {0.098f, 0.025f}}, 24).paint(M_GLOW, vec3(1.0f, 0.90f, 0.68f), 0.5f), lamp);
        m.add(sheet(8, 24, [](float u, float v) { const float a = 2 * PI * v; return vec3(0.055f * u * std::cos(a), 0.018f * u * std::sin(a), 0.012f * (1 - u * u)); }).paint(M_ENAMEL, vec3(0.30f, 0.20f, 0.09f), 0.8f), place(ahead(1, s * 0.665f, 0.600f, 0.004f), s * 0.12f));
        // Behind: a red eye in a chrome spear at the end of each fender.
        const vec3 tail = ahead(-1, s * 0.735f, 0.815f);
        m.add(lathe({{0.0f, 0.030f}, {0.020f, 0.027f}, {0.034f, 0.016f}, {0.040f, 0.0f}}, 22).paint(M_ENAMEL, vec3(0.17f, 0.008f, 0.006f), 0.9f), place(tail + vec3(0, 0, -0.004f), 0, {1.55f, 1, 0.92f}, -PI / 2));
        m.add(tube({tail + vec3(-s * 0.075f, 0, 0.004f), tail + vec3(-s * 0.13f, 0, -0.002f), tail + vec3(-s * 0.23f, -0.002f, -0.004f)}, {0.020f, 0.013f, 0.003f}, 10).paint(M_CHROME, kChrome, 0.6f));
        std::vector<vec3> bezel;
        for (int k = 0; k <= 24; ++k) bezel.push_back(tail + vec3(0.066f * std::cos(k * PI / 12), 0.041f * std::sin(k * PI / 12), 0.0f));
        bright(m, bezel, 0.0065f);
    }

    // The hood: a raised rib, a crest, the line where it opens. The same for the trunk, with its handle.
    std::vector<vec3> rib, shut[2], back[2];
    for (int k = 0; k <= 22; ++k) rib.push_back(above(0, 0.93f + 1.36f * k / 22, 0.002f));
    m.add(tube(rib, {0.0085f}, 8).paint(M_CHROME, kChrome, 0.6f));
    m.add(tube({above(0, 2.27f, 0.004f), above(0, 2.33f, 0.018f), above(0, 2.40f, 0.012f)}, {0.010f, 0.024f, 0.006f}, 12).paint(M_CHROME, kChrome, 0.7f));
    for (int j = 0; j < 2; ++j) {
        const float s = j ? 1.0f : -1.0f;
        for (int k = 0; k <= 24; ++k) shut[j].push_back(above(s * along(0.82f + 1.52f * k / 24, {{0.7f, 0.665f}, {1.6f, 0.615f}, {2.34f, 0.555f}}), 0.82f + 1.52f * k / 24, -0.001f));
        for (int k = 0; k <= 20; ++k) back[j].push_back(above(s * along(-1.42f - 0.93f * k / 20, {{-2.35f, 0.52f}, {-1.42f, 0.615f}}), -1.42f - 0.93f * k / 20, -0.001f));
        seam(m, shut[j]), seam(m, back[j]);
    }
    std::vector<vec3> lip, cowl;
    for (int k = 0; k <= 22; ++k) { const float x = -0.555f + 1.11f * k / 22; lip.push_back(ahead(1, x, 0.852f, -0.001f)); cowl.push_back(above(-0.60f + 1.20f * k / 22, 0.985f, -0.001f)); }
    seam(m, lip), seam(m, cowl);
    const vec3 grip = ahead(-1, 0, 0.90f);
    m.add(tube({grip + vec3(-0.055f, 0, 0), grip + vec3(-0.045f, 0, -0.026f), grip + vec3(0.045f, 0, -0.026f), grip + vec3(0.055f, 0, 0)}, {0.008f}, 8).paint(M_CHROME, kChrome, 0.6f));

    // The mouth. Black behind, a bar across it with a lamp's worth of bullet in the middle, and a bright lip.
    m.add(sheet(2, 2, [](float u, float v) { return vec3(-0.66f + 1.32f * u, 0.56f + 0.26f * v, 2.262f); }).paint(M_VOID));
    std::vector<vec3> ring, bar;
    for (int k = 0; k <= 72; ++k) {
        const float a = 2 * PI * k / 72, cx = std::cos(a), cy = std::sin(a), e = 0.38f;
        const float x = 0.632f * std::copysign(std::pow(std::abs(cx), e), cx), y = 0.690f + 0.119f * std::copysign(std::pow(std::abs(cy), 0.62f), cy);
        ring.push_back(ahead(1, x, y, 0.002f));
    }
    bright(m, ring, 0.0125f, 1, 9);
    for (int k = 0; k <= 24; ++k) { const float x = -0.615f + 1.23f * k / 24; bar.push_back({x, 0.690f, 2.405f - 0.13f * x * x}); }
    m.add(tube(bar, {0.027f}, 12).paint(M_CHROME, kChrome, 0.7f));
    m.add(lathe({{0.0f, 0.172f}, {0.022f, 0.168f}, {0.050f, 0.150f}, {0.076f, 0.115f}, {0.092f, 0.070f}, {0.097f, 0.030f}, {0.110f, 0.026f}, {0.118f, 0.014f}, {0.118f, -0.020f}, {0.100f, -0.05f}}, 40).paint(M_CHROME, kChrome, 0.7f), place({0, 0.690f, 2.392f}, 0, vec3(1), PI / 2));
    for (float s : {-1.0f, 1.0f}) for (float x : {0.30f, 0.46f}) block(m, {s * x - 0.006f, 0.585f, 2.33f}, {s * x + 0.006f, 0.795f, 2.36f}, M_CHROME, kChrome * 0.4f, 0.4f);

    // Bumpers: pressed steel, thick as a hand is wide, with two guards each. The front one has met a post.
    for (float s : {-1.0f, 1.0f}) {
        const float reach = s > 0 ? 2.600f : 2.595f;
        const auto line = [=](float u) { return vec3(u * 0.955f, 0.470f - (s > 0 ? 0.018f * std::exp(-std::pow((u + 0.72f) / 0.10f, 2.0f)) : 0.0f), s * (reach - 0.055f * u * u - 0.215f * std::pow(std::abs(u), 5.0f) - (s > 0 ? 0.030f * std::exp(-std::pow((u + 0.72f) / 0.08f, 2.0f)) : 0.0f))); };
        Mesh blade = sheet(18, 64, [&](float v, float t) {  // a flattened C, bright outside
            const float u = 2 * t - 1, a = PI * (v - 0.5f) * 1.06f, tall = 0.083f * (1 - 0.35f * std::pow(std::abs(u), 9.0f));
            return line(u) + vec3(0, tall * std::sin(a), s * (0.040f * std::pow(std::max(std::cos(a), 0.0f), 0.55f) + 0.006f * std::cos(a * 6) - 0.006f));
        });
        m.add(blade.paint(M_CHROME, kChrome * 0.9f, 0.6f));
        for (float x : {-0.36f, 0.36f}) {
            const vec3 p = line(x / 0.955f);
            m.add(tube({p + vec3(0, -0.098f, s * 0.012f), p + vec3(0, -0.075f, s * 0.046f), p + vec3(0, 0.02f, s * 0.060f), p + vec3(0, 0.105f, s * 0.050f), p + vec3(0, 0.135f, s * 0.024f)}, {0.022f, 0.034f, 0.037f, 0.032f, 0.014f}, 14).paint(M_CHROME, kChrome, 0.6f));
            block(m, {x * 1.5f - 0.02f, 0.44f, s > 0 ? 2.30f : -2.58f}, {x * 1.5f + 0.02f, 0.50f, s > 0 ? 2.58f : -2.30f}, M_IRON, vec3(0.25f), 0.3f);
        }
    }
    // The plate: a pressed tin one, on a bracket between the guards. What it says is written by whoever parks the car.
    m.add(box({0.330f, 0.150f, 0.006f}, 0.012f).paint(M_ENAMEL, vec3(0.045f, 0.012f, 0.013f), 0.3f), place({0.0f, 0.590f, -2.598f}));
    m.add(box({0.350f, 0.170f, 0.006f}, 0.014f).paint(M_CHROME, kChrome * 0.7f, 0.4f), place({0.0f, 0.590f, -2.592f}));

    // Glass, with the night in it. The passenger's window is rolled down; the driver's is not.
    const auto pane = [&](Mesh& to, vec3 a, vec3 b, vec3 c0, vec3 d0) {
        to.add(sheet(8, 8, [=](float u, float v) { return glm::mix(glm::mix(a, b, u), glm::mix(c0, d0, u), v); }).paint(M_ENAMEL, vec3(0.0045f, 0.0055f, 0.0060f), 1.0f));
    };
    const auto in = [](float y) { return 0.755f - 0.27f * (y - 1.02f) - 0.022f; };
    m.add(sheet(20, 6, [=](float v, float u) {  // as far forward as the pillar, and that leans
        const float y = 1.05f + 0.41f * v, front = 0.66f - 0.23f * glm::clamp((y - 1.29f) / 0.17f, 0.0f, 1.0f);
        return vec3(in(y), y, glm::mix(front, -0.26f, u));
    }).paint(M_ENAMEL, vec3(0.0045f, 0.0055f, 0.0060f), 1.0f));
    for (float s : {-1.0f, 1.0f}) pane(m, {s * in(1.06f), 1.06f, -0.29f}, {s * in(1.06f), 1.06f, -1.19f}, {s * in(1.47f), 1.47f, -0.29f}, {s * in(1.47f), 1.47f, -1.05f});
    pane(m, {-0.56f, 1.15f, -1.455f}, {0.56f, 1.15f, -1.455f}, {-0.45f, 1.455f, -1.03f}, {0.45f, 1.455f, -1.03f});
    // Bright strips round the windshield and the back window.
    const auto frame = [&](float y0, float y1, float w, float s) {
        std::vector<vec3> way;
        const auto put = [&](float x, float y) { way.push_back({x, y, s > 0 ? find([&](float z) { return over({x, y, z}); }, 1.2f, 0.0f) + 0.003f : -find([&](float z) { return over({x, y, -z}); }, 1.8f, 0.6f) - 0.003f}); };
        const auto edge = [&](float y) { return w - 0.27f * (y - 1.02f); };
        for (int k = 0; k <= 16; ++k) put(edge(y0) * (-1 + k / 8.0f), y0);
        for (int k = 1; k <= 10; ++k) { const float y = glm::mix(y0, y1, k / 10.0f); put(edge(y), y); }
        for (int k = 1; k <= 16; ++k) put(edge(y1) * (1 - k / 8.0f), y1);
        for (int k = 1; k <= 10; ++k) { const float y = glm::mix(y1, y0, k / 10.0f); put(-edge(y), y); }
        bright(m, way, 0.0080f, 0.9f);
    };
    frame(1.092f, 1.488f, 0.678f, 1), frame(1.162f, 1.443f, 0.563f, -1);
    for (float s : {-1.0f, 1.0f}) {  // inside, the pillars have a steel cover
        std::vector<vec3> way;
        for (int k = 0; k <= 12; ++k) {
            const float y = 1.075f + 0.415f * k / 12, x = 0.675f - 0.27f * (y - 1.02f) + 0.020f;
            way.push_back({s * x, y, find([&](float z) { return over({x, y, z}); }, 1.2f, 0.0f) - 0.045f});
        }
        m.add(tube(way, {0.036f}, 12).paint(M_ENAMEL, vec3(0.020f, 0.024f, 0.026f), 0.25f));
    }
    for (float s : {0.25f, -0.35f}) {  // wipers, parked
        const vec3 foot = above(s + 0.10f, 0.965f, 0.004f), tip(s - 0.28f, 1.150f, 0.905f);
        m.add(lathe({{0.0f, 0.020f}, {0.011f, 0.016f}, {0.013f, 0.0f}}, 12).paint(M_CHROME, kChrome * 0.7f, 0.5f), place(foot));
        rod(m, {foot + vec3(0, 0.014f, 0), glm::mix(foot, tip, 0.5f) + vec3(0, 0.022f, 0.012f), glm::mix(foot, tip, 0.72f) + vec3(0, 0.010f, 0.006f)}, 0.0038f, M_CHROME, kChrome * 0.6f, 0.4f, 6);
        rod(m, {glm::mix(foot, tip, 0.42f) + vec3(0, 0.002f, 0.004f), tip}, 0.0045f, M_LEATHER, vec3(0.03f), 0.3f, 6);
    }
    // An antenna, and a mirror on the driver's door.
    const vec3 mast = above(0.70f, 1.02f);
    rod(m, {mast, mast + vec3(0.015f, 0.62f, -0.05f)}, 0.0025f, M_CHROME, kChrome * 0.8f, 0.4f, 5);
    m.add(ball(0.012f).paint(M_CHROME, kChrome, 0.5f), place(mast));
    const vec3 perch = beside(1, 1.015f, 0.50f);
    rod(m, {perch, perch + vec3(0.075f, 0.045f, 0.010f)}, 0.006f, M_CHROME, kChrome, 0.5f);
    m.add(lathe({{0.0f, 0.030f}, {0.030f, 0.024f}, {0.050f, 0.008f}, {0.052f, 0.0f}, {0.0f, 0.001f}}, 26).paint(M_CHROME, kChrome, 0.7f), place(perch + vec3(0.110f, 0.060f, 0.012f), 0.12f, vec3(1), PI / 2));

    // Inside. A bench and a back seat, both in the same tired cloth; a floor with a hump.
    block(m, {-0.80f, 0.39f, -1.16f}, {0.80f, 0.435f, 0.90f}, M_LEATHER, vec3(0.10f, 0.095f, 0.090f));
    m.add(tube({{0, 0.41f, -1.1f}, {0, 0.42f, 0.3f}, {0, 0.52f, 0.86f}}, {0.10f, 0.11f, 0.14f}, 14).paint(M_LEATHER, vec3(0.10f, 0.095f, 0.090f)));
    const auto bench = [&](float z, float y) {
        const Mesh seat = cushion({1.44f, 0.20f, 0.52f}, 0.07f, 0.030f);
        m.add(Mesh(seat).paint(M_CLOTH, cloth), place({0, y, z}));
        m.add(cushion({1.26f, 0.17f, 0.54f}, 0.06f, 0.025f).paint(M_CLOTH, cloth), place({0, y + 0.32f, z - 0.265f}, 0, vec3(1), PI / 2 - 0.20f));
        for (int k = -3; k <= 3; ++k) {  // stitched from front to back, and sunk in where it is stitched
            std::vector<vec3> way;
            for (int j = 0; j <= 8; ++j) {
                const vec2 q(k * 0.20f, 0.20f - 0.35f * j / 8);
                float top = 0, near = 1;
                for (const Vertex& v : seat.v)
                    if (const float far = glm::length(vec2(v.p.x, v.p.z) - q); v.p.y > 0 && far < near) near = far, top = v.p.y;
                way.push_back({q.x, y + top - 0.0015f, z + q.y});
            }
            rod(m, way, 0.0030f, M_CLOTH, cloth * 0.35f, 0, 5);
        }
        rod(m, {{-0.60f, y + 0.585f, z - 0.335f}, {0.60f, y + 0.585f, z - 0.335f}}, 0.013f, M_CLOTH, cloth * 0.55f);
    };
    bench(-0.20f, 0.660f), bench(-0.93f, 0.640f);
    // Its door's inside: a card, an armrest, a crank, a handle.
    block(d, {-0.825f, 0.47f, -0.22f}, {-0.805f, 0.965f, 0.60f}, M_CLOTH, cloth, 0, 0.008f);
    block(d, {-0.812f, 0.47f, -0.22f}, {-0.798f, 0.66f, 0.60f}, M_LEATHER, vec3(0.09f), 0, 0.006f);
    for (float y : {0.665f, 0.85f}) rod(d, {{-0.803f, y, -0.21f}, {-0.803f, y, 0.59f}}, 0.0045f, M_CHROME, kChrome * 0.8f, 0.4f, 6);
    rod(d, {{-0.80f, 0.79f, 0.30f}, {-0.772f, 0.79f, 0.30f}, {-0.765f, 0.71f, 0.335f}}, 0.0065f, M_CHROME, kChrome, 0.4f);
    d.add(ball(0.013f).paint(M_ENAMEL, vec3(0.10f, 0.08f, 0.05f), 0.4f), place({-0.752f, 0.71f, 0.335f}));
    rod(d, {{-0.80f, 0.92f, 0.44f}, {-0.775f, 0.92f, 0.44f}, {-0.772f, 0.925f, 0.35f}}, 0.0065f, M_CHROME, kChrome, 0.4f);

    // The dash: painted steel with a padded brow, one round dial, a radio, a box for gloves.
    const vec3 steel(0.020f, 0.024f, 0.026f);
    Mesh dash = sheet(26, 60, [](float v, float u) {
        const float x = -0.735f + 1.47f * u;
        const vec2 way[] = {{0.930f, 1.095f}, {0.800f, 1.105f}, {0.700f, 1.100f}, {0.655f, 1.075f}, {0.650f, 1.055f}, {0.672f, 1.040f}, {0.668f, 0.900f}, {0.690f, 0.870f}, {0.760f, 0.860f}};
        const float t = v * 8;
        const int k = std::min(static_cast<int>(t), 7);
        const vec2 q = glm::mix(way[k], way[k + 1], t - k);
        return vec3(x, q.y, q.x + 0.05f * x * x);
    });
    m.add(dash.paint(M_ENAMEL, steel, 0.25f));
    for (float y : {1.036f, 0.905f}) { std::vector<vec3> way; for (int k = 0; k <= 20; ++k) { const float x = -0.73f + 1.46f * k / 20; way.push_back({x, y, 0.667f + 0.05f * x * x}); } bright(m, way, 0.0042f, 0.8f); }
    const mat4 dial = place({0.38f, 1.03f, 0.648f}, 0, vec3(1), -PI / 2);
    m.add(lathe({{0.0f, 0.022f}, {0.079f, 0.022f}, {0.082f, 0.030f}, {0.090f, 0.030f}, {0.097f, 0.016f}, {0.099f, -0.03f}}, 44).paint(M_CHROME, kChrome, 0.5f), dial);
    m.add(lathe({{0.0f, 0.0230f}, {0.079f, 0.0230f}}, 40).paint(M_PAPER, vec3(0.35f, 0.33f, 0.26f)), dial);
    // Lit from behind, as long as the key is turned.
    c.lenses.add(lathe({{0.0f, 0.0236f}, {0.078f, 0.0236f}}, 40).paint(M_GLOW, vec3(0.050f, 0.080f, 0.045f), 0.16f), dial);
    const float face = 0.6240f;
    for (int k = 0; k <= 40; ++k) {  // miles an hour
        const float a = PI * (1.20f - 0.035f * k), r = k % 4 ? 0.066f : 0.060f;
        rod(m, {{0.38f - r * std::cos(a), 1.03f + r * std::sin(a), face}, {0.38f - 0.072f * std::cos(a), 1.03f + 0.072f * std::sin(a), face}}, k % 4 ? 0.0006f : 0.0011f, M_VOID, vec3(1), 0, 4);
    }
    rod(m, {{0.38f + 0.012f, 1.026f, face - 0.001f}, {0.38f - 0.058f, 1.044f - 0.030f, face - 0.001f}}, 0.0013f, M_ENAMEL, vec3(0.25f, 0.02f, 0.01f), 0, 4);
    m.add(lathe({{0.0f, 0.004f}, {0.006f, 0.003f}, {0.008f, 0.0f}}, 14).paint(M_ENAMEL, kBlack), place({0.38f, 1.03f, face}, 0, vec3(1), -PI / 2));
    block(m, {0.348f, 0.990f, face - 0.0006f}, {0.412f, 1.004f, face + 0.0004f}, M_VOID);
    for (int k = 0; k < 6; ++k) block(m, {0.350f + 0.0102f * k, 0.9915f, face - 0.0012f}, {0.3594f + 0.0102f * k, 1.0025f, face - 0.0005f}, M_PAPER, vec3(k == 5 ? 0.35f : 0.10f));
    // The radio: a grille of bars, a strip of stations, two knobs.
    for (int k = 0; k < 11; ++k) rod(m, {{-0.075f + 0.015f * k, 1.022f, 0.6655f}, {-0.075f + 0.015f * k, 0.975f, 0.6650f}}, 0.0040f, M_CHROME, kChrome * 0.7f, 0.4f, 6);
    block(m, {-0.075f, 0.935f, 0.662f}, {0.075f, 0.960f, 0.668f}, M_PAPER, vec3(0.20f, 0.19f, 0.14f), 0, 0.002f);
    block(m, {-0.012f, 0.936f, 0.6612f}, {-0.0105f, 0.959f, 0.663f}, M_ENAMEL, vec3(0.25f, 0.02f, 0.01f));
    for (float x : {-0.105f, 0.105f, 0.195f, 0.235f, 0.530f, 0.570f}) m.add(lathe({{0.0f, 0.022f}, {0.009f, 0.021f}, {0.012f, 0.016f}, {0.013f, 0.0f}}, 18).paint(M_ENAMEL, std::abs(x) < 0.12f ? vec3(0.10f, 0.085f, 0.055f) : vec3(0.22f), 0.4f), place({x, 0.946f, 0.668f + 0.05f * x * x}, 0, vec3(1), -PI / 2));
    seam(m, {{-0.24f, 1.020f, 0.669f}, {-0.24f, 0.922f, 0.669f}, {-0.60f, 0.922f, 0.684f}, {-0.60f, 1.020f, 0.684f}, {-0.24f, 1.020f, 0.669f}}, 0.0030f);
    m.add(lathe({{0.0f, 0.012f}, {0.010f, 0.010f}, {0.013f, 0.0f}}, 16).paint(M_CHROME, kChrome, 0.4f), place({-0.42f, 1.000f, 0.673f}, 0, vec3(1), -PI / 2));
    // The wheel, two spokes and a ring to blow the horn with; the lever for the gears; a key with a tag on it.
    std::vector<vec3> rim, horn;
    for (int k = 0; k <= 48; ++k) rim.push_back({0.212f * std::cos(k * PI / 24), 0.212f * std::sin(k * PI / 24), 0});
    for (int k = 0; k <= 24; ++k) horn.push_back({0.118f * std::cos(PI + k * PI / 24), 0.118f * std::sin(PI + k * PI / 24), 0.012f});
    const mat4 wheel = place({0.38f, 1.005f, 0.40f}, 0, vec3(1), 0.55f);
    m.add(tube(rim, {0.0125f}, 12, false).paint(M_ENAMEL, vec3(0.016f, 0.015f, 0.013f), 0.35f), wheel);
    m.add(tube(horn, {0.0045f}, 7).paint(M_CHROME, kChrome, 0.5f), wheel);
    for (float a : {0.10f, PI - 0.10f}) {
        const vec3 dir(std::cos(a), std::sin(a), 0);
        m.add(tube({vec3(0, 0, 0.022f) + dir * 0.02f, vec3(0, 0, 0.016f) + dir * 0.11f, dir * 0.205f}, {0.015f, 0.011f, 0.009f}, 9).paint(M_ENAMEL, vec3(0.016f, 0.015f, 0.013f), 0.35f), wheel);
    }
    m.add(lathe({{0.0f, -0.030f}, {0.022f, -0.027f}, {0.036f, -0.014f}, {0.040f, 0.0f}, {0.030f, 0.05f}}, 26).paint(M_CHROME, kChrome * 0.8f, 0.5f), wheel * place({0, 0, -0.002f}, 0, vec3(1), PI / 2));
    rod(m, {at(wheel, {0, 0, 0.02f}), {0.38f, 0.72f, 0.80f}}, 0.024f, M_ENAMEL, steel, 0.2f, 12);
    rod(m, {{0.38f, 0.93f, 0.52f}, {0.24f, 0.955f, 0.485f}, {0.17f, 0.985f, 0.455f}}, 0.0050f, M_CHROME, kChrome, 0.4f);
    m.add(ball(0.014f).paint(M_ENAMEL, kBlack, 0.4f), place({0.17f, 0.985f, 0.455f}));
    rod(m, {{0.275f, 0.915f, 0.668f}, {0.275f, 0.915f, 0.640f}}, 0.005f, M_CHROME, kChrome, 0.4f);
    m.add(box({0.026f, 0.048f, 0.002f}, 0.001f).paint(M_LEATHER, vec3(0.16f, 0.09f, 0.05f)), place({0.277f, 0.872f, 0.640f}, 0.3f));
    // Over the windshield: visors, folded up, and a mirror that only shows the back seat.
    for (float s : {-1.0f, 1.0f}) m.add(box({0.46f, 0.014f, 0.135f}, 0.006f).paint(M_CLOTH, cloth * 1.1f), place({s * 0.31f, 1.488f, 0.405f}, 0, vec3(1), 0.42f));
    rod(m, {{0, 1.500f, 0.47f}, {0, 1.462f, 0.430f}}, 0.005f, M_CHROME, kChrome * 0.6f);
    m.add(box({0.20f, 0.052f, 0.014f}, 0.006f).paint(M_CHROME, kChrome * 0.5f, 0.6f), place({0, 1.445f, 0.425f}, 0.16f));
    // On the floor of the passenger's side: one small sandal, right foot.
    m.add(sandal(false), place({-0.30f, 0.4465f, 0.255f}, 0.9f, vec3(1.05f)));
    return c;
}
