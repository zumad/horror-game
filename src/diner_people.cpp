#include "diner_people.h"

#include <algorithm>
#include <cmath>
#include <future>
#include <initializer_list>

#include <glm/gtc/matrix_transform.hpp>

#include "furniture.h"
#include "util.h"

using glm::mat4;
using glm::vec2;
using glm::vec3;
using glm::vec4;

namespace {
constexpr float PI = 3.14159265f;

float lump(vec3 p, vec3 c, vec3 r) { return sdEllipsoid(p - c, r); }
vec3 mixed(vec3 a, vec3 b, float t) { return a + (b - a) * glm::clamp(t, 0.0f, 1.0f); }

// Reads a curve given as points: x, y, x, y...
float around(vec3 p) { return std::atan2(std::abs(p.x), p.z + 0.012f); }  // 0 at the forehead, pi at the nape

// A short haircut: how thick, and where it stops.
Mesh cut(const Features& f, std::initializer_list<vec2> edge, float top, float side, vec3 color, vec3 temples, float balding, float cell = 0.0024f) {
    std::vector<vec2> e(edge);
    const auto parting = [=](vec3 p) {
        // Combed back over the top, and down at the sides.
        const float up = ss(0.150f, 0.195f, p.y), a = std::atan2(p.x - 0.022f, p.y - 0.10f);
        const float back = noise3(vec3(a * 26, p.z * 9, 1)), down = noise3(vec3((p.z + 0.35f * p.y) * 190, p.y * 14, 4));
        return glm::clamp(0.5f + 0.9f * glm::mix(down, back, up), 0.0f, 1.0f);
    };
    const auto shape = [=](vec3 p) {
        const float az = around(p);
        float at = e.back().y;
        for (size_t k = 1; k < e.size(); ++k)
            if (az < e[k].x) {
                at = glm::mix(e[k - 1].y, e[k].y, ss(0, 1, (az - e[k - 1].x) / (e[k].x - e[k - 1].x)));
                break;
            }
        float in = p.y - at + 0.0045f * noise3(vec3(p.x * 260, p.y * 40, p.z * 260));
        if (balding > 0) in = std::min(in, balding - p.y + 0.004f * noise3(p * 180.0f));
        const float thick = glm::mix(side, top, ss(0.145f, 0.200f, p.y)) * (1 + 0.18f * noise3(p * 38.0f));
        return skull(f, p) - (thick * ss(-0.001f, 0.016f, in) - 0.0045f * ss(0.002f, -0.004f, in));
    };
    Mesh m = hair(shape, parting, color, cell);
    for (Vertex& v : m.v) v.tint = vec4(vec3(v.tint) / color * mixed(color, temples, ss(0.165f, 0.120f, v.p.y) * (0.75f + 0.5f * noise3(v.p * 200.0f))), 0.15f);
    return m;
}

// Folds in cloth: long ones that fall, and small ones where it gives.
float folds(vec3 p, float seed) {
    return 0.55f * noise3(vec3(p.x * 13 + seed, p.y * 4.0f, p.z * 13)) + 0.30f * noise3(vec3(p.x * 26, p.y * 9 + seed, p.z * 26)) + 0.15f * noise3(vec3(p.x * 30 + p.y * 40, p.y * 30, p.z * 40 + seed));
}

// The top half of anybody, hung from the height of the chin.
struct Trunk {
    float shoulder = 0.170f, chest = 0.112f, belly = 0.110f, waist = 0.145f, hip = 0.165f, neck = 0.060f, hunch = 0;
    float operator()(vec3 p) const {
        p.z += hunch * sqrt(std::max(0.0f, -p.y)) * 0.25f;
        const vec3 q(std::abs(p.x), p.y, p.z);
        float d = lump(q, {0, -0.300f, -0.030f}, {shoulder * 0.98f, 0.205f, chest});
        d = smin(d, sdCapsule(q, {0, -0.135f, -0.045f}, {shoulder - 0.022f, -0.142f, -0.040f}, 0.062f, 0.050f), 0.06f);
        d = smin(d, sdCapsule(q, {0.030f, -0.055f, -0.046f}, {shoulder - 0.055f, -0.118f, -0.046f}, neck - 0.018f, 0.030f), 0.05f);
        d = smin(d, lump(q, {0, -0.500f, -0.020f + 0.4f * (belly - 0.11f)}, {waist, 0.150f, belly}), 0.08f);
        d = smin(d, lump(q, {0, -0.640f, -0.030f}, {hip, 0.120f, 0.125f}), 0.08f);
        return d;
    }
};

vec3 slope(const std::function<float(vec3)>& d, vec3 p) {
    const float h = 0.002f;
    const vec3 s(d(p + vec3(h, 0, 0)) - d(p - vec3(h, 0, 0)), d(p + vec3(0, h, 0)) - d(p - vec3(0, h, 0)), d(p + vec3(0, 0, h)) - d(p - vec3(0, 0, h)));
    const float l = glm::length(s);
    return l > 1e-6f ? s / l : vec3(0, 1, 0);
}
// Lays a point on a body, or a little above it.
vec3 onto(const std::function<float(vec3)>& d, vec3 p, float above) {
    for (int k = 0; k < 14; ++k) p -= slope(d, p) * (d(p) - above) * 0.8f;
    return p;
}
// A collar: a band round the neck that folds over and lies on what is under it.
struct Collar { float r, tall, fall, point, open; };  // the neck, the band, the leaf at the back, how much longer it is in front, the gap
Mesh collar(const Collar& k, const mat4& at, const std::function<float(vec3)>& under, float above, Material m, vec3 tint) {
    constexpr int kAround = 56, kDown = 12;
    Mesh c = sheet(kAround, kDown, [&](float u, float v) {
        const float a = (u - 0.5f) * 2 * (PI - k.open), front = std::pow(std::abs(2 * u - 1), 4.0f);  // a = 0 is the nape
        const vec3 out(std::sin(a), 0, -std::cos(a) * 1.05f);
        const float drop = 0.017f * std::pow(std::abs(2 * u - 1), 2.0f);  // it sits lower in front
        const vec3 top = out * k.r + vec3(0, k.tall * (1 - 0.7f * front) - drop, 0), foot = out * (k.r + 0.004f) - vec3(0, drop + 0.004f, 0);
        if (v < 0.3f) return vec3(at * vec4(glm::mix(foot, top, v / 0.3f), 1));
        const float t = (v - 0.3f) / 0.7f, leaf = (k.fall + k.point * front) * t;
        // Past the front edge the points swing apart.
        const vec3 flat = out + vec3(0.5f * glm::sign(a) * front, 0, 0);
        const vec3 loose = vec3(at * vec4(top + flat * (0.004f + 0.45f * leaf) - vec3(0, leaf, 0), 1));
        return glm::mix(loose, onto(under, loose, above), ss(0.10f, 0.75f, t));
    });
    Mesh two = c;  // two skins, so it has an edge
    for (Vertex& v : two.v) v.p -= v.n * 0.0020f;
    c.add(two).paint(m, tint);
    for (size_t j = 0; j < c.v.size(); ++j)  // a line of stitching, and the shade under the fold
        if (j % (kDown + 1) == kDown - 1) c.v[j].tint *= vec4(vec3(0.72f), 1);
    return c;
}
void button(Mesh& m, vec3 at, float r, vec3 tint, vec3 out = {0, 0, 1}) {
    const float yaw = std::atan2(out.x, out.z), pitch = std::asin(glm::clamp(out.y, -1.0f, 1.0f));
    m.add(lathe({{0.0f, 0.0010f}, {r * 0.55f, 0.0010f}, {r * 0.70f, 0.0024f}, {r, 0.0016f}, {r, -0.002f}}, 14).paint(M_ENAMEL, tint), place(at, yaw, vec3(1), PI / 2 - pitch));
}
// The front of a body at x, y.
float frontOf(const std::function<float(vec3)>& d, float x, float y, float from = 0.4f) {
    float z = from;
    for (int k = 0; k < 80; ++k) {
        const float s = d({x, y, z});
        if (s < 0.0004f) break;
        z -= s * 0.7f;
    }
    return z;
}
}  // namespace

// ---------------------------------------------------------------- the picture on the wall

Team bowlingTeam() {
    Team team;
    // Carl, Earl, Frank, Lou, Sonny.
    Features f[5];
    f[0].wide = 1.02f, f[0].jaw = 1.10f, f[0].fat = 0.75f, f[0].brow = 1.2f, f[0].nose = 1.12f, f[0].noseWide = 1.20f, f[0].smile = 0.85f, f[0].lips = 0.75f, f[0].age = 0.60f, f[0].droop = 0.3f, f[0].neck = 1.12f;
    f[1].wide = 1.03f, f[1].jaw = 1.04f, f[1].chin = 1.05f, f[1].fat = 0.40f, f[1].brow = 1.25f, f[1].nose = 1.06f, f[1].noseWide = 1.14f, f[1].lips = 0.85f, f[1].smile = 0.95f, f[1].droop = 0.25f, f[1].age = 0.28f, f[1].bushy = 1.25f, f[1].beard = 0.4f;
    f[2].wide = 0.94f, f[2].jaw = 0.90f, f[2].chin = 1.06f, f[2].cheek = 1.12f, f[2].nose = 1.20f, f[2].noseWide = 0.90f, f[2].smile = 0.70f, f[2].lips = 0.62f, f[2].age = 0.50f, f[2].neck = 1.02f;
    f[3].wide = 1.07f, f[3].jaw = 1.15f, f[3].chin = 1.0f, f[3].fat = 0.55f, f[3].brow = 1.35f, f[3].nose = 1.16f, f[3].noseWide = 1.24f, f[3].smile = 0.90f, f[3].age = 0.32f, f[3].bushy = 1.7f, f[3].beard = 0.75f, f[3].neck = 1.18f;
    f[4].wide = 0.95f, f[4].jaw = 0.92f, f[4].chin = 0.94f, f[4].nose = 0.94f, f[4].smile = 1.0f, f[4].eyes = 1.06f, f[4].age = 0.0f, f[4].neck = 1.0f, f[4].lips = 1.05f, f[4].bushy = 0.9f;
    for (Features& one : f) one.iris = vec3(0.055f, 0.032f, 0.018f);
    const vec3 hairs[5] = {{0.16f, 0.14f, 0.12f}, {0.060f, 0.038f, 0.025f}, {0.20f, 0.15f, 0.10f}, {0.020f, 0.016f, 0.014f}, {0.42f, 0.30f, 0.16f}};
    const float chin[5] = {1.525f, 1.500f, 1.545f, 1.455f, 1.535f}, across[5] = {-0.735f, -0.365f, -0.005f, 0.355f, 0.715f}, depth[5] = {0.0f, 0.05f, -0.03f, 0.06f, 0.0f}, wide[5] = {0.186f, 0.180f, 0.162f, 0.190f, 0.160f};
    const vec3 turn[5] = {{0.16f, 0.02f, -0.05f}, {0.08f, 0.04f, 0.06f}, {-0.05f, -0.02f, 0.02f}, {0.02f, 0.05f, -0.07f}, {-0.22f, 0.07f, 0.08f}};
    const float jaw[5] = {0, 0, 0, 0, 0.30f};
    std::future<Mesh> shirts[5];
    std::future<Head> heads[5];
    for (int k = 0; k < 5; ++k) {
        heads[k] = std::async(std::launch::async, [&, k] {
            Head h = head(f[k], 0.0025f);
            const float line = k == 2 ? 0.208f : k == 4 ? 0.178f : 0.190f;
            h.skin.add(cut(f[k], {{0, line}, {0.45f, line + 0.005f}, {0.80f, 0.170f}, {1.05f, 0.132f}, {1.22f, 0.092f}, {1.36f, 0.100f}, {1.50f, 0.146f}, {1.85f, 0.138f}, {2.05f, 0.085f}, {3.2f, 0.066f}}, k == 4 ? 0.022f : 0.013f, 0.0065f, hairs[k], hairs[k] * (k == 0 ? 2.4f : 1.3f), 0, 0.0042f));
            return h;
        });
        shirts[k] = std::async(std::launch::async, [&, k] {
            const float c = chin[k] + 0.030f;
            Trunk t;
            t.shoulder = wide[k], t.chest = 0.118f, t.belly = k == 0 || k == 3 ? 0.155f : 0.118f, t.waist = 0.155f, t.neck = 0.062f;
            const auto body = [&](vec3 q) {
                float d = t(q);
                for (float s : {-1.0f, 1.0f}) {  // one arm behind the next man; the last ones hang
                    const bool last = (s < 0 && k == 0) || (s > 0 && k == 4);
                    const vec3 from(s * (wide[k] - 0.018f), -0.142f, -0.040f), to = last ? vec3(s * (wide[k] + 0.045f), -0.42f, -0.01f) : vec3(s * (wide[k] + 0.10f), -0.120f, -0.21f);
                    d = smin(d, sdCapsule(q, from, to, 0.056f, 0.060f), 0.035f);
                }
                d = smin(d, lump(q, {0, -0.84f, -0.030f}, {0.172f, 0.36f, 0.128f}), 0.05f);
                return d - 0.007f + 0.0085f * folds(q, 60.0f + 9 * static_cast<float>(k));
            };
            const auto shirt = [&](vec3 p) {
                const vec3 q = p - vec3(0, c, 0);
                const float open = std::min(0.62f * (q.y + 0.172f - 1.5f * std::abs(q.x)), 0.7f * (q.z - 0.010f));  // two buttons undone
                return std::max(smax(body(q), q.y + 0.072f + 0.34f * std::abs(q.z + 0.045f), 0.008f), open);
            };
            Mesh m = sculpt(shirt, {-0.36f, c - 0.98f, -0.34f}, {0.36f, c, 0.24f}, 0.0080f);
            for (Vertex& v : m.v) {
                const float x = std::abs(v.p.x), y = v.p.y - c;
                v.material = M_CLOTH;
                v.tint = vec4(mixed(mixed(vec3(0.60f), vec3(0.11f), ss(0.062f, 0.070f, x)), vec3(0.045f), ss(-0.640f, -0.650f, y)), 0);
            }
            m.add(sculpt([&](vec3 p) { const vec3 q = p - vec3(0, c, 0); return std::max({t(q) + 0.001f, -0.24f - q.y, q.y + 0.070f + 0.10f * std::abs(q.z)}); }, {-0.14f, c - 0.25f, -0.12f}, {0.14f, c, 0.16f}, 0.0060f).paint(M_CLOTH, vec3(0.92f)));
            m.add(collar({0.070f, 0.012f, 0.050f, 0.034f, 0.52f}, place({0, c - 0.078f, -0.034f}, 0, vec3(1), 0.24f), shirt, 0.006f, M_CLOTH, vec3(0.70f)));
            for (int j = 0; j < 4; ++j) {
                const float y = c - 0.205f - 0.075f * static_cast<float>(j);
                button(m, {0.012f, y, frontOf(shirt, 0.012f, y) + 0.001f}, 0.0065f, vec3(0.9f));
            }
            for (float s : {-1.0f, 1.0f})
                if ((s < 0 && k == 0) || (s > 0 && k == 4)) m.add(limb(0.27f, 0.044f, 0.032f, 0.006f, M_SKIN, f[k].skin, 0, 3), place({s * (wide[k] + 0.050f), c - 0.40f, -0.005f})),
                    m.add(hand({}, 1.03f, f[k].skin, f[k].skin * 1.1f, 0.3f, 0.0032f), handAt({s * (wide[k] + 0.050f), c - 0.665f, -0.005f}, {0, -1, 0.1f}, {-s, 0, 0}) * glm::scale(mat4(1), vec3(-s, 1, 1)));
                else {  // somebody's hand, over this shoulder
                    const int owner = k - static_cast<int>(s);
                    if (owner < 0 || owner > 4) continue;
                    const mat4 lying = handAt({s * (wide[k] - 0.036f), c - 0.062f, -0.060f}, {s * 0.42f, -0.30f, 0.80f}, {s * -0.25f, -0.88f, -0.25f});
                    const vec3 wrist(s * (wide[k] - 0.036f), c - 0.062f, -0.060f);
                    m.add(tube({wrist + vec3(s * 0.010f, -0.006f, 0.008f), wrist + vec3(s * 0.045f, -0.012f, -0.060f), wrist + vec3(s * 0.16f, -0.050f, -0.140f)}, {0.027f, 0.032f, 0.044f}, 12, false).paint(M_SKIN, f[owner].skin));
                    m.add(hand({{0.42f, 0.50f, 0.30f}, 0.05f, 0.15f}, 1.02f, f[owner].skin, f[owner].skin * 1.15f, f[owner].age * 0.6f, 0.0032f), s < 0 ? lying : lying * glm::scale(mat4(1), vec3(-1, 1, 1)));
                }
            Mesh out;
            out.add(m, place({across[k], 0, depth[k]}));
            return out;
        });
    }
    for (int k = 0; k < 5; ++k) {
        Team::Man& man = team.men[k];
        man.head = heads[k].get();
        man.at = {across[k], chin[k], depth[k] + 0.012f};
        man.turn = turn[k];
        man.jaw = jaw[k];
        team.rest.add(shirts[k].get());
    }
    for (int k = 0; k < 14; ++k) block(team.rest, {-1.6f, 0.4f + 0.135f * k, -0.42f}, {1.6f, 0.4f + 0.135f * k + 0.131f, -0.39f}, M_VARNISH, vec3(1.7f, 1.6f, 1.5f) * (0.92f + 0.08f * noise3(vec3(k * 1.7f, 2, 5))), 0, 0.004f);
    return team;
}
