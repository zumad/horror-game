#include "lightfield.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <numeric>
#include <thread>

#include "assets.h"
#include "place.h"
#include "util.h"

using glm::vec2;
using glm::vec3;
using glm::vec4;

int Lightfield::again = 0;

namespace {
constexpr float PI = 3.14159265f, kFar = 1e9f;

// What each material throws back, on the whole, before its tint.
const vec3 kBack[kLayers] = {
    {0.22f, 0.21f, 0.18f}, {0.11f, 0.09f, 0.07f}, {0.08f, 0.055f, 0.04f}, {0.12f, 0.09f, 0.07f}, {0.24f, 0.22f, 0.17f}, {0.09f, 0.085f, 0.08f}, {0.06f, 0.11f, 0.20f}, {0.25f, 0.24f, 0.22f},
    {0.17f, 0.15f, 0.11f}, {0.05f, 0.055f, 0.02f}, {0.12f, 0.11f, 0.11f}, {0.13f, 0.07f, 0.04f}, {0.25f, 0.25f, 0.26f}, {0.60f, 0.55f, 0.52f}, {0.08f, 0.08f, 0.07f}, {0, 0, 0},
    {0.44f, 0.41f, 0.34f}, {0.11f, 0.06f, 0.03f}, {0.80f, 0.77f, 0.70f}, {0.92f, 0.92f, 0.92f}, {0.90f, 0.82f, 0.76f}, {0.65f, 0.65f, 0.65f}, {0.82f, 0.82f, 0.82f}, {0.48f, 0.48f, 0.49f}, {0.26f, 0.25f, 0.21f},
    {0.70f, 0.70f, 0.70f}, {0.30f, 0.30f, 0.30f}, {0.70f, 0.70f, 0.70f}, {0.42f, 0.42f, 0.42f}, {0.09f, 0.08f, 0.065f}, {0.09f, 0.08f, 0.05f}, {0.12f, 0.11f, 0.09f}};

struct Triangle {
    vec3 a, u, v;       // a corner and two edges
    vec3 out;           // the way its normals point
    vec3 back;          // what it throws back
    uint32_t i[3];
};
struct Struck { float t = kFar; uint32_t which = ~0u; float u = 0, v = 0; };

class Tree {  // boxes in boxes
public:
    explicit Tree(std::vector<Triangle> all) : tri_(std::move(all)) {
        std::vector<vec3> lo(tri_.size()), hi(tri_.size());
        for (size_t k = 0; k < tri_.size(); ++k) {
            const Triangle& t = tri_[k];
            lo[k] = glm::min(t.a, glm::min(t.a + t.u, t.a + t.v)), hi[k] = glm::max(t.a, glm::max(t.a + t.u, t.a + t.v));
        }
        order_.resize(tri_.size());
        std::iota(order_.begin(), order_.end(), 0u);
        box_.reserve(tri_.size());
        box_.push_back({});
        split(0, 0, static_cast<uint32_t>(order_.size()), lo, hi);
        std::vector<Triangle> sorted;
        sorted.reserve(tri_.size());
        for (uint32_t k : order_) sorted.push_back(tri_[k]);
        tri_ = std::move(sorted);
    }
    const Triangle& triangle(uint32_t k) const { return tri_[k]; }

    // The nearest thing along a ray, or, with `any`, whether there is one.
    Struck cast(vec3 o, vec3 d, float far, bool any = false) const {
        Struck s;
        s.t = far;
        if (tri_.empty()) return s;
        const vec3 inv(1.0f / (std::abs(d.x) < 1e-9f ? 1e-9f : d.x), 1.0f / (std::abs(d.y) < 1e-9f ? 1e-9f : d.y), 1.0f / (std::abs(d.z) < 1e-9f ? 1e-9f : d.z));
        uint32_t stack[64];
        int top = 0;
        stack[top++] = 0;
        while (top) {
            const Box& b = box_[stack[--top]];
            if (enter(b, o, inv, s.t) == kFar) continue;
            if (b.count) {
                for (uint32_t k = b.first; k < b.first + b.count; ++k) {
                    const Triangle& t = tri_[k];
                    const vec3 p = glm::cross(d, t.v);
                    const float det = glm::dot(t.u, p);
                    if (std::abs(det) < 1e-14f) continue;
                    const vec3 q = o - t.a;
                    const float u = glm::dot(q, p) / det;
                    if (u < 0 || u > 1) continue;
                    const vec3 r = glm::cross(q, t.u);
                    const float v = glm::dot(d, r) / det;
                    if (v < 0 || u + v > 1) continue;
                    const float at = glm::dot(t.v, r) / det;
                    if (at > 1e-4f && at < s.t) {
                        s = {at, k, u, v};
                        if (any) return s;
                    }
                }
                continue;
            }
            const float near = enter(box_[b.first], o, inv, s.t), other = enter(box_[b.first + 1], o, inv, s.t);
            if (near <= other) {
                if (other < kFar) stack[top++] = b.first + 1;
                if (near < kFar) stack[top++] = b.first;
            } else {
                if (near < kFar) stack[top++] = b.first;
                stack[top++] = b.first + 1;
            }
        }
        return s;
    }

private:
    struct Box { vec3 lo{kFar}; uint32_t first = 0; vec3 hi{-kFar}; uint32_t count = 0; };
    std::vector<Triangle> tri_;
    std::vector<uint32_t> order_;
    std::vector<Box> box_;

    static float enter(const Box& b, vec3 o, vec3 inv, float far) {
        const vec3 x = (b.lo - o) * inv, y = (b.hi - o) * inv, n = glm::min(x, y), f = glm::max(x, y);
        const float in = std::max(std::max(n.x, n.y), std::max(n.z, 0.0f)), out = std::min(std::min(f.x, f.y), std::min(f.z, far));
        return in <= out ? in : kFar;
    }
    void split(uint32_t at, uint32_t from, uint32_t to, const std::vector<vec3>& lo, const std::vector<vec3>& hi) {
        vec3 a(kFar), b(-kFar), ca(kFar), cb(-kFar);
        for (uint32_t k = from; k < to; ++k) {
            const uint32_t t = order_[k];
            a = glm::min(a, lo[t]), b = glm::max(b, hi[t]);
            const vec3 c = lo[t] + hi[t];
            ca = glm::min(ca, c), cb = glm::max(cb, c);
        }
        box_[at].lo = a, box_[at].hi = b;
        const uint32_t n = to - from;
        const vec3 wide = cb - ca;
        const int axis = wide.x > wide.y && wide.x > wide.z ? 0 : wide.y > wide.z ? 1 : 2;
        const auto leaf = [&] { box_[at].first = from, box_[at].count = n; };
        if (n <= 4 || wide[axis] < 1e-7f) return leaf();
        constexpr int kBins = 16;
        struct Bin { vec3 lo{kFar}, hi{-kFar}; uint32_t n = 0; } bin[kBins];
        const auto slot = [&](uint32_t t) { return std::min(kBins - 1, static_cast<int>((lo[t][axis] + hi[t][axis] - ca[axis]) / wide[axis] * kBins)); };
        for (uint32_t k = from; k < to; ++k) {
            Bin& s = bin[slot(order_[k])];
            s.lo = glm::min(s.lo, lo[order_[k]]), s.hi = glm::max(s.hi, hi[order_[k]]), ++s.n;
        }
        const auto area = [](vec3 l, vec3 h) { const vec3 d = glm::max(h - l, vec3(0)); return d.x * d.y + d.y * d.z + d.z * d.x; };
        float cost[kBins] = {};
        Bin l, r;
        for (int k = 0; k < kBins - 1; ++k) l.lo = glm::min(l.lo, bin[k].lo), l.hi = glm::max(l.hi, bin[k].hi), l.n += bin[k].n, cost[k] += l.n ? area(l.lo, l.hi) * static_cast<float>(l.n) : 0;
        for (int k = kBins - 1; k > 0; --k) r.lo = glm::min(r.lo, bin[k].lo), r.hi = glm::max(r.hi, bin[k].hi), r.n += bin[k].n, cost[k - 1] += r.n ? area(r.lo, r.hi) * static_cast<float>(r.n) : 0;
        const int best = static_cast<int>(std::min_element(cost, cost + kBins - 1) - cost);
        uint32_t cut = static_cast<uint32_t>(std::partition(order_.begin() + from, order_.begin() + to, [&](uint32_t t) { return slot(t) <= best; }) - order_.begin());
        if (cut == from || cut == to) cut = from + n / 2;
        const auto first = static_cast<uint32_t>(box_.size());
        box_[at].first = first;
        box_.push_back({}), box_.push_back({});
        split(first, from, cut, lo, hi);
        split(first + 1, cut, to, lo, hi);
    }
};

// Faces with an edge longer than this are halved until there are none, neighbors the same way, so no gap opens.
template <class F>
void cut(Mesh& m, vec3 lo, vec3 hi, F finest) {
    std::vector<uint32_t> todo, done;
    todo.reserve(m.i.size());
    for (size_t k = 0; k < m.i.size(); k += 3) {
        const Vertex &a = m.v[m.i[k]], &b = m.v[m.i[k + 1]], &c = m.v[m.i[k + 2]];
        const vec3 l = glm::min(a.p, glm::min(b.p, c.p)), h = glm::max(a.p, glm::max(b.p, c.p));
        const bool here = glm::all(glm::lessThan(l, hi)) && glm::all(glm::greaterThan(h, lo)) && static_cast<int>(a.material) != M_VOID;
        auto& to = here ? todo : done;
        to.insert(to.end(), {m.i[k], m.i[k + 1], m.i[k + 2]});
    }
    std::map<std::pair<uint32_t, uint32_t>, uint32_t> halves;
    const auto half = [&](uint32_t a, uint32_t b) {
        const auto [at, fresh] = halves.try_emplace(std::minmax(a, b), static_cast<uint32_t>(m.v.size()));
        if (fresh) {
            Vertex v = m.v[a];
            const Vertex w = m.v[b];
            v.p = (v.p + w.p) * 0.5f, v.tint = (v.tint + w.tint) * 0.5f;
            const vec3 n = v.n + w.n;
            if (glm::dot(n, n) > 1e-8f) v.n = glm::normalize(n);
            m.v.push_back(v);
        }
        return at->second;
    };
    while (!todo.empty()) {
        const uint32_t c = todo.back(), b = todo[todo.size() - 2], a = todo[todo.size() - 3];
        todo.resize(todo.size() - 3);
        const vec3 p = m.v[a].p, q = m.v[b].p, r = m.v[c].p;
        const float ab = glm::distance(p, q), bc = glm::distance(q, r), ca = glm::distance(r, p), most = std::max(ab, std::max(bc, ca));
        // What an edge may be depends on where its middle is, so that both faces along it say the same.
        const vec3 middle = 0.5f * (ab > most - 1e-4f ? p + q : bc > most - 1e-4f ? q + r : r + p);
        if (!(most > finest(middle))) done.insert(done.end(), {a, b, c});
        else if (ab > most - 1e-4f) { const uint32_t h = half(a, b); todo.insert(todo.end(), {a, h, c, h, b, c}); }
        else if (bc > most - 1e-4f) { const uint32_t h = half(b, c); todo.insert(todo.end(), {b, h, a, h, c, a}); }
        else { const uint32_t h = half(c, a); todo.insert(todo.end(), {c, h, b, h, a, b}); }
    }
    m.i = std::move(done);
}

struct Dice {  // even over the unit square, and different at every spot
    uint32_t n = 0;
    vec2 shift;
    explicit Dice(uint32_t seed) {
        Rng r(seed);
        r.next();
        shift = {r.f(), r.f()};
    }
    vec2 next() {
        const float k = static_cast<float>(++n);
        return glm::fract(shift + vec2(k * 0.7548776662f, k * 0.5698402910f));
    }
};
void aside(vec3 n, vec3& t, vec3& b) {
    t = glm::normalize(glm::cross(n, std::abs(n.y) < 0.9f ? vec3(0, 1, 0) : vec3(1, 0, 0)));
    b = glm::cross(n, t);
}
vec3 leaving(vec3 n, vec2 e) {  // more of them straight up than along the surface, as light goes
    vec3 t, b;
    aside(n, t, b);
    const float r = std::sqrt(e.x), a = 2 * PI * e.y;
    return t * (r * std::cos(a)) + b * (r * std::sin(a)) + n * std::sqrt(std::max(0.0f, 1 - e.x));
}
template <class F>
void everyone(size_t n, F f) {
    std::atomic<size_t> next{0};
    std::vector<std::thread> all;
    for (unsigned t = 0; t < std::max(1u, std::thread::hardware_concurrency()); ++t)
        all.emplace_back([&] {
            for (size_t from; (from = next.fetch_add(256)) < n;)
                for (size_t k = from; k < std::min(n, from + 256); ++k) f(k);
        });
    for (auto& t : all) t.join();
}
float bright(vec3 c) { return glm::dot(c, vec3(0.2126f, 0.7152f, 0.0722f)); }
}  // namespace

void Lightfield::lay(Place& place, const std::function<void(Vertex&)>& wear) {
    if (name.empty()) return;
    Mesh& m = place.solid;
    cut(m, lo, hi, [&](vec3 p) {
        float far = 1;
        if (closer < 1)
            for (const Bulb& b : bulbs) far = std::min(far, glm::smoothstep(0.4f, 1.7f, glm::distance(p, b.at)));
        return finest * glm::mix(closer, 1.0f, far);
    });
    if (wear)
        for (Vertex& v : m.v)
            if (glm::all(glm::greaterThan(v.p, lo)) && glm::all(glm::lessThan(v.p, hi))) wear(v);
    middle_ = vec3(0);
    for (const Vertex& v : m.v)
        if (glm::dot(v.p, v.p) < 1e9f) middle_ += v.p / static_cast<float>(m.v.size());
    if (!again) {
        try {
            if (unpack(asset("assets/light/" + name + ".light"), m.v.size(), middle_)) return;
        } catch (const std::exception&) {}
        std::fprintf(stderr, "light: %s is not on file as it is now, working it out\n", name.c_str());
    }
    solve(place, again ? again : 48, again > 200 ? 4 : 2);
}

void Lightfield::solve(const Place& place, int rays, int steps) {
    const Mesh& m = place.solid;
    const vec3 more(0.6f);
    std::vector<Triangle> all;
    for (size_t k = 0; k < m.i.size(); k += 3) {
        const Vertex &a = m.v[m.i[k]], &b = m.v[m.i[k + 1]], &c = m.v[m.i[k + 2]];
        const vec3 l = glm::min(a.p, glm::min(b.p, c.p)), h = glm::max(a.p, glm::max(b.p, c.p));
        if (glm::any(glm::greaterThan(l, hi + more)) || glm::any(glm::lessThan(h, lo - more)) || static_cast<int>(a.material) == M_GLOW || !(glm::dot(l, l) + glm::dot(h, h) < 1e9f)) continue;
        const vec3 tint = vec3(a.tint + b.tint + c.tint) / 3.0f;
        all.push_back({a.p, b.p - a.p, c.p - a.p, a.n + b.n + c.n, glm::min(kBack[layerOf(static_cast<int>(a.material + 0.5f))] * tint, vec3(0.85f)), {m.i[k], m.i[k + 1], m.i[k + 2]}});
    }
    const Tree tree(std::move(all));
    const vec4 great = place.key;
    const auto within = [&](vec3 p) { return glm::all(glm::greaterThan(p, lo - 0.02f)) && glm::all(glm::lessThan(p, hi + 0.02f)); };
    std::vector<uint32_t> mine;
    for (size_t k = 0; k < m.v.size(); ++k)
        if (within(m.v[k].p) && static_cast<int>(m.v[k].material) != M_VOID) mine.push_back(static_cast<uint32_t>(k));

    // Where each one looks from: a little in from the edge of its faces, and a little off them.
    std::vector<vec3> from(m.v.size(), vec3(0)), out(m.v.size());
    std::vector<float> weight(m.v.size(), 0);
    for (size_t k = 0; k < m.i.size(); k += 3) {
        const vec3 c = (m.v[m.i[k]].p + m.v[m.i[k + 1]].p + m.v[m.i[k + 2]].p) / 3.0f;
        for (int j = 0; j < 3; ++j) from[m.i[k + static_cast<size_t>(j)]] += c, weight[m.i[k + static_cast<size_t>(j)]] += 1;
    }
    for (size_t k = 0; k < m.v.size(); ++k) {
        const vec3 n = glm::dot(m.v[k].n, m.v[k].n) > 1e-8f ? glm::normalize(m.v[k].n) : vec3(0, 1, 0), c = weight[k] > 0 ? from[k] / weight[k] : m.v[k].p;
        out[k] = n;
        from[k] = glm::mix(m.v[k].p, c, 0.30f) + n * 0.004f;
    }

    // Straight from the lamps.
    const auto lamps = [&](vec3 p, vec3 n, Dice& dice, int tries, bool less = false) {
        vec3 sum(0);
        for (const Bulb& b : bulbs)
            for (int k = 0; k < (less && b.drawn ? 0 : tries); ++k) {
                const vec2 e = dice.next();
                const float z = 1 - 2 * e.x, r = std::sqrt(std::max(0.0f, 1 - z * z));
                const vec3 to = b.at + vec3(r * std::cos(2 * PI * e.y), z, r * std::sin(2 * PI * e.y)) * b.r - p;
                const float d2 = glm::dot(to, to), d = std::sqrt(d2), nl = glm::dot(n, to) / d;
                if (nl > 0 && tree.cast(p, to / d, d - 0.01f, true).which == ~0u) sum += b.color * nl / (d2 + b.r * b.r) / static_cast<float>(tries);
            }
        return sum;
    };
    const auto greatLight = [&](vec3 p, vec3 n) {  // for a great light of one; its color comes when it is drawn
        const vec3 to = great.w < 0.5f ? vec3(great) * 60.0f : vec3(great) - p;  // the moon, or a lamp
        const float d2 = glm::dot(to, to), d = std::sqrt(d2), nl = glm::dot(n, to) / d;
        const vec4 c = place.keyView * vec4(p, 1);
        if (nl <= 0 || c.w <= 0 || std::max(std::abs(c.x), std::abs(c.y)) > c.w) return 0.0f;
        return tree.cast(p, to / d, d - 0.02f, true).which == ~0u ? nl * (great.w > 1.5f ? 1.0f / (d2 + 0.15f) : 1.0f) : 0.0f;
    };
    std::vector<vec3> direct(m.v.size(), vec3(0)), now[2], next[2];
    for (int l = 0; l < 2; ++l) now[l].assign(m.v.size(), vec3(0)), next[l].assign(m.v.size(), vec3(0));
    const int tries = rays > 100 ? 24 : 4;
    everyone(mine.size(), [&](size_t j) {
        const uint32_t k = mine[j];
        Dice dice(k * 2u + 1u);
        const vec3 base = from[k] - out[k] * 0.004f, there = lamps(from[k], out[k], dice, tries), behind = lamps(base - out[k] * 0.004f, -out[k], dice, 4);
        direct[k] = there;
        now[1][k] = vec3(greatLight(from[k], out[k]));
        const float other = greatLight(base - out[k] * 0.004f, -out[k]);
        const bool shade = std::any_of(bulbs.begin(), bulbs.end(), [&](const Bulb& b) { return glm::distance(b.at, base) < 0.16f; });
        const auto near = [&](float side, float far) { return tree.cast(base + out[k] * (side * 0.004f), out[k] * side, far, true).which != ~0u; };
        const bool lies = near(-1, 0.06f), under = near(1, 0.06f) && !near(-1, 0.30f);  // cloth on a bed has one side only, whichever way it was made
        if (!shade && !lies && (under || bright(there) + now[1][k].x < 0.05f * (bright(behind) + other))) {  // a thin thing, made facing the other way
            out[k] = -out[k];
            from[k] = base + out[k] * 0.004f;
            direct[k] = lamps(from[k], out[k], dice, tries);
            now[1][k] = vec3(other);
        }
        now[0][k] = direct[k];
    });
    const std::vector<vec3> first = now[1];
    std::vector<vec3> kept = direct;  // of the light straight from the lamps, what is not drawn by the lamp itself
    if (std::any_of(bulbs.begin(), bulbs.end(), [](const Bulb& b) { return b.drawn; }))
        everyone(mine.size(), [&](size_t j) {
            Dice dice(mine[j] * 2u + 1u);
            kept[mine[j]] = lamps(from[mine[j]], out[mine[j]], dice, tries, true);
        });

    // And then round and round.
    std::vector<float> open(m.v.size(), 1);
    std::vector<char> lost(m.v.size(), 0);
    const auto seen = [&](vec3 p, vec3 d, vec3 got[2], float& far, bool& inside) {
        const Struck s = tree.cast(p, d, 60);
        far = s.t, inside = false;
        got[0] = got[1] = vec3(0);
        if (s.which == ~0u) {
            got[0] = sky;
            return;
        }
        const Triangle& t = tree.triangle(s.which);
        inside = glm::dot(t.out, d) > 0 && s.t < 0.35f;
        for (int l = 0; l < 2; ++l) got[l] = t.back * (now[l][t.i[0]] * (1 - s.u - s.v) + now[l][t.i[1]] * s.u + now[l][t.i[2]] * s.v);
    };
    for (int step = 0; step < steps; ++step) {
        const bool last = step == steps - 1;
        const int n = last ? rays : std::max(32, rays / 6);
        everyone(mine.size(), [&](size_t j) {
            const uint32_t k = mine[j];
            Dice dice(k * 7u + static_cast<uint32_t>(step) * 131u + 5u);
            vec3 sum[2] = {vec3(0), vec3(0)};
            float air = 0;
            int within_ = 0;
            for (int r = 0; r < n; ++r) {
                vec3 got[2];
                float far;
                bool inside;
                seen(from[k], leaving(out[k], dice.next()), got, far, inside);
                sum[0] += got[0], sum[1] += got[1];
                air += 1 - std::exp(-far / 0.45f);
                within_ += inside;
            }
            next[0][k] = (last ? kept[k] : direct[k]) + sum[0] / static_cast<float>(n);
            next[1][k] = (last ? vec3(0) : first[k]) + sum[1] / static_cast<float>(n);
            open[k] = air / static_cast<float>(n);
            lost[k] = within_ * 10 > n * 4;
        });
        if (!last) std::swap(now[0], next[0]), std::swap(now[1], next[1]);  // the air below still wants the lights themselves on the walls
    }

    // The air, for whoever stands in it.
    cells = glm::max(glm::ivec3(glm::ceil((hi - lo) / cell)), glm::ivec3(2));
    const size_t count = static_cast<size_t>(cells.x) * cells.y * cells.z;
    for (auto& a : air) a.assign(count * 3, vec4(0));
    std::vector<char> solid(count, 0);
    everyone(count, [&](size_t k) {
        const glm::ivec3 c(static_cast<int>(k % static_cast<size_t>(cells.x)), static_cast<int>(k / static_cast<size_t>(cells.x) % static_cast<size_t>(cells.y)), static_cast<int>(k / (static_cast<size_t>(cells.x) * cells.y)));
        const vec3 p = lo + (vec3(c) + 0.5f) / vec3(cells) * (hi - lo);
        Dice dice(static_cast<uint32_t>(k) * 3u + 11u);
        const int n = std::max(64, rays / 2);
        int within_ = 0;
        vec4 sum[2][3] = {};
        const auto count_ = [&](int layer, vec3 light, vec3 way) {
            for (int q = 0; q < 3; ++q) sum[layer][q] += vec4(0.07958f, 0.15915f * way.x, 0.15915f * way.y, 0.15915f * way.z) * light[q];
        };
        for (int r = 0; r < n; ++r) {
            const vec2 e = dice.next();
            const float y = 1 - 2 * e.x, s = std::sqrt(std::max(0.0f, 1 - y * y));
            const vec3 d(s * std::cos(2 * PI * e.y), y, s * std::sin(2 * PI * e.y));
            vec3 got[2];
            float far;
            bool inside;
            seen(p, d, got, far, inside);
            within_ += inside;
            for (int l = 0; l < 2; ++l) count_(l, got[l] * (4 * PI / static_cast<float>(n)), d);
        }
        for (const Bulb& b : bulbs)
            for (int t = 0; t < (b.drawn ? 0 : 8); ++t) {
                const vec2 e = dice.next();
                const float z = 1 - 2 * e.x, r = std::sqrt(std::max(0.0f, 1 - z * z));
                const vec3 to = b.at + vec3(r * std::cos(2 * PI * e.y), z, r * std::sin(2 * PI * e.y)) * b.r - p;
                const float d2 = glm::dot(to, to), d = std::sqrt(d2);
                if (d > 0.02f && tree.cast(p, to / d, d - 0.01f, true).which == ~0u) count_(0, b.color * PI / (d2 + b.r * b.r) / 8.0f, to / d);
            }
        for (int l = 0; l < 2; ++l)
            for (int q = 0; q < 3; ++q) air[l][count * static_cast<size_t>(q) + k] = sum[l][q];
        solid[k] = within_ * 10 > n * 3;
    });
    for (int pass = 0; pass < 4; ++pass) {  // nobody stands inside a wall, but the points around him reach there
        const std::vector<char> was = solid;
        for (size_t k = 0; k < count; ++k) {
            if (!was[k]) continue;
            const glm::ivec3 c(static_cast<int>(k % static_cast<size_t>(cells.x)), static_cast<int>(k / static_cast<size_t>(cells.x) % static_cast<size_t>(cells.y)), static_cast<int>(k / (static_cast<size_t>(cells.x) * cells.y)));
            vec4 sum[2][3] = {};
            float n = 0;
            for (int z = -1; z <= 1; ++z)
                for (int y = -1; y <= 1; ++y)
                    for (int x = -1; x <= 1; ++x) {
                        const glm::ivec3 q = c + glm::ivec3(x, y, z);
                        if (glm::any(glm::lessThan(q, glm::ivec3(0))) || glm::any(glm::greaterThanEqual(q, cells))) continue;
                        const size_t o = static_cast<size_t>(q.x) + static_cast<size_t>(cells.x) * (static_cast<size_t>(q.y) + static_cast<size_t>(cells.y) * static_cast<size_t>(q.z));
                        if (was[o]) continue;
                        n += 1;
                        for (int l = 0; l < 2; ++l)
                            for (size_t w = 0; w < 3; ++w) sum[l][w] += air[l][count * w + o];
                    }
            if (n == 0) continue;
            solid[k] = 0;
            for (int l = 0; l < 2; ++l)
                for (size_t w = 0; w < 3; ++w) air[l][count * w + k] = sum[l][w] / n;
        }
    }
    std::swap(now[0], next[0]), std::swap(now[1], next[1]);

    // A vertex buried in something else would draw a dark smear out of it: it takes its neighbors' word instead.
    // And what is left of the graininess goes, between neighbors that face the same way.
    for (int pass = 0; pass < 6; ++pass) {
        const std::vector<char> was = lost;
        std::vector<vec3> sum[2] = {std::vector<vec3>(m.v.size(), vec3(0)), std::vector<vec3>(m.v.size(), vec3(0))};
        std::vector<float> n(m.v.size(), 0);
        for (size_t k = 0; k < m.i.size(); k += 3)
            for (size_t j = 0; j < 3; ++j) {
                const uint32_t a = m.i[k + j], b = m.i[k + (j + 1) % 3];
                for (const auto& [x, y] : {std::pair{a, b}, std::pair{b, a}}) {
                    if (was[y] || glm::dot(out[x], out[y]) < 0.9f) continue;
                    n[x] += 1;
                    for (int l = 0; l < 2; ++l) sum[l][x] += now[l][y];
                }
            }
        for (uint32_t k : mine) {
            if (n[k] == 0) continue;
            const float mix = was[k] ? 1.0f : pass < 2 ? 0.35f : 0.0f;
            for (int l = 0; l < 2; ++l) now[l][k] = glm::mix(now[l][k], sum[l][k] / n[k], mix);
            lost[k] = 0;
        }
    }

    for (int l = 0; l < 2; ++l) {
        std::vector<float> all_;
        for (uint32_t k : mine) all_.push_back(std::max(now[l][k].x, std::max(now[l][k].y, now[l][k].z)));
        if (all_.empty()) all_.push_back(1);
        const size_t top = all_.size() - 1 - all_.size() / 2000;  // the few spots that all but touch a lamp do not count
        std::nth_element(all_.begin(), all_.begin() + static_cast<std::ptrdiff_t>(top), all_.end());
        most[l] = std::max(all_[top], 1e-6f);
    }
    laid.assign(m.v.size() * 8, 0);
    for (uint32_t k : mine) {
        for (int l = 0; l < 2; ++l)
            for (int q = 0; q < 3; ++q) laid[k * 8u + static_cast<size_t>(l * 4 + q)] = static_cast<uint8_t>(255 * std::cbrt(glm::clamp(now[l][k][q] / most[l], 0.0f, 1.0f)) + 0.5f);
        laid[k * 8u + 3] = static_cast<uint8_t>(255 * glm::clamp(open[k], 0.0f, 1.0f) + 0.5f);
    }
}

// On file: only what is in the room, for the rest is dark.
std::string Lightfield::pack() const {
    std::string s = "LGT3";
    const auto put = [&](const auto& v) { s.append(reinterpret_cast<const char*>(&v), sizeof v); };
    std::vector<uint32_t> runs;  // so many without, so many with, and so on
    std::string some;
    bool with = false;
    uint32_t n = 0;
    for (size_t k = 0; k < laid.size(); k += 8) {
        bool lit = false;
        for (size_t j = 0; j < 8; ++j) lit |= laid[k + j] != 0;
        if (lit != with) runs.push_back(n), n = 0, with = lit;
        ++n;
        if (lit) some.append(reinterpret_cast<const char*>(&laid[k]), 8);
    }
    runs.push_back(n);
    put(static_cast<uint32_t>(laid.size() / 8)), put(middle_), put(most[0]), put(most[1]), put(cells), put(static_cast<uint32_t>(runs.size()));
    s.append(reinterpret_cast<const char*>(runs.data()), runs.size() * 4);
    s += some;
    for (const auto& a : air)
        for (const vec4& v : a)
            for (int q = 0; q < 4; ++q) put(static_cast<int16_t>(glm::clamp(std::copysign(std::sqrt(std::abs(v[q])), v[q]) * 4096.0f, -32767.0f, 32767.0f)));
    return s;
}

bool Lightfield::unpack(const std::string& s, size_t vertices, vec3 middle) {
    size_t at = 4;
    const auto take = [&](auto& v) {
        if (at + sizeof v > s.size()) return false;
        std::memcpy(&v, s.data() + at, sizeof v);
        at += sizeof v;
        return true;
    };
    uint32_t n = 0, count = 0;
    vec3 was(0);
    if (s.compare(0, 4, "LGT3") != 0 || !take(n) || !take(was) || !take(most[0]) || !take(most[1]) || !take(cells) || !take(count)) return false;
    if (n != vertices || glm::distance(was, middle) > 2e-3f) return false;
    std::vector<uint32_t> runs(count);
    for (uint32_t& r : runs)
        if (!take(r)) return false;
    laid.assign(vertices * 8, 0);
    size_t v = 0;
    for (size_t k = 0; k < runs.size(); ++k) {
        const size_t bytes = static_cast<size_t>(runs[k]) * 8;
        if (v + bytes > laid.size() || (k % 2 && at + bytes > s.size())) return laid.clear(), false;
        if (k % 2) std::memcpy(&laid[v], s.data() + at, bytes), at += bytes;
        v += bytes;
    }
    for (auto& a : air) {
        a.assign(static_cast<size_t>(cells.x) * cells.y * cells.z * 3, vec4(0));
        for (vec4& q : a)
            for (int j = 0; j < 4; ++j) {
                int16_t x = 0;
                if (!take(x)) return laid.clear(), false;
                q[j] = std::copysign(static_cast<float>(x) * static_cast<float>(x) / (4096.0f * 4096.0f), static_cast<float>(x));
            }
    }
    return true;
}
