#include "diner_world.h"

#include <algorithm>
#include <cmath>
#include <future>
#include <stdexcept>
#include <utility>

#include <glm/gtc/matrix_transform.hpp>

#include "barriers.h"
#include "clutter.h"
#include "furniture.h"
#include "household.h"
#include "util.h"

using glm::mat3;
using glm::mat4;
using glm::vec2;
using glm::vec3;
using glm::vec4;

namespace {
constexpr float PI = 3.14159265f;
const vec3 kOne(1), kBlack(0.012f), kCream(0.50f, 0.43f, 0.29f), kGreen(0.10f, 0.165f, 0.125f), kRed(0.30f, 0.020f, 0.018f), kChina(0.66f, 0.62f, 0.52f), kTop(0.62f, 0.60f, 0.50f);
const vec3 kVinyl(0.44f, 0.046f, 0.042f);
const float kStools[] = {-3.6f, -2.9f, -2.2f, -1.5f, -0.8f, -0.1f, 0.6f, 1.3f, 2.0f};
const float kBooths[] = {-4.3f, -2.75f, -1.2f, 0.35f, 1.9f};
constexpr float kLamp0 = -4.75f, kLampStep = 1.6f, kLampY = 2.42f, kLampZ = -0.22f;  // six globes; three of them still burn
constexpr float kStoolZ = 0.18f, kCounter0 = -0.75f, kCounter1 = -0.15f, kCounterEnd = 2.45f;

vec3 at(const mat4& m, vec3 p) { return vec3(m * vec4(p, 1)); }
float arch(float z) { return 2.42f + 0.30f * (1 - (z / 2.1f) * (z / 2.1f)); }  // the ceiling

// Thick white china. The handle points to +x.
Mesh mug(vec3 tint = kChina) {
    Mesh m = lathe({{0.0f, 0.004f}, {0.028f, 0.004f}, {0.030f, 0.0f}, {0.036f, 0.006f}, {0.0405f, 0.030f}, {0.0405f, 0.088f}, {0.0385f, 0.092f}, {0.0355f, 0.088f}, {0.0350f, 0.012f}, {0.0f, 0.009f}}, 30).paint(M_ENAMEL, tint);
    std::vector<vec3> ear;
    for (int k = 0; k <= 12; ++k) {
        const float a = PI * (0.5f - k / 12.0f);
        ear.push_back({0.038f + 0.028f * std::cos(a), 0.049f + 0.026f * std::sin(a), 0});
    }
    return m.add(tube(ear, {0.0058f}, 8).paint(M_ENAMEL, tint));
}
Mesh saucer() { return lathe({{0.0f, 0.004f}, {0.036f, 0.004f}, {0.045f, 0.008f}, {0.072f, 0.018f}, {0.074f, 0.016f}, {0.046f, 0.003f}, {0.030f, 0.0f}, {0.0f, 0.0f}}, 32).paint(M_ENAMEL, kChina); }
Mesh coffee(float r = 0.0354f) { return lathe({{0.0f, 0.0f}, {r, 0.0f}}, 24).paint(M_ENAMEL, vec3(0.016f, 0.007f, 0.003f)); }
Mesh fork(Material m, vec3 tint) {  // lies along z, tines toward -z
    Mesh f;
    f.add(sheet(16, 2, [](float u, float v) {
        const float z = 0.095f - 0.150f * u, w = 0.0055f - 0.0028f * std::sin(u * PI) + 0.006f * ss(0.85f, 1.0f, u);
        return vec3((v - 0.5f) * 2 * w, 0.0045f + 0.004f * std::sin(u * 5), z);
    }).paint(m, tint));
    for (int k = 0; k < 4; ++k) {
        const float x = -0.0085f + 0.0057f * k;
        f.add(tube({{x, 0.0030f, -0.052f}, {x, 0.0015f, -0.070f}, {x * 0.94f, 0.0055f, -0.098f}}, {0.0016f, 0.0015f, 0.0008f}, 5).paint(m, tint));
    }
    return f;
}
Mesh knife(Material m, vec3 tint) {
    return sheet(14, 2, [](float u, float v) { return vec3((v - 0.5f) * (u < 0.5f ? 0.012f : 0.020f * std::sqrt(std::max(0.02f, 1 - std::pow(2 * u - 1, 6.0f)))), 0.0035f, 0.10f - 0.21f * u); }).paint(m, tint);
}
// The five letters somebody painted on hers, in a square of one by one.
std::vector<std::vector<vec2>> strokes(char c) {
    switch (c) {
        case 'B': return {{{0, 0}, {0, 1}, {0.7f, 0.95f}, {0.75f, 0.6f}, {0, 0.52f}, {0.85f, 0.42f}, {0.85f, 0.08f}, {0, 0}}};
        case 'E': return {{{0.8f, 1}, {0, 1}, {0, 0}, {0.8f, 0}}, {{0, 0.5f}, {0.65f, 0.5f}}};
        case 'T': return {{{0, 1}, {0.9f, 1}}, {{0.45f, 1}, {0.45f, 0}}};
        default: return {{{0, 1}, {0.42f, 0.5f}, {0.42f, 0}}, {{0.42f, 0.5f}, {0.9f, 1}}};
    }
}
vec3 around_(float x, float y) {  // on the side of a mug, facing +z
    const float a = x / 0.0408f;
    return {0.0408f * std::sin(a), y, 0.0408f * std::cos(a)};
}
Mesh onion() { return lathe({{0.0f, 0.034f}, {0.016f, 0.031f}, {0.030f, 0.018f}, {0.033f, 0.004f}, {0.030f, 0.0f}}, 20).paint(M_ENAMEL, vec3(0.62f, 0.50f, 0.30f)); }  // half an onion
}  // namespace

void DinerPlace::build() {
    air = Air::Valley;
    houseAt = {0, 1.2f, 0.10f};
    houseHalf = {kX + 0.10f, 1.72f, 2.175f};
    fogThick = 2.3f;
    moon = glm::normalize(vec3(0.62f, 0.34f, -0.71f));
    moonlight = vec3(0.185f, 0.228f, 0.285f) * 0.30f;
    lamp = {0, -1e4f, 0};
    movers = true;
    keySoft = 0.055f;
    // One lamp rules the room, over the end of the counter where people talk. The other shines out of the windows.
    const vec3 over(kLamp0 + 3 * kLampStep, 2.40f, kLampZ);
    key = vec4(over, 2);
    keyView = glm::perspective(2.72f, 1.0f, 0.05f, 12.0f) * glm::lookAt(over, over + vec3(0, -1, -0.10f), vec3(0, 0, 1));
    const vec3 out(-0.8f, 4.5f, -6.0f);  // standing for all of them, so it starts well behind the wall
    spill = vec4(out, 2);
    spillView = glm::perspective(1.75f, 1.0f, 6.9f, 60.0f) * glm::lookAt(out, out + glm::normalize(vec3(0, -0.30f, 1)), vec3(0, 1, 0));
    // Lamps down the length of it, the jukebox, the red sign on the roof, and the lamp over the town's own sign.
    const vec3 warm(0.155f, 0.128f, 0.092f);
    glows = {{{-3.5f, 1.90f, 0.70f}, warm * 2.0f, true, 1}, {{3.4f, 1.90f, 0.40f}, warm * 1.8f, true, 1}, {{0.2f, 1.36f, 0.42f}, warm * 1.1f, true, 1},
             {{4.35f, 0.9f, -1.15f}, vec3(0.42f, 0.20f, 0.07f), false, 1}, {{0.0f, 3.55f, 3.0f}, vec3(1.5f, 0.13f, 0.07f), false, -1}, {{-6.6f, 1.95f, 8.35f}, vec3(0.70f, 0.52f, 0.30f), false, -1}};
    shine = {vec3(0.42f, 0.35f, 0.24f), vec3(0.20f, 0.17f, 0.12f), vec3(0.045f, 0.040f, 0.032f), vec4(-4.0f, 2.40f, 0.35f, 1.6f)};
    window = {-kX + 0.05f, kSill, 2.88f, kHead - 0.03f};
    windowZ = kFront + 0.11f;

    props.resize(PropCount);
    std::future<void> three = std::async(std::launch::async, [&] { buildPeople(); });
    buildShell();
    buildFront();
    buildCounter();
    buildBack();
    buildBooths();
    buildRight();
    buildOutside();
    three.get();
    things.push_back({"cup", cold + vec3(0, 0.05f, 0), 0.13f, 1.6f, cold + vec3(0.16f, 0.36f, 0.46f), true, true});

    light.name = "diner";
    light.lo = {-kX - 0.0137f, -0.0137f, kBack - 0.0137f};
    light.hi = {kX + 0.0137f, 2.7337f, kFront + 0.1137f};
    light.sky = vec3(0.010f, 0.009f, 0.011f);
    const vec3 yellow(1.0f, 0.70f, 0.40f), cold_(0.70f, 0.95f, 0.86f);
    light.bulbs = {{{kLamp0, kLampY, kLampZ}, 0.115f, yellow * 0.34f}, {{kLamp0 + 5 * kLampStep, kLampY, kLampZ}, 0.115f, yellow * 0.75f},
                   {{-1.08f, 1.650f, -1.803f}, 0.02f, cold_ * 0.16f}, {{-0.52f, 1.650f, -1.803f}, 0.02f, cold_ * 0.16f},
                   {{-3.35f, 1.855f, -1.72f}, 0.032f, vec3(1.0f, 0.62f, 0.28f) * 0.26f}, {{kBooths[0], 2.12f, kFront - 0.09f}, 0.026f, vec3(1.0f, 0.58f, 0.26f) * 0.13f},
                   {{kBooths[2], 2.12f, kFront - 0.09f}, 0.026f, vec3(1.0f, 0.58f, 0.26f) * 0.13f},
                   {{4.35f, 0.95f, -1.28f}, 0.20f, vec3(1.0f, 0.36f, 0.07f) * 0.13f}};
    grime = 1;
    light.lay(*this, [](Vertex& v) {
        const int m = static_cast<int>(v.material);
        const float a = noise3(v.p * 0.9f + 3.0f), b = noise3(v.p * 3.1f + 9.0f), grill_ = std::exp(-0.55f * glm::dot(v.p - vec3(-3.35f, 1.8f, -1.8f), v.p - vec3(-3.35f, 1.8f, -1.8f)));
        float dark = 0;
        if (m == M_PLASTER) {  // forty cigarettes a day for each of them, and a grill
            dark = 0.42f * ss(1.0f, 2.6f, v.p.y) + 0.30f * a + 0.16f * b + 0.75f * grill_;
            if (v.n.y < -0.5f)  // the roof has let some in
                for (vec3 leak : {vec3(2.55f, 0, 1.1f), vec3(-1.9f, 0, -0.9f), vec3(-4.4f, 0, 1.5f)}) {
                    const float d = glm::length(vec2(v.p.x - leak.x, (v.p.z - leak.z) * 1.3f)) + 0.16f * b + 0.10f * a;
                    dark += 0.55f * ss(0.52f, 0.46f, d) * ss(0.30f, 0.48f, d) + 0.16f * ss(0.5f, 0.3f, d);
                }
            v.tint *= vec4(glm::mix(vec3(1), vec3(0.34f, 0.225f, 0.105f), glm::clamp(dark, 0.0f, 0.9f)), 1);
        } else if (m == M_STEEL) {
            v.tint *= vec4(glm::mix(vec3(1), vec3(0.30f, 0.20f, 0.10f), glm::clamp(0.8f * grill_ + 0.14f * b, 0.0f, 0.85f)), 1);
        } else if (m == M_CHECK) {  // walked grey where people walk, black where nobody does
            const float path = ss(0.52f, 0.15f, std::abs(v.p.z - 0.72f - 0.10f * a)) + ss(0.7f, 0.2f, glm::length(vec2(v.p.x - 3.95f, (v.p.z - 1.6f) * 0.7f)));
            v.tint *= vec4(vec3(0.72f + 0.30f * glm::min(path, 1.0f) + 0.16f * b), 1);
            const float wet = ss(1.5f, 0.3f, glm::length(vec2(v.p.x - 3.9f, (v.p.z - 1.9f) * 0.8f)) + 0.5f * b) + ss(0.42f, 0.15f, glm::length(vec2(v.p.x - 2.6f, v.p.z - 1.02f)) + 0.12f * b);
            v.tint.a = 0.85f * std::min(1.0f, wet);
        }
    });
    start = {beside.x, std::atan2(beside.x - 1.5f, beside.z - 2.0f), beside.z};
}

float DinerPlace::groundAt(vec2 p) const {
    if (p.y < kFront + kWall && std::abs(p.x) < kX + 0.4f) return 0;
    const float mid = (kDoor0 + kDoor1) / 2;
    if (std::abs(p.x - mid) < 0.80f && p.y < kFront + kWall + 1.10f) return p.y < kFront + kWall + 0.62f ? -0.06f : -0.255f;
    return ground.height(p);
}

void DinerPlace::buildShell() {
    // Floor, ceiling, ends, back.
    block(solid, {-kX, -0.12f, kBack}, {kX, 0, kFront}, M_CHECK, vec3(0.66f, 0.60f, 0.47f));
    block(solid, {-kX - 0.35f, -0.62f, kBack - kWall}, {kX + 0.35f, -0.02f, kFront + kWall}, M_CONCRETE, vec3(0.6f), 0.4f);
    solid.add(sheet(60, 24, [](float u, float v) {
        const float z = kBack + (kFront - kBack) * v;
        return vec3(-kX + 2 * kX * u, arch(z), z);
    }).paint(M_PLASTER, vec3(1.02f, 0.90f, 0.62f), -1.0f));
    for (float x = -kX + 0.8f; x < kX; x += 1.6f) {
        std::vector<vec3> rib;
        for (int k = 0; k <= 20; ++k) {
            const float z = kBack + (kFront - kBack) * k / 20;
            rib.push_back({x, arch(z) - 0.004f, z});
        }
        rod(solid, rib, 0.012f, M_STEEL, vec3(0.8f), 0, 6);
    }
    for (float s : {-1.0f, 1.0f}) {
        const float x0 = s > 0 ? kX : -kX - 0.35f, x1 = s > 0 ? kX + 0.35f : -kX;
        block(solid, {x0, 0, kBack}, {x1, 0.98f, kFront}, M_TILE, kGreen);
        block(solid, {x0, 0.98f, kBack}, {x1, 2.9f, kFront}, M_PLASTER, vec3(1.00f, 0.86f, 0.58f), -1.0f);
        block(solid, {s * kX - 0.012f, 0.965f, kBack}, {s * kX + 0.012f, 0.995f, kFront}, M_STEEL);
        block(solid, {s * kX - 0.012f, 0.0f, kBack}, {s * kX + 0.012f, 0.10f, kFront}, M_ENAMEL, kBlack);
    }
    block(solid, {-kX, 0, kBack - kWall}, {kX, 1.55f, kBack}, M_TILE, kGreen);
    block(solid, {-kX, 1.55f, kBack - kWall}, {kX, 2.9f, kBack}, M_PLASTER, vec3(1.00f, 0.86f, 0.58f), -1.0f);
    // Six opal globes in a row. Nobody has been up the ladder in a while.
    for (int k = 0; k < 6; ++k) {
        const vec3 c(kLamp0 + kLampStep * k, kLampY, kLampZ);
        rod(solid, {{c.x, arch(c.z), c.z}, {c.x, c.y + 0.10f, c.z}}, 0.012f, M_STEEL);
        solid.add(lathe({{0.0f, 0.13f}, {0.060f, 0.125f}, {0.075f, 0.105f}, {0.062f, 0.085f}}, 24).paint(M_STEEL), place(c));
        const Mesh globe = ball(0.115f, 22);
        if (k == 3) horizon.add(Mesh(globe).paint(M_GLOW, vec3(1.0f, 0.80f, 0.56f), 0.52f), place(c));
        else if (k == 0 || k == 5) horizon.add(Mesh(globe).paint(M_GLOW, vec3(1.0f, 0.68f, 0.36f), k ? 0.40f : 0.20f), place(c));
        else {
            Mesh dead = Mesh(globe).paint(M_ENAMEL, vec3(0.34f, 0.32f, 0.26f), -1.0f);
            for (Vertex& v : dead.v) v.tint *= vec4(vec3(1 - 0.75f * ss(-0.05f, -0.115f, v.p.y + 0.02f * noise3(v.p * 30.0f + static_cast<float>(k)))), 1);  // what flew in and stayed
            solid.add(dead, place(c));
        }
    }
    for (vec3 p : {vec3(-2.62f, 0, 0.78f), vec3(1.05f, 0, -0.98f), vec3(3.05f, 0, -0.85f)}) solid.add(flyPaper(static_cast<uint32_t>(p.x * 10 + 50)), place({p.x, arch(p.z), p.z}, p.x));
    // Wires that were put in later, by somebody in a hurry.
    rod(solid, {{-3.6f, arch(-1.90f) - 0.03f, -1.93f}, {2.6f, arch(-1.90f) - 0.03f, -1.93f}, {2.62f, 2.30f, -1.985f}, {2.62f, 1.40f, -1.985f}}, 0.0095f, M_STEEL, vec3(0.7f), 0, 8);
    for (vec3 p : {vec3(-0.8f, arch(-1.90f) - 0.03f, -1.93f), vec3(2.62f, 1.36f, -1.975f)}) solid.add(box({0.075f, 0.105f, 0.050f}, 0.006f).paint(M_STEEL, vec3(0.65f)), place(p));
}

void DinerPlace::buildFront() {
    const float z0 = kFront, z1 = kFront + kWall, mid = (kFront + kFront + kWall) / 2;
    struct Span { float a, b; };
    const float end = kX + 0.35f, pane = 2.92f;  // the band of windows ends here
    // Under the windows: green inside, red outside, with chrome between the panels.
    for (Span s : {Span{-end, kDoor0}, Span{kDoor1, end}}) {
        block(solid, {std::max(s.a, -kX), 0, z0}, {std::min(s.b, kX), kSill - 0.015f, mid}, M_TILE, kGreen);
        block(solid, {s.a, kLot, mid}, {s.b, kSill - 0.015f, z1}, M_PAINT, kRed * 1.15f, 0.25f);
        for (float y : {-0.12f, 0.12f, 0.36f, 0.60f}) block(solid, {s.a, y, z1 - 0.004f}, {s.b, y + 0.030f, z1 + 0.012f}, M_CHROME, kOne, 0, 0.004f);
        block(solid, {s.a, kSill - 0.03f, z0 - 0.05f}, {s.b, kSill, z1 + 0.05f}, M_STEEL, kOne, 0, 0.01f);
    }
    // Over them.
    block(solid, {-end, kHead, z0}, {end, 2.60f, mid}, M_PLASTER, vec3(1.00f, 0.86f, 0.58f), -1.0f);
    block(solid, {-end, kHead, mid}, {end, 2.78f, z1}, M_PAINT, vec3(0.62f, 0.57f, 0.44f), 0.25f);
    block(solid, {-end, kHead - 0.03f, z0 - 0.03f}, {end, kHead + 0.02f, z1 + 0.04f}, M_STEEL, kOne, 0, 0.01f);
    // Solid wall to the right of the windows, round the door.
    for (Span s : {Span{pane, kDoor0}, Span{kDoor1, end}, Span{-end, -kX}}) {
        block(solid, {s.a, kSill, z0}, {s.b, kHead, mid}, M_PLASTER, vec3(1.00f, 0.86f, 0.58f), -1.0f);
        block(solid, {s.a, kSill, mid}, {s.b, kHead, z1}, M_PAINT, vec3(0.62f, 0.57f, 0.44f), 0.25f);
    }
    for (float x : {-5.18f, -4.4f, -3.525f, -2.75f, -1.975f, -1.2f, -0.425f, 0.35f, 1.125f, 1.9f, 2.90f}) block(solid, {x - 0.024f, kSill, z0 + 0.035f}, {x + 0.024f, kHead, z0 + 0.105f}, M_STEEL, vec3(0.9f), 0, 0.006f);
    // The door, and its frame.
    for (float x : {kDoor0, kDoor1 - 0.05f}) block(solid, {x, 0, z0 - 0.02f}, {x + 0.05f, kDoorTop, z1 + 0.02f}, M_STEEL, vec3(0.9f), 0, 0.006f);
    block(solid, {kDoor0, kDoorTop, z0 - 0.02f}, {kDoor1, kHead + 0.15f, z1 + 0.02f}, M_STEEL, vec3(0.9f), 0, 0.006f);
    solid.add(extinguisher(), place({3.20f, 0.72f, z0}, PI));
    Mesh& d = props[FrontDoor];  // hinged at the origin, the leaf along +x
    const float w = kDoor1 - kDoor0 - 0.11f, h = kDoorTop - 0.02f;
    for (vec4 e : {vec4(0, 0, 0.09f, h), vec4(w - 0.09f, 0, w, h), vec4(0, 0, w, 0.30f), vec4(0, h - 0.10f, w, h), vec4(0, 0.96f, w, 1.06f)}) block(d, {e.x, e.y + 0.012f, -0.020f}, {e.z, e.w, 0.020f}, M_STEEL, kOne, 0, 0.004f);
    block(d, {0.09f, 0.30f, -0.008f}, {w - 0.09f, 0.96f, 0.008f}, M_PAINT, kRed * 1.15f);
    for (float s : {-1.0f, 1.0f}) rod(d, {{w - 0.045f, 0.86f, s * 0.022f}, {w - 0.045f, 0.88f, s * 0.062f}, {w - 0.045f, 1.16f, s * 0.062f}, {w - 0.045f, 1.18f, s * 0.022f}}, 0.011f, M_CHROME);
    // A bell on a spring, over it.
    rod(solid, {{4.0f, kDoorTop + 0.02f, z0 - 0.02f}, {4.0f, kDoorTop + 0.055f, z0 - 0.06f}, {4.0f, kDoorTop + 0.02f, z0 - 0.10f}}, 0.003f, M_LEAD, vec3(1.5f, 1.12f, 0.5f), 0, 5);
    solid.add(lathe({{0.0f, 0.034f}, {0.012f, 0.032f}, {0.018f, 0.014f}, {0.028f, 0.0f}, {0.025f, 0.0f}, {0.0f, 0.02f}}, 16).paint(M_LEAD, vec3(1.5f, 1.12f, 0.5f)), place({4.0f, kDoorTop - 0.012f, z0 - 0.10f}));
}

void DinerPlace::buildCounter() {
    // The front of it: green tile between chrome ribs, a rail for the feet.
    block(solid, {-4.6f, 0, -0.62f}, {kCounterEnd - 0.05f, 0.92f, -0.38f}, M_TILE, kGreen);
    for (float x = -4.6f; x < kCounterEnd; x += 1.05f) block(solid, {x - 0.010f, 0.10f, -0.39f}, {x + 0.010f, 0.92f, -0.366f}, M_STEEL);
    block(solid, {-4.6f, 0, -0.39f}, {kCounterEnd - 0.05f, 0.10f, -0.370f}, M_ENAMEL, kBlack);
    rod(solid, {{-4.6f, 0.155f, -0.30f}, {kCounterEnd - 0.05f, 0.155f, -0.30f}}, 0.019f, M_CHROME, kOne, 0, 12);
    for (float x = -4.3f; x < kCounterEnd; x += 1.3f) rod(solid, {{x, 0.155f, -0.30f}, {x, 0.155f, -0.39f}}, 0.011f, M_CHROME);
    solid.add(box({kCounterEnd + 4.6f, 0.038f, 0.58f}, 0.004f).paint(M_LAMINATE, kTop), place({(kCounterEnd - 4.6f) / 2, kCounter - 0.020f, (kCounter0 + kCounter1) / 2}));
    for (float z : {kCounter0, kCounter1}) block(solid, {-4.6f, kCounter - 0.050f, z - 0.008f}, {kCounterEnd, kCounter - 0.001f, z + 0.008f}, M_CHROME, kOne, 0, 0.004f);
    block(solid, {kCounterEnd - 0.008f, kCounter - 0.050f, kCounter0}, {kCounterEnd + 0.008f, kCounter - 0.001f, kCounter1}, M_CHROME, kOne, 0, 0.004f);
    for (float x : kStools) {
        const vec3 c(x, 0, kStoolZ);
        solid.add(lathe({{0.0f, 0.045f}, {0.030f, 0.045f}, {0.050f, 0.035f}, {0.150f, 0.016f}, {0.160f, 0.0f}}, 28).paint(M_CHROME), place(c));
        rod(solid, {c + vec3(0, 0.03f, 0), c + vec3(0, 0.50f, 0)}, 0.031f, M_CHROME, kOne, 0, 18);
        solid.add(lathe({{0.032f, 0.44f}, {0.075f, 0.480f}, {0.185f, 0.505f}, {0.192f, 0.515f}, {0.192f, 0.565f}, {0.186f, 0.572f}}, 34).paint(M_CHROME), place(c));
        solid.add(lathe({{0.0f, 0.606f}, {0.08f, 0.605f}, {0.150f, 0.598f}, {0.178f, 0.586f}, {0.187f, 0.568f}}, 34).paint(M_VINYL, kVinyl * (x == kStools[2] ? 0.7f : 1.0f)), place(c));
        if (x == kStools[1] || x == kStools[7])  // it split, and somebody had tape
            solid.add(sheet(16, 3, [=](float u, float v) { const float t = (u - 0.5f) * 0.31f; return vec3(t, 0.6065f - 0.55f * t * t, 0.028f * (0.5f - v) * 2 - 0.02f); }).paint(M_STEEL, vec3(0.55f)), place(c, x * 3));
        pillars.push_back({x, kStoolZ, 0.17f});
    }
    // What stands on it, every few feet.
    const auto set = [&](float x) {
        const vec3 c(x, kCounter, -0.60f);
        solid.add(box({0.075f, 0.145f, 0.100f}, 0.012f).paint(M_CHROME), place(c + vec3(0, 0.073f, 0)));  // napkins
        for (float s : {-1.0f, 1.0f}) block(solid, c + vec3(-0.026f, 0.030f, s * 0.051f - 0.001f), c + vec3(0.026f, 0.115f, s * 0.051f + 0.001f), M_PAPER, vec3(0.9f));
        const vec3 k = c + vec3(0.10f, 0, 0.0f);  // ketchup
        solid.add(lathe({{0.0f, 0.215f}, {0.014f, 0.214f}, {0.015f, 0.192f}, {0.0115f, 0.188f}, {0.013f, 0.160f}, {0.028f, 0.110f}, {0.030f, 0.0f}, {0.0f, 0.0f}}, 20).paint(M_ENAMEL, vec3(0.23f, 0.012f, 0.006f)), place(k));
        solid.add(lathe({{0.0f, 0.004f}, {0.016f, 0.003f}, {0.0165f, -0.018f}}, 16).paint(M_ENAMEL, kChina), place(k + vec3(0, 0.212f, 0)));
        block(solid, k + vec3(-0.018f, 0.035f, 0.022f), k + vec3(0.018f, 0.080f, 0.0305f), M_PAPER, vec3(0.75f, 0.70f, 0.58f), 0, 0.004f);
        const vec3 s = c + vec3(-0.10f, 0, 0.02f);  // sugar
        solid.add(lathe({{0.036f, 0.0f}, {0.037f, 0.085f}, {0.030f, 0.105f}}, 20).paint(M_ENAMEL, vec3(0.70f, 0.71f, 0.70f)), place(s));
        solid.add(lathe({{0.0f, 0.140f}, {0.006f, 0.138f}, {0.012f, 0.125f}, {0.030f, 0.115f}, {0.032f, 0.100f}}, 20).paint(M_CHROME), place(s));
        for (float d : {-0.024f, 0.024f}) {
            solid.add(lathe({{0.015f, 0.0f}, {0.0135f, 0.050f}}, 12).paint(M_GLASS, vec3(3.0f)), place(c + vec3(d, 0, 0.085f)));
            solid.add(lathe({{0.0f, 0.066f}, {0.010f, 0.062f}, {0.0145f, 0.048f}}, 12).paint(M_CHROME), place(c + vec3(d, 0, 0.085f)));
        }
    };
    for (float x : {-3.95f, -2.55f, -1.32f, 1.62f}) set(x);
    // A pie under glass nobody has cut: three rings of chrome and a crust.
    const vec3 pie(1.13f, kCounter, -0.56f);
    solid.add(lathe({{0.0f, 0.088f}, {0.150f, 0.088f}, {0.155f, 0.080f}, {0.035f, 0.070f}, {0.018f, 0.045f}, {0.060f, 0.006f}, {0.075f, 0.0f}}, 34).paint(M_CHROME), place(pie));
    Mesh crust = lathe({{0.0f, 0.046f}, {0.060f, 0.045f}, {0.105f, 0.036f}, {0.122f, 0.030f}, {0.132f, 0.033f}, {0.136f, 0.024f}, {0.112f, 0.0f}}, 60);
    for (Vertex& v : crust.v) {
        const float a = std::atan2(v.p.z, v.p.x), r = glm::length(vec2(v.p.x, v.p.z));
        v.p.y += (0.004f * std::sin(a * 26) * ss(0.115f, 0.13f, r)) + 0.004f * noise3(v.p * 60.0f);
    }
    crust.smooth().paint(M_PAPER, vec3(0.52f, 0.29f, 0.11f));
    solid.add(crust, place(pie + vec3(0, 0.088f, 0)));
    for (int k = 0; k < 5; ++k) block(solid, at(place(pie + vec3(0, 0.1335f, 0), k * 1.257f), {0.030f, 0, 0}) - vec3(0.004f, 0, 0.004f), at(place(pie + vec3(0, 0.1335f, 0), k * 1.257f), {0.055f, 0, 0}) + vec3(0.004f, 0.0014f, 0.004f), M_VOID);
    // The register.
    const vec3 r(2.12f, kCounter, -0.48f);
    solid.add(box({0.40f, 0.20f, 0.42f}, 0.02f).paint(M_CHROME, vec3(0.75f)), place(r + vec3(0, 0.10f, 0)));
    solid.add(sculpt([](vec3 p) { return smax(sdRoundBox(p, {0.19f, 0.16f, 0.16f}, 0.03f), glm::dot(p, glm::normalize(vec3(0, 0.75f, 0.66f))) - 0.115f, 0.02f); }, {-0.22f, -0.19f, -0.19f}, {0.22f, 0.19f, 0.19f}, 0.008f).paint(M_CHROME, vec3(0.75f)), place(r + vec3(0, 0.34f, -0.02f), PI));
    for (int a = 0; a < 5; ++a)
        for (int b = 0; b < 4; ++b) solid.add(lathe({{0.0f, 0.012f}, {0.010f, 0.011f}, {0.011f, 0.0f}}, 12).paint(M_ENAMEL, a == 4 ? kRed : kChina), place(r + vec3(-0.12f + 0.06f * a, 0.43f - 0.042f * b, -0.075f - 0.046f * b), PI, kOne, 0.85f));
    // Earl's, and the other one.
    cold = {-0.12f, kCounter, -0.50f};
    const vec3 his(-0.50f, kCounter, -0.42f);
    solid.add(saucer(), place(his)).add(mug(), place(his + vec3(0, 0.006f, 0), 2.6f)).add(coffee(), place(his + vec3(0, 0.050f, 0)));
    solid.add(saucer(), place(cold));
    // An ashtray, a spoon, a folded cap.
    solid.add(ashtray(3, 7), place({-0.94f, kCounter, -0.60f}, 0.3f)).add(smokes(4), place({-0.74f, kCounter, -0.31f}, 0.5f));
    // Whoever sat here has gone home. A paper, a plate, and what he thought it was worth.
    solid.add(box({0.330f, 0.014f, 0.220f}, 0.004f).paint(M_PAPER, vec3(0.50f, 0.47f, 0.38f)), place({-1.86f, kCounter + 0.007f, -0.40f}, 0.22f));
    lay("record", {-1.86f, kCounter + 0.0142f, -0.40f}, 0.22f, 0.324f, 0.004f);
    const vec3 plate(-2.27f, kCounter, -0.43f);
    solid.add(lathe({{0.0f, 0.006f}, {0.072f, 0.006f}, {0.118f, 0.020f}, {0.121f, 0.016f}, {0.068f, 0.0f}, {0.0f, 0.0f}}, 34).paint(M_ENAMEL, kChina), place(plate));
    solid.add(sheet(14, 30, [](float u, float v) { const float a = 2 * PI * v, r = u * (0.045f + 0.018f * noise3(vec3(std::cos(a) * 1.7f, std::sin(a) * 1.7f, 4))); return vec3(r * std::cos(a) + 0.012f, 0.0068f + 0.0008f * noise3(vec3(u * 6, a * 3, 1)), r * std::sin(a)); }).paint(M_ENAMEL, vec3(0.085f, 0.030f, 0.012f)), place(plate));
    solid.add(fork(M_STEEL, kOne), place(plate + vec3(0.028f, 0.020f, 0.01f), 0.7f, kOne, -0.10f)).add(knife(M_STEEL, kOne), place(plate + vec3(0.055f, 0.021f, 0.0f), 0.55f, kOne, -0.08f));
    solid.add(crumbs(0.24f, 0.18f, 90, 6), place(plate + vec3(0.02f, 0, 0.05f))).add(crumpled(2), place(plate + vec3(-0.13f, 0, 0.10f), 1.0f, vec3(0.9f)));
    solid.add(mug(), place({-2.06f, kCounter, -0.60f}, 1.9f)).add(coffee(), place({-2.06f, kCounter + 0.022f, -0.60f}));
    for (vec3 c : {vec3(-2.04f, 0, -0.27f), vec3(-2.01f, 0, -0.29f), vec3(-2.025f, 0.0018f, -0.275f)}) solid.add(lathe({{0.0f, 0.0018f}, {0.0115f, 0.0018f}, {0.012f, 0.0f}}, 18).paint(M_STEEL, vec3(1.1f)), place(vec3(c.x, kCounter + c.y, c.z)));
    // Behind the pie: her cloth, her pad, the checks on their spike, and a tin for the crippled children.
    solid.add(rag(vec3(0.30f, 0.32f, 0.33f), 3, 0.24f), place({0.80f, kCounter + 0.001f, -0.32f}, 0.6f));
    solid.add(box({0.085f, 0.010f, 0.140f}, 0.001f).paint(M_PAPER, vec3(0.42f, 0.52f, 0.40f)), place({1.80f, kCounter + 0.006f, -0.30f}, 0.35f));
    rod(solid, {{1.76f, kCounter + 0.0145f, -0.33f}, {1.86f, kCounter + 0.0145f, -0.27f}}, 0.0035f, M_PAINT, vec3(0.55f, 0.36f, 0.06f), 0, 6);
    rod(solid, {{1.84f, kCounter, -0.66f}, {1.84f, kCounter + 0.15f, -0.66f}}, 0.0016f, M_IRON, vec3(2.0f), 0, 5);
    for (int k = 0; k < 9; ++k) solid.add(sheet(6, 3, [k](float u, float v) { return vec3((u - 0.5f) * 0.075f, 0.012f * std::abs(noise3(vec3(u * 2, k, v * 2))), (0.5f - v) * 0.12f); }).paint(M_PAPER, vec3(0.62f, 0.66f, 0.52f) * (0.8f + 0.03f * k)), place({1.84f, kCounter + 0.012f + 0.0075f * k, -0.66f}, k * 1.9f));
    solid.add(can(0.036f, 0.105f, vec3(0.10f, 0.16f, 0.24f)), place({1.72f, kCounter, -0.64f}, 0.5f));
    // What pie there is, chalked on a slate against the register.
    const mat4 slate = place({1.79f, kCounter + 0.128f, -0.235f}, 0.16f, kOne, -0.20f);
    solid.add(box({0.205f, 0.262f, 0.009f}, 0.002f).paint(M_WOOD, vec3(0.8f, 0.6f, 0.42f)), slate);
    print("pies", slate * place({0, 0, 0.0052f}), 0.184f);
    // Straws, toothpicks, the bill of fare.
    solid.add(lathe({{0.0f, 0.004f}, {0.040f, 0.004f}, {0.042f, 0.0f}, {0.044f, 0.17f}, {0.046f, 0.175f}, {0.042f, 0.17f}, {0.040f, 0.01f}}, 24).paint(M_STEEL, vec3(0.8f)), place({-3.30f, kCounter, -0.60f}));
    for (int k = 0; k < 26; ++k) rod(solid, {{-3.30f + 0.020f * std::cos(k * 2.4f) * std::sqrt(k / 26.0f), kCounter + 0.01f, -0.60f + 0.020f * std::sin(k * 2.4f) * std::sqrt(k / 26.0f)}, {-3.30f + 0.036f * std::cos(k * 2.4f) * std::sqrt(k / 26.0f), kCounter + 0.21f + 0.012f * std::sin(k * 5.0f), -0.60f + 0.036f * std::sin(k * 2.4f) * std::sqrt(k / 26.0f)}}, 0.0028f, M_PAPER, vec3(0.86f, 0.82f, 0.72f), 0, 5);
    for (float x : {-3.95f, -2.55f, -1.32f, 1.62f}) solid.add(box({0.115f, 0.190f, 0.002f}, 0.0005f).paint(M_PAPER, vec3(0.52f, 0.42f, 0.24f)), place({x + 0.005f, kCounter + 0.094f, -0.542f}, 0.06f * std::sin(x * 9), kOne, -0.16f));
    solid.add(sculpt([](vec3 p) {
        const float crown = sdEllipsoid(p - vec3(0, 0.028f, 0), {0.118f, 0.052f, 0.108f}) + 0.006f * noise3(p * 32.0f), peak = sdEllipsoid(p - vec3(0, 0.012f, 0.115f), {0.085f, 0.007f, 0.062f});
        return smax(smin(crown, peak, 0.012f), -p.y, 0.004f);
    }, {-0.14f, -0.01f, -0.13f}, {0.14f, 0.10f, 0.20f}, 0.005f).paint(M_CLOTH, vec3(0.055f, 0.060f, 0.065f)), place({-1.20f, kCounter, -0.34f}, 2.5f));
}

void DinerPlace::buildBack() {
    // Steel behind her: a bench with doors, and quilted sheet above it to throw the light back.
    block(solid, {-4.6f, 0.06f, kBack}, {2.70f, 0.90f, -1.45f}, M_STEEL, vec3(0.62f));
    block(solid, {-4.6f, 0.90f, kBack}, {2.72f, 0.93f, -1.42f}, M_STEEL, kOne, 0, 0.004f);
    for (float x = -4.45f; x < 2.5f; x += 0.60f) {
        block(solid, {x, 0.14f, -1.452f}, {x + 0.56f, 0.84f, -1.438f}, M_STEEL, vec3(0.70f + 0.10f * std::sin(x * 7)), 0, 0.004f);
        rod(solid, {{x + 0.50f, 0.66f, -1.438f}, {x + 0.50f, 0.66f, -1.415f}, {x + 0.50f, 0.78f, -1.415f}, {x + 0.50f, 0.78f, -1.438f}}, 0.006f, M_CHROME, kOne, 0, 6);
    }
    solid.add(sheet(440, 48, [](float u, float v) {
        const float x = -4.6f + 7.3f * u, y = 0.93f + 0.66f * v, k = 0.105f;
        const float a = std::abs(std::fmod((x + y) / k + 200.0f, 1.0f) - 0.5f), b = std::abs(std::fmod((x - y) / k + 200.0f, 1.0f) - 0.5f);
        return vec3(x, y, kBack + 0.004f + 0.010f * std::min(1.0f, 4 * std::min(0.5f - a, 0.5f - b)));
    }).paint(M_STEEL, vec3(0.80f)));
    block(solid, {-4.6f, 1.585f, kBack}, {2.72f, 1.605f, kBack + 0.030f}, M_STEEL);

    // Two urns, a gas ring, the pot's place.
    for (float x : {-0.95f, -0.58f}) {
        const vec3 c(x, 0.93f, -1.70f);
        solid.add(lathe({{0.0f, 0.70f}, {0.018f, 0.695f}, {0.022f, 0.672f}, {0.10f, 0.655f}, {0.148f, 0.620f}, {0.155f, 0.600f}, {0.155f, 0.10f}, {0.165f, 0.08f}, {0.165f, 0.05f}, {0.13f, 0.03f}, {0.13f, 0.0f}}, 36).paint(M_CHROME, vec3(0.62f, 0.60f, 0.55f)), place(c));
        rod(solid, {c + vec3(0, 0.115f, 0.15f), c + vec3(0, 0.115f, 0.20f), c + vec3(0, 0.075f, 0.21f)}, 0.010f, M_CHROME);
        rod(solid, {c + vec3(0, 0.115f, 0.185f), c + vec3(0, 0.165f, 0.195f)}, 0.006f, M_ENAMEL, kBlack);
        rod(solid, {c + vec3(0.03f, 0.18f, 0.157f), c + vec3(0.03f, 0.56f, 0.157f)}, 0.007f, M_GLASS, vec3(1.2f, 0.6f, 0.3f));
    }
    solid.add(lathe({{0.0f, 0.03f}, {0.085f, 0.03f}, {0.095f, 0.02f}, {0.095f, 0.0f}}, 26).paint(M_ENAMEL, kBlack), place({0.72f, 0.93f, -1.66f}));
    // Plates and glasses on a shelf.
    block(solid, {-2.45f, 1.70f, kBack}, {-0.10f, 1.715f, kBack + 0.24f}, M_STEEL);
    // A cold tube under it, for whoever has to see what they are doing.
    block(solid, {-1.42f, 1.672f, -1.845f}, {-0.18f, 1.700f, -1.762f}, M_PAINT, vec3(0.62f, 0.62f, 0.56f));
    horizon.add(tube({{-1.38f, 1.652f, -1.803f}, {-0.22f, 1.652f, -1.803f}}, {0.014f}, 12).paint(M_GLOW, vec3(0.80f, 1.0f, 0.93f), 0.46f));
    for (float x : {-1.40f, -0.20f}) block(solid, {x - 0.012f, 1.635f, -1.820f}, {x + 0.012f, 1.675f, -1.786f}, M_ENAMEL, vec3(0.5f));
    for (int k = 0; k < 13; ++k) solid.add(lathe({{0.026f, 0.0f}, {0.030f, 0.11f}, {0.028f, 0.11f}, {0.024f, 0.006f}, {0.0f, 0.006f}}, 16).paint(M_STEEL, vec3(0.62f, 0.60f, 0.56f) * (0.8f + 0.05f * (k * 7 % 5))), place({-1.42f + 0.082f * k, 1.715f, kBack + 0.12f}));
    for (int s = 0; s < 3; ++s)
        for (int k = 0; k < 9 - 2 * s; ++k) solid.add(lathe({{0.0f, 0.006f}, {0.065f, 0.006f}, {0.112f, 0.018f}, {0.114f, 0.014f}, {0.062f, 0.0f}, {0.0f, 0.0f}}, 26).paint(M_ENAMEL, kChina), place({-2.28f + 0.26f * s, 1.715f + 0.011f * k, kBack + 0.12f}));

    // The grill, its hood, and what is always on it.
    grill = {-3.35f, 0.96f, -1.70f};
    block(solid, {-3.95f, 0.93f, -1.96f}, {-2.75f, 0.985f, -1.46f}, M_LEAD, vec3(0.12f), 0.6f, 0.006f);
    for (int k = 0; k < 3; ++k) solid.add(lathe({{0.0f, 0.016f}, {0.048f, 0.014f}, {0.054f, 0.004f}, {0.052f, 0.0f}}, 20).paint(M_LEATHER, vec3(0.8f, 0.55f, 0.45f), 0.8f), place({-3.62f + 0.13f * k, 0.985f, -1.70f + 0.02f * (k % 2)}));
    solid.add(sheet(2, 12, [](float u, float v) {
        const float a = v * PI / 2;
        return vec3(-4.0f + 1.30f * u, 1.62f + 0.52f * std::sin(a), kBack + 0.10f + 0.46f * std::cos(a));
    }).paint(M_STEEL, vec3(0.72f)));
    for (float x : {-4.0f, -2.70f}) solid.add(sheet(1, 12, [=](float u, float v) { const float a = v * PI / 2; return vec3(x, 1.62f + 0.52f * std::sin(a), kBack + u * (0.10f + 0.46f * std::cos(a))); }).paint(M_STEEL, vec3(0.72f)));
    rod(solid, {{-4.0f, 1.62f, kBack + 0.56f}, {-2.70f, 1.62f, kBack + 0.56f}}, 0.012f, M_STEEL);
    solid.add(tube({{-3.35f, 2.10f, -1.78f}, {-3.35f, 2.80f, -1.78f}}, {0.13f}, 22).paint(M_STEEL, vec3(0.60f)));  // up and out
    for (float y : {2.24f, 2.46f}) solid.add(tube({{-3.35f, y, -1.78f}, {-3.35f, y + 0.02f, -1.78f}}, {0.136f}, 22).paint(M_STEEL, vec3(0.55f)));
    horizon.add(ball(0.030f, 12).paint(M_GLOW, vec3(1.0f, 0.70f, 0.36f), 0.44f), place({-3.35f, 1.86f, -1.72f}));
    solid.add(lathe({{0.014f, 0.09f}, {0.018f, 0.030f}, {0.030f, 0.020f}}, 12).paint(M_STEEL, vec3(0.5f)), place({-3.35f, 1.86f, -1.72f}));
    // What hangs over it, and what stands beside it.
    for (int k = 0; k < 4; ++k) solid.add(k == 1 ? ladle() : pan(0.085f + 0.012f * k), place({-3.86f + 0.33f * k, 1.60f, kBack + 0.012f}, 0, kOne, 0, 0.05f * std::sin(k * 2.0f)));
    block(solid, {-5.16f, 0.05f, kBack}, {-4.64f, 1.88f, -1.42f}, M_PAINT, vec3(0.62f, 0.60f, 0.52f), 0, 0.03f);  // the ice box
    block(solid, {-5.13f, 0.12f, -1.425f}, {-4.67f, 0.60f, -1.400f}, M_PAINT, vec3(0.60f, 0.58f, 0.50f), 0, 0.01f);
    block(solid, {-5.13f, 0.64f, -1.425f}, {-4.67f, 1.82f, -1.400f}, M_PAINT, vec3(0.60f, 0.58f, 0.50f), 0, 0.01f);
    for (float y : {0.36f, 1.18f}) rod(solid, {{-4.72f, y, -1.40f}, {-4.72f, y, -1.365f}, {-4.72f, y + 0.12f, -1.365f}, {-4.72f, y + 0.12f, -1.40f}}, 0.009f, M_CHROME, vec3(0.7f));
    solid.add(carton({0.36f, 0.26f, 0.34f}, 3), place({-4.93f, 1.88f, -1.72f}, 0.12f));
    block(solid, {-4.52f, 0.93f, -1.86f}, {-4.16f, 0.955f, -1.52f}, M_WOOD, vec3(3.4f, 2.6f, 1.6f), 0, 0.004f);  // a board, a knife, half an onion
    solid.add(knife(M_STEEL, vec3(0.8f)), place({-4.30f, 0.956f, -1.66f}, 0.8f, vec3(1.7f, 1, 1.5f)));
    solid.add(onion(), place({-4.40f, 0.955f, -1.74f}));
    solid.add(crumbs(0.30f, 0.26f, 60, 8), place({-4.34f, 0.955f, -1.68f}));
    for (int k = 0; k < 5; ++k) solid.add(can(0.052f, 0.13f + 0.03f * static_cast<float>(k % 2), k % 2 ? vec3(0.32f, 0.05f, 0.04f) : vec3(0.36f, 0.28f, 0.12f)), place({-2.58f + 0.125f * k, 0.93f, -1.88f + 0.02f * std::sin(k * 3.0f)}, k * 0.7f));
    solid.add(lathe({{0.0f, 0.02f}, {0.15f, 0.02f}, {0.17f, 0.15f}, {0.185f, 0.155f}, {0.180f, 0.145f}, {0.155f, 0.0f}, {0.0f, 0.0f}}, 4).paint(M_STEEL, vec3(0.7f)), place({-1.62f, 0.93f, -1.70f}, PI / 4, vec3(1.25f, 1, 0.95f)));  // a tub of what came back
    for (int k = 0; k < 5; ++k) solid.add(lathe({{0.0f, 0.006f}, {0.065f, 0.006f}, {0.112f, 0.018f}, {0.114f, 0.014f}, {0.062f, 0.0f}, {0.0f, 0.0f}}, 26).paint(M_ENAMEL, kChina * 0.9f), place({-1.64f + 0.03f * std::sin(k * 2.0f), 0.98f + 0.020f * k, -1.70f + 0.02f * std::cos(k * 3.0f)}, k, kOne, 0.10f * std::sin(k * 1.7f), 0.12f * std::cos(k * 2.3f)));
    solid.add(mug(), place({-1.54f, 1.075f, -1.64f}, 0.4f, kOne, 1.3f, 0.3f)).add(fork(M_STEEL, kOne), place({-1.70f, 1.085f, -1.62f}, 0.9f, kOne, 0.35f)).add(rag(vec3(0.46f, 0.44f, 0.38f), 8, 0.22f), place({-1.30f, 0.93f, -1.62f}, 1.2f));
    for (int k = 0; k < 6; ++k) solid.add(mug(), place({-0.16f + 0.10f * (k % 3) + 0.02f * (k / 3), 0.93f + 0.093f * (k / 3), -1.80f + 0.03f * std::sin(k * 2.0f)}, k * 1.3f + 0.4f));
    solid.add(radio(), place({1.30f, 0.93f, -1.78f}, -0.12f));
    rod(solid, {{1.32f, 0.96f, -1.86f}, {1.55f, 0.94f, -1.90f}, {2.0f, 0.945f, -1.93f}, {2.45f, 0.95f, -1.95f}, {2.60f, 1.10f, -1.975f}, {2.62f, 1.32f, -1.975f}}, 0.0035f, M_CLOTH, vec3(0.10f, 0.08f, 0.05f), 0, 5);
    solid.add(papers(9, 12), place({1.86f, 0.93f, -1.68f}, 0.3f)).add(can(0.042f, 0.11f, vec3(0.36f, 0.30f, 0.16f)), place({2.12f, 0.93f, -1.80f}, 0.8f)).add(carton({0.30f, 0.20f, 0.26f}, 5), place({2.46f, 0.93f, -1.76f}, -0.1f));
    stain(Stain::Runs, {-3.35f, 1.34f, kBack + 0.0155f}, 0, {1.3f, 0.55f}, vec3(0.36f, 0.25f, 0.12f));
    stain(Stain::Runs, {-0.76f, 0.66f, -1.4365f}, 0, {0.8f, 0.50f}, vec3(0.36f, 0.25f, 0.13f));

    // The board.
    const vec3 b0(-2.42f, 1.86f, kBack);
    block(solid, b0 + vec3(-0.02f, -0.02f, 0), b0 + vec3(1.54f, 0.50f, 0.016f), M_VARNISH);
    block(solid, b0, b0 + vec3(1.52f, 0.48f, 0.022f), M_PAPER, vec3(0.028f, 0.036f, 0.030f));
    const char* menu[][2] = {{"MEAT LOAF", ".85"}, {"FRANKS & BEANS", ".65"}, {"HAM & EGGS", ".70"}, {"PIE", ".20"}, {"COFFEE", ".10"}};
    for (int k = 0; k < 5; ++k)
        for (int c = 0; c < 2; ++c) write(menu[k][c], place(b0 + vec3(c ? 1.26f : 0.08f, 0.385f - 0.082f * k, 0.024f)), 0.046f, vec3(0.72f, 0.69f, 0.58f));

    // Twenty past two.
    clock = {0.30f, 2.15f, kBack + 0.05f};
    solid.add(lathe({{0.0f, 0.030f}, {0.155f, 0.030f}, {0.165f, 0.042f}, {0.180f, 0.040f}, {0.190f, 0.0f}}, 40).paint(M_CHROME), place({clock.x, clock.y, kBack}, 0, kOne, PI / 2));
    solid.add(lathe({{0.0f, 0.034f}, {0.156f, 0.034f}}, 40).paint(M_PAPER, vec3(0.85f, 0.82f, 0.72f)), place({clock.x, clock.y, kBack}, 0, kOne, PI / 2));
    for (int k = 0; k < 12; ++k) {
        const float a = k * PI / 6, r = k % 3 ? 0.128f : 0.118f;
        rod(solid, {clock + vec3(std::sin(a) * r, std::cos(a) * r, -0.014f), clock + vec3(std::sin(a) * 0.142f, std::cos(a) * 0.142f, -0.014f)}, k % 3 ? 0.0022f : 0.0036f, M_ENAMEL, kBlack, 0, 5);
    }
    for (vec2 h : {vec2(2 * PI / 6 + PI / 18, 0.075f), vec2(4 * PI / 6, 0.118f)}) rod(solid, {clock + vec3(0, 0, -0.011f), clock + vec3(std::sin(h.x) * h.y, std::cos(h.x) * h.y, -0.011f)}, h.y < 0.1f ? 0.0045f : 0.0030f, M_ENAMEL, kBlack, 0, 5);

    // Ten hooks, ten mugs, ten names in nail polish.
    const char* names[10] = {"BETTY", "CARL", "DOT", "EARL", "FRANK", "HARRY", "HOWARD", "JIM", "LOU", "SONNY"};
    const vec3 colors[10] = {{0.42f, 0.03f, 0.05f}, {0.04f, 0.10f, 0.26f}, {0.42f, 0.03f, 0.05f}, {0.05f, 0.18f, 0.10f}, {0.04f, 0.10f, 0.26f}, {0.10f, 0.08f, 0.06f}, {0.05f, 0.18f, 0.10f}, {0.42f, 0.03f, 0.05f}, {0.04f, 0.10f, 0.26f}, {0.05f, 0.18f, 0.10f}};
    block(solid, {0.76f, 1.862f, kBack}, {2.42f, 1.922f, kBack + 0.022f}, M_VARNISH, vec3(0.8f, 0.7f, 0.6f), 0, 0.005f);
    for (int k = 0; k < 10; ++k) {
        const vec3 hook(0.86f + 0.162f * k, 1.888f, kBack + 0.024f);
        rod(solid, {hook, hook + vec3(0, -0.006f, 0.040f), hook + vec3(0, 0.012f, 0.050f)}, 0.0030f, M_LEAD, vec3(1.5f, 1.12f, 0.5f), 0, 6);
        // It hangs by its ear, a little crooked, its name to the room.
        const float tilt = 0.06f * std::sin(k * 2.4f);
        const mat4 hang = place(hook + vec3(0, -0.006f, 0.034f), 0, kOne, 0.05f, PI / 2 + tilt) * glm::translate(mat4(1), {-0.063f, -0.049f, 0});
        solid.add(mug(), hang);
        mugs[k] = at(hang, {0, 0.05f, 0});
        const mat4 upright = place(mugs[k], 0, kOne, 0.05f, tilt);
        const std::string name = names[k];
        const float step = std::min(0.0165f, 0.074f / static_cast<float>(name.size())), tall = step / 0.92f;
        for (size_t j = 0; j < name.size(); ++j)  // letter by letter down its side
            write(name.substr(j, 1), upright * place({-0.039f + (0.092f - step * static_cast<float>(name.size())) / 2 + step * static_cast<float>(j), -0.47f * tall, 0.0418f}), tall, colors[k]);
    }
    props[Named] = mug();  // hers, once somebody has taken it down
    for (int k = 0; k < 5; ++k)
        for (const auto& s : strokes("BETTY"[k])) {
            std::vector<vec3> way;
            for (vec2 q : s) way.push_back(around_(-0.034f + 0.0148f * k + 0.0118f * q.x, 0.040f + 0.0165f * q.y));
            rod(props[Named], way, 0.0012f, M_ENAMEL, colors[0], 0, 5);
        }
    things.push_back({"mugs", (mugs[4] + mugs[5]) * 0.5f, 0.55f, 3.4f, {1.50f, 1.66f, -0.62f}, true, true});
    // The way through to the kitchen.
    block(solid, {2.95f, 0, kBack}, {3.70f, 2.05f, kBack + 0.02f}, M_STEEL, vec3(0.8f), 0, 0.004f);
    block(solid, {3.00f, 0.02f, kBack + 0.01f}, {3.65f, 2.0f, kBack + 0.035f}, M_ENAMEL, vec3(0.085f, 0.140f, 0.105f), 0, 0.006f);
    block(solid, {3.03f, 0.04f, kBack + 0.034f}, {3.62f, 0.34f, kBack + 0.039f}, M_STEEL, vec3(0.7f));
    solid.add(lathe({{0.0f, 0.006f}, {0.105f, 0.006f}, {0.112f, 0.014f}, {0.130f, 0.012f}, {0.134f, 0.0f}}, 32).paint(M_CHROME), place({3.325f, 1.52f, kBack + 0.035f}, 0, kOne, PI / 2));
    solid.add(lathe({{0.0f, 0.009f}, {0.104f, 0.009f}}, 32).paint(M_GLASS, vec3(0.2f)), place({3.325f, 1.52f, kBack + 0.035f}, 0, kOne, PI / 2));
    block(solid, {3.02f, 0.9f, kBack + 0.034f}, {3.12f, 1.2f, kBack + 0.040f}, M_STEEL);
    solid.add(mop(), place({2.80f, 0, -1.02f}, 0.2f));
    blocks.push_back({2.62f, -1.45f, 2.98f, -0.84f});
}

void DinerPlace::buildBooths() {
    const Mesh roll = cushion({0.115f, 0.50f, 0.10f}, 0.045f, 0.012f).paint(M_VINYL, kVinyl), seat = cushion({0.46f, 0.12f, 1.02f}, 0.045f, 0.0f).paint(M_VINYL, kVinyl);
    const auto bench = [&](float x, float s) {  // s: which way it faces
        solid.add(seat, place({x, 0.395f, 1.66f}));
        block(solid, {x - 0.20f, 0, 1.18f}, {x + 0.20f, 0.35f, 2.18f}, M_ENAMEL, kBlack);
        for (int k = 0; k < 9; ++k) solid.add(roll, place({x - s * 0.225f, 0.70f, 1.205f + 0.114f * k}, PI / 2 * s, kOne, -0.10f));
        block(solid, {x - s * 0.30f - 0.028f, 0, 1.14f}, {x - s * 0.30f + 0.028f, 0.975f, 2.19f}, M_ENAMEL, vec3(0.085f, 0.140f, 0.105f), 0, 0.008f);
        rod(solid, {{x - s * 0.30f, 0.0f, 1.14f}, {x - s * 0.30f, 0.955f, 1.14f}, {x - s * 0.30f, 0.985f, 1.17f}, {x - s * 0.30f, 0.985f, 2.19f}}, 0.020f, M_CHROME, kOne, 0, 10);
    };
    Rng rng(88);
    for (int b = 0; b < 5; ++b) {
        const float x = kBooths[b];
        bench(x - 0.62f, 1);
        bench(x + 0.62f, -1);
        solid.add(box({0.66f, 0.034f, 1.04f}, 0.004f).paint(M_LAMINATE, kTop), place({x, kTable - 0.018f, 1.665f}));
        for (vec4 e : {vec4(x - 0.338f, 1.14f, x - 0.324f, 2.19f), vec4(x + 0.324f, 1.14f, x + 0.338f, 2.19f), vec4(x - 0.338f, 1.138f, x + 0.338f, 1.152f)}) block(solid, {e.x, kTable - 0.042f, e.y}, {e.z, kTable - 0.001f, e.w}, M_CHROME, kOne, 0, 0.004f);
        rod(solid, {{x, 0, 1.45f}, {x, kTable - 0.03f, 1.45f}}, 0.035f, M_CHROME, kOne, 0, 14);
        solid.add(lathe({{0.036f, 0.030f}, {0.15f, 0.012f}, {0.155f, 0.0f}}, 24).paint(M_CHROME), place({x, 0, 1.45f}));
        blocks.push_back({x - 0.95f, 1.13f, x + 0.95f, kFront});
        // By the window: napkins, salt, a lamp the size of a hat.
        const vec3 c(x, kTable, 2.09f);
        solid.add(box({0.075f, 0.13f, 0.075f}, 0.010f).paint(M_CHROME), place(c + vec3(-0.08f, 0.065f, 0)));
        solid.add(lathe({{0.036f, 0.0f}, {0.037f, 0.085f}, {0.030f, 0.105f}}, 18).paint(M_ENAMEL, vec3(0.70f, 0.71f, 0.70f)), place(c + vec3(0.03f, 0, 0)));
        solid.add(lathe({{0.0f, 0.140f}, {0.012f, 0.125f}, {0.030f, 0.115f}, {0.032f, 0.100f}}, 18).paint(M_CHROME), place(c + vec3(0.03f, 0, 0)));
        solid.add(box({0.105f, 0.180f, 0.002f}, 0.0005f).paint(M_PAPER, vec3(0.52f, 0.42f, 0.24f)), place(c + vec3(-0.08f, 0.088f, -0.046f), 0.05f * std::sin(b * 5.0f), kOne, -0.14f));
        if (b != 3) solid.add(ashtray(20 + static_cast<uint32_t>(b), b == 0 ? 11 : b == 2 ? 6 : 2), place(c + vec3(0.17f, 0, -0.02f), b * 0.7f));
        if (b == 2) solid.add(newspaper(31), place({x + 0.12f, 0.458f, 0}, 0) * place({-0.72f, 0, 1.62f}, 1.35f));
        if (b == 0) continue;
        // Laid for four. At one table nobody has sat down for a long time.
        const bool forgotten = b == 3;
        const vec3 gray(0.30f, 0.28f, 0.24f);
        for (float s : {-1.0f, 1.0f})
            for (float z : {1.36f, 1.80f}) {
                const mat4 p = place({x + s * 0.205f, kTable + 0.0006f, z}, s * PI / 2 + rng.range(-0.05f, 0.05f));
                block(solid, at(p, {0, 0, 0}) - vec3(0.105f, 0, 0.155f), at(p, {0, 0, 0}) + vec3(0.105f, 0.0010f, 0.155f), M_PAPER, forgotten ? gray * 1.9f : vec3(0.78f, 0.76f, 0.68f));
                const Material m = forgotten ? M_SILT : M_CHROME;
                const vec3 t = forgotten ? vec3(1.7f, 1.6f, 1.45f) : kOne;
                solid.add(fork(m, t), p * place({-0.105f, 0.0012f, 0}));
                solid.add(knife(m, t), p * place({0.075f, 0.0012f, 0}));
                solid.add(saucer().paint(M_ENAMEL, forgotten ? gray * 1.5f : kChina), p * place({0.03f, 0.001f, -0.075f}, 0, vec3(0.92f)));
                Mesh cup = mug(forgotten ? gray * 1.6f : kChina);
                solid.add(cup, p * place({0.03f, 0.100f, -0.075f}, rng.range(0, 6), kOne, PI));  // upside down, waiting
            }
        if (forgotten) {
            // Dust, as even as snow, and the fluff that lands on it.
            Mesh dust = sheet(60, 90, [&](float u, float v) {
                const vec3 q(x + 0.655f * (u - 0.5f), 0, 1.15f + 1.03f * v);
                return vec3(q.x, kTable + 0.0009f + 0.0004f * noise3(q * 30.0f), q.z);
            });
            dust.paint(M_ENAMEL, kOne, -1.0f);
            for (Vertex& v : dust.v) v.tint = vec4(vec3(0.235f, 0.215f, 0.180f) * (0.85f + 0.35f * noise3(v.p * 9.0f) + 0.25f * noise3(v.p * 70.0f)), -1);
            solid.add(dust);
            for (int k = 0; k < 70; ++k) {
                const vec3 q(x + rng.range(-0.31f, 0.31f), kTable + 0.0014f, rng.range(1.17f, 2.0f));
                solid.add(tube({q, q + vec3(rng.range(-0.008f, 0.008f), rng.range(0.0005f, 0.003f), rng.range(-0.008f, 0.008f)), q + vec3(rng.range(-0.012f, 0.012f), 0.0004f, rng.range(-0.012f, 0.012f))}, {0.0004f}, 3, false).paint(M_SILT, vec3(3.0f, 2.9f, 2.7f)));
            }
            const mat4 p = place({x + 0.205f, kTable, 1.36f}, PI / 2);
            const vec3 mark = at(p, {-0.075f, 0.004f, 0});
            things.push_back({"booths", mark, 0.42f, 1.5f, mark + vec3(0.02f, 0.27f, -0.24f), true, true});
        }
    }
    // The old man's: a mug, and nothing in it.
    const vec3 his(-4.53f, kTable, 1.60f);
    solid.add(mug(), place(his + vec3(0, 0.001f, 0), PI));
    // Small lamps on the wall over each table, or what is left of them.
    for (float x : kBooths) {
        const vec3 c(x, 2.12f, kFront - 0.09f);
        rod(solid, {{x, 2.16f, kFront}, {x, 2.20f, kFront - 0.05f}, {x, 2.18f, c.z}}, 0.008f, M_CHROME);
        solid.add(lathe({{0.018f, 0.055f}, {0.030f, 0.050f}, {0.072f, 0.0f}, {0.070f, 0.0f}, {0.026f, 0.044f}}, 24).paint(M_PAINT, kRed * 1.3f), place(c));
        if (x == kBooths[0] || x == kBooths[2]) horizon.add(ball(0.024f, 12).paint(M_GLOW, vec3(1.0f, 0.66f, 0.34f), 0.42f), place(c + vec3(0, 0.014f, 0)));
        else solid.add(ball(0.024f, 12).paint(M_ENAMEL, vec3(0.30f, 0.29f, 0.26f)), place(c + vec3(0, 0.014f, 0)));
    }
}

void DinerPlace::buildRight() {
    // The jukebox: an arch of colored light round a window.
    const vec3 c(4.35f, 0, -1.66f);
    juke = c + vec3(0, 0.75f, 0.34f);
    const auto outline = [](float u, float half, float tall) {  // from one foot over the top to the other
        const float straight = tall - half, len = 2 * straight + PI * half, s = u * len;
        if (s < straight) return vec2(-half, s);
        if (s < straight + PI * half) {
            const float a = (s - straight) / half;
            return vec2(-half * std::cos(a), straight + half * std::sin(a));
        }
        return vec2(half, tall - half - (s - straight - PI * half));
    };
    solid.add(sheet(60, 2, [&](float u, float v) { const vec2 p = outline(u, 0.43f, 1.50f); return c + vec3(p, -0.30f + 0.58f * v); }).paint(M_VARNISH, vec3(1.0f, 0.8f, 0.6f)));
    const auto face = [&](float half, float tall, float z, Material m, vec3 t, float base) {
        solid.add(sheet(60, 6, [&](float u, float v) { const vec2 p = outline(u, half, tall - base); return c + vec3(p.x * (1 - v), base + glm::mix(p.y, std::min(p.y, (tall - base) * 0.45f), v), z); }).paint(m, t));
    };
    face(0.43f, 1.50f, 0.28f, M_VARNISH, vec3(1.0f, 0.8f, 0.6f), 0.0f);
    for (int k = 0; k < 3; ++k) {  // tubes of light, one inside the other
        const float half = 0.385f - 0.045f * k, tall = 1.455f - 0.045f * k;
        const vec3 color = k == 0 ? vec3(1.0f, 0.42f, 0.06f) : k == 1 ? vec3(0.10f, 0.60f, 0.25f) : vec3(1.0f, 0.30f, 0.04f);
        std::vector<vec3> way;
        for (int j = 0; j <= 60; ++j) way.push_back(c + vec3(outline(j / 60.0f, half, tall - 0.12f) + vec2(0, 0.12f), 0.290f));
        horizon.add(tube(way, {k == 1 ? 0.010f : 0.018f}, 10).paint(M_GLOW, color, 0.13f));
    }
    // Behind the glass: a stack of records and an arm.
    block(solid, c + vec3(-0.25f, 0.86f, 0.284f), c + vec3(0.25f, 1.20f, 0.290f), M_ENAMEL, vec3(0.10f, 0.05f, 0.03f));
    solid.add(lathe({{0.0f, 0.008f}, {0.030f, 0.008f}, {0.031f, 0.005f}, {0.115f, 0.005f}, {0.117f, 0.0f}}, 40).paint(M_ENAMEL, kBlack), place(c + vec3(0.02f, 1.04f, 0.305f), 0, kOne, 1.15f));
    solid.add(lathe({{0.0f, 0.010f}, {0.028f, 0.010f}}, 24).paint(M_PAPER, vec3(0.55f, 0.06f, 0.04f)), place(c + vec3(0.02f, 1.04f, 0.305f), 0, kOne, 1.15f));
    rod(solid, {c + vec3(0.19f, 1.13f, 0.30f), c + vec3(0.15f, 1.10f, 0.325f), c + vec3(0.075f, 1.045f, 0.330f)}, 0.006f, M_CHROME);
    // Names of songs, the slot, the grille.
    solid.add(box({0.52f, 0.20f, 0.05f}, 0.01f).paint(M_CHROME), place(c + vec3(0, 0.72f, 0.31f), 0, kOne, -0.35f));
    for (int k = 0; k < 24; ++k) {
        const mat4 p = place(c + vec3(0, 0.72f, 0.31f), 0, kOne, -0.35f) * place({-0.205f + 0.082f * (k % 6), 0.066f - 0.044f * (k / 6), 0.0260f});
        solid.add(box({0.074f, 0.034f, 0.002f}).paint(M_PAPER, vec3(0.82f, 0.74f, 0.52f)), p);
        for (float y : {0.006f, -0.006f}) solid.add(box({0.050f, 0.0035f, 0.0024f}).paint(M_PAPER, vec3(0.16f, 0.07f, 0.05f)), p * place({0, y, 0.0004f}));
    }
    for (float x : {-0.18f, -0.06f, 0.06f, 0.18f}) block(solid, c + vec3(x - 0.012f, 0.16f, 0.284f), c + vec3(x + 0.012f, 0.56f, 0.300f), M_CHROME);
    block(solid, c + vec3(-0.25f, 0.14f, 0.278f), c + vec3(0.25f, 0.58f, 0.288f), M_CLOTH, vec3(0.16f, 0.055f, 0.02f));
    blocks.push_back({c.x - 0.45f, kBack, c.x + 0.45f, c.z + 0.32f});

    // Friday night, some year.
    const vec3 pic(kX - 0.004f, 1.52f, 0.42f);
    block(solid, pic - vec3(0.004f, 0.155f, 0.215f), pic + vec3(0.004f, 0.155f, 0.215f), M_PAPER, vec3(0.55f, 0.50f, 0.40f));
    solid.add(picture("assets/people/team.jpg", 0.35f, 0.23f), place(pic - vec3(0.0050f, 0, 0), -PI / 2));
    for (float e : {-1.0f, 1.0f}) {
        block(solid, pic + vec3(-0.012f, e * 0.160f - 0.010f, -0.225f), pic + vec3(0.004f, e * 0.160f + 0.010f, 0.225f), M_VARNISH, vec3(0.35f));
        block(solid, pic + vec3(-0.012f, -0.160f, e * 0.220f - 0.010f), pic + vec3(0.004f, 0.160f, e * 0.220f + 0.010f), M_VARNISH, vec3(0.35f));
    }
    things.push_back({"photo", pic, 0.26f, 1.9f, pic + vec3(-0.55f, 0.01f, 0), true, true});
    // A calendar from the feed store, and hooks with nothing on them.
    const vec3 cal(kX - 0.004f, 1.55f, 1.22f);
    block(solid, cal - vec3(0.002f, 0.23f, 0.15f), cal + vec3(0.002f, 0.23f, 0.15f), M_PAPER, vec3(0.80f, 0.76f, 0.64f));
    block(solid, cal + vec3(-0.0028f, 0.00f, -0.135f), cal + vec3(0, 0.215f, 0.135f), M_PAPER, vec3(0.40f, 0.47f, 0.42f));
    const auto wall = [&](vec3 p) { return place(p, -PI / 2); };
    lakeView(wall(cal + vec3(-0.0030f, 0, 0)));
    decals.push_back({"The lake at New Harken", wall(cal + vec3(-0.0030f, -0.0140f, -0.052f)), 0.0080f, vec3(0.04f), Face::Italic});
    write("NEW HARKEN FEED & GRAIN", wall(cal + vec3(-0.0030f, -0.2130f, -0.098f)), 0.0090f, vec3(0.04f));
    write("NOVEMBER 1957", wall(cal + vec3(-0.0030f, -0.040f, -0.118f)), 0.018f, vec3(0.30f, 0.03f, 0.02f));
    for (int d = 1; d <= 30; ++d) {
        const int cell = d + 4;  // the first was a Friday
        write(std::to_string(d), wall(cal + vec3(-0.0030f, -0.072f - 0.026f * static_cast<float>(cell / 7), -0.126f + 0.0365f * static_cast<float>(cell % 7))), 0.0115f, cell % 7 ? vec3(0.03f) : vec3(0.30f, 0.03f, 0.02f));
    }
    block(solid, {kX - 0.02f, 1.70f, -0.75f}, {kX, 1.76f, -0.15f}, M_VARNISH, vec3(0.7f), 0, 0.004f);
    for (int k = 0; k < 4; ++k) rod(solid, {{kX - 0.02f, 1.73f, -0.67f + 0.147f * k}, {kX - 0.08f, 1.72f, -0.67f + 0.147f * k}, {kX - 0.10f, 1.76f, -0.67f + 0.147f * k}}, 0.006f, M_LEAD, vec3(1.5f, 1.12f, 0.5f));
    things.push_back({"calendar", cal, 0.20f, 1.9f, {}, false, true});
    things.push_back({"jukebox", c + vec3(0, 0.95f, 0.30f), 0.42f, 1.9f, {}, false, true});
    // Empties for the truck, a board of things for sale, a pail for whatever the roof lets in.
    for (int k = 0; k < 3; ++k) solid.add(crate(static_cast<uint32_t>(k) + 2), place({5.00f + 0.012f * std::sin(k * 4.0f), 0.215f * k, -0.98f}, PI / 2 + 0.05f * std::sin(k * 2.0f)));
    blocks.push_back({4.82f, -1.25f, kX, -0.72f});
    solid.add(carton({0.42f, 0.34f, 0.36f}, 7), place({-4.93f, 0, -0.52f}, 0.14f)).add(carton({0.32f, 0.24f, 0.30f}, 9), place({-4.95f, 0.36f, -0.52f}, -0.22f));
    blocks.push_back({-kX, -0.76f, -4.66f, -0.28f});
    // Who has lost what, and who has found it.
    const vec3 cork(4.79f, 1.47f, kFront - 0.022f);
    solid.add(sheet(40, 40, [&](float u, float v) { return cork + vec3((0.5f - u) * 0.58f, (v - 0.5f) * 0.70f, 0.0015f * noise3(vec3(u * 60, v * 60, 3))); }).paint(M_CONCRETE, vec3(1.55f, 1.05f, 0.62f), -1.0f));
    for (float s : {-1.0f, 1.0f}) {
        block(solid, cork + vec3(s * 0.300f - 0.014f, -0.365f, -0.010f), cork + vec3(s * 0.300f + 0.014f, 0.365f, 0.022f), M_VARNISH, vec3(0.62f, 0.48f, 0.34f), 0, 0.004f);
        block(solid, cork + vec3(-0.314f, s * 0.360f - 0.014f, -0.010f), cork + vec3(0.314f, s * 0.360f + 0.014f, 0.022f), M_VARNISH, vec3(0.62f, 0.48f, 0.34f), 0, 0.004f);
    }
    const auto on = [&](float right, float up) { return cork + vec3(-right, up, -0.002f); };
    const struct { const char* name; float right, up, wide, tilt; } cards[] = {{"supper", -0.185f, 0.215f, 0.170f, 0.03f}, {"drawdown", 0.010f, 0.235f, 0.140f, -0.02f}, {"room-to-let", 0.190f, 0.275f, 0.148f, 0.05f}, {"league", 0.195f, 0.110f, 0.152f, -0.03f},
        {"found-coat", -0.195f, 0.030f, 0.158f, -0.05f}, {"found-bicycle", -0.180f, -0.085f, 0.146f, 0.04f}, {"greetings", 0.185f, -0.245f, 0.150f, 0.07f}, {"greetings", -0.005f, -0.285f, 0.140f, -0.04f}};
    for (const auto& c : cards) {
        pin(c.name, on(c.right, c.up), PI, c.wide, 0.010f, c.tilt);
        const float high = prints.back().size.y;
        solid.add(ball(0.0045f, 10).paint(M_ENAMEL, c.tilt > 0 ? vec3(0.35f, 0.03f, 0.02f) : vec3(0.05f, 0.09f, 0.16f)), place(on(c.right + 0.004f, c.up + high * 0.44f) - vec3(0, 0, 0.004f)));
    }
    const vec2 spots[] = {{0.015f, 0.080f}, {0.190f, -0.090f}, {-0.010f, -0.070f}, {-0.190f, -0.220f}};
    const auto notice = [&](int k) { return place(on(spots[k].x, spots[k].y) - vec3(0, 0, 0.001f), PI, kOne, 0, 0.09f * std::sin(k * 2.7f + 1)); };
    const auto curl = [](float v) { return 0.016f * std::pow(std::abs(v - 0.9f), 3.0f); };
    for (int k = 0; k < 4; ++k) solid.add(sheet(5, 5, [=](float u, float v) { return vec3((u - 0.5f) * (k == 2 ? 0.115f : 0.135f), (v - 0.5f) * 0.115f, curl(v)); }).paint(M_PAPER, (k % 2 ? vec3(0.60f, 0.54f, 0.30f) : vec3(0.70f, 0.66f, 0.54f)) * (0.85f + 0.05f * k)), notice(k));
    const struct { int on; float x, y, tall; const char* words; Face hand; } lines[] = {
        {0, -0.058f, 0.024f, 0.0240f, "Found, booth 3:", Face::Dot}, {0, -0.058f, -0.004f, 0.0240f, "lady's gloves.", Face::Dot}, {0, -0.058f, -0.032f, 0.0240f, "Whose?", Face::Dot},
        {1, -0.052f, 0.026f, 0.0100f, "BOWLING", Face::Type}, {1, -0.052f, -0.002f, 0.0185f, "Fridays at 8.", Face::Jim}, {1, -0.052f, -0.030f, 0.0185f, "Need three.", Face::Jim},
        {2, -0.048f, 0.022f, 0.0310f, "LOST", Face::Smith}, {2, -0.048f, -0.006f, 0.0220f, "Brown dog.", Face::Smith}, {2, -0.048f, -0.030f, 0.0220f, "Answers to", Face::Smith},
        {3, -0.060f, 0.010f, 0.0210f, "Rowboat, cheap.", Face::Teacher}, {3, -0.060f, -0.018f, 0.0210f, "Lake or no lake.", Face::Teacher}};
    for (const auto& l : lines) decals.push_back({l.words, notice(l.on) * place({l.x, l.y, curl(l.y / 0.115f + 0.5f) + 0.0012f}), l.tall, vec3(0.03f, 0.03f, 0.045f), l.hand});
    things.push_back({"board", cork, 0.40f, 1.9f, cork + vec3(0, 0.0f, -0.66f), true, true});
    // The coat on the card. It has been here since spring, and it still hangs like somebody.
    Mesh lost = coat();
    for (Vertex& v : lost.v) v.tint = vec4(vec3(v.tint) * vec3(0.30f, 0.225f, 0.165f) * (1 + 0.25f * noise3(v.p * 5.0f)), v.tint.a);
    solid.add(lost, place({kX - 0.125f, 1.715f, -0.523f}, -PI / 2 - 0.08f, {1.05f, 1.0f, 1.0f}));
    // Over Harry's booth: a fish out of the lake, from when it was new, a tin sign, and the supper.
    solid.add(pike(), place({-kX, 2.06f, 0.62f}, PI / 2));
    write("HARKEN LAKE 1941", place({-kX + 0.0222f, 1.9365f, 0.673f}, PI / 2), 0.0095f, vec3(0.03f));
    tin("tin-tobacco", place({-kX, 1.92f, -0.42f}, PI / 2, kOne, 0, -0.02f), 0.54f);
    pin("supper", {-kX, 1.60f, 1.50f}, PI / 2, 0.36f, 0.012f, 0.015f);
    tin("tin-root-beer", place({4.36f, 2.00f, kBack}, 0, kOne, 0, 0.03f), 0.60f);
    solid.add(lathe({{0.105f, 0.0f}, {0.128f, 0.22f}, {0.132f, 0.222f}, {0.128f, 0.214f}, {0.106f, 0.012f}, {0.0f, 0.010f}}, 26).paint(M_STEEL, vec3(0.75f)), place({2.62f, 0, 0.98f}));
    solid.add(lathe({{0.0f, 0.045f}, {0.108f, 0.045f}}, 26).paint(M_ENAMEL, vec3(0.05f, 0.045f, 0.035f)), place({2.62f, 0, 0.98f}));
    pillars.push_back({2.62f, 0.98f, 0.14f});
    // A mat, and a stand with one umbrella.
    block(solid, {3.52f, 0.0f, 1.45f}, {4.38f, 0.012f, 2.10f}, M_CLOTH, vec3(0.040f, 0.036f, 0.032f), 0.5f, 0.004f);
    solid.add(lathe({{0.105f, 0.0f}, {0.110f, 0.46f}, {0.104f, 0.46f}, {0.100f, 0.01f}}, 20).paint(M_LEAD, vec3(0.5f)), place({4.92f, 0, 1.92f}));
    rod(solid, {{4.89f, 0.03f, 1.90f}, {4.97f, 0.62f, 1.96f}}, 0.028f, M_CLOTH, kBlack);
    rod(solid, {{4.97f, 0.62f, 1.96f}, {4.99f, 0.80f, 1.975f}, {4.965f, 0.835f, 1.96f}, {4.93f, 0.81f, 1.95f}}, 0.009f, M_VARNISH, vec3(0.8f));
    pillars.push_back({4.92f, 1.92f, 0.12f});
}

void DinerPlace::buildPeople() {
    dotHome = {0.30f, 0, -1.02f};
    stand[Dot] = place(dotHome);
    stand[Earl] = place({kStools[4], 0, kStoolZ}, PI);
    stand[Harry] = place({-4.95f, 0, 1.60f}, PI / 2);
    for (const char* name : {"dot", "earl", "harry", "husband"}) people.push_back(Figure::load(name));
    // The same man made again with a mug in his hands: Earl's skin, lying on him the way it lies on Earl.
    Figure &earl = people[Earl], &husband = people[Husband];
    if (husband.v.size() != earl.v.size()) throw std::runtime_error("the husband is not made like Earl");
    husband.name = earl.name;
    for (size_t k = 0; k < earl.v.size(); ++k) std::copy_n(earl.v[k].uv, 2, husband.v[k].uv);
    for (size_t k = 0; k < 3; ++k) {
        const auto eye = [&](const char* name) { return people[k].bones[static_cast<size_t>(people[k].bone(name))].at; };
        eyes[k] = (eye("eye_l") + eye("eye_r")) * 0.5f;
    }

    // A pot with a black handle; its origin is where a hand takes it.
    Mesh& pot = props[Pot];
    const mat4 body = place({0, -0.085f, 0.115f});
    pot.add(lathe({{0.0f, 0.135f}, {0.040f, 0.135f}, {0.044f, 0.125f}, {0.040f, 0.115f}, {0.052f, 0.095f}, {0.080f, 0.060f}, {0.086f, 0.030f}, {0.078f, 0.004f}, {0.070f, 0.0f}, {0.0f, 0.0f}}, 30).paint(M_CHROME), body);
    pot.add(lathe({{0.0f, 0.148f}, {0.010f, 0.146f}, {0.012f, 0.136f}}, 14).paint(M_ENAMEL, kBlack), body);
    pot.add(tube({{0, 0.105f, 0.045f}, {0, 0.128f, 0.075f}, {0, 0.138f, 0.092f}}, {0.016f, 0.012f, 0.009f}, 12).paint(M_CHROME), body);
    rod(pot, {{0, 0.034f, 0.078f}, {0, 0.030f, 0.018f}, {0, 0.010f, 0.0f}, {0, -0.045f, 0.0f}, {0, -0.060f, 0.012f}}, 0.0105f, M_ENAMEL, kBlack, 0, 10);
    props[Cup] = mug();
    props[Coffee] = coffee();
    props[Stream] = tube({{0, 0, 0}, {0, -0.3f, 0.002f}, {0, -1, 0.004f}}, {0.0045f, 0.0036f, 0.0030f}, 8).paint(M_ENAMEL, vec3(0.030f, 0.012f, 0.005f));
}

void DinerPlace::buildOutside() {
    ground.lo = {-15, 2.4f};
    ground.hi = {15, 17.4f};
    ground.w = 1200;
    ground.h = 600;
    ground.data.resize(static_cast<size_t>(ground.w) * ground.h);
    for (int y = 0; y < ground.h; ++y)
        for (int x = 0; x < ground.w; ++x) {
            const vec2 p = ground.lo + (vec2(x, y) + 0.5f) * ground.cell();
            const float lumps = fbm(vec3(p.x * 0.55f, 71, p.y * 0.55f), 4), stones = fbm(vec3(p.x * 17, 5, p.y * 17), 2);
            const float road = ss(11.6f, 12.4f, p.y);
            float h = kLot + (0.040f * std::max(lumps, -0.18f) + 0.007f * stones) * (1 - road) - 0.05f * road;
            const float flat = ss(1.6f, 0.4f, std::max(std::abs(p.x - 3.95f) - 1.0f, p.y - 3.4f));
            h = glm::mix(h, kLot + 0.003f * stones, flat);
            h -= 0.70f * ss(9.8f, 14.0f, p.x) * ss(10.2f, 11.9f, p.y);
            const float wet = glm::clamp(0.50f + 0.75f * ss(0.03f, -0.11f, lumps) * (1 - flat), 0.0f, 1.0f);
            ground.data[static_cast<size_t>(y) * ground.w + x] = {h, wet};
        }
    terrain = sheet(110, 220, [&](float u, float v) {
        const vec2 p = ground.lo + vec2(v, u) * (ground.hi - ground.lo);
        return vec3(p.x, ground.height(p), p.y);
    }).paint(M_MUD, vec3(1.05f, 1.02f, 0.98f));
    // The ridge road, wet through, and the edge of everything after it.
    const auto dip = [](float x) { return 0.75f * ss(9.8f, 15.0f, x) * ss(46, 34, x); };  // to the right it goes down into the creek, which is up
    solid.add(sheet(150, 8, [&](float u, float v) {
        const float x = -60 + 120 * u;
        return vec3(x, kLot + 0.035f - 0.05f * (2 * v - 1) * (2 * v - 1) - dip(x), 11.9f + 5.2f * v);
    }).paint(M_CONCRETE, vec3(0.20f, 0.20f, 0.21f), 0.95f));
    for (int k = -16; k < 17; ++k)
        if (dip(k * 3.0f + 0.7f) < 0.01f) block(solid, {k * 3.0f, kLot + 0.030f, 14.42f}, {k * 3.0f + 1.4f, kLot + 0.0385f, 14.54f}, M_PAPER, vec3(0.50f, 0.38f, 0.10f), 0.6f);
    solid.add(sheet(90, 40, [](float u, float v) {  // black, and moving a little
        const vec2 p(10.2f + 34 * u, 10.9f + 7.4f * v);
        return vec3(p.x, kLot - 0.055f + 0.008f * noise3(vec3(p.x * 1.1f, 3, p.y * 2.6f)) + 0.003f * noise3(vec3(p.x * 4, 8, p.y * 9)), p.y);
    }).paint(M_ENAMEL, vec3(0.010f, 0.011f, 0.011f), 1.0f));
    solid.add(sheet(60, 60, [](float u, float v) {  // round the back, and the hill behind
        const vec2 p(-60 + 120 * u, 2.5f - 50 * v);
        return vec3(p.x, kLot - 0.03f + 0.32f * std::max(0.0f, -4.5f - p.y) + 0.8f * noise3(vec3(p.x * 0.11f, 6, p.y * 0.11f)) * ss(-4, -10, p.y), p.y);
    }).paint(M_MUD, vec3(0.6f), 0.4f));
    for (float s : {-1.0f, 1.0f}) solid.add(sheet(30, 20, [&](float u, float v) { return vec3(s * (15 + 45 * u), kLot - 0.02f - (s > 0 ? 0.7f * ss(0.70f, 1.0f, v) : 0.0f), 2.4f + 9.7f * v); }).paint(M_MUD, vec3(0.8f), 0.5f));
    solid.add(sheet(60, 30, [](float u, float v) {  // down, where the lake should be
        const float t = v * v;
        return vec3(-70 + 140 * u, kLot - 0.02f - 46 * t - 0.8f * noise3(vec3(u * 30, v * 20, 8)) * ss(0, 0.2f, v), 17.0f + 75 * t + 3 * v);
    }).paint(M_MUD, vec3(0.7f), 0.4f));
    Rng rng(702);
    for (int k = 0; k < 24; ++k) {  // posts and a cable
        const float x = -34.5f + 3.0f * k;
        solid.add(stoneBlock({0.19f, 1.30f, 0.19f}, 0.4f, 0.010f, 40 + k, 5).paint(M_WOOD, vec3(2.4f, 2.3f, 2.1f), 0.5f), place({x, kLot + 0.42f, 17.55f}, rng.range(-0.1f, 0.1f), kOne, rng.range(-0.05f, 0.05f), rng.range(-0.05f, 0.05f)));
        for (float y : {0.34f, 0.60f, 0.86f}) {
            std::vector<vec3> way;
            for (int j = 0; j <= 6; ++j) way.push_back({x + 3.0f * j / 6, kLot + y - 0.05f * std::sin(j * PI / 6), 17.45f});
            rod(solid, way, 0.013f, M_IRON, vec3(1.4f), 0.4f, 6);
        }
    }
    for (int k = 0; k < 170; ++k) {
        const bool behind = k < 120;
        const vec2 p = behind ? vec2(rng.range(-40, 40), rng.range(-38, -7)) : vec2(rng.range(-60, 60), rng.range(24, 60));
        if (!behind && std::abs(p.x) < 13) continue;
        const float t = (p.y - 17) / 78, foot = behind ? kLot + 0.32f * std::max(0.0f, -4.5f - p.y) - 0.5f : kLot - 46 * std::max(0.0f, t) - 1.0f, tall = rng.range(6, 13);
        solid.add(conifer(tall, tall * rng.range(0.16f, 0.23f), rng, behind && p.y > -22 ? 1 : 0), place({p.x, foot, p.y}, rng.range(0, 6), kOne, rng.range(-0.04f, 0.04f), rng.range(-0.04f, 0.04f)));
    }
    for (int k = 0; k < 60; ++k) {  // stones and dead grass at the edges
        const vec2 p(rng.range(-15, 15), rng.f() < 0.5f ? rng.range(17.0f, 17.9f) : rng.range(2.5f, 2.9f));
        if (p.y < 3 && p.x > 2.6f && p.x < 5.4f) continue;
        for (int b = 0; b < 6; ++b) {
            const vec3 foot(p.x + rng.range(-0.12f, 0.12f), kLot - 0.02f, p.y + rng.range(-0.08f, 0.08f)), lean(rng.range(-0.18f, 0.18f), rng.range(0.20f, 0.45f), rng.range(-0.12f, 0.12f));
            solid.add(tube({foot, foot + lean * 0.6f, foot + lean + vec3(lean.x, -0.06f, lean.z) * 0.5f}, {0.005f, 0.004f, 0.001f}, 3).paint(M_WEED, vec3(1.9f, 1.6f, 1.0f), 0.3f));
        }
    }

    // The steps to the door.
    const float mid = (kDoor0 + kDoor1) / 2, wall = kFront + kWall;
    for (int k = 0; k < 2; ++k) block(solid, {mid - 0.78f, kLot - 0.1f, wall}, {mid + 0.78f, k ? -0.255f : -0.06f, wall + (k ? 1.08f : 0.62f)}, M_CONCRETE, vec3(1.0f), 0.6f, 0.012f);
    for (float s : {-1.0f, 1.0f}) rod(solid, {{mid + s * 0.80f, kLot, wall + 1.0f}, {mid + s * 0.80f, 0.55f, wall + 1.0f}, {mid + s * 0.80f, 0.62f, wall + 0.92f}, {mid + s * 0.80f, 0.86f, wall + 0.12f}, {mid + s * 0.80f, 0.86f, wall}}, 0.019f, M_CHROME, vec3(0.8f), 0, 10);

    // The roof, and the sign that can be read from the road.
    solid.add(sheet(8, 20, [](float u, float v) {
        const float z = -2.45f + 5.15f * v, t = (z - 0.12f) / 2.6f;
        return vec3(-5.75f + 11.5f * u, 2.80f + 0.42f * (1 - t * t), z);
    }).paint(M_LEAD, vec3(0.28f), 0.7f));
    for (float s : {-1.0f, 1.0f}) solid.add(sheet(20, 2, [=](float u, float v) { const float z = -2.45f + 5.15f * u, t = (z - 0.12f) / 2.6f; return vec3(s * 5.70f, glm::mix(2.55f, 2.80f + 0.42f * (1 - t * t), v), z); }).paint(M_ENAMEL, vec3(0.5f, 0.47f, 0.38f), 0.3f));
    rod(solid, {{-5.8f, 2.80f, 2.62f}, {5.8f, 2.80f, 2.62f}}, 0.055f, M_CHROME, kOne, 0, 14);
    for (float y : {2.52f, 2.70f}) {
        std::vector<vec3> line = {{-5.50f, y, wall + 0.045f}, {5.50f, y, wall + 0.045f}};
        horizon.add(tube(line, {0.011f}, 8).paint(M_GLOW, y > 2.6f ? vec3(1.0f, 0.10f, 0.05f) : vec3(0.15f, 0.42f, 1.0f), 0.30f));
    }
    const struct { std::vector<std::vector<vec2>> strokes; float wide; } letters[] = {
        {{{{0, 0}, {0, 1}, {0.34f, 1}, {0.55f, 0.80f}, {0.60f, 0.5f}, {0.55f, 0.20f}, {0.34f, 0}, {0, 0}}}, 0.60f},
        {{{{0, 0}, {0, 1}}}, 0.0f},
        {{{{0, 0}, {0, 1}, {0.60f, 0}, {0.60f, 1}}}, 0.60f},
        {{{{0.52f, 1}, {0, 1}, {0, 0}, {0.52f, 0}}, {{0, 0.52f}, {0.42f, 0.52f}}}, 0.52f},
        {{{{0, 0}, {0, 1}, {0.36f, 1}, {0.54f, 0.87f}, {0.54f, 0.66f}, {0.36f, 0.52f}, {0, 0.52f}}, {{0.28f, 0.52f}, {0.56f, 0}}}, 0.56f}};
    const float tall = 0.72f, foot = 3.26f, gap = 0.34f, plane = 2.05f;
    float x = -(0.60f + 0 + 0.60f + 0.52f + 0.56f) * tall / 2 - 2 * gap;
    block(solid, {-2.05f, foot - 0.14f, plane - 0.16f}, {2.05f, foot + tall + 0.14f, plane - 0.06f}, M_ENAMEL, vec3(0.045f, 0.012f, 0.012f), 0.5f, 0.01f);
    for (float p : {-1.7f, 1.7f}) rod(solid, {{p, 2.8f, plane - 0.11f}, {p, foot, plane - 0.11f}, {p, foot + 0.4f, plane - 0.11f}}, 0.03f, M_IRON);
    for (const auto& l : letters) {
        for (const auto& s : l.strokes)
            for (float side : {-1.0f, 1.0f}) {  // two tubes to a stroke
                std::vector<vec3> way;
                for (vec2 q : s) way.push_back({x + q.x * tall + side * 0.017f, foot + q.y * tall - side * 0.017f, plane});
                horizon.add(tube(way, {0.0115f}, 8).paint(M_GLOW, vec3(1.0f, 0.075f, 0.035f), 0.36f));
            }
        x += l.wide * tall + gap;
    }

    // The town's own sign, with its own lamp.
    const mat4 board = place({-6.9f, kLot, 8.0f}, 0.62f);
    for (float s : {-1.0f, 1.0f}) rod(solid, {at(board, {s * 0.98f, -0.2f, 0}), at(board, {s * 0.98f, 2.05f, 0})}, 0.055f, M_WOOD, vec3(2.6f, 2.5f, 2.3f), 0.4f, 8);
    solid.add(box({2.10f, 1.18f, 0.045f}, 0.008f).paint(M_ENAMEL, vec3(0.62f, 0.60f, 0.50f), 0.2f), board * place({0, 1.42f, 0.055f}));
    solid.add(box({2.02f, 1.10f, 0.046f}, 0.004f).paint(M_ENAMEL, vec3(0.040f, 0.090f, 0.075f), 0.2f), board * place({0, 1.42f, 0.058f}));
    const vec3 white(0.70f, 0.68f, 0.58f);
    write("NEW HARKEN", board * place({-0.80f, 1.56f, 0.083f}), 0.200f, white);
    write("EST. 1928", board * place({-0.415f, 1.29f, 0.083f}), 0.115f, white);
    write("A GOOD PLACE TO STAY", board * place({-0.83f, 1.03f, 0.083f}), 0.098f, white);
    rod(solid, {at(board, {0, 2.0f, 0.03f}), at(board, {0, 2.42f, 0.10f}), at(board, {0, 2.46f, 0.38f}), at(board, {0, 2.36f, 0.50f})}, 0.014f, M_IRON, vec3(0.9f), 0.3f);
    solid.add(lathe({{0.0f, 0.075f}, {0.025f, 0.070f}, {0.115f, 0.0f}, {0.110f, 0.0f}, {0.0f, 0.055f}}, 22).paint(M_ENAMEL, vec3(0.03f, 0.09f, 0.05f), 0.4f), board * place({0, 2.30f, 0.52f}, 0, kOne, 0.35f));
    horizon.add(ball(0.030f, 12).paint(M_GLOW, vec3(1.0f, 0.80f, 0.50f), 0.45f), board * place({0, 2.32f, 0.52f}));
    things.push_back({"sign", at(board, {0, 1.42f, 0.08f}), 0.95f, 5.5f, {}, false, false});
    for (float s : {-1.0f, 1.0f}) { const vec3 p = at(board, {s * 0.98f, 0, 0}); pillars.push_back({p.x, p.z, 0.12f}); }

    // On the walls and along them: signs, what runs down under them, vents, cans, and the milk come early.
    tin("tin-root-beer", place({4.98f, 1.40f, wall + 0.012f}, 0, kOne, 0, -0.025f), 0.62f);
    tin("tin-tobacco", place({-4.55f, 0.33f, wall + 0.050f}, 0, kOne, 0, 0.02f), 0.66f);
    const vec3 rust(0.30f, 0.17f, 0.09f), mud(0.20f, 0.17f, 0.13f);
    for (float at : {-4.9f, -3.5f, -2.1f, -0.7f, 0.7f, 2.1f}) stain(Stain::Runs, {at + 0.2f * std::sin(at * 9), 0.52f, wall + 0.002f}, 0, {1.35f, 0.80f}, rust);
    for (float at : {-5.0f, 3.05f, 5.0f}) stain(Stain::Runs, {at, 1.85f, wall + 0.002f}, 0, {0.70f, 1.20f}, rust * 0.8f);
    for (int k = 0; k < 6; ++k) stain(Stain::Leak, {-4.6f + 1.55f * k, -0.38f, wall + 0.0025f}, 0, {1.9f, 0.55f}, mud);
    for (vec3 vent : {vec3(-3.35f, 2.95f, -1.10f), vec3(1.30f, 3.05f, -0.75f)}) {
        solid.add(lathe({{0.0f, 0.62f}, {0.05f, 0.61f}, {0.20f, 0.54f}, {0.205f, 0.52f}, {0.115f, 0.52f}, {0.105f, 0.40f}, {0.105f, 0.02f}, {0.17f, 0.0f}}, 22).paint(M_IRON, vec3(0.55f), 0.6f), place(vent));
    }
    solid.add(ashcan(3), place({5.42f, kLot, 2.86f}, 0.4f)).add(ashcan(8), place({5.98f, kLot, 3.02f}, 2.0f));
    pillars.push_back({5.42f, 2.86f, 0.25f});
    pillars.push_back({5.98f, 3.02f, 0.25f});
    solid.add(churn(), place({2.62f, kLot, 2.62f}, 0.3f)).add(churn(), place({2.27f, kLot, 2.58f}, 1.1f));
    blocks.push_back({2.08f, wall, 2.80f, 2.80f});
    for (int k = 0; k < 2; ++k) solid.add(crate(static_cast<uint32_t>(k) + 11), place({1.62f + 0.02f * k, kLot + 0.215f * k, 2.60f}, 0.05f - 0.12f * k));
    blocks.push_back({1.36f, wall, 1.90f, 2.80f});
    // A pump nobody has bought gas from in a while.
    const vec3 isle(-3.75f, kLot, 7.55f);
    solid.add(stoneBlock({1.70f, 0.30f, 0.85f}, 0.25f, 0.012f, 77, 9).paint(M_CONCRETE, vec3(0.80f, 0.77f, 0.70f), 0.6f), place(isle + vec3(0.10f, -0.02f, 0), 0.10f));
    solid.add(gasPump(vec3(0.19f, 0.035f, 0.025f)), place(isle + vec3(-0.28f, 0.125f, 0), 0.10f));
    write("GAS", place(isle + vec3(-0.28f, 0.125f + 2.555f, 0), 0.10f) * place({-0.108f, -0.038f, 0.0655f}), 0.105f, vec3(0.22f, 0.03f, 0.02f));
    const mat4 none = place(isle + vec3(-0.28f, 0.125f, 0), 0.10f) * place({-0.02f, 0.86f, 0.157f}, 0, kOne, 0, 0.05f);
    solid.add(box({0.20f, 0.13f, 0.003f}).paint(M_PAPER, vec3(0.52f, 0.47f, 0.35f), 0.4f), none);
    write("NO GAS", none * place({-0.076f, 0.012f, 0.002f}), 0.040f, vec3(0.03f));
    write("ask inside", none * place({-0.070f, -0.038f, 0.002f}), 0.024f, vec3(0.03f));
    rod(solid, {isle + vec3(0.62f, 0.0f, 0.02f), isle + vec3(0.62f, 2.02f, 0.0f)}, 0.030f, M_IRON, vec3(0.7f), 0.5f);
    tin("tin-oil", place(isle + vec3(0.62f, 1.62f, 0.040f), 0.16f, kOne, 0, -0.03f), 0.56f);
    solid.add(bucket(vec3(0.30f)), place(isle + vec3(0.22f, 0.12f, 0.16f), 0.8f));
    blocks.push_back({isle.x - 0.80f, isle.z - 0.42f, isle.x + 0.95f, isle.z + 0.42f});

    // The Ford, nose to the windows.
    const mat4 car = place({7.3f, kLot - 0.01f, 7.6f}, PI + 0.36f);
    const Sedan ford = sedan();
    solid.add(ford.body, car);
    solid.add(ford.door, car);
    decals.push_back({"MASS 57", car * place({-0.095f, 0.565f, -2.605f}, PI) * place({-0.19f, 0.02f, 0.0f}), 0.030f, vec3(0.5f)});
    for (float z : {-1.7f, -0.6f, 0.6f, 1.75f}) { const vec3 p = at(car, {0, 0, z}); pillars.push_back({p.x, p.z, 0.94f}); }
    beside = at(car, {1.45f, 0, 0.10f});
    buildTelephone();
    // Poles along the road, their wires going on into the fog.
    std::vector<vec3> tops;
    for (int k = -3; k < 4; ++k) {
        const vec3 p(-3.5f + 21.0f * k, kLot, 18.4f), top = p + vec3(0.05f, 7.2f, 0);
        rod(solid, {p - vec3(0, 0.4f, 0), p + vec3(0.02f, 3, 0), top}, 0.12f, M_WOOD, vec3(0.75f), 0.5f, 10);
        block(solid, top + vec3(-0.05f, -0.62f, -0.8f), top + vec3(0.05f, -0.50f, 0.8f), M_WOOD, vec3(0.7f), 0.5f);
        tops.push_back(top + vec3(0, -0.42f, 0));
    }
    for (size_t k = 0; k + 1 < tops.size(); ++k)
        for (float z : {-0.7f, -0.25f, 0.25f, 0.7f}) {
            std::vector<vec3> way;
            for (int s = 0; s <= 14; ++s) way.push_back(glm::mix(tops[k], tops[k + 1], s / 14.0f) + vec3(0, -2.4f * (s / 14.0f) * (1 - s / 14.0f), z));
            rod(solid, way, 0.009f, M_LEATHER, vec3(0.2f), 0, 4);
        }
    lights = {{-46, 9, -34, 0.0f}, {52, 12, -40, 0.1f}, {30, 7, -46, 0.05f}, {17, -9, 118, 0.06f}};  // the few people still up, and Howard's lamp, down on the dam
    things.push_back({"dark", {1.0f, -4.0f, 30.0f}, 9.0f, 26.0f, {}, false, false});

    // The edges of the lot: planks round the kitchen yard, a rail along the woods, the cable over the drop, and the road
    // shut at one end by the state and at the other by the creek.
    {
        Barriers bars(*this, 71);
        const vec3 green(0.20f, 0.27f, 0.21f);
        bars.boards({{-5.75f, 2.72f}, {-9.6f, 2.72f}}, 1.85f, green);
        bars.boards({{5.75f, 2.72f}, {10.4f, 2.72f}}, 1.85f, green);
        bars.rails({{-9.75f, 3.0f}, {-9.75f, 11.3f}});
        bars.rails({{10.5f, 3.0f}, {10.5f, 10.7f}});
        bars.barricade({-9.75f, 11.8f}, {-9.75f, 14.35f});
        bars.barricade({-9.75f, 14.6f}, {-9.75f, 17.2f});
        bars.stop({-9.75f, 17.5f}, {10.5f, 17.5f}, 0.10f);
        // The other way it goes under the creek. The trestles there are the ones the water left standing.
        bars.barricade({10.55f, 11.9f}, {10.62f, 14.3f});
        bars.barricade({10.70f, 14.7f}, {10.55f, 17.2f});
        bars.stop({10.6f, 10.7f}, {10.6f, 17.5f}, 0.12f);
        const mat4 under = place({10.48f, kLot + 1.28f, 13.1f}, -PI / 2, kOne, 0, -0.03f);
        solid.add(box({1.24f, 0.36f, 0.03f}, 0.005f).paint(M_ENAMEL, vec3(0.62f, 0.60f, 0.52f), 0.4f), under * place({0, 0.12f, 0.02f}));
        write("ROAD FLOODED", under * place({-0.52f, 0.08f, 0.037f}), 0.105f, vec3(0.03f));
        const mat4 closed = place({-9.68f, kLot + 1.30f, 13.1f}, PI / 2, kOne, 0, 0.02f);
        solid.add(box({1.50f, 0.62f, 0.03f}, 0.005f).paint(M_ENAMEL, vec3(0.62f, 0.60f, 0.52f), 0.4f), closed * place({0, 0.12f, 0.02f}));
        write("DAM ROAD CLOSED", closed * place({-0.66f, 0.20f, 0.037f}), 0.105f, vec3(0.03f));
        write("STATE VEHICLES ONLY", closed * place({-0.64f, 0.02f, 0.037f}), 0.076f, vec3(0.03f));
        // A flare pot at each end of it, the way road crews left them burning all night.
        for (vec2 at : {vec2(-9.35f, 12.15f), vec2(-9.35f, 16.85f), vec2(10.18f, 14.5f)}) {
            const vec3 p(at.x, ground.height(at), at.y);
            solid.add(lathe({{0.0f, 0.16f}, {0.03f, 0.155f}, {0.09f, 0.12f}, {0.115f, 0.07f}, {0.10f, 0.02f}, {0.06f, 0.0f}, {0.0f, 0.0f}}, 18).paint(M_IRON, vec3(0.25f), 0.5f), place(p));
            horizon.add(lathe({{0.0f, 0.13f}, {0.010f, 0.085f}, {0.019f, 0.035f}, {0.008f, 0.0f}, {0.0f, 0.0f}}, 10).paint(M_GLOW, vec3(1.0f, 0.42f, 0.10f), 0.40f), place(p + vec3(0, 0.155f, 0)));
        }
        for (float z : {12.15f, 16.85f}) glows.push_back({{-9.2f, kLot + 0.42f, z}, vec3(1.0f, 0.36f, 0.08f), false, -1});
        glows.push_back({{10.05f, kLot + 0.42f, 14.5f}, vec3(1.0f, 0.36f, 0.08f), false, -1});
    }

    // Where a walker cannot go: the building, and everything behind it.
    blocks.push_back({-kX - 0.35f, -9, kDoor0 + 0.05f, -9 + 0.01f});
    blocks.push_back({-30, kFront, kDoor0 + 0.05f, wall});
    blocks.push_back({kDoor1 - 0.05f, kFront, 30, wall});
    blocks.push_back({-kX, kBack, 2.74f, kCounter1 + 0.02f});
    for (float s : {-1.0f, 1.0f}) pillars.push_back({mid + s * 0.80f, wall + 0.95f, 0.03f});
}

// The telephone outside: three walls, a roof with its own lamp, and the way in on the side of the lot.
void DinerPlace::buildTelephone() {
    const vec3 paint(0.33f, 0.045f, 0.035f), steel(0.62f, 0.63f, 0.62f), black(0.014f);
    const mat4 box_ = place(booth);
    Mesh m;
    const float r = 0.43f, high = 2.12f;
    for (float x : {-r, r})
        for (float z : {-r, r}) block(m, {x - 0.028f, 0, z - 0.028f}, {x + 0.028f, high, z + 0.028f}, M_ENAMEL, paint, 0.4f, 0.006f);
    block(m, {-r - 0.05f, -0.06f, -r - 0.05f}, {r + 0.05f, 0.02f, r + 0.05f}, M_CONCRETE, vec3(0.7f), 0.7f, 0.01f);
    block(m, {-r - 0.06f, high, -r - 0.06f}, {r + 0.06f, high + 0.26f, r + 0.06f}, M_ENAMEL, paint, 0.4f, 0.02f);
    block(m, {-r, high - 0.01f, -r}, {r, high, r}, M_ENAMEL, vec3(0.45f, 0.43f, 0.36f));
    m.add(lathe({{0.0f, 0.022f}, {0.07f, 0.018f}, {0.09f, 0.0f}}, 24).paint(M_GLOW, vec3(1.0f, 0.86f, 0.62f), 0.16f), place({0, high - 0.012f, 0.02f}, 0, kOne, PI));
    // Panels as high as a hip, a rail at the chest, and bars where the glass was.
    const auto wall = [&](const mat4& side) {
        Mesh w;
        block(w, {-r, 0.10f, -0.012f}, {r, 0.78f, 0.012f}, M_ENAMEL, paint * 0.9f, 0.3f);
        for (float y : {0.10f, 0.78f, 1.44f, high - 0.07f}) block(w, {-r, y - 0.022f, -0.020f}, {r, y + 0.022f, 0.020f}, M_ENAMEL, paint, 0.4f, 0.004f);
        return m.add(w, side);
    };
    wall(place({0, 0, -r})), wall(place({-r, 0, 0}, PI / 2)), wall(place({r, 0, 0}, PI / 2));
    for (float s : {-1.0f, 1.0f}) block(m, {s * (r - 0.03f) - 0.012f, 0.05f, r - 0.30f}, {s * (r - 0.03f) + 0.012f, high - 0.05f, r}, M_ENAMEL, paint * 0.8f, 0.4f, 0.004f);  // the door, folded back both ways
    // The telephone, on a board, to the left of whoever is in here.
    const mat4 set = place({-0.205f, 1.44f, -r + 0.055f}, 0.30f);
    m.add(box({0.30f, 0.62f, 0.02f}, 0.004f).paint(M_STEEL, steel), set * place({0, 0.02f, -0.03f}));
    m.add(box({0.195f, 0.34f, 0.13f}, 0.012f).paint(M_ENAMEL, black, 0.5f), set * place({0, -0.075f, 0.045f}));
    m.add(box({0.190f, 0.145f, 0.124f}, 0.012f).paint(M_ENAMEL, black, 0.5f), set * place({0, 0.169f, 0.042f}));
    m.add(box({0.150f, 0.058f, 0.008f}, 0.003f).paint(M_CHROME, vec3(0.34f), 0.6f), set * place({0, 0.196f, 0.106f}));
    for (float x : {-0.050f, -0.004f, 0.046f}) m.add(box({0.0028f, 0.017f + 0.006f * (x > 0), 0.004f}).paint(M_VOID), set * place({x, 0.196f, 0.110f}));
    m.add(box({0.118f, 0.044f, 0.003f}).paint(M_PAPER, vec3(0.62f, 0.58f, 0.46f), 0.5f), set * place({0, 0.130f, 0.1045f}));
    const auto small = [&](const std::string& words, const mat4& where, float h) { write(words, box_ * where * place({-0.41f * h * static_cast<float>(words.size()), -0.35f * h, 0}), h, vec3(0.035f)); };
    const char* card[] = {"LOCAL CALLS 10 CENTS", "DEPOSIT COIN, THEN DIAL", "LONG DISTANCE: DIAL 0"};
    for (int k = 0; k < 3; ++k) small(card[k], set * place({0, 0.1425f - 0.0125f * k, 0.1064f}), k ? 0.0052f : 0.0062f);
    small("5", set * place({-0.050f, 0.1775f, 0.1105f}), 0.0085f), small("10", set * place({-0.004f, 0.1775f, 0.1105f}), 0.0085f), small("25", set * place({0.046f, 0.1775f, 0.1105f}), 0.0085f);
    // The dial: numbers on a dark plate, and a wheel with ten holes over them.
    const mat4 dial = set * place({0, -0.03f, 0.112f}, 0, kOne, PI / 2 - 0.12f), upright = dial * glm::rotate(mat4(1), -PI / 2, vec3(1, 0, 0));
    m.add(lathe({{0.0f, 0.003f}, {0.050f, 0.003f}, {0.053f, 0.0f}}, 36).paint(M_ENAMEL, vec3(0.03f), 0.3f), dial);
    m.add(lathe({{0.0f, 0.0125f}, {0.0165f, 0.0125f}, {0.0180f, 0.0100f}, {0.0205f, 0.0095f}, {0.0205f, 0.0060f}}, 28).paint(M_CHROME, vec3(0.42f), 0.5f), dial);
    m.add(lathe({{0.0f, 0.0130f}, {0.0135f, 0.0130f}, {0.0140f, 0.0124f}}, 24).paint(M_PAPER, vec3(0.62f, 0.59f, 0.48f), 0.5f), dial);
    m.add(lathe({{0.0440f, 0.0060f}, {0.0440f, 0.0092f}, {0.0470f, 0.0092f}, {0.0480f, 0.0060f}}, 36).paint(M_CHROME, vec3(0.42f), 0.5f), dial);
    for (int k = 0; k < 10; ++k) {
        const float a = 0.9f + k * 0.50f;
        const vec3 hole(0.0325f * std::cos(a), 0.0325f * std::sin(a), 0);
        m.add(lathe({{0.0f, 0.0040f}, {0.0068f, 0.0040f}, {0.0068f, 0.0030f}}, 14).paint(M_PAPER, vec3(0.50f, 0.48f, 0.40f), 0.4f), dial * place({hole.x, 0, -hole.y}));
        m.add(lathe({{0.0072f, 0.0060f}, {0.0072f, 0.0092f}, {0.0098f, 0.0092f}, {0.0104f, 0.0060f}}, 16).paint(M_CHROME, vec3(0.42f), 0.5f), dial * place({hole.x, 0, -hole.y}));
        small(std::to_string((k + 1) % 10), upright * place({hole.x, hole.y, 0.0044f}), 0.0088f);
    }
    m.add(box({0.017f, 0.0035f, 0.0060f}, 0.001f).paint(M_CHROME, vec3(0.42f), 0.5f), upright * place({0.0400f, -0.0130f, 0.0110f}) * glm::rotate(mat4(1), -0.35f, vec3(0, 0, 1)));  // where a finger stops
    small("PUBLIC", upright * place({0, 0.0f, 0.0134f}), 0.0046f);
    m.add(box({0.07f, 0.035f, 0.012f}, 0.004f).paint(M_CHROME, vec3(0.8f)), set * place({0.045f, -0.185f, 0.114f}));  // where the change comes back
    // Its hook is empty, and the cord goes up to somebody's ear.
    rod(m, {at(set, {-0.098f, 0.16f, 0.05f}), at(set, {-0.135f, 0.165f, 0.05f}), at(set, {-0.150f, 0.185f, 0.05f})}, 0.006f, M_CHROME, vec3(0.8f));
    std::vector<vec3> cord;
    for (int k = 0; k <= 20; ++k) {
        const float t = k / 20.0f;
        cord.push_back(glm::mix(at(set, {-0.06f, -0.235f, 0.05f}), vec3(-0.17f, 1.30f, 0.34f), t) - vec3(0, 0.46f * std::sin(PI * t) * (1 - 0.25f * t), 0));
    }
    rod(m, cord, 0.0046f, M_LEATHER, vec3(0.20f), 0.2f, 7);
    // A shelf, and what is left of the book.
    block(m, {-0.05f, 0.98f, -r + 0.02f}, {r - 0.03f, 1.0f, -r + 0.24f}, M_STEEL, steel * 0.8f, 0, 0.003f);
    m.add(papers(9, 77, vec3(0.80f, 0.74f, 0.52f)), place({0.20f, 1.0f, -r + 0.13f}, 0.12f, {0.9f, 2.2f, 0.7f}));
    m.add(papers(3, 78, vec3(0.70f, 0.66f, 0.55f)), place({0.10f, 0.022f, 0.12f}, 1.1f));
    for (int k = 0; k < 4; ++k) m.add(cigarette(true, 90 + static_cast<uint32_t>(k)), place({-0.2f + 0.13f * k, 0.026f, 0.1f * std::sin(k * 2.3f)}, k * 1.9f));
    solid.add(m, box_);
    for (int k = 0; k < 4; ++k) {  // its name, on every side of the roof
        const mat4 side = box_ * glm::rotate(mat4(1), k * PI / 2, vec3(0, 1, 0)) * place({0, high + 0.13f, r + 0.062f});
        solid.add(box({0.86f, 0.15f, 0.006f}).paint(M_ENAMEL, vec3(0.60f, 0.58f, 0.48f), 0.2f), side);
        write("TELEPHONE", side * place({-0.300f, -0.030f, 0.006f}), 0.084f, vec3(0.035f, 0.05f, 0.12f));
    }
    pillars.push_back({booth.x, booth.z, 0.56f});
}

vec2 DinerPlace::walk(vec2 from, vec2 to, float r) const {
    vec2 p = to;
    const float line = kFront + kWall / 2;
    if (open) {
        const float mid = (kDoor0 + kDoor1) / 2, near = (kDoor1 - kDoor0) / 2 - 0.05f - r - 0.04f, off = p.x - mid, d = std::abs(from.y - to.y);
        if (std::abs(p.y - line) < r + 0.45f && std::abs(off) > near && std::abs(off) < 0.75f) p.x -= std::copysign(std::min(std::abs(off) - near, d * 1.3f), off);
    }
    for (int pass = 0; pass < 4; ++pass) {
        p = around(p, r);
        if (!open && p.x > kDoor0 - r && p.x < kDoor1 + r && std::abs(p.y - line) < r + 0.07f) p.y = from.y > line ? line + r + 0.07f : line - r - 0.07f;
    }
    if (p.y < line) {
        p.x = glm::clamp(p.x, -kX + r, kX - r);
        p.y = std::max(p.y, kBack + r);
    } else {
        p.x = glm::clamp(p.x, -9.6f, 10.4f);  // what stops him before this is there to be seen
        p.y = std::min(p.y, 17.4f - r);
    }
    return p;
}

Hit DinerPlace::cast(vec3 o, vec3 d) const {
    Hit h{30.0f, o + d * 30.0f, -d, vec3(0.08f)};
    const bool in = inside(o);
    if (d.y < -1e-3f) {
        const float t = ((in ? 0.0f : kLot) - o.y) / d.y;
        if (t > 0.05f && t < h.distance) h = {t, o + d * t, {0, 1, 0}, vec3(0.10f)};
    }
    return h;
}

mat4 DinerPlace::standing(const Acting& a, int who) const {
    if (who != Dot) return stand[who];
    return place(a.dot, a.dotTurn) * glm::translate(mat4(1), {0, 0.9f, 0}) * glm::rotate(mat4(1), a.lean, vec3(1, 0, 0)) * glm::translate(mat4(1), {0, -0.9f, 0});
}

vec2 DinerPlace::facing(const Acting& a, int who, vec3 point) const {
    const Figure& f = people[static_cast<size_t>(who)];
    const vec3 d = glm::transpose(f.bones[static_cast<size_t>(f.bone("head"))].frame) * (vec3(glm::inverse(standing(a, who)) * vec4(point, 1)) - eyes[who]);
    return {std::atan2(d.x, d.z), std::atan2(d.y, glm::length(vec2(d.x, d.z)))};
}

std::vector<View::Person> DinerPlace::pose(const Acting& a) const {
    std::vector<View::Person> out;
    for (size_t who = 0; who < 3; ++who) {
        const Acting::Face& f = a.face[who];
        const mat4 body = standing(a, static_cast<int>(who));
        Figure::Pose p = people[who].still();
        p.blink = f.blink;
        p.jaw = 0.45f * f.jaw;
        people[who].face(p, f.turn.x, f.turn.y + 0.006f * f.breath, 0, vec3(glm::inverse(body) * vec4(f.gaze, 1)));
        out.push_back({who, body, std::move(p)});
    }
    for (int k = 0; k < 2; ++k) {
        const Acting::Arm& arm = a.arm[k];
        people[Dot].arm(out[Dot].pose, k ? 'r' : 'l', arm.wrist, arm.fingers, arm.palm, {k ? -0.75f : 0.75f, -0.6f, -0.35f}, k ? 0.0f : arm.grip);
    }
    // Finger and thumb on the ring; the rest of the arm follows.
    const Figure& earl = people[Earl];
    const Figure::Bone& hand = earl.bones[static_cast<size_t>(earl.bone("hand_r"))];
    const vec3 ring = earl.spots.at("ring");
    const mat3 turn(glm::rotate(mat4(1), a.ring, earl.spots.at("ringaxis")));
    earl.arm(out[Earl].pose, 'r', ring + turn * (hand.at - ring), turn * hand.frame[1], turn * hand.frame[0], {-0.8f, -0.6f, -0.2f}, 0);
    return out;
}
