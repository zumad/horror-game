#include "place.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <stdexcept>
#include <string>
#include <utility>

#include <glm/gtc/constants.hpp>
#include <stb_image.h>

#include "assets.h"
#include "util.h"

using glm::mat4;
using glm::vec2;
using glm::vec3;

float Heightmap::height(vec2 p) const {
    const vec2 g = glm::clamp((p - lo) / (hi - lo), 0.0f, 1.0f) * vec2(w, h) - 0.5f;
    const int x = glm::clamp(static_cast<int>(std::floor(g.x)), 0, w - 2);
    const int y = glm::clamp(static_cast<int>(std::floor(g.y)), 0, h - 2);
    const vec2 f = glm::clamp(g - vec2(x, y), 0.0f, 1.0f);
    auto at = [&](int a, int b) { return data[static_cast<size_t>(b) * w + a].x; };
    return glm::mix(glm::mix(at(x, y), at(x + 1, y), f.x), glm::mix(at(x, y + 1), at(x + 1, y + 1), f.x), f.y);
}

glm::ivec4 Heightmap::boot(vec2 at, float yaw, bool left, float depth, float water) {
    const vec2 fwd(-std::sin(yaw), -std::cos(yaw)), right(-fwd.y, fwd.x);
    const vec2 mid = at + right * (left ? -0.09f : 0.09f);
    const vec2 size = (hi - lo) / vec2(w, h);
    glm::ivec4 box(glm::floor((mid - 0.24f - lo) / size), glm::ceil((mid + 0.24f - lo) / size));
    box = glm::clamp(box, glm::ivec4(0), glm::ivec4(w, h, w, h));
    for (int y = box.y; y < box.w; ++y)
        for (int x = box.x; x < box.z; ++x) {
            const vec2 d = lo + (vec2(x, y) + 0.5f) * size - mid;
            const float u = glm::dot(d, fwd), v = glm::dot(d, right) * (left ? 1.0f : -1.0f);
            // Two ellipses, sole and heel, joined by a narrow waist.
            const float sole = glm::length(vec2((u - 0.055f) / 0.105f, (v + 0.004f) / 0.052f)) - 1.0f;
            const float heel = glm::length(vec2((u + 0.105f) / 0.047f, v / 0.040f)) - 1.0f;
            const float s = smin(sole * 0.06f, heel * 0.04f, 0.022f);
            const float press = 1.0f - ss(-0.012f, 0.006f, s);
            const float rim = std::exp(-std::pow((s - 0.016f) / 0.010f, 2.0f));
            const float tread = heel * 0.04f < sole * 0.06f ? 0.0f : 0.12f * ss(0.2f, 0.8f, std::sin(u * 190.0f));
            glm::vec2& c = data[static_cast<size_t>(y) * w + x];
            c.x += depth * (-press * (1.0f - tread) + 0.28f * rim);
            c.y = std::max(c.y, press * glm::clamp(std::max(depth * 22.0f, water), 0.0f, 0.95f));
        }
    return box;
}

const Thing* Place::thing(const std::string& id) const {
    for (const Thing& t : things)
        if (t.id == id) return &t;
    return nullptr;
}

void Place::stain(Stain::Kind kind, vec3 middle, float yaw, vec2 size, vec3 color) {
    stains.push_back({kind, place(middle, yaw), size, color, static_cast<float>(stains.size() + 1)});
}

void Place::ceilingStain(Stain::Kind kind, vec3 middle, float turn, vec2 size, vec3 color) {
    stains.push_back({kind, place(middle, turn, vec3(1), glm::half_pi<float>()), size, color, static_cast<float>(stains.size() + 1)});
}

float Place::print(const std::string& name, mat4 at, float wide, float curl, float shine, float dim) {
    const std::string file = asset("assets/prints/" + name + ".jpg");
    int w = 0, h = 0, n = 0;
    if (!stbi_info_from_memory(reinterpret_cast<const unsigned char*>(file.data()), static_cast<int>(file.size()), &w, &h, &n)) throw std::runtime_error("cannot read " + name);
    const float high = wide * static_cast<float>(h) / static_cast<float>(w);
    prints.push_back({name, at, {wide, high}, curl, shine, dim});
    return high;
}

float Place::pin(const std::string& name, vec3 middle, float yaw, float wide, float curl, float tilt) {
    return print(name, place(middle, yaw, vec3(1), 0, tilt) * place({0, 0, 0.0012f}), wide, curl);
}

float Place::lay(const std::string& name, vec3 middle, float yaw, float wide, float curl) {
    return print(name, place(middle, yaw, vec3(1), -glm::half_pi<float>()) * place({0, 0, 0.0010f}), wide, curl);
}

float Place::tin(const std::string& name, mat4 at, float wide, float dim) {
    const float high = print(name, at * place({0, 0, 0.0052f}), wide, 0, 1, dim);
    solid.add(box({wide, high, 0.007f}, 0.002f).paint(M_IRON, vec3(0.75f), 0.4f), at);
    return high;
}

// As they printed them: a few flat inks, one over the other. 27 centimeters wide, and `at` is the middle of its foot.
void Place::lakeView(mat4 at) {
    using Edge = std::function<float(float)>;
    const auto print = [&](vec3 ink, std::vector<vec2> shape) {
        decals.push_back({"", at, 1, ink, Face::Type, std::move(shape)});
        at = at * place({0, 0, 0.0002f});
    };
    const auto band = [&](vec3 ink, const Edge& low, const Edge& high) {  // from one side of the picture to the other
        std::vector<vec2> t;
        for (int k = 0; k < 45; ++k) {
            const float a = 0.006f * static_cast<float>(k) - 0.135f, b = a + 0.006f;
            for (vec2 p : {vec2(a, low(a)), vec2(b, low(b)), vec2(b, high(b)), vec2(a, low(a)), vec2(b, high(b)), vec2(a, high(a))}) t.push_back(p);
        }
        print(ink, std::move(t));
    };
    const auto level = [](float y) { return [y](float) { return y; }; };
    const float shore = 0.098f;
    band({0.60f, 0.52f, 0.34f}, level(shore), [](float x) { return 0.143f + 0.003f * std::sin(x * 40); });
    band({0.24f, 0.32f, 0.33f}, level(shore), [](float x) { return 0.127f + 0.013f * std::sin(x * 23 + 0.6f) + 0.004f * std::sin(x * 61); });
    band({0.10f, 0.17f, 0.13f}, level(shore), [](float x) { return 0.102f + 0.80f * std::pow(std::max(0.0f, std::abs(x + 0.012f) - 0.035f), 1.25f) + 0.0022f * std::abs(std::sin(x * 260)); });
    band({0.18f, 0.31f, 0.34f}, level(0.020f), level(shore));
    band({0.11f, 0.19f, 0.18f}, [](float x) { return 0.092f - 0.22f * std::max(0.0f, std::abs(x + 0.012f) - 0.035f) + 0.0015f * std::sin(x * 330); }, level(shore));
    std::vector<vec2> light;
    Rng rng(57);
    for (int k = 0; k < 26; ++k) {  // the sun on it
        const float y = glm::mix(0.040f, 0.095f, static_cast<float>(k) / 26), x = -0.012f + 0.024f * (rng.f() - 0.5f) * (2.4f - 18 * (y - 0.040f)), w = 0.004f + 0.010f * rng.f();
        for (vec2 p : {vec2(x - w, y), vec2(x, y - 0.0008f), vec2(x + w, y), vec2(x - w, y), vec2(x + w, y), vec2(x, y + 0.0008f)}) light.push_back(p);
    }
    print({0.62f, 0.55f, 0.38f}, light);
    // Somebody's boat, and nobody in it.
    print({0.32f, 0.05f, 0.025f}, {{0.040f, 0.0600f}, {0.068f, 0.0600f}, {0.073f, 0.0665f}, {0.040f, 0.0600f}, {0.073f, 0.0665f}, {0.035f, 0.0665f}});
    band({0.05f, 0.075f, 0.040f}, level(0), [](float x) { return 0.030f + 0.010f * std::sin(x * 26 + 2.0f) + 0.0015f * std::abs(std::sin(x * 400)); });
    std::vector<vec2> pines;
    for (vec3 t : {vec3(-0.104f, 0.018f, 0.150f), vec3(-0.074f, 0.022f, 0.098f), vec3(0.106f, 0.020f, 0.125f)}) {
        const float h = t.z;
        for (vec2 p : {vec2(-0.012f, 0), vec2(0.012f, 0), vec2(0.0f, 0.95f)}) pines.push_back(vec2(t) + p * h);
        for (int k = 0; k < 6; ++k) {
            const float y = 0.13f + 0.115f * static_cast<float>(k), w = 0.20f - 0.030f * static_cast<float>(k);
            for (vec2 p : {vec2(-w, y), vec2(w, y + 0.012f), vec2(0, y + 0.29f)}) pines.push_back(vec2(t) + p * h);
        }
    }
    print({0.022f, 0.040f, 0.026f}, pines);
}

vec2 Place::around(vec2 p, float r) const {
    for (const vec3& c : pillars) {
        const vec2 d = p - vec2(c.x, c.y);
        const float l = glm::length(d), need = c.z + r;
        if (l < need) p = vec2(c.x, c.y) + (l > 1e-4f ? d / l : vec2(1, 0)) * need;
    }
    for (const glm::vec4& b : blocks) {
        if (p.x > b.x - r && p.x < b.z + r && p.y > b.y - r && p.y < b.w + r) {
            const float px[4] = {p.x - (b.x - r), (b.z + r) - p.x, p.y - (b.y - r), (b.w + r) - p.y};
            const int k = static_cast<int>(std::min_element(px, px + 4) - px);
            if (k == 0) p.x = b.x - r;
            if (k == 1) p.x = b.z + r;
            if (k == 2) p.y = b.y - r;
            if (k == 3) p.y = b.w + r;
        }
    }
    return p;
}
