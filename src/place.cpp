#include "place.h"

#include <algorithm>
#include <cmath>

#include <glm/gtc/constants.hpp>

#include "util.h"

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
