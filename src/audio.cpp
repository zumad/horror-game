#include "audio.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <functional>
#include <mutex>

#define MA_NO_WAV
#define MA_NO_FLAC
#define MA_NO_ENCODING
#define MA_NO_GENERATION
#define MA_NO_ENGINE
#define MA_NO_RESOURCE_MANAGER
#define MA_NO_NODE_GRAPH
#include <miniaudio.h>

#include "assets.h"

namespace {
using Buffer = std::vector<float>;
constexpr float kPi = 3.14159265f, kRateF = static_cast<float>(Audio::kRate);
constexpr float kWind = 0.52f, kRain = 0.50f, kAir = 0.80f;  // behind everything else, not in front of it

struct Noise {
    uint32_t s;
    explicit Noise(uint32_t seed) : s(seed * 2654435761u + 1u) {}
    float next() {
        s ^= s << 13;
        s ^= s >> 17;
        s ^= s << 5;
        return static_cast<float>(s) / 2147483648.0f - 1.0f;
    }
    float range(float a, float b) { return a + (b - a) * (next() * 0.5f + 0.5f); }
};

// State variable filter: low, band and high at once, safe to sweep.
struct Filter {
    float a = 0, b = 0, low = 0, band = 0, high = 0;
    void run(float x, float hz, float q) {
        const float g = std::tan(kPi * std::min(hz, kRateF * 0.45f) / kRateF), k = 1.0f / q;
        const float a1 = 1.0f / (1.0f + g * (g + k));
        const float v3 = x - b, v1 = a1 * a + g * a1 * v3, v2 = b + g * v1;
        a = 2 * v1 - a;
        b = 2 * v2 - b;
        low = v2;
        band = v1 * k;
        high = x - k * v1 - v2;
    }
};

Buffer make(float seconds, const std::function<float(float)>& f) {
    Buffer out(static_cast<size_t>(seconds * kRateF));
    for (size_t i = 0; i < out.size(); ++i) out[i] = f(static_cast<float>(i) / kRateF);
    return out;
}
Buffer level(Buffer b, float peak) {
    float most = 1e-6f;
    for (float& x : b) {
        if (!std::isfinite(x)) x = 0;  // one bad sample would live in the echo for good
        most = std::max(most, std::abs(x));
    }
    const size_t tail = std::min<size_t>(b.size(), 480);
    for (float& x : b) x *= peak / most;
    for (size_t i = 0; i < tail; ++i) b[b.size() - 1 - i] *= static_cast<float>(i) / tail;
    return b;
}
// Folds the end over the start so that the loop has no seam.
Buffer loop(Buffer b, float seam) {
    const size_t n = static_cast<size_t>(seam * kRateF), len = b.size() - n;
    for (size_t i = 0; i < n; ++i) {
        const float t = static_cast<float>(i) / n;
        b[i] = b[i] * std::sin(t * kPi / 2) + b[len + i] * std::cos(t * kPi / 2);
    }
    b.resize(len);
    return b;
}
float ss01(float t) {
    t = std::min(std::max(t, 0.0f), 1.0f);
    return t * t * (3 - 2 * t);
}
float bump(float t, float at, float width) {
    const float x = (t - at) / width;
    return std::exp(-x * x);
}

// ---- the recordings (assets/sounds, and CREDITS.txt there for whose they are), and what can be done to them

// Nothing sharp in it: heard through a coat, or mud.
Buffer soften(Buffer b, float hz) {
    Filter one, two;
    for (float& x : b) {
        one.run(x, hz, 0.6f);
        two.run(one.low, hz, 0.6f);
        x = two.low;
    }
    return b;
}
Buffer recording(const char* name, int k, int of = 3) {
    const std::string file = asset("assets/sounds/" + std::string(name) + "-" + std::to_string(k % of + 1) + ".wav");
    const size_t head = 44;  // plain 16 bit mono at kRate, the way they were cut
    if (file.size() < head + 960 || file.compare(36, 4, "data") != 0) return Buffer(480, 0.0f);
    Buffer out((file.size() - head) / 2);
    for (size_t i = 0; i < out.size(); ++i) {
        const auto lo = static_cast<unsigned char>(file[head + 2 * i]), hi = static_cast<unsigned char>(file[head + 2 * i + 1]);
        out[i] = static_cast<float>(static_cast<int16_t>(lo | hi << 8)) / 32768.0f;
    }
    return out;
}
Buffer slowed(const Buffer& b, float pitch) {
    Buffer out(static_cast<size_t>(static_cast<float>(b.size() - 1) / pitch));
    for (size_t i = 0; i < out.size(); ++i) {
        const float p = static_cast<float>(i) * pitch;
        const size_t k = std::min(static_cast<size_t>(p), b.size() - 2);
        out[i] = b[k] + (b[k + 1] - b[k]) * (p - static_cast<float>(k));
    }
    return out;
}
Buffer without(Buffer b, float hz) {  // the rumble of the place it was recorded in
    Filter f;
    for (float& x : b) f.run(x, hz, 0.7f), x = f.high;
    return b;
}
void lay(Buffer& on, const Buffer& b, float at, float gain, float in = 0.0f, float out = 9.0f) {
    const size_t from = static_cast<size_t>(at * kRateF);
    if (on.size() < from + b.size()) on.resize(from + b.size(), 0.0f);
    for (size_t i = 0; i < b.size(); ++i) {
        const float t = static_cast<float>(i) / kRateF;
        on[from + i] += gain * b[i] * (in > 0 ? ss01(t / in) : 1.0f) * std::exp(-t / out);
    }
}
// Equally loud to the ear, whatever its peak: the strongest 50 ms of what is above the bass.
Buffer asLoud(Buffer b, float loud) {
    const Buffer heard = without(b, 160);
    const size_t w = static_cast<size_t>(0.05f * kRateF);
    double sum = 0, most = 1e-9;
    for (size_t i = 0; i < heard.size(); ++i) {
        sum += heard[i] * heard[i] - (i >= w ? heard[i - w] * heard[i - w] : 0.0f);
        most = std::max(most, sum / static_cast<double>(w));
    }
    float peak = 0;
    for (float x : b) peak = std::max(peak, std::abs(x));
    return level(std::move(b), std::min(0.95f, peak * loud / static_cast<float>(std::sqrt(most))));
}

// ---- the endless sounds

// Air over a hillside: it never holds still, and the more of it there is the brighter it gets.
Buffer wind(uint32_t seed) {
    Noise n(seed);
    Filter slow, fast, body, grass, hollow, far;
    return level(loop(make(26, [&, p = n.range(0, 6)](float t) {
        slow.run(n.next(), 0.22f, 0.7f);  // the gusts are noise too, only a very slow one
        fast.run(n.next(), 1.6f, 0.7f);
        const float gust = std::clamp(0.45f + 0.16f * std::sin(t * 0.37f + p) + 85.0f * slow.low + 11.0f * fast.low, 0.10f, 1.0f);
        const float x = n.next();
        body.run(x, 150 + 330 * gust, 0.55f);
        grass.run(n.next(), 1300 + 700 * gust, 0.6f);
        hollow.run(x, 380 + 260 * gust, 6);
        far.run(body.band + 0.55f * body.low + 0.30f * gust * hollow.band, 420 + 700 * gust, 0.6f);
        return (far.low + 0.03f * gust * gust * grass.band) * (0.12f + 0.88f * gust);
    }), 3), 0.5f);
}
// What there is to hear at the bottom of a lake: its weight, and now and then some air on its way up.
Buffer lakebed() {
    Noise n(9);
    Filter low, mid;
    Buffer out = make(25, [&](float t) {
        const float swell = 0.6f + 0.25f * std::sin(t * 0.41f) + 0.15f * std::sin(t * 1.13f + 2);
        const float x = n.next();
        low.run(x, 62 + 26 * swell, 1.6f);
        mid.run(x, 210 + 90 * std::sin(t * 0.29f), 5);
        return low.low * swell + 0.10f * mid.band * swell;
    });
    for (int k = 0; k < 26; ++k) {
        const size_t from = static_cast<size_t>(n.range(0.2f, 24.2f) * kRateF);
        const float hz = n.range(210, 480), gain = 0.028f * n.range(0.3f, 1.0f), rise = n.range(1.5f, 4.0f);
        float ph = 0;
        for (size_t i = from; i < out.size(); ++i) {
            const float t = static_cast<float>(i - from) / kRateF;
            if (t > 0.22f) break;
            ph += hz * (1 + rise * t) / kRateF;
            out[i] += gain * std::sin(2 * kPi * ph) * std::min(1.0f, t * 220) * std::exp(-t * 24);
        }
    }
    return level(loop(std::move(out), 3), 0.5f);
}
Buffer drone() {
    Noise n(5);
    Filter rumble;
    return level(loop(make(24, [&](float t) {
        rumble.run(n.next(), 58, 2.5f);
        float x = 0;
        for (float hz : {36.75f, 37.0f, 55.125f, 58.375f, 73.625f}) x += std::sin(2 * kPi * hz * t) / (hz * 0.03f);
        return 0.5f * x * (0.7f + 0.3f * std::sin(t * 2 * kPi / 21)) + 2.2f * rumble.low;
    }), 3), 0.5f);
}
// Air going in and out of something deep. Slower than a person.
Buffer breath() {
    Noise n(6);
    Filter in, throat;
    return level(loop(make(27, [&](float t) {
        const float ph = std::fmod(t, 9.0f) / 9.0f;
        const float draw = bump(ph, 0.24f, 0.12f), give = bump(ph, 0.66f, 0.16f);
        in.run(n.next(), 95 + 90 * draw + 40 * give, 3.5f);
        throat.run(n.next(), 230 + 120 * draw, 5);
        return in.band * (0.12f + draw + 0.8f * give) + 0.22f * throat.band * draw;
    }), 1), 0.5f);
}
Buffer lineNoise() {
    Noise n(7);
    Filter f;
    float crackle = 0;
    return level(loop(make(9, [&](float t) {
        if (n.next() > 0.9996f) crackle = n.range(0.3f, 1.0f);
        crackle *= 0.96f;
        f.run(0.5f * n.next() + crackle * n.next() * 5 + 0.7f * std::sin(2 * kPi * 120 * t) + 0.3f * std::sin(2 * kPi * 360 * t), 1300, 1.2f);
        return f.band;
    }), 1), 0.4f);
}
Buffer lapping() {
    Noise n(8);
    Filter f, g;
    return level(loop(make(15, [&](float t) {
        const float w = std::pow(0.5f + 0.5f * std::sin(t * 1.9f + 1.3f * std::sin(t * 0.7f)), 3.0f);
        f.run(n.next(), 380 + 500 * w, 1.5f);
        g.run(n.next(), 900 + 700 * std::sin(t * 13 + 5 * std::sin(t * 3)), 8);
        return f.band * (0.15f + w) + 0.2f * g.band * w;
    }), 2), 0.4f);
}
// Rain on a street, and nearer: drops on the glass and on the tin of the sill.
Buffer rain() {
    const Buffer gutter = loop(recording("stream", 0), 1);  // somewhere off to the side it runs down a pipe
    Noise n(9);
    Filter far, near, glass, tin;
    float drop = 0, big = 0;
    return level(loop(make(19, [&](float t) {
        far.run(n.next(), 1500 + 250 * std::sin(t * 0.41f), 0.5f);
        near.run(n.next(), 420, 0.6f);
        if (n.next() > 0.9975f) drop = n.range(0.2f, 1.0f);
        if (n.next() > 0.99985f) big = n.range(0.5f, 1.0f);
        drop *= 0.985f;
        big *= 0.994f;
        glass.run(drop * n.next(), 2300, 1.4f);
        tin.run(big * n.next(), 760, 5);
        const float gust = 0.85f + 0.15f * std::sin(t * 0.63f + 2 * std::sin(t * 0.19f));
        return gust * (0.45f * far.band + 0.35f * near.low) + 1.3f * glass.band + 1.6f * tin.band + 0.9f * gutter[static_cast<size_t>(t * kRateF) % gutter.size()];
    }), 2), 0.45f);
}
// Neon: twice the mains, and everything above it, through a sheet of glass.
Buffer neon() {
    Noise n(10);
    Filter f, sizzle;
    float ph = 0;
    return level(loop(make(8, [&](float t) {
        ph += 120.0f / kRateF;
        const float x = ph - std::floor(ph), arc = std::exp(-x * 16) - 0.0625f + 0.7f * (std::exp(-std::abs(x - 0.5f) * 30) - 0.066f);
        f.run(arc * (0.75f + 0.25f * n.next()) * (0.85f + 0.15f * std::sin(t * 5.3f)), 2600, 0.7f);
        sizzle.run(n.next() * std::exp(-x * 7), 3400, 0.8f);
        return f.low + 0.30f * sizzle.band + 0.10f * std::sin(2 * kPi * 120 * t);
    }), 1), 0.35f);
}

// ---- the sounds that happen once

float weight(float t, float at, float rise, float fall) {  // pressing down, then letting go
    if (t < at) return 0;
    const float in = std::min(1.0f, (t - at) / rise);
    return in * in * (3 - 2 * in) * std::exp(-std::max(0.0f, t - at - rise) / fall);
}
// One long rub out of short sounds: many small windows on them, over one another, as loud as pull says.
void smear(Buffer& on, const char* name, float pitch, float grain, float gain, Noise& n, const std::function<float(float)>& pull) {
    Buffer from[3];
    for (int k = 0; k < 3; ++k) from[k] = asLoud(slowed(recording(name, k), pitch), 0.1f);
    const size_t size = static_cast<size_t>(grain * kRateF);
    const float length = static_cast<float>(on.size()) / kRateF - grain;
    for (float t = 0; t < length; t += grain * n.range(0.15f, 0.35f)) {
        const Buffer& b = from[std::min(2, static_cast<int>(n.range(0, 3)))];
        const float a = gain * pull(t) * n.range(0.6f, 1.2f);
        if (a <= 0 || b.size() <= size) continue;
        const size_t rest = std::min(b.size() - size, static_cast<size_t>(0.35f / pitch * kRateF));
        const size_t skip = std::min(rest, static_cast<size_t>(n.range(0, static_cast<float>(rest)))), at = static_cast<size_t>(t * kRateF);
        for (size_t i = 0; i < size; ++i) on[at + i] += a * b[skip + i] * (0.5f - 0.5f * std::cos(2 * kPi * static_cast<float>(i) / static_cast<float>(size)));
    }
}
// Something heavy and wet, pulled a yard through mud, with a stop in the middle.
Buffer drag(uint32_t seed) {
    Noise n(seed);
    const float slip = n.range(1.15f, 1.35f);
    const auto pull = [slip](float t) { return weight(t, 0.0f, 0.60f, 0.30f) + 0.85f * weight(t, slip, 0.55f, 0.40f); };
    Buffer out(static_cast<size_t>(3.5f * kRateF), 0.0f);
    smear(out, "water", n.range(0.55f, 0.65f), 0.08f, 1.0f, n, pull);
    smear(out, "sand", n.range(0.45f, 0.55f), 0.16f, 0.3f, n, pull);
    return asLoud(without(soften(std::move(out), 5000), 90), 0.142f);
}
// A brass wheel, dropping into its notch.
Buffer dial() {
    Noise n(131);
    Filter tick, body;
    return level(make(0.12f, [&](float t) {
        const float e = std::exp(-t * 190), late = t > 0.018f ? std::exp(-(t - 0.018f) * 130) : 0.0f;
        tick.run(n.next(), 3100, 2.2f);
        body.run(n.next(), 900, 3.0f);
        return tick.band * (0.5f * e + late) + 0.9f * body.band * late + 0.10f * late * std::sin(t * 2 * 3.14159265f * 2350);
    }), 0.4f);
}
// ---- footsteps

// A leather heel on concrete, then the sole coming down after it.
Buffer stepStone(int k) {
    Noise n(110 + k);
    Buffer out;
    lay(out, soften(slowed(recording("hard", k), n.range(0.80f, 0.92f)), 5000), 0, 1.0f);
    lay(out, soften(slowed(recording("hard", k + 1), n.range(1.10f, 1.25f)), 1900), n.range(0.085f, 0.110f), 0.30f);
    lay(out, soften(slowed(recording("sand", k), n.range(0.85f, 1.0f)), 3600), 0.02f, 0.10f);
    return asLoud(std::move(out), 0.088f);
}
// The same shoe on boards: lower, and the floor answers.
Buffer stepWood(int k) {
    Noise n(100 + k);
    const float tone = n.range(0.92f, 1.08f);
    Buffer dry, out;
    lay(dry, soften(slowed(recording("hard", k), 0.74f * tone), 3200), 0, 1.0f);
    lay(dry, soften(slowed(recording("hard", k + 1), 0.92f * tone), 1300), n.range(0.090f, 0.115f), 0.38f);
    dry.resize(dry.size() + static_cast<size_t>(0.15f * kRateF), 0.0f);
    Filter a, b;
    Buffer floor(dry.size());
    for (size_t i = 0; i < dry.size(); ++i) {
        a.run(dry[i], 98 * tone, 6);
        b.run(dry[i], 187 * tone, 7);
        floor[i] = a.band + 0.6f * b.band;
    }
    lay(out, dry, 0, 1.0f);
    lay(out, floor, 0, 0.55f);
    return asLoud(std::move(out), 0.088f);
}
// A finger of silt over stone.
Buffer stepSilt(int k) {
    Noise n(60 + k);
    const float tone = n.range(0.86f, 0.98f);
    Buffer out;
    lay(out, soften(slowed(recording("sole", k), tone), 5000), 0, 1.0f);
    lay(out, soften(slowed(recording("hard", k), 0.80f * tone), 3000), 0.004f, 0.45f);
    lay(out, soften(slowed(recording("sole", k + 1), 1.1f * tone), 4000), n.range(0.085f, 0.110f), 0.45f);
    lay(out, soften(slowed(recording("earth", k, 5), 0.9f * tone), 5500), 0.02f, 0.30f);
    lay(out, soften(slowed(recording("sand", k), tone), 2800), 0.03f, 0.10f, 0.02f);
    return asLoud(std::move(out), 0.082f);
}
// Mud and wet grass: the boot goes in, and then it has to come out again.
Buffer stepMud(int k) {
    Noise n(50 + k);
    const float tone = n.range(0.86f, 0.98f);
    Buffer out;
    lay(out, soften(without(slowed(recording("earth", k, 5), tone), 90), 9000), 0, 1.0f, 0, 0.20f);
    lay(out, soften(slowed(recording("sole", k), 0.95f * tone), 6000), 0, 0.8f);
    lay(out, slowed(without(recording("snow", k), 200), n.range(0.80f, 0.92f)), 0.01f, 0.08f);
    lay(out, slowed(recording("water", k + k / 3), n.range(0.78f, 0.95f)), n.range(0.09f, 0.13f), 0.09f, 0, 0.10f);
    return asLoud(std::move(out), 0.082f);
}
Buffer splash(int k) {
    Noise n(70 + k);
    Buffer out;
    lay(out, soften(slowed(recording("water", k + k / 3), n.range(0.86f, 1.02f)), 5000), 0, 1.0f, 0.03f, 0.30f);
    lay(out, soften(slowed(recording("earth", k, 5), 0.75f), 1200), 0.0f, 0.30f);
    return asLoud(std::move(out), 0.090f);
}

// ---- and the rest of it

Buffer drip(uint32_t seed) {  // the drop lands, and then the bubble it took down with it rings
    Noise n(seed);
    Filter hit;
    const float base = n.range(620, 1150), late = n.range(0.035f, 0.060f);
    float a = 0, b = 0;
    return asLoud(make(0.4f, [&, base, late](float t) {
        hit.run(n.next() * std::exp(-t * 420), 3200, 0.9f);
        float x = 1.1f * hit.band;
        a += 2 * kPi * base * (1 + 5 * t) / kRateF;
        x += 0.35f * std::sin(a) * std::exp(-t * 95) * std::min(1.0f, t * 900);
        if (const float u = t - late; u > 0) {
            b += 2 * kPi * base * 1.35f * (1 + 9 * u) / kRateF;
            x += std::sin(b) * std::exp(-u * 62) * std::min(1.0f, u * 700);
        }
        return x;
    }), 0.105f);
}
// The dam, taking the weight.
Buffer groan(uint32_t seed) {
    Noise n(seed);
    Filter a, b, c;
    float ph = 0;
    const float base = n.range(38, 48);
    Buffer out = level(make(6, [&, base](float t) {
        const float e = std::min(1.0f, t / 1.6f) * std::min(1.0f, (6 - t) / 2.6f) * (0.7f + 0.3f * std::sin(t * 2.3f + 2 * std::sin(t * 1.1f)));
        ph += base * (1 + 0.10f * std::sin(t * 0.8f) + 0.04f * std::sin(t * 7.1f) + 0.25f * n.next()) / kRateF;
        const float rub = 2 * (ph - std::floor(ph)) - 1 + 0.9f * n.next();
        a.run(rub, 96, 4);
        b.run(rub, 211, 5);
        c.run(rub, 390, 5);
        return e * (a.band + 0.6f * b.band + 0.25f * c.band);
    }), 0.5f);
    const int k = static_cast<int>(seed);
    lay(out, soften(slowed(recording("door", k), 0.17f), 800), 0.7f, 1.3f, 0.8f, 2.2f);  // steel and concrete, moving a hair
    lay(out, soften(slowed(recording("door", k + 1), 0.21f), 700), 2.4f, 0.8f, 0.6f, 1.6f);
    out.resize(static_cast<size_t>(6.5f * kRateF));
    return asLoud(std::move(out), 0.137f);
}
// The switch of the flashlight.
Buffer click() {
    Buffer out;
    lay(out, soften(slowed(recording("latch", 2), 0.85f), 6500), 0, 1.0f, 0, 0.05f);
    return asLoud(std::move(out), 0.050f);
}
Buffer page(int k) {
    Buffer out;
    lay(out, soften(slowed(recording("page", k), k == 2 ? 0.62f : 0.88f), 7500), 0, 1.0f);
    lay(out, soften(slowed(recording("cloth", k), 1.2f), 2600), 0.03f, 0.18f);
    return asLoud(std::move(out), 0.060f);
}
Buffer pencil() {
    Noise n(33);
    Filter f;
    return level(make(0.95f, [&](float t) {
        const float stroke = std::pow(std::abs(std::sin(t * 21 + 2 * std::sin(t * 7))), 1.4f);
        f.run(n.next(), 2300 + 900 * stroke, 1.3f);
        return f.band * stroke * std::min(1.0f, t * 30) * std::min(1.0f, (0.95f - t) * 8);
    }), 0.16f);
}
// A hand-cranked bell: two gongs and a clapper that is not quite even.
Buffer ringing() {
    Buffer out(static_cast<size_t>(3.1f * kRateF), 0.0f);
    Noise n(34);
    const float partial[5] = {1.0f, 2.02f, 2.74f, 4.15f, 5.43f}, amount[5] = {1.0f, 0.55f, 0.42f, 0.25f, 0.14f}, decay[5] = {5.5f, 8, 11, 17, 24};
    int k = 0;
    for (float at = 0; at < 1.75f; at += n.range(0.043f, 0.050f), ++k) {
        const float base = k % 2 ? 1245.0f : 1046.0f, hit = n.range(0.7f, 1.0f);
        const size_t from = static_cast<size_t>(at * kRateF);
        for (size_t i = from; i < out.size(); ++i) {
            const float t = static_cast<float>(i - from) / kRateF;
            if (t > 1.2f) break;
            float x = 0;
            for (int p = 0; p < 5; ++p) x += amount[p] * std::sin(2 * kPi * base * partial[p] * t) * std::exp(-t * decay[p]);
            out[i] += hit * x;
        }
    }
    Filter box;  // it hangs in a leather case
    for (float& x : out) {
        box.run(x, 3300, 0.8f);
        x = box.low;
    }
    return level(out, 0.6f);
}
// The desk telephone: two brass gongs, a clapper that keeps time, and a desk to stand on.
Buffer bell() {
    Buffer out(static_cast<size_t>(2.7f * kRateF), 0.0f);
    Noise n(35);
    const float partial[5] = {1.0f, 1.51f, 2.63f, 3.92f, 5.2f}, amount[5] = {1.0f, 0.35f, 0.40f, 0.16f, 0.07f}, decay[5] = {4.2f, 6, 9, 15, 24};
    int k = 0;
    for (float at = 0; at < 1.55f; at += n.range(0.0485f, 0.0515f), ++k) {
        const float base = k % 2 ? 1397.0f : 1109.0f, hit = n.range(0.85f, 1.0f);
        const size_t from = static_cast<size_t>(at * kRateF);
        for (size_t i = from; i < out.size(); ++i) {
            const float t = static_cast<float>(i - from) / kRateF;
            if (t > 1.1f) break;
            float x = 0;
            for (int p = 0; p < 5; ++p) x += amount[p] * std::sin(2 * kPi * base * partial[p] * t) * std::exp(-t * decay[p]);
            out[i] += hit * x * std::min(1.0f, t * 1200) + 0.5f * hit * std::sin(2 * kPi * 215 * t) * std::exp(-t * 55);
        }
    }
    Filter shell;
    for (float& x : out) {
        shell.run(x, 3800, 0.7f);
        x = shell.low;
    }
    return level(out, 0.55f);
}
// Tires on a wet street, three floors down.
Buffer car() {
    Noise n(42);
    Filter hiss, spray;
    const Buffer motor = soften(slowed(recording("motor", 0), 1.15f), 420);
    return asLoud(make(7.5f, [&](float t) {
        const float e = std::pow(bump(t, 3.4f, 1.5f), 1.3f) * std::min(1.0f, t) * std::min(1.0f, 7.5f - t), pass = glm::smoothstep(2.9f, 4.1f, t);
        hiss.run(n.next(), 900 - 330 * pass + 500 * e, 0.6f);
        spray.run(n.next(), 3300 - 1100 * pass, 0.7f);
        return e * (hiss.band + 0.30f * e * spray.band) + 3.2f * std::pow(e, 0.7f) * motor[static_cast<size_t>(t * kRateF) % motor.size()];
    }), 0.092f);
}
Buffer pipe(uint32_t seed) {  // the heat coming up
    Noise n(seed);
    Buffer out;
    float at = 0.02f;
    for (int k = 0; k < 5; ++k, at += n.range(0.16f, 0.75f)) {
        const float gain = n.range(0.25f, 1.0f), tone = n.range(0.97f, 1.03f);
        lay(out, soften(slowed(recording("iron", 2), 0.30f * tone), 1500), at, gain, 0, 0.16f);
        lay(out, soften(slowed(recording("iron", 0), 0.62f * tone), 2600), at, 0.5f * gain, 0, 0.05f);
    }
    return asLoud(std::move(out), 0.110f);
}
Buffer glass() {
    return level(make(0.8f, [&](float t) {
        float x = 0;
        for (float hz : {1870.0f, 3120.0f, 4730.0f}) {  // the bottle, and the glass beside it
            x += 1870 / hz * std::sin(2 * kPi * hz * t) * std::exp(-t * 11);
            if (t > 0.13f) x += 700 / hz * std::sin(2 * kPi * hz * 1.02f * (t - 0.13f)) * std::exp(-(t - 0.13f) * 14);
        }
        return x * std::min(1.0f, t * 800);
    }), 0.22f);
}
// Runners that want soap, and the stop.
Buffer drawer() {
    Buffer out;
    lay(out, soften(slowed(recording("door", 1), 1.12f), 4200), 0, 0.9f, 0.02f, 0.45f);
    lay(out, soften(slowed(recording("cloth", 0), 0.7f), 1500), 0.02f, 0.5f, 0.05f);
    lay(out, soften(slowed(recording("shut", 0), 0.95f), 3200), 0.50f, 0.8f);
    return asLoud(std::move(out), 0.080f);
}
Buffer signOff() {  // a relay somewhere, and then the tubes letting go
    Noise n(44);
    Filter f;
    float ph = 0;
    return level(make(1.4f, [&](float t) {
        ph += 120.0f / kRateF;
        const float buzz = t < 0.5f ? (std::sin(t * 90) > 0.2f ? 1.0f : 0.2f) * (0.5f - t) * 2 : 0.0f;
        f.run(std::exp(-(ph - std::floor(ph)) * 8) * buzz + 0.9f * n.next() * (std::exp(-t * 70) + (t > 0.5f ? std::exp(-(t - 0.5f) * 60) : 0.0f)), 1100, 1.1f);
        return f.band + 0.7f * std::sin(2 * kPi * 82 * t) * (t > 0.5f ? std::exp(-(t - 0.5f) * 14) : 0.0f);
    }), 0.4f);
}
// A little brass bell on a spring over a door.
Buffer shopBell() {
    Buffer out(static_cast<size_t>(2.4f * kRateF), 0.0f);
    const float hits[][2] = {{0.02f, 1.0f}, {0.13f, 0.55f}, {0.21f, 0.8f}, {0.36f, 0.45f}, {0.47f, 0.35f}, {0.66f, 0.25f}, {0.80f, 0.14f}};
    for (const auto& h : hits)
        for (size_t i = static_cast<size_t>(h[0] * kRateF); i < out.size(); ++i) {
            const float t = static_cast<float>(i) / kRateF - h[0];
            if (t > 1.5f) break;
            out[i] += h[1] * std::min(1.0f, t * 900) * (std::sin(2 * kPi * 2210 * t) * std::exp(-t * 4.5f) + 0.45f * std::sin(2 * kPi * 3390 * t) * std::exp(-t * 7) + 0.25f * std::sin(2 * kPi * 5170 * t) * std::exp(-t * 13));
        }
    return level(soften(out, 4800), 0.22f);
}
Buffer china(int k) {  // a mug, put down where it always goes
    Buffer out;
    lay(out, soften(slowed(recording("china", k), 0.92f), 7000), 0, 1.0f, 0, 0.16f);
    lay(out, soften(slowed(recording("china", k + 1), 1.1f), 6000), 0.06f, 0.28f, 0, 0.10f);
    lay(out, soften(slowed(recording("shut", 1), 1.5f), 500), 0, 0.07f);
    const float tone = 1 + 0.05f * static_cast<float>(k);
    lay(out, make(0.3f, [tone](float t) {
        float x = 0;
        for (float hz : {1480.0f, 2630.0f, 3900.0f, 5350.0f}) x += std::sin(2 * kPi * hz * tone * t) * std::exp(-t * hz * 0.018f);
        return 0.05f * x * std::min(1.0f, t * 2500);
    }), 0.003f, 1.0f);
    return asLoud(std::move(out), 0.080f);
}
Buffer pour() {  // the note climbs as the mug fills
    const Buffer water = slowed(recording("stream", 0), 0.86f);
    Noise n(58);
    Filter a, b;
    float wobble = 0;
    return asLoud(make(2.3f, [&](float t) {
        const float u = std::min(1.0f, t / 2.0f), e = std::min(1.0f, t * 9) * glm::smoothstep(2.15f, 1.85f, t);
        wobble += 0.004f * (n.next() - 0.02f * wobble);
        const float x = water[static_cast<size_t>((t + 1.0f) * kRateF)];
        a.run(x, 420 + 700 * u * u + 90 * wobble, 4);
        b.run(x, 1250 + 800 * u, 2);
        return e * (0.45f * x + 1.3f * a.band + 0.5f * b.band);
    }), 0.077f);
}
// The needle in the last groove, round and round, until something in the works gives up.
Buffer runOut() {
    Noise n(59);
    Filter f, low;
    return level(make(9.0f, [&](float t) {
        const float turn = std::fmod(t, 60.0f / 45.0f);
        float x = 0.05f * n.next() + (n.next() > 0.9994f ? n.range(-0.5f, 0.5f) : 0.0f);
        if (t < 7.2f) x += n.next() * (weight(turn, 0.10f, 0.002f, 0.004f) + 0.5f * weight(turn, 0.16f, 0.002f, 0.003f)) * 1.6f;
        else x = 0;
        f.run(x, 1500, 0.7f);
        low.run(n.next(), 150, 3);
        return f.band + 2.4f * low.low * (weight(t, 7.25f, 0.006f, 0.05f) + 0.6f * weight(t, 7.9f, 0.006f, 0.04f));
    }), 0.30f);
}
// Something slow for people who have gone home. Four bars, four bars, and a bridge, on a steel guitar.
Buffer jukebox() {
    constexpr float kBeat = 0.335f;  // an eighth; twelve to the bar
    struct Note { float at, len; int key; };
    const auto hz = [](float key) { return 440.0f * std::exp2((key - 69) / 12); };
    static const int chords[24][4] = {{48, 60, 64, 67}, {45, 60, 64, 69}, {41, 60, 65, 69}, {43, 59, 62, 67}, {48, 60, 64, 67}, {45, 60, 64, 69}, {41, 60, 65, 69}, {43, 59, 65, 67},
                                      {48, 60, 64, 67}, {45, 60, 64, 69}, {41, 60, 65, 69}, {43, 59, 62, 67}, {48, 60, 64, 67}, {45, 60, 64, 69}, {41, 60, 65, 69}, {43, 59, 65, 67},
                                      {41, 60, 65, 69}, {41, 60, 65, 68}, {48, 60, 64, 67}, {45, 61, 64, 67}, {38, 60, 65, 69}, {43, 59, 65, 67}, {48, 60, 64, 67}, {43, 59, 65, 67}};
    static const Note tune[] = {
        {0, 5, 76}, {5, 1, 74}, {6, 4, 72}, {10, 2, 69}, {12, 3, 69}, {15, 3, 72}, {18, 5, 71}, {23, 1, 67}, {24, 5, 76}, {29, 1, 77}, {30, 4, 79}, {34, 2, 76}, {36, 3, 74}, {39, 3, 72}, {42, 6, 74},
        {48, 5, 76}, {53, 1, 74}, {54, 4, 72}, {58, 2, 69}, {60, 3, 69}, {63, 3, 72}, {66, 5, 74}, {71, 1, 76}, {72, 6, 72}, {78, 3, 69}, {81, 3, 67}, {84, 3, 65}, {87, 3, 69}, {90, 6, 71},
        {96, 4, 72}, {100, 2, 69}, {102, 4, 72}, {106, 2, 68}, {108, 5, 67}, {113, 1, 72}, {114, 5, 76}, {119, 1, 73}, {120, 4, 74}, {124, 2, 77}, {126, 4, 71}, {130, 2, 74}, {132, 8, 72}, {141, 3, 67}};
    const float length = 144 * kBeat;
    const size_t n = static_cast<size_t>(length * kRateF);
    Buffer out(n, 0.0f);
    const auto lay = [&](float at, float seconds, const std::function<float(float)>& f) {
        const size_t from = static_cast<size_t>(at * kRateF), count = static_cast<size_t>(seconds * kRateF);
        for (size_t i = 0; i < count; ++i) out[(from + i) % n] += f(static_cast<float>(i) / kRateF);  // what rings over the end is heard at the start
    };
    Noise noise(60);
    Filter brush;
    for (int k = 0; k < 24; ++k) {
        const float at = static_cast<float>(k) * 6 * kBeat;
        const float bass = hz(static_cast<float>(chords[k][0] - 12 < 28 ? chords[k][0] : chords[k][0] - 12));
        lay(at, 1.5f, [&](float t) { return 0.34f * std::min(1.0f, t * 200) * std::exp(-t * 2.4f) * (std::sin(2 * kPi * bass * t) + 0.35f * std::sin(4 * kPi * bass * t) * std::exp(-t * 5)); });
        for (int e = 0; e < 6; ++e) {  // piano, in threes
            const float soft = e % 3 == 0 ? 1.0f : 0.62f;
            for (int c = 1; c < 4; ++c) {
                const float f = hz(static_cast<float>(chords[k][c]));
                lay(at + static_cast<float>(e) * kBeat + 0.004f * static_cast<float>(c), 0.75f, [&](float t) {
                    return 0.075f * soft * std::min(1.0f, t * 350) * std::exp(-t * 5.5f) * (std::sin(2 * kPi * f * t) + 0.45f * std::sin(4 * kPi * f * t) * std::exp(-t * 4) + 0.18f * std::sin(6.01f * kPi * f * t) * std::exp(-t * 9));
                });
            }
        }
        lay(at + 3 * kBeat, 0.30f, [&](float t) { brush.run(noise.next(), 2600, 0.8f); return 0.16f * brush.band * std::min(1.0f, t * 120) * std::exp(-t * 14); });
    }
    float before = 0;
    for (const Note& note : tune) {
        const float to = hz(static_cast<float>(note.key)), from = before > 0 && note.len < 6 ? before : to * 0.944f, seconds = note.len * kBeat;
        float ph = 0;
        lay(note.at * kBeat, seconds + 0.25f, [&](float t) {  // it slides to every note, and shakes when it gets there
            const float slide = 1 - std::exp(-t * 16), f = (from + (to - from) * slide) * (1 + 0.006f * std::sin(2 * kPi * 5.4f * t) * std::min(1.0f, t * 2));
            ph += 2 * kPi * f / kRateF;
            return 0.20f * std::min(1.0f, t * 30) * std::exp(-t * 0.8f) * std::min(1.0f, std::max(0.0f, (seconds + 0.25f - t) * 5)) * (std::sin(ph) + 0.30f * std::sin(2 * ph) + 0.16f * std::sin(3 * ph));
        });
        before = to;
    }
    // Through a warped record and a twelve inch speaker.
    Filter low, high, box;
    Buffer heard(n);
    float dust = 0;
    for (size_t i = 0; i < n; ++i) {
        const float t = static_cast<float>(i) / kRateF, wow = 34 * (1 + std::sin(2 * kPi * std::round(length * 0.75f) / length * t));
        const float at = static_cast<float>(i) - wow, whole = std::floor(at), part = at - whole;
        const size_t a = static_cast<size_t>(static_cast<long>(whole) + static_cast<long>(n)) % n;
        if (noise.next() > 0.99985f) dust = noise.range(0.1f, 0.5f);
        dust *= 0.90f;
        const float x = out[a] * (1 - part) + out[(a + 1) % n] * part + 0.004f * noise.next() + dust * 0.35f * noise.next();
        high.run(std::tanh(1.5f * x), 150, 0.8f);
        low.run(high.high, 3100, 0.8f);
        box.run(low.low, 420, 1.6f);
        heard[i] = low.low + 0.5f * box.band;
    }
    float most = 1e-6f;
    for (float x : heard) most = std::max(most, std::abs(x));
    for (float& x : heard) x *= 0.45f / most;
    return heard;
}
// Fat on hot iron, and the icebox under everything.
Buffer grill() {
    Noise n(61);
    Filter hiss, spit, hum;
    float pop = 0, ph = 0;
    return level(loop(make(17, [&](float t) {
        if (n.next() > 0.9990f) pop = n.range(0.2f, 1.0f);
        pop *= 0.975f;
        hiss.run(n.next(), 3300 + 300 * std::sin(t * 0.7f), 0.6f);
        spit.run(pop * n.next(), 2500, 1.1f);
        ph += 60.0f / kRateF;
        hum.run(std::sin(2 * kPi * ph) + 0.5f * std::sin(4 * kPi * ph) + 0.25f * std::sin(6 * kPi * ph), 180, 0.8f);
        return (0.16f + 0.05f * std::sin(t * 1.3f)) * hiss.band + 0.42f * spit.band + 0.30f * hum.low;
    }), 2), 0.4f);
}
// A flathead eight, idling eight seconds, and then the key.
Buffer engine() {
    Noise n(48);
    Filter pipe, body, rattle, fan;
    const Buffer motor = recording("motor", 0);
    float ph = 0, hz = 34, hit = 0;
    int last = -1;
    return asLoud(soften(make(9.6f, [&](float t) {
        const float off = std::max(0.0f, t - 8.0f);
        hz = off > 0 ? 34 * std::exp(-off * 1.9f) : 34 + 1.1f * std::sin(t * 2.1f) + 0.7f * std::sin(t * 5.3f);
        ph += hz * (1 + 0.5f * n.next()) / kRateF;
        const int beat = static_cast<int>(ph);
        if (beat != last) last = beat, hit = (beat % 8 == 3 ? 0.50f : 1.0f) * n.range(0.65f, 1.15f);  // one of them is tired
        const float x = ph - std::floor(ph), puff = hit * std::exp(-x * 6) * std::min(1.0f, x * 30), hiss = n.next();
        pipe.run(puff * (0.5f + 0.9f * hiss), 92, 1.1f);
        body.run(puff * hiss, 240, 0.8f);
        rattle.run((0.25f + puff) * hiss, 1100, 0.8f);
        fan.run(n.next(), 420, 0.7f);
        const float gone = off > 0 ? std::exp(-std::max(0.0f, off - 0.75f) * 9) : 1.0f, turning = std::min(1.0f, hz / 34);
        const float under = motor[static_cast<size_t>(t * kRateF) % motor.size()] * turning * (0.55f + 0.9f * puff);
        return (2.2f * pipe.low + 1.3f * body.band + 0.16f * rattle.band + 0.10f * turning * fan.band + 2.4f * under) * std::min(1.0f, t / 0.9f) * gone;
    }), 2400), 0.056f);
}
Buffer tick(uint32_t seed) {  // hot iron, thinking it over
    Noise n(seed);
    Buffer out;
    lay(out, soften(slowed(recording("iron", 0), n.range(1.25f, 1.7f)), 4200), 0, 1.0f, 0, 0.012f);
    lay(out, soften(slowed(recording("iron", 2), n.range(1.3f, 1.8f)), 3600), 0, 0.30f, 0, 0.030f);
    return asLoud(std::move(out), 0.034f);
}
// Out of a Plymouth: the handle, the hinge, and a hundred pounds of door.
Buffer carDoor() {
    Buffer out;
    lay(out, soften(slowed(recording("iron", 0), 0.90f), 5200), 0, 0.55f);
    lay(out, soften(slowed(recording("door", 2), 0.55f), 2600), 0.12f, 0.50f, 0.10f, 0.6f);
    lay(out, soften(slowed(recording("shut", 0), 0.66f), 2600), 1.50f, 1.0f);
    lay(out, soften(slowed(recording("shut", 1), 0.60f), 420), 1.505f, 1.5f);
    lay(out, soften(slowed(recording("iron", 1), 0.62f), 3400), 1.51f, 0.40f, 0, 0.12f);
    return asLoud(std::move(out), 0.115f);
}
// A wooden door: the latch, old hinges, and the frame taking it back.
Buffer door() {
    Buffer out;
    lay(out, soften(slowed(recording("latch", 1), 0.75f), 4500), 0, 0.45f, 0, 0.12f);
    lay(out, soften(slowed(recording("door", 1), 0.62f), 7000), 0.08f, 1.0f, 0.03f);
    lay(out, soften(slowed(recording("shut", 0), 0.82f), 5000), 1.95f, 0.65f);
    lay(out, soften(slowed(recording("shut", 1), 0.80f), 1800), 1.955f, 0.7f);
    return asLoud(std::move(out), 0.100f);
}
// The iron one on the dam. It has rusted where it stood.
Buffer ironDoor() {
    Buffer out;
    lay(out, soften(slowed(recording("iron", 1), 0.55f), 4500), 0, 0.7f);
    lay(out, soften(slowed(recording("door", 0), 0.36f), 2600), 0.15f, 1.0f, 0.15f);
    lay(out, soften(slowed(recording("iron", 2), 0.24f), 1700), 0.35f, 0.16f, 0.5f, 1.3f);
    lay(out, soften(slowed(recording("shut", 1), 0.42f), 700), 2.45f, 1.3f);
    lay(out, soften(slowed(recording("iron", 1), 0.45f), 3200), 2.45f, 0.65f);
    return asLoud(std::move(out), 0.100f);
}
Buffer keys(int k) {  // one key, coming off a brass hook
    Buffer out;
    lay(out, soften(slowed(recording("keys", 0), k ? 0.92f : 1.05f), 8000), 0, 1.0f, 0, 0.30f);
    lay(out, soften(slowed(recording("keys", 1 + k), 1.0f), 9000), 0.10f, 0.30f, 0.02f, 0.18f);
    return asLoud(std::move(out), 0.050f);
}
Buffer lock(bool turns) {  // in, and then either round or not
    Buffer out;
    lay(out, soften(slowed(recording("keys", 2), 0.9f), 5500), 0, 0.30f, 0.01f, 0.10f);
    lay(out, soften(slowed(recording("latch", 0), 0.75f), 5000), 0.13f, 0.55f);
    if (turns) {
        lay(out, soften(slowed(recording("latch", 1), 0.62f), 4200), 0.45f, 1.0f);
        lay(out, soften(slowed(recording("shut", 1), 1.15f), 900), 0.56f, 0.9f, 0, 0.12f);
    } else {
        for (float at : {0.42f, 0.55f, 0.66f}) lay(out, soften(slowed(recording("iron", 0), 0.80f + 0.5f * (at - 0.4f)), 4200), at, 0.6f, 0, 0.05f);
    }
    return asLoud(std::move(out), turns ? 0.075f : 0.085f);
}
// Bakelite, on a steel cradle with a spring in it.
Buffer handset(bool down) {
    Buffer out;
    if (down) lay(out, soften(slowed(recording("shut", 2), 1.7f), 2600), 0, 0.9f, 0, 0.10f);
    lay(out, soften(slowed(recording("latch", 0), down ? 0.62f : 0.78f), 5200), down ? 0.012f : 0.0f, 0.7f);
    lay(out, soften(slowed(recording("china", 2), 0.50f), 1800), down ? 0.0f : 0.05f, 0.5f, 0, 0.06f);
    lay(out, soften(slowed(recording("latch", 2), down ? 0.6f : 0.8f), 4200), down ? 0.09f : 0.11f, 0.35f, 0, 0.08f);
    return asLoud(std::move(out), 0.080f);
}
// A child, a long way down. Built from breath and a throat, because nobody recorded one.
Buffer laugh() {
    Noise n(36);
    Filter f1, f2, f3, air, dull;
    float ph = 0;
    struct Puff { float at, len, pitch, gain; };
    const Puff puffs[] = {{0.05f, 0.13f, 455, 0.75f}, {0.25f, 0.12f, 500, 1.0f}, {0.43f, 0.11f, 478, 0.95f}, {0.60f, 0.11f, 450, 0.85f},
                          {0.77f, 0.10f, 425, 0.65f}, {0.95f, 0.12f, 400, 0.45f}, {1.62f, 0.14f, 470, 0.55f}, {1.83f, 0.20f, 430, 0.5f}};
    Buffer dry = make(5.2f, [&](float t) {
        float e = 0, hz = 440;
        for (const Puff& p : puffs)
            if (t > p.at && t < p.at + p.len + 0.12f) {
                const float x = (t - p.at) / p.len;
                e = p.gain * std::min(1.0f, x * 5) * std::exp(-std::max(0.0f, x - 0.5f) * 3.6f);
                hz = p.pitch * (1.07f - 0.13f * x) * (1 + 0.012f * std::sin(t * 41));
            }
        ph += hz / kRateF;
        const float saw = 2 * (ph - std::floor(ph)) - 1;
        const float src = 0.75f * saw + 0.35f * n.next();
        f1.run(src, 930, 5);
        f2.run(src, 1650, 7);
        f3.run(src, 3500, 8);
        const float gasp = 0.5f * bump(t, 1.34f, 0.10f);
        air.run(n.next(), 2100, 1.6f);
        dull.run(e * (f1.band + 0.75f * f2.band + 0.35f * f3.band) + 0.25f * air.band * (gasp + 0.4f * e), 3600, 0.7f);
        return dull.low;
    });
    // Round and round the stones on its way up.
    Buffer out = dry;
    const int delay[4] = {1409, 1777, 2269, 2917};
    for (int k = 0; k < 4; ++k) {
        Buffer line(static_cast<size_t>(delay[k]), 0.0f);
        float lp = 0;
        for (size_t s = 0; s < dry.size(); ++s) {
            float& cell = line[s % line.size()];
            const float heard = cell;
            lp += 0.30f * (heard - lp);
            cell = dry[s] + 0.83f * lp;
            out[s] += 0.30f * heard;
        }
    }
    return level(out, 0.75f);
}
Buffer chalk(uint32_t seed) {  // one stroke or two, and the tap before it
    Noise n(seed);
    Filter tap, scrape, body;
    const float long_ = n.range(0.13f, 0.19f), hz = n.range(1900, 2700);
    return level(make(0.24f, [&, long_, hz](float t) {
        const float hit = std::exp(-t * 170) * std::min(1.0f, t * 3000), u = (t - 0.02f) / long_;
        const float drag = u > 0 && u < 1 ? std::pow(std::sin(kPi * u), 0.6f) * (0.65f + 0.35f * std::sin(t * 610)) : 0.0f;
        const float x = n.next();
        tap.run(x, 780, 3);
        scrape.run(x, hz + 500 * u, 2.2f);
        body.run(x, 430, 2);
        return 2.4f * hit * tap.band + drag * (0.55f * scrape.band + 0.30f * body.band);
    }), 0.34f);
}
Buffer lid() {  // a wooden lid going up on an iron hinge, and leaning back
    Buffer out;
    lay(out, soften(slowed(recording("shut", 2), 1.2f), 2600), 0, 0.35f, 0, 0.08f);
    lay(out, soften(slowed(recording("door", 2), 0.80f), 3600), 0.02f, 0.9f, 0.03f);
    lay(out, soften(slowed(recording("shut", 1), 1.05f), 2600), 0.72f, 0.65f);
    return asLoud(std::move(out), 0.100f);
}
// A bell a long way down. Only the bottom of it gets here.
Buffer deepBell() {
    Noise n(152);
    Filter mud, dull;
    const float partial[7] = {0.5f, 1.0f, 1.19f, 1.5f, 2.0f, 2.74f, 3.76f}, amount[7] = {0.9f, 1.0f, 0.55f, 0.35f, 0.45f, 0.20f, 0.10f}, decay[7] = {0.30f, 0.42f, 0.55f, 0.8f, 0.9f, 1.6f, 2.4f};
    return level(make(9, [&](float t) {
        float x = 0;
        for (int p = 0; p < 7; ++p) x += amount[p] * std::sin(2 * kPi * 98.0f * partial[p] * t * (1 + 0.0009f * std::sin(t * 3 + static_cast<float>(p)))) * std::exp(-t * decay[p]);
        mud.run(n.next(), 70, 2);
        dull.run(x * std::min(1.0f, t * 60) + 2.5f * mud.low * std::exp(-t * 1.7f), 520, 0.7f);
        return dull.low;
    }), 0.62f);
}
// A bronze bell, right overhead. The tongue first, then the metal, and at the end only the hum of it.
Buffer church() {
    Noise n(154);
    Filter tongue, shell;
    const float partial[10] = {0.5f, 1.0f, 1.19f, 1.5f, 2.0f, 2.51f, 2.66f, 3.01f, 4.17f, 5.43f}, amount[10] = {0.62f, 0.50f, 0.62f, 0.20f, 0.75f, 0.24f, 0.22f, 0.30f, 0.20f, 0.13f},
                decay[10] = {0.28f, 0.52f, 0.60f, 1.1f, 0.95f, 1.9f, 2.2f, 2.6f, 4.2f, 6.5f};
    return level(make(12, [&](float t) {
        float x = 0;
        for (int p = 0; p < 10; ++p) {  // no bell is quite round, so every note in it is two
            const float f = 2 * kPi * 372.0f * partial[p] * t, apart = 0.0011f + 0.0006f * static_cast<float>(p % 3);
            x += amount[p] * (0.62f * std::sin(f * (1 - apart)) + 0.38f * std::sin(f * (1 + apart) + 0.7f)) * std::exp(-t * decay[p]);
        }
        const float hit = n.next() * std::exp(-t * 85);
        tongue.run(hit, 1850, 1.6f);
        shell.run(hit, 520, 2.5f);
        for (int p = 0; p < 7; ++p) {  // the clang, before the note settles
            const float up = 6.8f + 1.37f * static_cast<float>(p) + 0.11f * static_cast<float>(p * p);
            x += 0.16f * std::sin(2 * kPi * 372.0f * up * t + static_cast<float>(p)) * std::exp(-t * (5.0f + 2.2f * static_cast<float>(p)));
        }
        return (x * std::min(1.0f, t * 1500) + 1.3f * tongue.band + 0.9f * shell.band) * std::min(1.0f, (12 - t) / 3.0f);
    }), 0.72f);
}
// A motor siren on the dam, a long way up in the fog: it takes its time to get there, and longer to come down.
Buffer siren() {
    Noise n(175);
    Filter fog, horn;
    float a = 0, b = 0;
    const float length = 17;
    Buffer dry = make(length, [&](float t) {
        const float up = 1 - std::exp(-t * 0.75f), down = std::exp(-std::max(0.0f, t - 9.0f) * 0.42f), hz = 520 * up * down;
        a = std::fmod(a + hz / kRateF, 1.0f), b = std::fmod(b + hz * 1.2f / kRateF, 1.0f);  // two rows of holes in the drum
        const float tone = std::tanh(3 * std::sin(2 * kPi * a)) + 0.75f * std::tanh(3 * std::sin(2 * kPi * b)) + 0.05f * n.next();
        horn.run(tone, 900, 0.6f);
        const float reach = 2800 + 700 * std::sin(t * 0.9f);  // the wind takes some of it
        fog.run(horn.band + 0.25f * tone, reach, 0.7f);
        return fog.low * std::min(1.0f, hz / 190) * (0.86f + 0.14f * std::sin(t * 1.7f + 1));
    });
    Buffer out(dry);  // the other side of the valley says it again
    for (const auto& [late, much] : {std::pair{0.43f, 0.45f}, std::pair{0.97f, 0.34f}, std::pair{1.61f, 0.20f}}) {
        const size_t by = static_cast<size_t>(late * kRateF);
        for (size_t i = by; i < out.size(); ++i) out[i] += much * dry[i - by];
    }
    return asLoud(std::move(out), 0.27f);
}
// Wood or hemp with weight on it, letting go a little at a time.
Buffer strain(uint32_t seed, float length, float from, float to, float body, float fuzz) {
    Noise n(seed);
    Filter a, b, c;
    float ph = 0, held = 0;
    return level(make(length, [&, length, from, to, body, fuzz](float t) {
        const float u = t / length, e = std::pow(std::sin(kPi * std::min(1.0f, u * 1.02f)), 0.8f) * (0.55f + 0.45f * std::sin(u * 13 + static_cast<float>(seed)));
        ph += (from + (to - from) * u) * (1 + 0.25f * std::sin(u * 21 + 2)) / kRateF;
        if (ph >= 1) ph -= 1, held = 0.5f + 0.5f * std::abs(n.next());
        const float slip = held * std::exp(-ph * 26) + fuzz * 0.25f * n.next();
        a.run(slip, body, 7);
        b.run(slip, body * 1.9f, 9);
        c.run(slip, body * 3.3f, 8);
        return std::max(0.0f, e) * (a.band + 0.7f * b.band + 0.35f * c.band);
    }), 0.34f);
}
Buffer creak(int k) {  // a pew, or a beam
    Buffer out;
    const float slow[3] = {0.42f, 0.55f, 0.40f};
    lay(out, soften(slowed(recording("door", k), slow[k]), 1900), 0, 1.0f, 0.12f, 1.2f);
    lay(out, strain(159 + static_cast<uint32_t>(k), 0.9f, 26, 44, 310, 0.15f), 0.1f, 0.12f);
    return asLoud(std::move(out), 0.078f);
}
Buffer rope(uint32_t seed) {
    const bool up = seed % 2 != 0;
    Buffer out;
    lay(out, soften(slowed(recording("cloth", up ? 0 : 1), up ? 0.50f : 0.38f), 3600), 0, 1.0f, 0.05f);
    lay(out, soften(slowed(recording("door", up ? 2 : 1), 0.62f), 3000), 0.08f, 0.55f, 0.12f, 0.5f);
    lay(out, strain(seed, 0.9f, up ? 60.0f : 44.0f, up ? 34.0f : 66.0f, 620, 0.8f), 0.05f, 0.18f);
    return asLoud(std::move(out), 0.080f);
}
Buffer knock(uint32_t seed) {  // an empty box against a beam, and once more as it settles
    Noise n(seed);
    Filter box, beam, edge;
    const float again = n.range(0.26f, 0.36f);
    return level(soften(make(0.9f, [&, again](float t) {
        const float x = n.next() * (std::exp(-t * 55) + (t > again ? 0.35f * std::exp(-(t - again) * 60) : 0.0f));
        box.run(x, 148, 6);
        beam.run(x, 265, 5);
        edge.run(x, 820, 2);
        return 1.2f * box.band + 0.8f * beam.band + 0.18f * edge.band;
    }), 2200), 0.6f);
}
// Somebody small, running past with nothing on their feet, on boards and then on grass.
Buffer feet(uint32_t seed) {
    Noise n(seed);
    Buffer out;
    int k = static_cast<int>(seed);
    for (float t = 0.10f; t < 2.3f; t += n.range(0.205f, 0.250f), ++k) {
        const float how = n.range(0.7f, 1.0f) * (0.35f + 0.65f * std::sin(kPi * t / 2.6f)), wood = ss01((1.5f - t) / 0.5f), light = n.range(1.05f, 1.25f);
        lay(out, soften(slowed(recording("sole", k), light), 3000), t, 0.8f * how);
        lay(out, soften(slowed(recording("hard", k), 0.95f * light), 1600), t, 0.55f * wood * how);
        lay(out, soften(slowed(recording("earth", k, 5), 1.15f * light), 3000), t, (1 - wood) * how, 0, 0.12f);
    }
    return asLoud(std::move(out), 0.107f);
}
// Dry wood in a hearth: the draught, small cracks close together, and now and then a log that settles.
Buffer hearth() {
    Noise n(171);
    Filter draught, flap, crack, snap, log;
    float small = 0, big = 0, busy = 0.5f, fall = 0;
    return level(loop(make(23, [&](float t) {
        busy = 0.5f + 0.35f * std::sin(t * 0.71f) + 0.25f * std::sin(t * 1.93f + 1);
        if (n.next() > 0.9994f - 0.0006f * busy) small = n.range(0.15f, 0.8f);
        if (n.next() > 0.99996f) big = n.range(0.6f, 1.0f);
        if (n.next() > 0.999997f) fall = 1;
        small *= 0.984f, big *= 0.9935f, fall *= 0.9996f;
        const float x = n.next();
        draught.run(x, 130 + 40 * std::sin(t * 1.1f), 0.8f);
        flap.run(x, 330 + 120 * std::sin(t * 5.1f + 3 * std::sin(t * 1.7f)), 1.2f);
        crack.run(small * x, 2900, 1.4f);
        snap.run(big * x, 1250, 2.2f);
        log.run(fall * x, 210, 1.6f);
        return 0.42f * draught.low + 0.10f * (0.6f + 0.4f * std::sin(t * 6.3f)) * flap.band + 0.85f * crack.band + 1.1f * snap.band + 0.5f * log.band;
    }), 2), 0.42f);
}
Buffer gasp() {  // in, all of it, and then a very careful nothing
    Noise n(153);
    Filter throat, air, chest;
    return level(make(1.9f, [&](float t) {
        const float in = ss01(t / 0.10f) * std::exp(-std::max(0.0f, t - 0.55f) * 6.5f), out = 0.22f * bump(t, 1.45f, 0.17f), x = n.next();
        throat.run(x, 640 + 420 * std::min(t * 1.8f, 1.0f), 4.2f);
        air.run(x, 1700, 1.2f);
        chest.run(x, 240, 3);
        return in * (throat.band + 0.35f * air.band + 0.3f * chest.band) + out * (0.6f * throat.band + 0.5f * chest.band);
    }), 0.36f);
}
Buffer swell() {
    Noise n(37);
    Filter f;
    return level(make(7, [&](float t) {
        const float e = std::pow(std::min(1.0f, t / 2.4f), 3.0f) * std::exp(-std::max(0.0f, t - 2.4f) * 0.9f);
        f.run(n.next(), 90 + 500 * e, 1.5f);
        float x = 0;
        for (float hz : {49.0f, 51.9f, 98.4f, 103.7f, 146.8f, 155.6f}) x += std::sin(2 * kPi * hz * t * (1 + 0.004f * t)) * 18 / hz;
        return e * (x + 0.9f * f.band);
    }), 0.6f);
}
// Wool, moving: a lot of very small creases, and the weight of a sleeve under them.
Buffer cloth(int k) {
    Noise n(180 + k);
    Filter crease, nap;
    float crackle = 0;
    const float again = n.range(0.30f, 0.42f);
    Buffer out = make(0.75f, [&, again](float t) {
        const float e = bump(t, 0.13f, 0.09f) + 0.7f * bump(t, again, 0.11f);
        if (n.next() > 0.97f) crackle = n.range(0.3f, 1.0f);
        crackle *= 0.992f;
        crease.run(crackle * n.next(), 1300 + 600 * e, 0.8f);
        nap.run(n.next(), 800, 0.5f);
        return e * (crease.band + 0.30f * nap.band);
    });
    lay(out, without(soften(slowed(recording("cloth", k), 0.80f), 3600), 260), 0.05f, 0.35f, 0.04f);
    return asLoud(soften(std::move(out), 5200), 0.060f);
}
Buffer metal() {
    Noise n(39);
    return level(make(1.0f, [&](float t) {
        float x = 0;
        for (float hz : {611.0f, 1033.0f, 1711.0f, 2390.0f}) x += std::sin(2 * kPi * hz * t) * std::exp(-t * hz * 0.011f);
        return x + n.next() * std::exp(-t * 200);
    }), 0.25f);
}

// A small stone room: four combs into two all-passes, a little different left and right.
struct Reverb {
    struct Line {
        std::vector<float> d;
        size_t i = 0;
        float lp = 0;
    };
    Line comb[2][4], pass[2][2];
    Reverb() {
        const int c[4] = {1557, 1861, 2179, 2503}, a[2] = {556, 341};
        for (int s = 0; s < 2; ++s) {
            for (int k = 0; k < 4; ++k) comb[s][k].d.assign(static_cast<size_t>(c[k] + s * 37), 0.0f);
            for (int k = 0; k < 2; ++k) pass[s][k].d.assign(static_cast<size_t>(a[k] + s * 23), 0.0f);
        }
    }
    float run(int s, float x) {
        float sum = 0;
        for (Line& l : comb[s]) {
            float& cell = l.d[l.i];
            sum += cell;
            l.lp += 0.42f * (cell - l.lp);
            cell = x + l.lp * 0.86f;
            l.i = (l.i + 1) % l.d.size();
        }
        sum *= 0.25f;
        for (Line& l : pass[s]) {
            float& cell = l.d[l.i];
            const float out = cell - 0.5f * sum;
            cell = sum + 0.5f * out;
            sum = out;
            l.i = (l.i + 1) % l.d.size();
        }
        return sum;
    }
};
}  // namespace

struct Audio::Impl {
    struct Voice {
        Sound id;
        const Buffer* buf;
        double pos = 0;
        float pitch = 1, gain = 1;
        bool placed = false, stopping = false;
        glm::vec3 at{0};
        float lean = 0;  // which foot
        float l = -1, r = -1;
    };
    struct Speech {
        Buffer buf;
        size_t pos = 0;
        Heard how = Heard::Inside;
        glm::vec3 at{0};
        float gain = 1;  // glides to nothing when somebody cuts in
        float loud = 1;
        Buffer shaft;    // what is still on its way up a well
        bool leaving = false;
        Filter low, high, body;
        float l = -1, r = -1;
    };
    std::mutex lock;
    std::vector<Speech> speeches;
    bool held = false;
    float duck = 1, quiet = 1, open = 0, spoken = 1, spokenNow = 1;
    float wet[2][2] = {{0, 0}, {0, 0}};
    std::atomic<float> mouth{0};
    std::vector<Buffer> once[static_cast<int>(Sound::Count)];
    size_t last[static_cast<int>(Sound::Count)] = {};
    Buffer windL, windR, droneBuf, wellBuf, lineBuf, waterBuf, rainBuf, buzzBuf, jukeBuf, grillBuf, lakeBuf, hearthBuf;
    std::vector<Voice> voices;
    Ambience target, now;
    Reverb reverb;
    std::vector<float> dryBuf, roomBuf;
    float throughWall = 0;
    float deaf[2][2] = {{0, 0}, {0, 0}};  // what is left of a sound that came through water
    Noise pick{77};
    glm::vec3 ear{0}, right{1, 0, 0};
    float volume = 0.8f, volumeNow = 0, weather = 1, weatherNow = 1;
    uint64_t clock = 0;
    ma_device device{};
    bool running = false, otherFoot = false;

    std::vector<Buffer>& bank(Sound s) { return once[static_cast<int>(s)]; }
    void add(Sound s, float gain, float pitch, bool placed, glm::vec3 at) {
        auto& b = bank(s);
        if (b.empty() || voices.size() > 40) return;
        // Never the same one twice running, if there is another.
        size_t& before = last[static_cast<int>(s)];
        const size_t others = std::max<size_t>(b.size(), 2) - 1, k = std::min(static_cast<size_t>(pick.range(0, static_cast<float>(others))), others - 1);
        before = (before + 1 + k) % b.size();
        Voice v;
        v.id = s;
        v.buf = &b[before];
        v.gain = gain;
        v.pitch = pitch;
        v.placed = placed;
        v.at = at;
        if (s <= Sound::StepStone) otherFoot = !otherFoot, v.lean = otherFoot ? 0.10f : -0.10f;
        voices.push_back(v);
    }
    // Adds one block of speech: dry to the listener, and what the room gets of it.
    void speak(float* dry, float* room, int frames) {
        for (Speech& s : speeches) {
            float l = 1, r = 1, send = 0;
            if (s.how == Heard::Self) send = 0.5f;
            if (s.how == Heard::There || s.how == Heard::Behind || s.how == Heard::Well) {
                const glm::vec3 d = s.at - ear;
                const float dist = glm::length(d), g = 2.4f / (1.6f + std::max(dist, 0.8f));  // a voice carries further than a thing does
                const float pan = dist > 1e-3f ? glm::dot(d / dist, right) * std::min(1.0f, dist) * 0.55f : 0.0f;
                l = g * std::sqrt(0.5f * (1 - pan)) * 1.414f;
                r = g * std::sqrt(0.5f * (1 + pan)) * 1.414f;
                send = s.how == Heard::Well ? 1.5f : 0.8f;
            }
            if (s.l < 0) s.l = l, s.r = r;
            const float dl = (l - s.l) / static_cast<float>(frames), dr = (r - s.r) / static_cast<float>(frames);
            for (int i = 0; i < frames && s.pos < s.buf.size(); ++i, ++s.pos) {
                float x = s.buf[s.pos];
                if (!s.leaving) open += (std::abs(x) - open) * (std::abs(x) > open ? 0.004f : 0.0006f);
                if (s.how == Heard::Wire) {  // a carbon microphone, and forty miles of copper
                    s.high.run(x, 380, 0.8f);
                    s.body.run(std::tanh(3.2f * s.high.high) * 0.42f, 1500, 0.9f);
                    s.low.run(0.55f * s.body.band + 0.6f * std::tanh(3.2f * s.high.high) * 0.42f, 3100, 0.8f);
                    x = 1.25f * s.low.low;
                }
                if (s.how == Heard::Behind) s.low.run(x, 1700, 0.8f), x = 1.5f * s.low.low;
                if (s.how == Heard::Well) {  // the shaft hums along with it, and gives everything back a little later and a little duller
                    const size_t n = s.shaft.size(), at = s.pos % n;
                    const float early = s.shaft[(at + n - static_cast<size_t>(0.0137f * kRateF)) % n], late = s.shaft[(at + 1) % n];
                    s.low.run(x + 0.34f * early + 0.30f * late, 2300, 0.7f);
                    s.high.run(s.low.low, 150, 0.7f);
                    s.shaft[at] = s.high.high;
                    s.body.run(s.high.high, 310, 1.6f);
                    x = 0.86f * s.high.high + 0.42f * s.body.band;
                }
                if (s.leaving) s.gain = std::max(0.0f, s.gain - 1.0f / (0.05f * kRateF));
                s.l += dl;
                s.r += dr;
                const float a = x * s.gain * s.loud * spokenNow;
                // Water takes the edge off a voice that has to come through it. It cannot get at the one in his head.
                float side[2] = {a * s.l, a * s.r};
                if (s.how == Heard::There || s.how == Heard::Behind || s.how == Heard::Well || s.how == Heard::Self)
                    for (int k = 0; k < 2; ++k) {
                        const float pass = 1 - 0.68f * now.under;
                        wet[k][0] += pass * (side[k] - wet[k][0]);
                        side[k] = wet[k][0];
                    }
                for (int k = 0; k < 2; ++k) dry[2 * i + k] += side[k], room[2 * i + k] += send * side[k];
            }
        }
        speeches.erase(std::remove_if(speeches.begin(), speeches.end(), [](const Speech& s) { return s.pos >= s.buf.size() || s.gain <= 0; }), speeches.end());
        const bool speaking = std::any_of(speeches.begin(), speeches.end(), [](const Speech& s) { return !s.leaving; });
        if (!speaking) open *= 0.5f;
        mouth = std::min(1.0f, open * 4.6f);
        const float settle = std::min(1.0f, static_cast<float>(frames) / (0.35f * kRateF));
        duck += ((speaking ? 0.62f : 1.0f) - duck) * settle;  // the weather steps back while somebody talks
        quiet += ((speaking ? 0.52f : 1.0f) - quiet) * settle;  // and whatever hums, laps, breathes or sings, further
    }
    void mix(float* out, int frames) {
        spokenNow += (spoken - spokenNow) * std::min(1.0f, static_cast<float>(frames) / (0.12f * kRateF));
        std::vector<float>& dry = dryBuf;
        std::vector<float>& room = roomBuf;
        dry.assign(2 * static_cast<size_t>(frames), 0.0f);
        room.assign(2 * static_cast<size_t>(frames), 0.0f);
        if (!held) speak(dry.data(), room.data(), frames);
        else mouth = 0;
        const auto at = [this](const Buffer& b, uint64_t shift = 0) { return b[(clock + shift) % b.size()]; };
        for (Voice& v : voices) {  // where each voice sits, once a block
            const float under = 0.45f + 0.55f * quiet;  // a page can turn while somebody talks, only not over them
            float l = v.gain * under * (1 - v.lean), r = v.gain * under * (1 + v.lean);
            if (v.placed) {
                const glm::vec3 d = v.at - ear;
                const float dist = glm::length(d), g = v.gain * under * 1.6f / (1.6f + dist);
                const float pan = dist > 1e-3f ? glm::dot(d / dist, right) * std::min(1.0f, dist) * 0.8f : 0.0f;
                l = g * std::sqrt(0.5f * (1 - pan)) * 1.414f;
                r = g * std::sqrt(0.5f * (1 + pan)) * 1.414f;
            }
            if (v.stopping) l = r = 0;
            if (v.l < 0) v.l = l, v.r = r;
            const float k = 1.0f / static_cast<float>(frames);
            double pos = v.pos;
            const float dl = (l - v.l) * k, dr = (r - v.r) * k;
            for (int i = 0; i < frames; ++i) {
                const size_t p = static_cast<size_t>(pos);
                if (p + 1 >= v.buf->size()) break;
                const float f = static_cast<float>(pos - static_cast<double>(p)), x = (*v.buf)[p] * (1 - f) + (*v.buf)[p + 1] * f;
                v.l += dl;
                v.r += dr;
                out[2 * i] += x * v.l;
                out[2 * i + 1] += x * v.r;
                pos += v.pitch;
            }
            v.pos = pos;
        }
        voices.erase(std::remove_if(voices.begin(), voices.end(), [](const Voice& v) {
            return v.stopping || static_cast<size_t>(v.pos) + 1 >= v.buf->size();
        }), voices.end());
        const float glide = 1.0f / (0.9f * kRateF), quick = 1.0f / (0.12f * kRateF);
        for (int i = 0; i < frames; ++i, ++clock) {
            now.wind += (target.wind - now.wind) * glide;
            now.drone += (target.drone - now.drone) * glide;
            now.well += (target.well - now.well) * glide;
            now.water += (target.water - now.water) * glide;
            now.line += (target.line - now.line) * quick;
            now.rain += (target.rain - now.rain) * glide;
            now.buzz += (target.buzz - now.buzz) * quick;
            now.juke += (target.juke - now.juke) * quick;
            now.grill += (target.grill - now.grill) * glide;
            now.wall += (target.wall - now.wall) * quick;
            now.hearth += (target.hearth - now.hearth) * quick;
            now.room += (target.room - now.room) * glide * 2;
            now.under += (target.under - now.under) * glide * 1.5f;
            volumeNow += (volume - volumeNow) * quick;
            weatherNow += (weather - weatherNow) * quick;
            float l = out[2 * i], r = out[2 * i + 1];
            const float air = 0.25f + 0.75f * now.room;
            const float wl = reverb.run(0, (l + room[2 * i]) * 0.5f), wr = reverb.run(1, (r + room[2 * i + 1]) * 0.5f);
            l += wl * air;
            r += wr * air;
            const float diner = quiet * (now.juke * at(jukeBuf) + now.grill * at(grillBuf));
            throughWall += (diner - throughWall) * 0.045f;  // only the low notes get out
            const float mono = diner + now.wall * (throughWall - diner) + quiet * kAir * (now.drone * at(droneBuf) + now.well * at(wellBuf) + now.water * at(waterBuf) + now.buzz * at(buzzBuf)) + now.line * at(lineBuf) + quiet * now.hearth * at(hearthBuf);
            const float blow = duck * kWind * weatherNow * now.wind, pour = duck * kRain * weatherNow * now.rain;
            l += blow * at(windL) + pour * at(rainBuf) + mono;
            r += blow * at(windR) + pour * at(rainBuf, 7 * kRate) + mono;
            const float deep = 0.38f * now.under * at(lakeBuf), pass = 1 + now.under * (0.15f - 1), lift = 1 + 0.35f * now.under;
            float* side[2] = {&l, &r};
            for (int s = 0; s < 2; ++s) {
                deaf[s][0] += pass * (*side[s] - deaf[s][0]);
                deaf[s][1] += pass * (deaf[s][0] - deaf[s][1]);
                *side[s] = deaf[s][1] * lift + deep;
            }
            out[2 * i] = std::tanh((l + dry[2 * i]) * volumeNow);
            out[2 * i + 1] = std::tanh((r + dry[2 * i + 1]) * volumeNow);
        }
    }
};

Audio::Audio() : impl_(std::make_unique<Impl>()) {}
Audio::~Audio() {
    if (impl_->running) ma_device_uninit(&impl_->device);
}

void Audio::start(bool device) {
    Impl& m = *impl_;
    m.windL = wind(3);
    m.windR = wind(4);
    m.droneBuf = drone();
    m.wellBuf = breath();
    m.lineBuf = lineNoise();
    m.waterBuf = lapping();
    m.rainBuf = rain();
    m.buzzBuf = neon();
    m.jukeBuf = jukebox();
    m.grillBuf = grill();
    m.hearthBuf = hearth();
    m.lakeBuf = lakebed();
    for (int k = 0; k < 5; ++k) {
        m.bank(Sound::StepMud).push_back(stepMud(k));
        m.bank(Sound::StepSilt).push_back(stepSilt(k));
        m.bank(Sound::StepSplash).push_back(splash(k));
        m.bank(Sound::Drip).push_back(drip(80 + k));
        m.bank(Sound::StepWood).push_back(stepWood(k));
        m.bank(Sound::StepStone).push_back(stepStone(k));
        m.bank(Sound::Tick).push_back(tick(120 + k));
    }
    m.bank(Sound::Groan) = {groan(90), groan(91)};
    m.bank(Sound::Click) = {click()};
    m.bank(Sound::Page) = {page(0), page(1), page(2)};
    m.bank(Sound::Pencil) = {pencil()};
    m.bank(Sound::Ring) = {ringing()};
    m.bank(Sound::PickUp) = {handset(false)};
    m.bank(Sound::HangUp) = {handset(true)};
    m.bank(Sound::Laugh) = {laugh()};
    m.bank(Sound::Swell) = {swell()};
    m.bank(Sound::Cloth) = {cloth(0), cloth(1), cloth(2)};
    m.bank(Sound::Metal) = {metal()};
    m.bank(Sound::Bell) = {bell()};
    m.bank(Sound::Car) = {car()};
    m.bank(Sound::Pipe) = {pipe(45), pipe(46), pipe(47)};
    m.bank(Sound::Glass) = {glass()};
    m.bank(Sound::Drawer) = {drawer()};
    m.bank(Sound::SignOff) = {signOff()};
    m.bank(Sound::ShopBell) = {shopBell()};
    m.bank(Sound::China) = {china(0), china(1), china(2)};
    m.bank(Sound::Pour) = {pour()};
    m.bank(Sound::RunOut) = {runOut()};
    m.bank(Sound::Engine) = {engine()};
    m.bank(Sound::CarDoor) = {carDoor()};
    m.bank(Sound::Door) = {door()};
    m.bank(Sound::IronDoor) = {ironDoor()};
    m.bank(Sound::Keys) = {keys(0), keys(1)};
    m.bank(Sound::KeyTurn) = {lock(true)};
    m.bank(Sound::KeyStuck) = {lock(false)};
    m.bank(Sound::Drag) = {drag(140), drag(141)};
    m.bank(Sound::Dial) = {dial()};
    m.bank(Sound::Chalk) = {chalk(161), chalk(162), chalk(163), chalk(164), chalk(165)};
    m.bank(Sound::Lid) = {lid()};
    m.bank(Sound::DeepBell) = {deepBell()};
    m.bank(Sound::Gasp) = {gasp()};
    m.bank(Sound::Church) = {church()};
    m.bank(Sound::Siren) = {siren()};
    m.bank(Sound::Rope) = {rope(155), rope(156)};
    m.bank(Sound::Knock) = {knock(157), knock(158)};
    m.bank(Sound::Feet) = {feet(172), feet(173), feet(174)};
    m.bank(Sound::Creak) = {creak(0), creak(1), creak(2)};
    if (!device) return;
    ma_device_config cfg = ma_device_config_init(ma_device_type_playback);
    cfg.playback.format = ma_format_f32;
    cfg.playback.channels = 2;
    cfg.sampleRate = kRate;
    cfg.pUserData = &m;
    cfg.dataCallback = [](ma_device* d, void* out, const void*, ma_uint32 frames) {
        Impl* self = static_cast<Impl*>(d->pUserData);
        std::lock_guard<std::mutex> hold(self->lock);
        self->mix(static_cast<float*>(out), static_cast<int>(frames));
    };
    // A machine with no sound card still gets a game.
    if (ma_device_init(nullptr, &cfg, &m.device) != MA_SUCCESS) return;
    m.running = true;
    ma_device_start(&m.device);
}

void Audio::render(float* stereo, int frames) {
    std::fill(stereo, stereo + 2 * frames, 0.0f);
    std::lock_guard<std::mutex> hold(impl_->lock);
    impl_->mix(stereo, frames);
}
float Audio::speak(const std::string& name, Heard how, glm::vec3 at, float gain) {
    const std::string file = name.empty() ? "" : assetOr("assets/voices/" + name + ".mp3", "");
    Impl::Speech s;
    if (!file.empty()) {
        ma_decoder_config cfg = ma_decoder_config_init(ma_format_f32, 1, kRate);
        ma_uint64 frames = 0;
        void* pcm = nullptr;
        if (ma_decode_memory(file.data(), file.size(), &cfg, &frames, &pcm) == MA_SUCCESS) {
            s.buf.assign(static_cast<float*>(pcm), static_cast<float*>(pcm) + frames);
            ma_free(pcm, nullptr);
        }
    }
    const float seconds = static_cast<float>(s.buf.size()) / kRateF;
    s.how = how;
    s.at = at;
    s.loud = gain;
    if (how == Heard::Well) {
        s.shaft.assign(static_cast<size_t>(0.071f * kRateF), 0.0f);
        s.buf.resize(s.buf.size() + static_cast<size_t>(s.buf.empty() ? 0 : kRate / 2), 0.0f);  // and it takes a while to stop
    }
    std::lock_guard<std::mutex> hold(impl_->lock);
    for (auto& before : impl_->speeches) before.leaving = true;
    if (!s.buf.empty()) impl_->speeches.push_back(std::move(s));
    return seconds;
}
void Audio::hush() {
    std::lock_guard<std::mutex> hold(impl_->lock);
    for (auto& s : impl_->speeches) s.leaving = true;
}
void Audio::holdSpeech(bool on) {
    std::lock_guard<std::mutex> hold(impl_->lock);
    impl_->held = on;
}
void Audio::voices(float v) {
    std::lock_guard<std::mutex> hold(impl_->lock);
    impl_->spoken = v;
}
float Audio::mouth() const { return impl_->mouth; }
void Audio::weather(float v) {
    std::lock_guard<std::mutex> hold(impl_->lock);
    impl_->weather = v;
}
void Audio::volume(float v) {
    std::lock_guard<std::mutex> hold(impl_->lock);
    impl_->volume = v;
}
void Audio::listener(glm::vec3 pos, glm::vec3 right) {
    std::lock_guard<std::mutex> hold(impl_->lock);
    impl_->ear = pos;
    impl_->right = right;
}
void Audio::ambience(const Ambience& a) {
    std::lock_guard<std::mutex> hold(impl_->lock);
    impl_->target = a;
}
void Audio::play(Sound s, float gain, float pitch) {
    std::lock_guard<std::mutex> hold(impl_->lock);
    impl_->add(s, gain, pitch, false, {});
}
void Audio::playAt(Sound s, glm::vec3 at, float gain, float pitch) {
    std::lock_guard<std::mutex> hold(impl_->lock);
    impl_->add(s, gain, pitch, true, at);
}
void Audio::stop(Sound s) {
    std::lock_guard<std::mutex> hold(impl_->lock);
    for (auto& v : impl_->voices)
        if (v.id == s) v.stopping = true;
}
