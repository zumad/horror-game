#include "geometry.h"

#include <algorithm>
#include <cmath>
#include <thread>
#include <unordered_map>

#include <glm/gtc/matrix_transform.hpp>

using glm::mat3;
using glm::mat4;
using glm::vec2;
using glm::vec3;

uint32_t Rng::next() {
    s = s * 747796405u + 2891336453u;
    const uint32_t w = ((s >> ((s >> 28u) + 4u)) ^ s) * 277803737u;
    return (w >> 22u) ^ w;
}

static float hash3(int x, int y, int z) {
    uint32_t h = static_cast<uint32_t>(x) * 374761393u + static_cast<uint32_t>(y) * 668265263u +
                 static_cast<uint32_t>(z) * 2147483647u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return static_cast<float>(h & 0xffffffu) / 8388607.5f - 1.0f;
}

float noise3(vec3 p) {
    const vec3 fl = glm::floor(p);
    vec3 f = p - fl;
    f = f * f * f * (f * (f * 6.0f - 15.0f) + 10.0f);
    const int x = static_cast<int>(fl.x), y = static_cast<int>(fl.y), z = static_cast<int>(fl.z);
    auto lerp = [](float a, float b, float t) { return a + (b - a) * t; };
    auto row = [&](int yy, int zz) { return lerp(hash3(x, yy, zz), hash3(x + 1, yy, zz), f.x); };
    return lerp(lerp(row(y, z), row(y + 1, z), f.y), lerp(row(y, z + 1), row(y + 1, z + 1), f.y), f.z);
}

float fbm(vec3 p, int octaves) {
    float sum = 0, amp = 0.5f;
    for (int o = 0; o < octaves; ++o) {
        sum += amp * noise3(p);
        p = p * 2.03f + vec3(17.1f, 9.2f, 31.7f);
        amp *= 0.5f;
    }
    return sum;
}

mat4 place(vec3 pos, float yaw, vec3 scale, float pitch, float roll) {
    mat4 m = glm::translate(mat4(1.0f), pos);
    m = glm::rotate(m, yaw, vec3(0, 1, 0));
    m = glm::rotate(m, pitch, vec3(1, 0, 0));
    m = glm::rotate(m, roll, vec3(0, 0, 1));
    return glm::scale(m, scale);
}

Mesh& Mesh::add(const Mesh& m, const mat4& t) {
    const uint32_t base = static_cast<uint32_t>(v.size());
    const mat3 nm = glm::transpose(glm::inverse(mat3(t)));
    const bool flip = glm::determinant(mat3(t)) < 0;
    float turned[3];  // the grain goes round with the wood
    for (int k = 0; k < 3; ++k) {
        const vec3 a = glm::abs(vec3(t[k]));
        turned[k] = a.y > std::max(a.x, a.z) * 1.001f ? -1.0f : a.z > a.x * 1.001f ? -2.0f : 0.0f;
    }
    for (Vertex x : m.v) {
        x.p = vec3(t * glm::vec4(x.p, 1));
        x.n = glm::normalize(nm * x.n);
        if (x.bend <= 0 && (static_cast<int>(x.material) == M_WOOD || static_cast<int>(x.material) == M_VARNISH)) x.bend = turned[static_cast<int>(-x.bend)];
        v.push_back(x);
    }
    for (size_t k = 0; k + 2 < m.i.size(); k += 3) {
        i.push_back(base + m.i[k]);
        i.push_back(base + m.i[k + (flip ? 2 : 1)]);
        i.push_back(base + m.i[k + (flip ? 1 : 2)]);
    }
    return *this;
}

Mesh& Mesh::paint(Material m, vec3 tint, float wet) {
    for (Vertex& x : v) {
        x.material = static_cast<float>(m);
        x.tint = glm::vec4(tint, wet);
    }
    return *this;
}

Mesh& Mesh::grain(Grain g) {
    for (Vertex& x : v) x.bend = -static_cast<float>(g);
    return *this;
}

Mesh& Mesh::smooth() {
    for (Vertex& x : v) x.n = vec3(0);
    for (size_t k = 0; k + 2 < i.size(); k += 3) {
        const vec3 a = v[i[k]].p, b = v[i[k + 1]].p, c = v[i[k + 2]].p;
        const vec3 n = glm::cross(b - a, c - a);
        for (int j = 0; j < 3; ++j) v[i[k + j]].n += n;
    }
    for (Vertex& x : v) {
        const float l = glm::length(x.n);
        x.n = l > 1e-12f ? x.n / l : vec3(0, 1, 0);
    }
    return *this;
}

// Six div x div faces whose shared corners are welded, so normals stay smooth across edges.
static Mesh cubeGrid(int div) {
    Mesh m;
    std::unordered_map<int, uint32_t> seen;
    const int s = div + 1;
    auto vert = [&](int x, int y, int z) {
        const int key = (x * s + y) * s + z;
        auto [it, fresh] = seen.try_emplace(key, static_cast<uint32_t>(m.v.size()));
        if (fresh) {
            Vertex k;
            k.p = vec3(x, y, z) / static_cast<float>(div) * 2.0f - 1.0f;
            m.v.push_back(k);
        }
        return it->second;
    };
    for (int axis = 0; axis < 3; ++axis)
        for (int side = 0; side < 2; ++side)
            for (int a = 0; a < div; ++a)
                for (int b = 0; b < div; ++b) {
                    auto at = [&](int da, int db) {
                        glm::ivec3 c;
                        c[axis] = side * div;
                        c[(axis + 1) % 3] = a + da;
                        c[(axis + 2) % 3] = b + db;
                        return vert(c.x, c.y, c.z);
                    };
                    const uint32_t q[4] = {at(0, 0), at(1, 0), at(1, 1), at(0, 1)};
                    if (side)
                        for (int k : {0, 1, 2, 0, 2, 3}) m.i.push_back(q[k]);
                    else
                        for (int k : {0, 2, 1, 0, 3, 2}) m.i.push_back(q[k]);
                }
    return m;
}

Mesh stoneBlock(vec3 size, float roundness, float rough, uint32_t seed, int div) {
    Mesh m = cubeGrid(div);
    const vec3 half = size * 0.5f;
    const float r = roundness * std::min({half.x, half.y, half.z});
    const vec3 off(static_cast<float>(seed % 977) * 3.7f, static_cast<float>(seed % 353) * 1.9f, 0);
    for (Vertex& x : m.v) {
        const vec3 p = x.p * half;
        const vec3 core = glm::clamp(p, -(half - r), half - r);
        vec3 d = p - core;
        const float l = glm::length(d);
        d = l > 1e-6f ? d / l : vec3(0);
        const vec3 q = core + d * r;
        x.p = q + glm::normalize(x.p) * (fbm(q * 5.0f + off, 3) * rough);
    }
    return m.smooth();
}

Mesh box(vec3 size, float bevel) {
    if (bevel > 0) {
        // Bevelled: push a coarse grid out to a rounded box, then keep the faces flat.
        Mesh m = cubeGrid(3);
        const vec3 half = size * 0.5f;
        for (Vertex& x : m.v) {
            vec3 p;
            for (int a = 0; a < 3; ++a) {
                const float t = x.p[a];
                p[a] = std::abs(t) > 0.9f ? half[a] * glm::sign(t) : (half[a] - bevel) * glm::sign(t);
            }
            const vec3 core = glm::clamp(p, -(half - bevel), half - bevel);
            const vec3 d = p - core;
            const float l = glm::length(d);
            x.p = l > 1e-6f ? core + d / l * bevel : p;
        }
        return m.smooth();
    }
    Mesh m;
    const vec3 h = size * 0.5f;
    for (int axis = 0; axis < 3; ++axis)
        for (int side = -1; side <= 1; side += 2) {
            const uint32_t b = static_cast<uint32_t>(m.v.size());
            vec3 n(0);
            n[axis] = static_cast<float>(side);
            for (int k = 0; k < 4; ++k) {
                vec3 p;
                p[axis] = side * h[axis];
                p[(axis + 1) % 3] = (k == 1 || k == 2 ? 1.0f : -1.0f) * h[(axis + 1) % 3];
                p[(axis + 2) % 3] = (k >= 2 ? 1.0f : -1.0f) * h[(axis + 2) % 3];
                m.v.push_back({p, n});
            }
            if (side > 0)
                for (uint32_t k : {0u, 1u, 2u, 0u, 2u, 3u}) m.i.push_back(b + k);
            else
                for (uint32_t k : {0u, 2u, 1u, 0u, 3u, 2u}) m.i.push_back(b + k);
        }
    return m;
}

Mesh tube(const std::vector<vec3>& path, const std::vector<float>& radius, int sides, bool caps) {
    Mesh m;
    const int n = static_cast<int>(path.size());
    vec3 up(0, 1, 0);
    for (int k = 0; k < n; ++k) {
        const vec3 t = glm::normalize(path[std::min(k + 1, n - 1)] - path[std::max(k - 1, 0)]);
        if (std::abs(glm::dot(up, t)) > 0.95f) up = std::abs(t.x) < 0.8f ? vec3(1, 0, 0) : vec3(0, 0, 1);
        const vec3 a = glm::normalize(glm::cross(up, t));
        const vec3 b = glm::cross(t, a);
        up = b;  // carry the frame along so the tube does not twist
        const float r = radius[std::min<size_t>(k, radius.size() - 1)];
        for (int s = 0; s < sides; ++s) {
            const float ang = 6.2831853f * static_cast<float>(s) / static_cast<float>(sides);
            const vec3 d = a * std::cos(ang) + b * std::sin(ang);
            m.v.push_back({path[k] + d * r, d});
        }
    }
    for (int k = 0; k + 1 < n; ++k)
        for (int s = 0; s < sides; ++s) {
            const uint32_t p = k * sides + s, q = k * sides + (s + 1) % sides;
            for (uint32_t x : {p, q, q + sides, p, q + sides, p + sides}) m.i.push_back(x);
        }
    if (caps)
        for (int e = 0; e < 2; ++e) {
            const int k = e ? n - 1 : 0;
            const vec3 t = glm::normalize(e ? path[n - 1] - path[n - 2] : path[0] - path[1]);
            const uint32_t c = static_cast<uint32_t>(m.v.size());
            m.v.push_back({path[k], t});
            for (int s = 0; s < sides; ++s) {
                m.v.push_back({m.v[k * sides + s].p, t});
            }
            for (int s = 0; s < sides; ++s) {
                const uint32_t a = c + 1 + s, b = c + 1 + (s + 1) % sides;
                m.i.push_back(c);
                m.i.push_back(e ? a : b);
                m.i.push_back(e ? b : a);
            }
        }
    const vec3 way = glm::abs(path.back() - path.front());  // the grain of a pole runs along it, not round it
    return m.grain(way.y > std::max(way.x, way.z) ? Mesh::Up : way.z > way.x ? Mesh::Deep : Mesh::Across);
}

Mesh lathe(const std::vector<vec2>& profile, int sides) {
    Mesh m;
    for (const vec2& p : profile)
        for (int s = 0; s < sides; ++s) {
            const float a = 6.2831853f * static_cast<float>(s) / static_cast<float>(sides);
            m.v.push_back({vec3(std::cos(a) * p.x, p.y, std::sin(a) * p.x), vec3(0)});
        }
    for (uint32_t k = 0; k + 1 < profile.size(); ++k)
        for (int s = 0; s < sides; ++s) {
            const uint32_t p = k * sides + s, q = k * sides + (s + 1) % sides;
            for (uint32_t x : {p, p + sides, q + sides, p, q + sides, q}) m.i.push_back(x);
        }
    return m.smooth();
}

Mesh ribbon(const std::vector<vec3>& path, float width, vec3 side, uint32_t seed) {
    Mesh m;
    const int n = static_cast<int>(path.size());
    for (int k = 0; k < n; ++k) {
        const float t = static_cast<float>(k) / static_cast<float>(n - 1);
        const float w = width * (0.35f + 1.6f * t * (1.0f - t) + 0.2f * noise3(vec3(t * 9.0f, seed, 0))) * 0.5f;
        const float tw = noise3(vec3(t * 3.0f, seed, 7)) * 1.6f;
        const vec3 dir = glm::normalize(path[std::min(k + 1, n - 1)] - path[std::max(k - 1, 0)]);
        vec3 s = side - dir * glm::dot(side, dir);
        s = glm::length(s) > 1e-4f ? glm::normalize(s) : vec3(1, 0, 0);
        const vec3 up = glm::cross(dir, s);
        s = s * std::cos(tw) + up * std::sin(tw);
        m.v.push_back({path[k] - s * w, vec3(0)});
        m.v.push_back({path[k] + s * w, vec3(0)});
    }
    for (int k = 0; k + 1 < n; ++k) {
        const uint32_t a = k * 2;
        for (uint32_t x : {a, a + 1, a + 3, a, a + 3, a + 2}) m.i.push_back(x);
    }
    return m.smooth();
}

Mesh musselShell(float length) {
    // Half a teardrop: narrow at the hinge, round at the lip.
    return sheet(12, 8, [length](float u, float v) {
        const float a = (v - 0.5f) * 3.14159265f;
        const float w = std::pow(std::max(0.0f, std::sin(3.14159265f * std::pow(u, 0.62f))), 0.8f) * 0.24f + 0.002f;
        const float ridge = 1.0f + 0.03f * std::sin(u * 60.0f);
        return vec3(std::sin(a) * w * ridge, std::cos(a) * w * 0.75f * ridge, u) * length;
    });
}

Mesh sheet(int nu, int nv, const std::function<vec3(float, float)>& f) {
    Mesh m;
    m.v.reserve((nu + 1) * (nv + 1));
    for (int a = 0; a <= nu; ++a)
        for (int b = 0; b <= nv; ++b)
            m.v.push_back({f(static_cast<float>(a) / nu, static_cast<float>(b) / nv), vec3(0)});
    for (int a = 0; a < nu; ++a)
        for (int b = 0; b < nv; ++b) {
            const uint32_t p = a * (nv + 1) + b, q = p + nv + 1;
            for (uint32_t x : {p, p + 1, q + 1, p, q + 1, q}) m.i.push_back(x);
        }
    return m.smooth();
}

static Mesh nets(const std::vector<float>& d, glm::ivec3 n, vec3 lo, float cell) {
    auto at = [&](int x, int y, int z) -> size_t { return (static_cast<size_t>(z) * n.y + y) * n.x + x; };
    Mesh m;
    std::vector<uint32_t> id(d.size(), 0);
    for (int z = 0; z + 1 < n.z; ++z)
        for (int y = 0; y + 1 < n.y; ++y)
            for (int x = 0; x + 1 < n.x; ++x) {
                vec3 sum(0);
                int count = 0;
                for (int e = 0; e < 12; ++e) {
                    const int axis = e / 4;
                    glm::ivec3 a(0);
                    a[(axis + 1) % 3] = e & 1;
                    a[(axis + 2) % 3] = (e >> 1) & 1;
                    glm::ivec3 b = a;
                    b[axis] = 1;
                    const float da = d[at(x + a.x, y + a.y, z + a.z)], db = d[at(x + b.x, y + b.y, z + b.z)];
                    if ((da < 0) == (db < 0)) continue;
                    vec3 p(a);
                    p[axis] = da / (da - db);
                    sum += p;
                    ++count;
                }
                if (!count) continue;
                id[at(x, y, z)] = static_cast<uint32_t>(m.v.size());
                m.v.push_back({lo + (vec3(x, y, z) + sum / static_cast<float>(count)) * cell, vec3(0)});
            }
    // One quad for every grid edge that crosses the surface.
    for (int z = 1; z + 1 < n.z; ++z)
        for (int y = 1; y + 1 < n.y; ++y)
            for (int x = 1; x + 1 < n.x; ++x)
                for (int axis = 0; axis < 3; ++axis) {
                    glm::ivec3 s(0), u(0), w(0);
                    s[axis] = 1;
                    u[(axis + 1) % 3] = 1;
                    w[(axis + 2) % 3] = 1;
                    const bool in0 = d[at(x, y, z)] < 0, in1 = d[at(x + s.x, y + s.y, z + s.z)] < 0;
                    if (in0 == in1) continue;
                    const uint32_t q0 = id[at(x - u.x - w.x, y - u.y - w.y, z - u.z - w.z)];
                    const uint32_t q1 = id[at(x - w.x, y - w.y, z - w.z)];
                    const uint32_t q2 = id[at(x, y, z)];
                    const uint32_t q3 = id[at(x - u.x, y - u.y, z - u.z)];
                    if (in0)
                        for (uint32_t k : {q0, q1, q2, q0, q2, q3}) m.i.push_back(k);
                    else
                        for (uint32_t k : {q0, q2, q1, q0, q3, q2}) m.i.push_back(k);
                }
    return m.smooth();
}

static glm::ivec3 gridSize(vec3 lo, vec3 hi, float cell) { return glm::ivec3(glm::ceil((hi - lo) / cell)) + 1; }

Mesh surface(const std::function<float(vec3)>& sdf, vec3 lo, vec3 hi, float cell) {
    const glm::ivec3 n = gridSize(lo, hi, cell);
    std::vector<float> d;
    d.reserve(static_cast<size_t>(n.x) * n.y * n.z);
    for (int z = 0; z < n.z; ++z)
        for (int y = 0; y < n.y; ++y)
            for (int x = 0; x < n.x; ++x) d.push_back(sdf(lo + vec3(x, y, z) * cell));
    return nets(d, n, lo, cell);
}

// Shares out n pieces of work that have nothing to do with each other.
static void spread(int n, const std::function<void(int)>& work) {
    const int hands = std::clamp(static_cast<int>(std::thread::hardware_concurrency()), 1, 16);
    std::vector<std::thread> crew;
    for (int h = 1; h < hands; ++h)
        crew.emplace_back([&, h] {
            for (int k = h; k < n; k += hands) work(k);
        });
    for (int k = 0; k < n; k += hands) work(k);
    for (std::thread& t : crew) t.join();
}

Mesh sculpt(const std::function<float(vec3)>& sdf, vec3 lo, vec3 hi, float cell) {
    constexpr int kBlock = 4, kRun = 512;
    const glm::ivec3 n = gridSize(lo, hi, cell);
    std::vector<float> d(static_cast<size_t>(n.x) * n.y * n.z);
    const float clear = 0.87f * kBlock * cell * 1.4f;  // half a block's diagonal, and some
    spread((n.z + kBlock - 1) / kBlock, [&](int slab) {
        for (int by = 0; by < n.y; by += kBlock)
            for (int bx = 0; bx < n.x; bx += kBlock) {
                const glm::ivec3 b(bx, by, slab * kBlock), e = glm::min(b + kBlock, n);
                const float middle = sdf(lo + (vec3(b) + (kBlock - 1) * 0.5f) * cell);
                const bool far = std::abs(middle) > clear;
                for (int z = b.z; z < e.z; ++z)
                    for (int y = b.y; y < e.y; ++y)
                        for (int x = b.x; x < e.x; ++x) d[(static_cast<size_t>(z) * n.y + y) * n.x + x] = far ? middle : sdf(lo + vec3(x, y, z) * cell);
            }
    });
    Mesh m = nets(d, n, lo, cell);
    const float h = cell * 0.55f;
    spread(static_cast<int>(m.v.size() / kRun) + 1, [&](int run) {
        for (size_t k = static_cast<size_t>(run) * kRun; k < std::min(m.v.size(), static_cast<size_t>(run + 1) * kRun); ++k) {
            Vertex& v = m.v[k];
            vec3 slope(0);  // four corners of a tetrahedron are enough
            for (const vec3 c : {vec3(1, -1, -1), vec3(-1, -1, 1), vec3(-1, 1, -1), vec3(1, 1, 1)}) slope += c * sdf(v.p + c * h);
            const float l = glm::length(slope);
            if (l > h * 0.4f) v.n = slope / l;
        }
    });
    return m;
}

float sdCapsule(vec3 p, vec3 a, vec3 b, float ra, float rb) {
    const vec3 pa = p - a, ba = b - a;
    const float h = glm::clamp(glm::dot(pa, ba) / glm::dot(ba, ba), 0.0f, 1.0f);
    return glm::length(pa - ba * h) - glm::mix(ra, rb, h);
}

float sdRoundBox(vec3 p, vec3 half, float r) {
    const vec3 q = glm::abs(p) - half + r;
    return glm::length(glm::max(q, vec3(0))) + std::min(std::max({q.x, q.y, q.z}), 0.0f) - r;
}

float sdEllipsoid(vec3 p, vec3 r) {
    const float a = glm::length(p / r), b = glm::length(p / (r * r));
    return b > 1e-6f ? a * (a - 1) / b : -std::min({r.x, r.y, r.z});
}

float smin(float a, float b, float k) {
    const float h = std::max(k - std::abs(a - b), 0.0f) / k;
    return std::min(a, b) - h * h * k * 0.25f;
}
