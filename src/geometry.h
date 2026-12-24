// Procedural modelling. Everything in the game is built from these shapes at start-up.
#pragma once
#include <cstdint>
#include <functional>
#include <vector>

#include <glm/glm.hpp>

// Layers of the material texture array. materials.glsl must list them in the same order.
enum Material : int {
    M_STONE, M_MUD, M_IRON, M_WOOD, M_CANVAS, M_WOOL, M_KNIT, M_CONCRETE,
    M_SILT, M_WEED, M_SHELL, M_LEATHER, M_LEAD, M_PAINT, M_GLASS, M_VOID,
    M_PLASTER, M_VARNISH, M_PAPER, M_ENAMEL,
    M_SKIN, M_HAIR, M_CLOTH, M_CHROME, M_CHECK,
    M_COUNT,
    M_GLOW = M_COUNT,  // gives light; tint.a over 0.5 follows the place's great light
    M_FACE, M_STRAND, M_EYE,  // on figures only (tools/people): painted skin, strips of hair, and eyes
    M_TILE, M_VINYL, M_LAMINATE, M_STEEL, M_BARK,  // more layers
    M_LITTER, M_GRAVEL,       // what lies on the lake bed. Only the ground uses these, by itself
    M_END,
    M_FLAME = M_END,  // a card with a fire on it, x and y in meters from the middle of its foot
    // no more layers after this
};
constexpr int kLayers = M_COUNT + M_END - M_TILE;
constexpr int layerOf(int material) { return material < M_TILE ? material : material - M_TILE + M_COUNT; }

struct Vertex {
    glm::vec3 p;
    glm::vec3 n;
    glm::vec4 tint{1.0f};  // rgb multiplies the albedo, a is how wet it is
    float material = 0;
    float bend = 0;  // how far it goes with the jaw when a mouth opens. Below nothing: which way the grain runs
};

struct Mesh {
    std::vector<Vertex> v;
    std::vector<uint32_t> i;

    Mesh& add(const Mesh& m, const glm::mat4& t = glm::mat4(1.0f));
    Mesh& paint(Material m, glm::vec3 tint = glm::vec3(1.0f), float wet = 0.0f);
    enum Grain { Across, Up, Deep };  // along x, y or z
    Mesh& grain(Grain g);
    Mesh& smooth();  // recompute normals from the triangles
};

struct Rng {
    uint32_t s;
    explicit Rng(uint32_t seed) : s(seed * 747796405u + 2891336453u) {}
    uint32_t next();
    float f() { return static_cast<float>(next() >> 8) / 16777216.0f; }
    float range(float a, float b) { return a + (b - a) * f(); }
};

float noise3(glm::vec3 p);  // -1..1
float fbm(glm::vec3 p, int octaves);

glm::mat4 place(glm::vec3 pos, float yaw = 0, glm::vec3 scale = glm::vec3(1), float pitch = 0, float roll = 0);

// A box with rounded, chipped edges: field stones, posts, steps.
Mesh stoneBlock(glm::vec3 size, float roundness, float rough, uint32_t seed, int div = 5);
Mesh box(glm::vec3 size, float bevel = 0.0f);
Mesh tube(const std::vector<glm::vec3>& path, const std::vector<float>& radius, int sides, bool caps = true);
Mesh lathe(const std::vector<glm::vec2>& profile, int sides);  // (radius, height)
Mesh ribbon(const std::vector<glm::vec3>& path, float width, glm::vec3 side, uint32_t seed);
Mesh musselShell(float length);
// A sheet over u, v in 0..1
Mesh sheet(int nu, int nv, const std::function<glm::vec3(float, float)>& f);
// Turns a signed distance function into a surface (naive surface nets).
Mesh surface(const std::function<float(glm::vec3)>& sdf, glm::vec3 lo, glm::vec3 hi, float cell);
// The same, for small cells: skips what is far from the surface, and takes the normals from the function.
Mesh sculpt(const std::function<float(glm::vec3)>& sdf, glm::vec3 lo, glm::vec3 hi, float cell);

float sdCapsule(glm::vec3 p, glm::vec3 a, glm::vec3 b, float ra, float rb);
float sdRoundBox(glm::vec3 p, glm::vec3 half, float r);
float sdEllipsoid(glm::vec3 p, glm::vec3 r);
float smin(float a, float b, float k);
inline float smax(float a, float b, float k) { return -smin(-a, -b, k); }
