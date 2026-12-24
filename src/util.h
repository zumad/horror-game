// Small things every scene needs.
#pragma once
#include <algorithm>
#include <cmath>
#include <random>
#include <thread>
#include <vector>

#include <glm/glm.hpp>

inline float ss(float a, float b, float x) {  // 0 before a, 1 after b, smooth between. Also works with a > b
    const float t = glm::clamp((x - a) / (b - a), 0.0f, 1.0f);
    return t * t * (3 - 2 * t);
}
inline float ease(float from, float to, float rate, float dt) { return to + (from - to) * std::exp(-rate * dt); }
inline glm::vec3 aimDir(float yaw, float pitch) { return {-std::sin(yaw) * std::cos(pitch), std::sin(pitch), -std::cos(yaw) * std::cos(pitch)}; }
inline glm::vec4 alpha(glm::vec4 c, float a) { return {glm::vec3(c), c.a * a}; }
inline float chance(float a, float b) {
    static std::minstd_rand r(1957);
    return std::uniform_real_distribution<float>(a, b)(r);
}

// f(y) for every y below n, on as many threads as there are.
template <class F>
void rows(int n, F f) {
    const int threads = static_cast<int>(std::max(1u, std::min(8u, std::thread::hardware_concurrency())));
    std::vector<std::thread> all;
    for (int t = 0; t < threads; ++t)
        all.emplace_back([=] {
            for (int y = t; y < n; y += threads) f(y);
        });
    for (auto& t : all) t.join();
}

inline const glm::vec4 kPale(0.86f, 0.84f, 0.78f, 1), kDim(0.62f, 0.61f, 0.57f, 1), kInk(0.10f, 0.10f, 0.13f, 1), kPencil(0.17f, 0.17f, 0.20f, 1);
