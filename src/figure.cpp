#include "figure.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <stdexcept>

#include <glm/gtc/matrix_transform.hpp>

#include "assets.h"
#include "stb_image.h"

using glm::mat3;
using glm::mat4;
using glm::quat;
using glm::vec3;

static_assert(sizeof(Figure::Point) == 60);

namespace {
struct Reader {
    const char *at, *end;
    template <class T>
    T take() {
        T out;
        copy(&out, sizeof out);
        return out;
    }
    void copy(void* to, size_t n) {
        const char* from = at;
        skip(n);
        std::memcpy(to, from, n);
    }
    void skip(size_t n) {
        if (n > static_cast<size_t>(end - at)) throw std::runtime_error("a figure ends too soon");
        at += n;
    }
    std::string name() {
        char text[17] = {};
        copy(text, 16);
        return text;
    }
};

// x to the side, y along.
mat3 frame(vec3 along, vec3 side) {
    const vec3 y = glm::normalize(along), x = glm::normalize(side - y * glm::dot(side, y));
    return mat3(x, y, glm::cross(x, y));
}

// The shortest way round from one direction to another.
mat3 between(vec3 a, vec3 b) {
    const quat q(1 + glm::dot(a, b), glm::cross(a, b));
    return glm::dot(q, q) < 1e-8f ? mat3(1) : glm::mat3_cast(glm::normalize(q));
}

mat4 about(vec3 at, const mat3& turn) { return glm::translate(mat4(1), at) * mat4(turn) * glm::translate(mat4(1), -at); }

mat4 carried(vec3 from, vec3 to, const mat3& turn) { return glm::translate(mat4(1), to) * mat4(turn) * glm::translate(mat4(1), -from); }
}  // namespace

Figure Figure::load(const std::string& name) {
    const std::string packed = asset("assets/people/" + name + ".fig");
    Reader head{packed.data(), packed.data() + packed.size()};
    const auto size = static_cast<int>(head.take<uint32_t>());
    std::vector<char> raw(static_cast<size_t>(size));
    if (stbi_zlib_decode_buffer(raw.data(), size, head.at, static_cast<int>(head.end - head.at)) != size) throw std::runtime_error("cannot read " + name);
    Reader r{raw.data(), raw.data() + raw.size()};
    if (r.take<uint32_t>() != 0x33474946) throw std::runtime_error(name + " is not a figure");  // FIG3
    const auto boneCount = r.take<uint32_t>(), spotCount = r.take<uint32_t>();
    if (boneCount > kBones) throw std::runtime_error(name + " has too many bones");
    Figure f;
    f.name = name;
    for (uint32_t k = 0; k < boneCount; ++k) {
        Bone b;
        b.name = r.name();
        b.parent = r.take<int32_t>();
        b.at = r.take<vec3>();
        b.frame = r.take<mat3>();
        b.other = glm::quat_cast(r.take<mat3>());
        f.bones.push_back(b);
    }
    for (uint32_t k = 0; k < spotCount; ++k) {
        const std::string spot = r.name();
        f.spots[spot] = r.take<vec3>();
    }
    f.v.resize(r.take<uint32_t>());
    f.i.resize(r.take<uint32_t>());
    const vec3 low = r.take<vec3>();
    const float step = r.take<float>();
    // Columns, each value as its difference from the one before (tools/people/figure.py).
    const auto small = [&](auto put) {
        uint8_t was = 0;
        for (Point& p : f.v) put(p, was = static_cast<uint8_t>(was + r.take<uint8_t>()));
    };
    const auto wide = [&](size_t count, size_t bytes, auto put) {
        const char* at = r.at;
        r.skip(count * bytes);
        int32_t was = 0;
        for (size_t k = 0; k < count; ++k) {
            uint32_t d = 0;
            for (size_t b = 0; b < bytes; ++b) d |= static_cast<uint32_t>(static_cast<uint8_t>(at[k + b * count])) << (8 * b);
            was += static_cast<int32_t>(d >> 1) ^ -static_cast<int32_t>(d & 1);
            put(k, was);
        }
    };
    const size_t n = f.v.size();
    for (int c = 0; c < 3; ++c) wide(n, 2, [&](size_t k, int32_t x) { f.v[k].p[c] = low[c] + step * static_cast<float>(x & 65535); });
    for (int c = 0; c < 2; ++c) small([&](Point& p, uint8_t x) { p.n[c] = static_cast<int8_t>(x); });
    for (Point& p : f.v) {  // the square folded back into a ball
        vec3 d(p.n[0] / 127.0f, p.n[1] / 127.0f, 0);
        d.z = 1 - std::abs(d.x) - std::abs(d.y);
        if (d.z < 0) d = vec3((1 - std::abs(d.y)) * (d.x < 0 ? -1.0f : 1.0f), (1 - std::abs(d.x)) * (d.y < 0 ? -1.0f : 1.0f), d.z);
        d = glm::normalize(d) * 32767.0f;
        for (int c = 0; c < 3; ++c) p.n[c] = static_cast<int16_t>(d[c]);
    }
    small([](Point& p, uint8_t x) { p.material = x; });
    for (int c = 0; c < 2; ++c) wide(n, 2, [&](size_t k, int32_t x) { f.v[k].uv[c] = static_cast<uint16_t>(x); });
    for (int c = 0; c < 4; ++c) small([&](Point& p, uint8_t x) { p.tint[c] = x; });
    for (int c = 0; c < 4; ++c) small([&](Point& p, uint8_t x) { p.bones[c] = x; });
    for (int c = 0; c < 4; ++c) small([&](Point& p, uint8_t x) { p.weights[c] = x; });
    for (int c = 0; c < 3; ++c) wide(n, 2, [&](size_t k, int32_t x) { f.v[k].blink[c] = static_cast<int16_t>(x); });
    for (int c = 0; c < 3; ++c) wide(n, 2, [&](size_t k, int32_t x) { f.v[k].jaw[c] = static_cast<int16_t>(x); });
    for (int c = 0; c < 3; ++c) wide(n, 2, [&](size_t k, int32_t x) { f.v[k].mood[c] = static_cast<int16_t>(x); });
    wide(f.i.size(), 3, [&](size_t k, int32_t x) { f.i[k] = static_cast<uint32_t>(x); });
    return f;
}

int Figure::bone(const std::string& called) const {
    for (size_t k = 0; k < bones.size(); ++k)
        if (bones[k].name == called) return static_cast<int>(k);
    throw std::runtime_error(name + " has no " + called);
}

void Figure::face(Pose& pose, float left, float up, float roll, vec3 gaze) const {
    const size_t low = static_cast<size_t>(bone("neck_low")), high = static_cast<size_t>(bone("neck_high")), head = static_cast<size_t>(bone("head"));
    const mat3 straight = bones[head].frame;
    const auto share = [&](float t) {
        const quat q = glm::angleAxis(left * t, vec3(0, 1, 0)) * glm::angleAxis(-up * t, vec3(1, 0, 0)) * glm::angleAxis(roll * t, vec3(0, 0, 1));
        return straight * glm::mat3_cast(q) * glm::transpose(straight);
    };
    pose.bones[low] = about(bones[low].at, share(0.30f));
    pose.bones[high] = pose.bones[low] * about(bones[high].at, share(0.30f));
    pose.bones[head] = pose.bones[high] * about(bones[head].at, share(0.40f));
    for (const char* called : {"eye_l", "eye_r"}) {
        const auto e = static_cast<size_t>(bone(called));
        const vec3 d = glm::transpose(bones[e].frame) * (vec3(glm::inverse(pose.bones[head]) * glm::vec4(gaze, 1)) - bones[e].at);
        const float x = glm::clamp(std::atan2(d.x, d.z), -0.60f, 0.60f), y = glm::clamp(std::atan2(d.y, glm::length(glm::vec2(d.x, d.z))), -0.42f, 0.33f);
        pose.blink = std::max(pose.blink, glm::clamp(-0.6f * y, 0.0f, 0.25f));  // a lid goes down with its eye
        const mat3 turn = glm::mat3_cast(glm::angleAxis(x, vec3(0, 1, 0)) * glm::angleAxis(-y, vec3(1, 0, 0)));
        pose.bones[e] = pose.bones[head] * about(bones[e].at, bones[e].frame * turn * glm::transpose(bones[e].frame));
    }
}

void Figure::round(Pose& pose, float left, float up, float tilt) const {
    struct Joint { const char* name; float turn, tip; };
    mat4 below(1);
    for (const Joint& j : {Joint{"waist", 0.10f, 0.0f}, Joint{"chest", 0.18f, 0.0f}, Joint{"neck_low", 0.23f, 0.2f}, Joint{"neck_high", 0.24f, 0.3f}, Joint{"head", 0.25f, 0.5f}}) {
        const auto b = static_cast<size_t>(bone(j.name));
        const quat q = glm::angleAxis(left * j.turn, vec3(0, 1, 0)) * glm::angleAxis(-up * j.tip, vec3(1, 0, 0)) * glm::angleAxis(tilt * j.tip, vec3(0, 0, 1));
        pose.bones[b] = below = below * about(bones[b].at, glm::mat3_cast(q));
    }
}

void Figure::arm(Pose& pose, char side, vec3 wrist, vec3 fingers, vec3 palm, vec3 pole, float grip) const {
    const std::string s = std::string("_") + side;
    const auto at = [&](const std::string& n) { return static_cast<size_t>(bone(n + s)); };
    const size_t shoulder = at("upperarm"), elbow = at("lowerarm"), hand = at("hand");
    const vec3 a = bones[shoulder].at, b = bones[elbow].at, c = bones[hand].at;
    const float upper = glm::distance(a, b), lower = glm::distance(b, c);
    vec3 way = wrist - a;
    const float far = glm::clamp(glm::length(way), std::abs(upper - lower) + 0.01f, upper + lower - 0.002f);
    way = glm::normalize(way);
    const float along = (upper * upper - lower * lower + far * far) / (2 * far);
    const vec3 out = glm::normalize(pole - way * glm::dot(pole, way)), joint = a + way * along + out * std::sqrt(std::max(0.0f, upper * upper - along * along)), end = a + way * far;

    const mat3 up = frame(joint - a, out) * glm::transpose(bones[shoulder].frame), low = frame(end - joint, out) * glm::transpose(bones[elbow].frame);
    const mat3 held = frame(fingers, palm) * glm::transpose(bones[hand].frame);
    pose.bones[at("round")] = carried(a, a, between(glm::normalize(b - a), glm::normalize(joint - a)));
    pose.bones[shoulder] = carried(a, a, up);
    pose.bones[elbow] = carried(b, joint, low);
    // The forearm carries the hand's twist along its length.
    const vec3 axis = glm::normalize(c - b);
    quat t = glm::quat_cast(glm::transpose(low) * held);
    if (t.w < 0) t = -t;
    const float twist = 2 * std::atan2(glm::dot(vec3(t.x, t.y, t.z), axis), t.w);
    pose.bones[at("half")] = carried(b, joint, low * glm::mat3_cast(glm::angleAxis(twist / 2, axis)));
    pose.bones[at("cuff")] = carried(b, joint, low * glm::mat3_cast(glm::angleAxis(twist, axis)));
    pose.bones[hand] = carried(c, end, held);
    for (const char* finger : {"thumb_0", "index_0", "middle_0", "ring_0", "pinky_0"})
        for (char k : {'1', '2', '3'}) {
            const size_t f = at(finger + std::string(1, k));
            pose.bones[f] = pose.bones[static_cast<size_t>(bones[f].parent)] * about(bones[f].at, glm::mat3_cast(glm::slerp(quat(1, 0, 0, 0), bones[f].other, grip)));
        }
}
