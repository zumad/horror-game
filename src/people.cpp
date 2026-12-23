#include "people.h"

#include <algorithm>
#include <cmath>

#include <glm/gtc/matrix_transform.hpp>

#include "furniture.h"
#include "util.h"

using glm::mat3;
using glm::mat4;
using glm::vec2;
using glm::vec3;
using glm::vec4;

namespace {
constexpr float PI = 3.14159265f, kEye = 0.0122f;

float sq(float x) { return x * x; }
float bell(float x) { return std::exp(-x * x); }
float sdBall(vec3 p, vec3 c, float r) { return glm::length(p - c) - r; }
float sdLump(vec3 p, vec3 c, vec3 r) { return sdEllipsoid(p - c, r); }

vec3 eyeMiddle(const Features& f) { return {0.0318f * f.wide, 0.116f, 0.0705f - 0.0015f * f.age}; }

// Where the lips meet, at x from the middle.
vec2 mouthLine(const Features& f, float x) {
    const float u = x / (0.0255f * f.mouth);
    return {0.0465f + f.smile * 0.0085f * u * u - 0.0010f * bell(u * 3) - 0.0012f * f.age * u * u, 0.0955f - 13.0f * x * x - 0.004f * f.smile - 0.0030f * f.age};
}

struct Lids { float up, low; };
// The opening between the lids, around the eye's middle. x: outward.
Lids lids(const Features& f, float x) {
    const float w = 0.0140f * f.eyes, u = glm::clamp((x - 0.0006f) / w, -1.0f, 1.0f), arch = std::pow(std::max(0.0f, 1 - u * u), 0.72f), tilt = 0.0014f * u;
    return {(0.0053f * f.eyes - 0.0024f * f.droop + 0.0009f * u * -1) * arch + tilt, -(0.0046f * f.eyes - 0.0008f * f.smile) * arch + tilt};
}

float ear(vec3 p, float s, float wide) {
    // Fore and aft, up, out.
    vec3 q = p - vec3(0.0760f * wide, 0.112f, -0.006f);
    const float a = -0.46f, b = -0.16f;
    q = {q.z * std::cos(a) + q.x * std::sin(a), q.y, q.x * std::cos(a) - q.z * std::sin(a)};
    q = {q.x * std::cos(b) - q.y * std::sin(b), q.x * std::sin(b) + q.y * std::cos(b), q.z};
    q /= s;
    q.x += 0.010f;
    const float taper = 1 - 7.0f * std::max(-q.y, 0.0f);
    const float ring = glm::length(vec2(q.x / (0.0165f * taper), q.y / 0.0300f));
    float d = std::max((ring - 1) * 0.016f, std::abs(q.z) - 0.0022f);
    const auto rim = [&](float at, float thick, float out) { return glm::length(vec2((ring - at) * 0.018f, q.z - out)) - thick; };
    const float helix = std::max(rim(0.94f, 0.0030f, 0.0025f), q.x * 0.6f - 0.0105f - 0.30f * std::max(q.y, 0.0f));
    d = smin(d, helix, 0.003f);
    d = smin(d, std::max(rim(0.52f, 0.0028f, 0.0020f), std::max(q.x - 0.002f, -q.y - 0.018f)), 0.004f);
    d = smin(d, sdLump(q, {0.001f, -0.0285f, 0.0010f}, {0.0068f, 0.0085f, 0.0042f}), 0.006f);   // lobe
    d = smin(d, sdLump(q, {0.0115f, -0.004f, 0.0030f}, {0.0040f, 0.0055f, 0.0035f}), 0.004f);  // tragus
    d = smin(d, sdLump(q, {0.0050f, -0.002f, -0.0060f}, {0.0120f, 0.0170f, 0.0070f}), 0.004f);  // what holds it to the head
    d = smax(d, -sdLump(q, {0.0030f, -0.003f, 0.0050f}, {0.0085f, 0.0125f, 0.0055f}), 0.003f);
    return d * s;
}

// The head without its mouth cut open.
struct HeadShape {
    Features f;
    vec3 eye;
    explicit HeadShape(const Features& face) : f(face), eye(eyeMiddle(face)) {}

    float base(vec3 q) const {
        const float a = f.age;
        // Nobody is the same on both sides.
        if (q.y < 0.0465f) q.y = 0.0465f - (0.0465f - q.y) * f.shorter;
        const vec3 p0 = q + vec3(0.0012f * noise3(q * 22.0f + 3.0f), 0.0014f * noise3(q * 19.0f + 40.0f), 0);
        const vec3 p(std::abs(p0.x), p0.y, p0.z);
        const float w = f.wide;
        float d = skull(f, p);
        d = smin(d, sdLump(p, {0, 0.088f, 0.028f}, {0.058f * w, 0.080f, 0.063f}), 0.030f);
        // Jaw, chin, cheeks.
        const vec3 corner(0.0465f * w * f.jaw, 0.041f, 0.006f), point(0.013f * f.jaw, 0.0155f, 0.0735f);
        d = smin(d, sdCapsule(p, corner, point, 0.0185f, 0.0135f), 0.026f);
        d = smin(d, sdCapsule(p, corner, {0.056f * w, 0.085f, 0.006f}, 0.017f, 0.014f), 0.024f);
        d = smin(d, sdLump(p, {0, 0.0150f, 0.0785f}, vec3(0.0200f * f.jaw, 0.0150f, 0.0150f) * f.chin), 0.014f);
        d = smin(d, sdLump(p, {0.0465f * w, 0.0935f + 0.002f * f.smile, 0.0530f}, vec3(0.0205f, 0.0135f, 0.0180f) * f.cheek), 0.022f);
        d = smin(d, sdLump(p, {0.0350f * w, 0.0690f + 0.006f * f.smile, 0.0620f}, vec3(0.0200f, 0.0190f, 0.0190f) * (1 + 0.16f * f.fat - 0.10f * a + 0.07f * f.smile)), 0.020f);
        d = smin(d, sdLump(p, {0.0415f * w, 0.0640f, 0.0400f}, {0.0205f, 0.0330f, 0.0330f}), 0.022f);
        if (f.fat > 0) d = smin(d, sdLump(p, {0, 0.004f, 0.045f}, vec3(0.040f, 0.017f, 0.034f) * (0.75f + 0.45f * f.fat)), 0.022f);
        if (a > 0) d = smin(d, sdLump(p, {0.0395f * w, 0.0300f, 0.0480f}, vec3(0.0125f, 0.0165f, 0.0190f) * (0.7f + 0.55f * a)), 0.016f);  // jowls
        if (a > 0.6f) d = smax(d, -sdLump(p, {0.0700f * w, 0.0660f, 0.0560f}, {0.0180f, 0.0240f, 0.0220f}), 0.030f);  // hollows
        // The muzzle, under the lips.
        d = smin(d, sdLump(p, {0, 0.0500f, 0.0700f}, {0.0300f * f.mouth, 0.0245f, 0.0215f}), 0.020f);
        // Brow, and the hollows the eyes sit in.
        d = smin(d, sdCapsule(p, {0.013f, 0.1345f, 0.0830f}, {0.0480f * w, 0.1360f, 0.0610f}, 0.0088f * (0.7f + 0.3f * f.brow), 0.0070f), 0.018f);
        d = smax(d, -sdLump(p, {0.0305f * w, 0.1165f, 0.0985f}, {0.0195f, 0.0125f + 0.001f * a, 0.0165f}), 0.014f);
        d = smax(d, -sdLump(p, {0.0165f * w, 0.1195f, 0.0980f}, {0.0060f, 0.0085f, 0.0120f}), 0.010f);
        // Nose.
        const float l = f.nose, nw = f.noseWide;
        const vec3 tip(0, 0.0790f - 0.0055f * (l - 1) - 0.002f * a, 0.1085f + 0.013f * (l - 1));
        d = smin(d, sdCapsule(p, {0, 0.1235f, 0.0845f}, tip + vec3(0, 0.006f, -0.0035f), 0.0058f, 0.0078f * nw), 0.011f);
        d = smin(d, sdLump(p, tip, vec3(0.0100f * nw, 0.0088f, 0.0092f)), 0.008f);
        d = smin(d, sdLump(p, {0.0118f * nw, tip.y - 0.0028f, 0.0950f}, {0.0062f * nw, 0.0066f, 0.0105f}), 0.0085f);
        d = smax(d, -sdLump(p, {0.0068f * nw, tip.y - 0.0085f, 0.1010f}, {0.0036f * nw, 0.0040f, 0.0062f}), 0.0022f);
        // The two lines from the nose past the mouth, and the groove under it.
        const vec3 n0(0.0195f * nw, 0.0805f, 0.0890f), n1(0.0310f * f.mouth, 0.0590f + 0.003f * f.smile, 0.0835f), n2(0.0345f * f.mouth, 0.0420f, 0.0730f);
        const float fold = std::min(sdCapsule(p, n0, n1, 0.0004f, 0.0006f), sdCapsule(p, n1, n2, 0.0006f, 0.0002f));
        d += (0.0006f + 0.0010f * f.smile + 0.0010f * a) * bell(fold / 0.0052f);
        d += 0.0009f * bell(p.x / 0.0034f) * ss(0.054f, 0.060f, p.y) * ss(0.071f, 0.066f, p.y) * ss(0.08f, 0.09f, p.z);
        // Lips.
        const float hw = 0.0262f * f.mouth, t = std::max(0.0f, 1 - sq(p.x / hw)), full = f.lips * (1 - 0.35f * a);
        if (p.z > 0.05f && p.x < hw * 1.3f) {
            const vec2 m = mouthLine(f, p.x), yz(p.y, p.z);
            const float bow = 0.0010f * bell((p.x - 0.006f) / 0.004f) - 0.0004f * bell(p.x / 0.003f);
            const float up = glm::length((yz - m - vec2(0.0036f * full * std::sqrt(t) + bow, -0.0018f)) * vec2(1.0f, 1.0f)) - 0.0046f * (0.25f + 0.75f * std::sqrt(t)) * full;
            const float low = glm::length((yz - m - vec2(-0.0046f * full * std::sqrt(t), -0.0018f - 0.0008f)) * vec2(1.0f, 1.0f)) - 0.0060f * (0.16f + 0.84f * std::pow(t, 0.7f)) * full;
            d = smin(d, up, 0.0050f);
            d = smin(d, low, 0.0050f);
            d += 0.0011f * bell((p.x - hw) / 0.0035f) * bell((p.y - m.x) / 0.0045f);  // the corners are tucked in
        }
        d += 0.0016f * bell((p.y - 0.0310f) / 0.0045f) * bell(p.x / 0.020f) * ss(0.07f, 0.08f, p.z);  // under the lower lip
        // Lids: a skin over the ball of the eye, then the cut.
        const vec3 e = p - eye;
        const float r = glm::length(e);
        d = smin(d, r - (kEye + 0.0019f), 0.0055f);
        // Bags, and the crease over the lid.
        d -= (0.0004f + 0.0016f * a) * bell((e.y + 0.0118f + 0.10f * std::abs(e.x)) / 0.0036f) * bell(e.x / 0.014f) * ss(0.06f, 0.07f, p.z);
        d += (0.0006f + 0.0010f * a) * bell((e.y + 0.0170f + 0.10f * std::abs(e.x)) / 0.0024f) * bell(e.x / 0.015f) * ss(0.06f, 0.07f, p.z);
        const Lids o = lids(f, e.x);
        d += 0.0011f * bell((e.y - o.up - 0.0036f + 0.001f * f.droop) / 0.0011f) * ss(0.0165f, 0.011f, std::abs(e.x)) * ss(0.065f, 0.072f, p.z);
        // Age writes on a forehead, beside the eyes, and down a neck.
        const float n = noise3(vec3(q.x * 30, q.y * 60, 5));
        d += (0.00015f + 0.0011f * a * a) * std::pow(0.5f + 0.5f * std::sin((q.y + 0.0035f * std::cos(q.x * 40) + 0.0012f * n) * 2 * PI / 0.0098f), 6.0f) * ss(0.144f, 0.152f, p.y) * ss(0.188f, 0.176f, p.y) * ss(0.056f, 0.040f, p.x) * ss(0.03f, 0.05f, p.z);
        const vec2 side(e.x - 0.0165f, e.y);
        if (a > 0 && side.x > -0.002f && p.z > 0.02f) {
            const float turn = std::atan2(side.y, side.x), far = glm::length(side);
            d += 0.0010f * a * std::pow(0.5f + 0.5f * std::cos(turn * 11 + 1.2f * n), 4.0f) * ss(0.001f, 0.004f, far) * ss(0.020f, 0.008f, far) * ss(1.3f, 0.7f, std::abs(turn));
        }
        d += (0.0004f + 0.0010f * a) * bell((p.x - 0.0065f - 0.0010f * n) / 0.0013f) * ss(0.126f, 0.132f, p.y) * ss(0.148f, 0.138f, p.y) * ss(0.07f, 0.08f, p.z);
        d = smin(d, ear(p, (0.95f + 0.05f * f.brow) * (1 + 0.10f * a), f.wide), 0.0060f);
        // Neck.
        const float nk = f.neck;
        float neck = sdCapsule(p, {0, 0.055f, -0.020f}, {0, -0.13f, -0.042f}, 0.0530f * nk, 0.0600f * nk);
        neck = smin(neck, sdCapsule(p, {0.050f * nk, 0.070f, -0.022f}, {0.013f, -0.112f, 0.006f}, 0.0100f, 0.0090f), 0.020f - 0.009f * a);
        if (f.brow > 0.6f) neck = smin(neck, sdLump(p, {0, -0.040f, 0.024f}, vec3(0.012f, 0.016f, 0.010f) * (0.7f + 0.4f * f.brow)), 0.016f);
        if (a > 0.5f) neck += 0.0008f * std::sin((q.y + 0.012f * n) * 420) * ss(0.0f, -0.02f, p.y) * ss(0.0f, 0.02f, p.z);
        return smin(d, neck, 0.022f);
    }
    float operator()(vec3 q) const {
        float d = base(q);
        const vec3 p(std::abs(q.x), q.y, q.z), e = p - eye;
        if (e.z > -0.002f && std::abs(e.x) < 0.022f && std::abs(e.y) < 0.02f) {
            const Lids o = lids(f, e.x);
            const float open = std::max(e.y - o.up, o.low - e.y);
            d = smax(d, -std::max({open, kEye - 0.0008f - glm::length(e), 0.0015f - e.z}), 0.0010f);
        }
        const float hw = 0.0262f * f.mouth;
        if (p.z > 0.06f && p.x < hw) {  // the mouth
            const vec2 m = mouthLine(f, p.x);
            d = std::max(d, -std::max({std::abs(p.y - m.x) - 0.0012f * std::sqrt(std::max(0.0f, 1 - sq(p.x / hw))), m.y - 0.0150f - p.z, p.x - hw + 0.001f}));
        }
        return d;
    }
};

vec3 mixed(vec3 a, vec3 b, float t) { return a + (b - a) * glm::clamp(t, 0.0f, 1.0f); }

float browLine(float u) { return 0.1340f + 0.0062f * std::sin(u * 2.2f) - 0.0050f * u * u; }

vec4 complexion(const Features& f, vec3 q, vec3 eye) {
    const vec3 p(std::abs(q.x), q.y, q.z), e = p - eye;
    const float n = noise3(q * 60.0f), n2 = noise3(q * 170.0f), wide = noise3(q * 25.0f + 9.0f);
    vec3 c = f.skin * (1 + 0.05f * n + 0.06f * wide);
    float wet = 0.10f;
    const vec3 red(1.05f, 0.76f, 0.70f);
    // Blood is close to the surface at the nose, the cheeks, the ears and the chin.
    const float flush = 0.7f * bell(glm::length(p - vec3(0, 0.080f, 0.108f)) / 0.016f) + 0.55f * bell(glm::length((p - vec3(0.042f, 0.082f, 0.070f)) * vec3(1, 1.2f, 1)) / 0.022f) * (1 + 1.5f * f.blush) + 0.8f * ss(0.069f, 0.078f, p.x) + 0.25f * bell(glm::length(p - vec3(0, 0.015f, 0.09f)) / 0.014f);
    c = mixed(c, c * red, std::min(flush, 1.4f));
    c *= mixed(vec3(1), vec3(0.80f, 0.72f, 0.74f), (0.55f + 0.5f * f.age) * bell(glm::length((e + vec3(0.001f, 0.0085f, 0)) * vec3(0.75f, 1.35f, 0.3f)) / 0.0115f));  // under the eyes
    c *= mixed(vec3(1), vec3(0.88f, 0.78f, 0.76f), bell(glm::length((e - vec3(0, 0.009f, 0)) * vec3(0.7f, 1.3f, 0.3f)) / 0.010f));
    if (f.beard > 0) {
        const float line = 0.066f + 0.016f * ss(0.020f, 0.050f, p.x) - 0.010f * bell(p.x / 0.010f);
        const float on = ss(line + 0.008f, line - 0.006f, p.y) * ss(-0.045f, -0.015f, p.y) * ss(-0.005f, 0.02f, p.z + 0.35f * ss(0.03f, 0.05f, p.x) * p.y) * ss(0.010f, 0.016f, glm::length(vec2(p.x * 0.45f, p.y - 0.046f)));
        c = mixed(c, c * vec3(0.52f, 0.54f, 0.58f) * (1 + 0.45f * noise3(q * 620.0f)), f.beard * on * (0.85f + 0.12f * n));
    }
    if (f.age > 0.6f) c = mixed(c, c * vec3(0.66f, 0.55f, 0.46f), 0.65f * ss(0.40f, 0.75f, noise3(q * 95.0f + 21.0f) + 0.30f * noise3(q * 300.0f) - 0.25f * noise3(q * 30.0f + 2.0f)) * ss(0.10f, 0.15f, p.y + 0.4f * p.x));  // spots
    // Brows: the shadow of the hair, and the hair itself later.
    const float along = (p.x / f.wide - 0.0110f) / 0.0365f;
    if (along > -0.1f && along < 1.1f && p.z > 0.04f) {
        const float mid = browLine(along), thin = 0.0040f * (1 - 0.62f * along) * std::sqrt(f.bushy);
        const float strand = noise3(vec3(q.x * 700 + q.y * 500, q.y * 160, 7));
        c = mixed(c, f.browHair * 1.3f, 0.85f * ss(1.25f, 0.35f, std::abs(p.y - mid) / thin + 0.35f * strand) * ss(-0.03f, 0.10f, along) * ss(1.05f, 0.80f, along));
    }
    // Lips.
    const float hw = 0.0262f * f.mouth, t = std::max(0.0f, 1 - sq(p.x / hw));
    const vec2 m = mouthLine(f, p.x);
    const float full = f.lips * (1 - 0.35f * f.age), above = p.y - m.x;
    const float top = 0.0078f * full * std::sqrt(t) + 0.0011f * bell((p.x - 0.006f) / 0.004f) - 0.0006f * bell(p.x / 0.003f), low = -0.0104f * full * std::pow(t, 0.8f);
    const float lip = ss(0.0016f, -0.0004f, above - top) * ss(-0.0016f, 0.0004f, above - low) * ss(m.y - 0.014f, m.y - 0.009f, p.z) * ss(1.0f, 0.93f, p.x / hw);
    c = mixed(c, f.lip * (1 + 0.10f * n2 - 0.15f * bell(above / 0.0012f)), lip * 0.92f);
    wet = glm::mix(wet, 0.38f, lip);
    if (p.x < hw && std::abs(above) < 0.0035f && p.z < m.y - 0.0045f && p.z > 0.05f) c = vec3(0.045f, 0.010f, 0.009f) , wet = 0.5f;  // inside
    // The rims of the lids, and the corners.
    const float r = glm::length(e);
    if (e.z > 0 && r < kEye + 0.0010f) c = vec3(0.42f, 0.17f, 0.14f), wet = 0.8f;
    return {c, wet};
}

float jawShare(const Features& f, vec3 q, vec3 hinge) {
    const vec3 p(std::abs(q.x), q.y, q.z);
    const float hw = 0.0262f * f.mouth;
    const vec2 m = mouthLine(f, std::min(p.x, hw));
    const float line = std::atan2(hinge.y - m.x, m.y - hinge.z), turn = std::atan2(hinge.y - p.y, p.z - hinge.z);
    float band = glm::mix(0.002f, 0.38f, ss(hw * 0.92f, hw * 1.9f, p.x));
    if (p.z < m.y - 0.02f) band = 0.38f;
    const float by = ss(line - band, line + band, turn);
    return by * ss(-0.045f, -0.004f, p.y) * ss(0.000f, 0.035f, p.z);
}
}  // namespace

float skull(const Features& f, vec3 p) {
    const float w = f.wide;
    float d = sdLump(p, {0, 0.1430f, -0.0120f}, {0.0745f * w, 0.0860f, 0.0940f});
    d = smin(d, sdLump(p, {0, 0.1500f, 0.0330f}, {0.0600f * w, 0.0560f, 0.0530f}), 0.030f);
    return d;
}

Head head(const Features& f, float cell) {
    Head h;
    const HeadShape shape(f);
    Mesh& m = h.skin;
    m = sculpt(shape, {-0.100f, -0.105f, -0.125f}, {0.100f, 0.245f, 0.135f}, cell);
    for (Vertex& v : m.v) {
        v.material = M_SKIN;
        v.tint = complexion(f, v.p, shape.eye);
        v.bend = jawShare(f, v.p, h.hinge);
    }
    h.eyeAt[0] = shape.eye * vec3(-1, 1, 1);
    h.eyeAt[1] = shape.eye;

    // Where the skin is, looking from the front.
    const auto front = [&](float x, float y) {
        float z = 0.15f;
        for (int k = 0; k < 60; ++k) {
            const float d = shape.base({x, y, z});
            if (d < 0.0002f) break;
            z -= d * 0.8f;
        }
        return z;
    };
    // Teeth: two rows, the lower one goes with the jaw.
    for (int row = 0; row < 2; ++row) {
        Mesh teeth = sheet(56, 4, [&](float u, float v) {
            const float x = (u - 0.5f) * 0.044f, gum = v * 0.0095f;
            const vec2 mid = mouthLine(f, 0);
            const float gap = 0.00035f * bell((std::fmod(std::abs(x) + 0.0037f, 0.0074f) - 0.0037f) / 0.0004f);
            return vec3(x, mid.x + 0.0008f + f.smile * 0.0045f * sq(x / 0.0255f) + (row ? -0.0052f - gum : gum - 0.0030f), mid.y - 0.0075f - 13.5f * x * x - gap);
        });
        for (Vertex& v : teeth.v) {
            const float edge = bell((std::fmod(std::abs(v.p.x) + 0.0037f, 0.0074f) - 0.0037f) / 0.0005f);
            v.tint = vec4(mixed(vec3(0.60f, 0.54f, 0.42f), vec3(0.50f, 0.38f, 0.20f), f.age) * (1 - 0.35f * edge), 0.6f);
            v.material = M_ENAMEL;
            v.bend = static_cast<float>(row);
        }
        m.add(teeth);
    }
    // Eyebrows, hair by hair.
    Rng rng(77);
    for (float s : {-1.0f, 1.0f})
        for (int k = 0; k < static_cast<int>(150 * f.bushy); ++k) {
            const float u = rng.f(), x = 0.0115f + 0.0350f * u, arch = browLine(u) + rng.range(-0.0034f, 0.0034f) * (1 - 0.62f * u) * std::sqrt(f.bushy);
            const vec3 foot(s * x * f.wide, arch, front(s * x * f.wide, arch));
            const float lean = glm::mix(1.15f, 0.0f, ss(0, 0.35f, u)) + rng.range(-0.35f, 0.35f), len = rng.range(0.005f, 0.0085f) * (0.8f + 0.35f * f.bushy);
            const vec2 dir(s * std::cos(lean), std::sin(lean) * 0.9f - 0.35f * u);
            const vec3 a = foot + vec3(dir * len * 0.5f, 0.0012f), b(foot.x + dir.x * len, foot.y + dir.y * len, 0);
            m.add(tube({foot - vec3(0, 0, 0.0006f), a, vec3(b.x, b.y, std::min(front(b.x, b.y) + 0.0008f, a.z + 0.001f))}, {0.00022f, 0.00020f, 0.00006f}, 3, false).paint(M_HAIR, f.browHair * rng.range(1.0f, 2.4f)));
        }

    // The eye: white, iris, pupil, around +z.
    const float ringAt[] = {0, 4, 8, 9.3f, 10.2f, 12, 15, 18, 21, 24, 26.5f, 28.3f, 29.8f, 32, 38, 46, 56, 68, 80, 95, 120, 150, 180};
    std::vector<vec2> profile;
    for (float deg : ringAt) {
        const float a = deg * PI / 180, bulge = 0.0008f * ss(33, 12, deg);
        profile.push_back({(kEye + bulge) * std::sin(a), (kEye + bulge) * std::cos(a)});
    }
    constexpr int kSides = 40;
    Mesh ball = lathe(profile, kSides);
    for (size_t k = 0; k < ball.v.size(); ++k) {
        const float deg = ringAt[k / kSides];
        const float ray = noise3(vec3((k % kSides) * 0.9f, deg * 0.10f, 3)), ang = 2 * PI * (k % kSides) / kSides;
        vec3 c = vec3(0.60f, 0.55f, 0.49f) * (1 - 0.12f * f.age);
        c = mixed(c, vec3(0.50f, 0.27f, 0.22f), 0.45f * ss(42, 75, deg) + 0.25f * f.age * std::max(0.0f, noise3(vec3(ang * 6, deg * 0.05f, 9))));
        if (deg < 31) c = f.iris * (0.75f + 0.55f * ray + 0.7f * bell((deg - 13) / 5));
        c = mixed(c, vec3(0.018f), ss(25, 29.5f, deg) * ss(33, 30, deg));
        if (deg < 9.8f) c = vec3(0.004f);
        ball.v[k].tint = vec4(c, 1);
        ball.v[k].material = M_ENAMEL;
    }
    h.eye.add(ball, glm::rotate(mat4(1), PI / 2, vec3(1, 0, 0)));

    // The lid that moves, with its lashes. It hides behind the other until it is needed.
    Mesh lid = sheet(22, 14, [&](float u, float v) {
        const float x = (u - 0.5f) * 0.0262f, edge = lids(f, x).up + 0.0004f;
        const float R = kEye + 0.0011f, flat = std::sqrt(std::max(1e-8f, R * R - x * x));
        const float from = std::asin(glm::clamp(edge / flat, -0.99f, 0.99f)), a = from + v * 1.25f;
        return vec3(x, flat * std::sin(a), flat * std::cos(a));
    });
    for (size_t k = 0; k < lid.v.size(); ++k) {  // dark along the lashes
        lid.v[k].material = M_SKIN;
        lid.v[k].tint = vec4(mixed(f.skin * vec3(0.86f, 0.74f, 0.72f), vec3(0.035f, 0.022f, 0.018f), k % 15 == 0 ? 0.75f * std::min(f.lash, 1.2f) : k % 15 == 1 ? 0.25f * f.lash : 0.0f), 0.2f);
    }
    Mesh lashes = sheet(26, 3, [&](float u, float v) {
        const float x = (u - 0.5f) * 0.0262f, edge = lids(f, x).up + 0.0003f, R = kEye + 0.0013f, flat = std::sqrt(std::max(1e-8f, R * R - x * x));
        const float a = std::asin(glm::clamp(edge / flat, -0.99f, 0.99f)), len = 0.0036f * f.lash * std::sin(PI * glm::clamp(u * 0.9f + 0.05f, 0.0f, 1.0f)) * (0.55f + 0.45f * std::abs(std::sin(u * 70))) * (0.6f + 0.6f * u);
        return vec3(x, flat * std::sin(a), flat * std::cos(a)) + len * v * glm::normalize(vec3(x * 30, 0.10f + 0.8f * v, 1.0f));
    });
    if (f.lash > 0.5f) lid.add(lashes.paint(M_HAIR, vec3(0.022f, 0.016f, 0.013f)));
    h.lid = lid;
    return h;
}

Mesh hair(const std::function<float(vec3)>& shape, const std::function<float(vec3)>& parting, vec3 color, float cell) {
    Mesh m = sculpt([&](vec3 p) { return shape(p) + 0.0045f * parting(p); }, {-0.125f, -0.06f, -0.155f}, {0.125f, 0.275f, 0.125f}, cell).paint(M_HAIR, color);
    for (Vertex& v : m.v) v.tint = vec4(color * glm::clamp(1.12f - 0.95f * parting(v.p), 0.15f, 1.6f), 0.15f);  // dark between the locks
    return m;
}

Mesh hand(const Grip& g, float size, vec3 skin, vec3 nails, float age, float cell) {
    struct Bone { vec3 a, b; float ra, rb; };
    std::vector<Bone> bones;
    std::vector<vec4> nail;  // where, and how big
    std::vector<vec3> nailUp;
    const vec3 root[4] = {{-0.0285f, -0.088f, 0.000f}, {-0.0095f, -0.092f, -0.002f}, {0.0100f, -0.088f, -0.001f}, {0.0275f, -0.080f, 0.002f}};
    const float length[4][3] = {{0.040f, 0.024f, 0.018f}, {0.044f, 0.028f, 0.019f}, {0.041f, 0.026f, 0.019f}, {0.032f, 0.019f, 0.017f}}, thick[4] = {0.0088f, 0.0090f, 0.0084f, 0.0074f};
    for (int k = 0; k < 4; ++k) {
        vec3 p = root[k];
        float turn = 0;
        const float out = g.spread * (k - 1.4f);
        for (int j = 0; j < 3; ++j) {
            turn += g.curl[j] * (1 + 0.10f * k * (g.curl[0] > 0.6f ? 0.3f : 1.0f));
            const vec3 dir(std::sin(out), -std::cos(turn) * std::cos(out), std::sin(turn)), q = p + dir * length[k][j];
            bones.push_back({p, q, thick[k] * (1 - 0.09f * j), thick[k] * (0.93f - 0.11f * j)});
            if (j == 2) {
                const vec3 up(0, -std::sin(turn), -std::cos(turn));
                nail.push_back(vec4(glm::mix(p, q, 0.72f) + up * thick[k] * 0.52f, thick[k]));
                nailUp.push_back(up);
            }
            p = q;
        }
    }
    const float t = g.thumb;  // how far it closes across the palm
    const vec3 t0(-0.018f, -0.022f, 0.008f), t1 = t0 + 0.046f * glm::normalize(vec3(-0.80f + 0.5f * t, -0.75f, 0.10f + 0.9f * t)), t2 = t1 + 0.034f * glm::normalize(vec3(-0.42f + 0.9f * t, -0.95f, 0.05f + 0.75f * t)), t3 = t2 + 0.026f * glm::normalize(vec3(-0.18f + 1.1f * t, -0.95f, 0.05f + 0.7f * t));
    bones.push_back({t0, t1, 0.0150f, 0.0115f});
    bones.push_back({t1, t2, 0.0108f, 0.0096f});
    bones.push_back({t2, t3, 0.0098f, 0.0082f});
    const auto palm = [&](vec3 p) {
        float d = sdRoundBox(p - vec3(-0.0005f, -0.055f, 0), {0.0360f - 0.12f * std::max(0.0f, p.y + 0.055f), 0.0370f, 0.0120f}, 0.0115f);
        d = smin(d, sdLump(p, {0.022f, -0.045f, 0.007f}, {0.013f, 0.030f, 0.010f}), 0.012f);
        d = smin(d, sdCapsule(p, {0, 0.045f, 0}, {0, -0.018f, 0}, 0.0225f, 0.0230f), 0.020f);
        d = smax(d, -(sdLump(p, {-0.002f, -0.055f, 0.024f}, {0.020f, 0.028f, 0.013f})), 0.012f);
        return d;
    };
    const auto shape = [&](vec3 q) {
        const vec3 p = q / size;
        float d = palm(p);
        for (const Bone& b : bones) d = smin(d, sdCapsule(p, b.a, b.b, b.ra, b.rb), 0.0050f);
        for (int k = 0; k < 4; ++k) {
            d = smin(d, sdBall(p, bones[k * 3].a + vec3(0, 0, -0.0030f), 0.0082f), 0.008f);                        // knuckles
            d -= 0.0009f * (1 + age) * bell(glm::length(p - bones[k * 3].b - vec3(0, 0, -0.002f)) / 0.0062f);
            d = smin(d, sdCapsule(p, vec3(root[k].x * 0.35f, -0.020f, -0.0125f), root[k] + vec3(0, 0, -0.0085f), 0.0012f, 0.0016f), 0.006f + 0.002f * (1 - age));  // cords
        }
        if (age > 0) d += 0.0007f * age * noise3(p * 260.0f);
        return d * size;
    };
    Mesh m = sculpt(shape, vec3(-0.085f, -0.205f, -0.055f) * size, vec3(0.055f, 0.040f, 0.110f) * size, cell);
    for (Vertex& v : m.v) {
        const vec3 p = v.p / size;
        vec3 c = skin * (0.96f + 0.08f * noise3(p * 70.0f));
        for (const Bone& b : bones) c = mixed(c, c * vec3(1.02f, 0.80f, 0.75f), 0.45f * bell(glm::length(p - b.b) / 0.010f));
        if (age > 0.5f) c = mixed(c, c * vec3(0.62f, 0.52f, 0.45f), 0.55f * ss(0.42f, 0.80f, noise3(p * 110.0f) - 0.3f * noise3(p * 37.0f)));
        float wet = 0.1f;
        for (size_t k = 0; k < nail.size(); ++k) {
            const vec3 e = p - vec3(nail[k]);
            if (glm::length(e - nailUp[k] * glm::dot(e, nailUp[k])) < nail[k].w * 0.72f && glm::dot(e, nailUp[k]) > nail[k].w * 0.05f) c = nails, wet = 0.7f;
        }
        v.material = M_SKIN;
        v.tint = vec4(c, wet);
    }
    return m;
}

mat4 handAt(vec3 wrist, vec3 fingers, vec3 palm) {
    const vec3 y = -glm::normalize(fingers), z = glm::normalize(palm - y * glm::dot(palm, y)), x = glm::cross(y, z);
    return mat4(vec4(x, 0), vec4(y, 0), vec4(z, 0), vec4(wrist, 1));
}

Mesh limb(float length, float r0, float r1, float bulge, Material mat, vec3 tint, float folds, uint32_t seed) {
    const float s = static_cast<float>(seed) * 3.1f;
    const auto shape = [&](vec3 p) {
        const float u = glm::clamp(-p.y / length, 0.0f, 1.0f);
        const float r = glm::mix(r0, r1, u) + bulge * std::sin(PI * std::min(1.0f, u * 1.6f)) * (u < 0.63f ? 1.0f : 0.0f);
        float d = glm::length(p - vec3(0, -u * length, 0)) - r;
        if (folds > 0) {
            const float a = std::atan2(p.x, p.z);
            const float bent = ss(0.62f, 1.0f, u) + ss(0.30f, 0.0f, u);  // it creases near the joints
            d += folds * (0.35f + 0.65f * bent) * noise3(vec3(std::cos(a) * 1.1f + s, p.y * 27 + 1.8f * std::sin(a + s), std::sin(a) * 1.1f)) + 0.20f * folds * noise3(vec3(p.x * 30 + s, p.y * 40, p.z * 30));
        }
        return d;
    };
    const float R = std::max(r0, r1) + bulge + folds * 1.5f + 0.012f;
    return sculpt(shape, {-R, -length - R, -R}, {R, R, R}, mat == M_SKIN ? 0.0032f : 0.0042f).paint(mat, tint, mat == M_SKIN ? 0.1f : 0.0f);
}

Reach reach(vec3 shoulder, vec3 wrist, float upper, float lower, vec3 pole) {
    vec3 way = wrist - shoulder;
    const float far = glm::clamp(glm::length(way), std::abs(upper - lower) + 0.01f, upper + lower - 0.002f);
    way = glm::normalize(way);
    const float along = (upper * upper - lower * lower + far * far) / (2 * far), off = std::sqrt(std::max(0.0f, upper * upper - along * along));
    vec3 side = pole - way * glm::dot(pole, way);
    side = glm::normalize(side);
    const vec3 elbow = shoulder + way * along + side * off, hand = shoulder + way * far;
    const auto bone = [&](vec3 from, vec3 to) {
        const vec3 y = glm::normalize(from - to), x = glm::normalize(glm::cross(y, side + vec3(1e-4f, 0, 0))), z = glm::cross(x, y);
        return mat4(vec4(x, 0), vec4(y, 0), vec4(z, 0), vec4(from, 1));
    };
    return {bone(shoulder, elbow), bone(elbow, hand)};
}
