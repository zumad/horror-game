#include "told.h"

#include <algorithm>
#include <cmath>

#include <glm/gtc/matrix_transform.hpp>

#include "people.h"

using glm::mat4;
using glm::vec3;
using glm::vec4;

namespace {
constexpr float PI = 3.14159265f;
const vec3 kSilt(0.40f, 0.37f, 0.32f);
const vec3 kLeftWrist(0.115f, 1.045f, 0.205f), kFingers(-0.86f, -0.10f, 0.02f), kPalm(-0.05f, 0.10f, -1.0f);  // held against her, as if it were cold
constexpr float kHand = 0.98f;

mat4 leftHand() { return handAt(kLeftWrist, kFingers, kPalm) * glm::scale(mat4(1), vec3(-1, 1, 1)); }
Grip resting() { return {{0.16f, 0.24f, 0.18f}, 0.05f, 0.25f}; }
vec3 ringBone() {  // the first bone of the ring finger, as hand() lays it
    const Grip g = resting();
    const float bent = g.curl[0] * 1.2f, out = g.spread * 0.6f;
    return {std::sin(out), -std::cos(bent) * std::cos(out), std::sin(bent)};
}

// "Frank", the way the lady at the sporting goods store does it: one thread, chain stitch.
Mesh stitched(const std::function<vec3(glm::vec2)>& cloth) {
    const std::vector<std::vector<glm::vec2>> strokes = {
        {{0.02f, 0.92f}, {0.14f, 1.02f}, {0.32f, 1.00f}, {0.52f, 1.05f}},                                                        // F
        {{0.30f, 1.00f}, {0.27f, 0.70f}, {0.24f, 0.35f}, {0.17f, 0.06f}, {0.06f, 0.00f}},
        {{0.12f, 0.55f}, {0.26f, 0.57f}, {0.42f, 0.60f}},
        {{0.46f, 0.02f}, {0.50f, 0.25f}, {0.52f, 0.46f}, {0.58f, 0.50f}, {0.68f, 0.45f}, {0.70f, 0.20f}, {0.76f, 0.04f}, {0.86f, 0.08f}},  // r
        {{1.12f, 0.42f}, {1.00f, 0.50f}, {0.88f, 0.34f}, {0.88f, 0.12f}, {0.98f, 0.02f}, {1.10f, 0.14f}, {1.14f, 0.42f}, {1.14f, 0.12f}, {1.22f, 0.03f}, {1.30f, 0.12f}},  // a
        {{1.30f, 0.12f}, {1.34f, 0.46f}, {1.36f, 0.05f}, {1.44f, 0.38f}, {1.54f, 0.48f}, {1.62f, 0.36f}, {1.62f, 0.08f}, {1.72f, 0.04f}, {1.80f, 0.14f}},                 // n
        {{1.80f, 0.14f}, {1.92f, 0.70f}, {1.92f, 1.02f}, {1.84f, 0.96f}, {1.83f, 0.40f}, {1.84f, 0.02f}, {1.90f, 0.34f}, {2.02f, 0.46f}, {2.06f, 0.36f}, {1.92f, 0.26f}, {2.02f, 0.06f}, {2.18f, 0.04f}, {2.30f, 0.14f}},
    };
    Mesh m;
    for (const auto& s : strokes) {
        std::vector<vec3> way;
        for (size_t k = 0; k + 1 < s.size(); ++k)
            for (int j = 0; j < 6; ++j) {  // Catmull-Rom through the points
                const glm::vec2 p0 = s[k ? k - 1 : 0], p1 = s[k], p2 = s[k + 1], p3 = s[std::min(k + 2, s.size() - 1)];
                const float t = j / 6.0f;
                way.push_back(cloth(0.5f * (2.0f * p1 + (p2 - p0) * t + (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3) * t * t + (3.0f * p1 - p0 - 3.0f * p2 + p3) * t * t * t)));
            }
        way.push_back(cloth(s.back()));
        m.add(tube(way, {0.0021f}, 5).paint(M_KNIT, vec3(1.9f, 1.75f, 1.4f), 0.1f));
    }
    return m;
}
}  // namespace

vec3 toldRing() { return vec3(leftHand() * vec4((vec3(0.0100f, -0.088f, -0.001f) + ringBone() * 0.017f) * kHand, 1)); }

Mesh told(const Told& t) {
    const float h = t.tall, worn = t.worn, k1 = 1 + 1.2f * worn, sh = t.shoulders;
    const vec3 off(static_cast<float>(t.seed) * 1.73f);
    const bool ring = t.keeps == Told::Ring;
    // A person's height and a person's shoulders, and nothing else you could swear to.
    auto body = [=](vec3 p) {
        p /= h;
        const float sway = 0.03f * std::sin(p.y * 2.0f);
        p.x -= sway;
        p.z -= t.bowed * glm::smoothstep(1.0f, 1.7f, p.y);
        float d = sdCapsule(p, {0, 0.05f, 0}, {0, 0.95f, 0.01f}, 0.27f * t.skirt, 0.155f);                             // skirts of mud
        d = smin(d, sdCapsule(p, {0, 0.9f, 0}, {0, 1.33f, 0.0f}, 0.15f, 0.165f), 0.12f);                                // trunk
        d = smin(d, sdCapsule(p, {-0.17f * sh, 1.41f, 0}, {0.17f * sh, 1.43f, 0}, 0.085f, 0.085f), 0.12f * k1);         // shoulders
        for (float s : {-1.0f, 1.0f}) {
            if (ring && s > 0) {  // her left arm is up across her
                d = smin(d, sdCapsule(p, {0.205f, 1.38f, 0}, {0.265f, 1.10f, 0.06f}, 0.058f, 0.050f), 0.04f);
                d = smin(d, sdCapsule(p, {0.265f, 1.10f, 0.06f}, kLeftWrist / h, 0.048f, 0.030f), 0.02f);
                continue;
            }
            d = smin(d, sdCapsule(p, {s * 0.215f * sh, 1.38f, 0}, {s * 0.225f * sh, 0.78f, 0.05f}, 0.062f, 0.05f), 0.05f * k1);
        }
        d = smin(d, sdCapsule(p, {0, 1.45f, 0}, {0.025f, 1.56f, 0.025f}, 0.062f, 0.06f), 0.05f * k1);                   // neck
        const vec3 head = p - vec3(0.045f, 1.67f - 0.05f * worn, 0.045f);                                               // head, tilted to listen
        d = smin(d, (glm::length(head / vec3(0.088f, 0.122f, 0.105f)) - 1.0f) * 0.09f, 0.045f * k1);
        d += (0.030f + 0.016f * worn) * fbm(p * vec3(5, 2.2f, 5) + 4.0f + off, 3);  // slumped, run downward
        d += 0.010f * (1 - 0.7f * worn) * fbm(p * vec3(24, 9, 24) + off, 3);
        return d * h;
    };
    Mesh m = surface(body, vec3(-0.5f, -0.05f, -0.45f) * h, vec3(0.5f, 1.9f, 0.6f) * h, 0.016f);
    m.paint(M_SILT, kSilt, 0.35f);
    for (Vertex& x : m.v) x.tint.a = glm::clamp(0.75f - 0.35f * x.p.y + 0.3f * fbm(x.p * 6.0f + off, 2), 0.0f, 1.0f);

    auto normal = [&](vec3 p) {
        const float e = 0.004f;
        return glm::normalize(vec3(body(p + vec3(e, 0, 0)) - body(p - vec3(e, 0, 0)), body(p + vec3(0, e, 0)) - body(p - vec3(0, e, 0)),
                                   body(p + vec3(0, 0, e)) - body(p - vec3(0, 0, e))));
    };
    Rng rng(1928 + t.seed);

    if (t.keeps == Told::Shirt) {
        // A bowling shirt, two colors, with the lake in it.
        const auto cloth = [&](vec3 p) {
            const vec3 q = p / h;
            float d = body(p) - 0.016f + 0.010f * noise3(vec3(q.x * 14, q.y * 5, q.z * 14)) + 0.004f * noise3(q * 40.0f);
            d = std::max(d, q.y - 1.475f + 0.20f * std::abs(q.x));                       // the neck of it
            d = std::max(d, 0.80f + 0.05f * noise3(vec3(q.x * 9, 1, q.z * 9)) - q.y);    // the tail
            d = std::max(d, std::min(1.06f - q.y, 0.0f) + (std::abs(q.x) > 0.20f ? 1.10f - q.y : -1.0f));  // short sleeves
            return d;
        };
        Mesh shirt = surface(cloth, vec3(-0.42f, 0.70f, -0.34f) * h, vec3(0.42f, 1.55f, 0.36f) * h, 0.010f);
        for (Vertex& v : shirt.v) {
            const vec3 q = v.p / h;
            const float mud = glm::smoothstep(1.25f, 0.82f, q.y + 0.16f * noise3(q * 6.0f)), panel = glm::smoothstep(0.088f, 0.078f, std::abs(q.x - 0.02f));
            v.material = M_CLOTH;
            v.tint = vec4(glm::mix(glm::mix(vec3(0.15f, 0.045f, 0.040f), vec3(0.55f, 0.50f, 0.38f), panel), vec3(0.12f, 0.105f, 0.085f), 0.35f + 0.6f * mud), 0.55f);
        }
        m.add(shirt);
        m.add(stitched([&](glm::vec2 s) {
            vec3 p(0.112f + 0.050f * s.x, 1.262f + 0.046f * s.y + 0.004f * s.x, 0.5f);
            p *= h;
            for (int k = 0; k < 90; ++k) p.z -= std::max(cloth(p) * 0.6f, 0.0002f);
            return p + vec3(0, 0, 0.0022f);
        }));
        for (int k = 0; k < 4; ++k) {
            vec3 p = vec3(0.02f, 1.34f - 0.115f * k, 0.5f) * h;
            for (int j = 0; j < 90; ++j) p.z -= std::max(cloth(p) * 0.6f, 0.0002f);
            m.add(lathe({{0.0f, 0.0030f}, {0.0065f, 0.0030f}, {0.0080f, 0.0f}}, 12).paint(M_ENAMEL, vec3(0.6f, 0.57f, 0.48f), 0.4f), place(p, 0, vec3(1), PI / 2));
        }
    }
    if (ring) {
        const mat4 at = leftHand();
        Mesh palm = hand(resting(), kHand, vec3(1), vec3(1), 0.6f, 0.0030f);
        for (Vertex& v : palm.v) v.tint = vec4(kSilt * (1.25f + 0.25f * noise3(v.p * 60.0f)), 0.45f), v.material = M_SILT;
        m.add(palm, at);
        const vec3 axis = glm::normalize(vec3(at * vec4(ringBone(), 0))), c = toldRing();
        const vec3 u = glm::normalize(glm::cross(axis, vec3(0, 1, 0))), w = glm::cross(axis, u);
        m.add(sheet(40, 10, [&](float a, float b) {
            const float a1 = 2 * PI * a, b1 = 2 * PI * b;
            const vec3 round = u * std::cos(a1) + w * std::sin(a1);
            return c + round * (0.0104f + 0.0013f * std::cos(b1)) + axis * (0.0030f * std::sin(b1));
        }).paint(M_LEAD, vec3(1.7f, 1.10f, 0.36f), 0.3f));
    }

    // Shells down the front, like buttons, and a scatter of others.
    for (int k = 0; k < t.shells; ++k) {
        vec3 p;
        if (k < 9) {
            if (t.keeps == Told::Shirt) continue;
            p = {0.012f * noise3(vec3(k, 1, 1)), 1.36f - 0.115f * k, 0.6f};
        } else {
            const float a = rng.range(0, 2 * PI);
            p = {0.6f * std::sin(a), rng.range(0.1f, 1.62f), 0.6f * std::cos(a)};
            if (t.keeps == Told::Shirt && p.y > 0.8f && p.y < 1.45f) continue;
        }
        p *= vec3(1, h, 1);
        const vec3 dir = glm::normalize(vec3(-p.x, 0, -p.z));
        for (int s = 0; s < 80; ++s) p += dir * (body(p) * 0.6f);
        const vec3 n = normal(p);
        const vec3 along = glm::normalize(glm::cross(n, std::abs(n.y) < 0.9f ? vec3(0, 1, 0) : vec3(1, 0, 0)));
        const vec3 b = glm::cross(n, along);
        const float spin = k < 9 ? rng.range(-0.5f, 0.5f) : rng.range(0, 6.28f), len = k < 9 ? rng.range(0.062f, 0.078f) : rng.range(0.045f, 0.095f);
        const vec3 z = along * std::cos(spin) + b * std::sin(spin);
        const mat4 at(vec4(glm::cross(n, z), 0), vec4(n, 0), vec4(z, 0), vec4(p - n * 0.004f - z * len * 0.5f, 1));
        m.add(musselShell(len).paint(M_SHELL, vec3(rng.range(1.1f, 1.8f)), 0.35f), at);
    }
    // Weed over the head and shoulders, clinging as it hangs.
    for (int k = 0; k < t.weeds; ++k) {
        const float a = rng.range(0, 2 * PI);
        const bool head = k < t.weeds / 2;
        const float lean = t.bowed;
        vec3 p = head ? vec3(0.045f + 0.05f * std::sin(a), 1.80f, 0.045f + lean + 0.05f * std::cos(a))
                      : vec3(rng.range(-0.24f, 0.24f) * sh, 1.53f, 0.5f * lean + rng.range(-0.06f, 0.06f));
        p *= vec3(h);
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
    return m;
}
