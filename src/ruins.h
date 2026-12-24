// What is left standing in Harken: houses, chimneys, and what was in them.
#pragma once
#include <vector>

#include "geometry.h"

inline const glm::vec3 kGrayWood(0.95f, 0.93f, 0.90f), kDarkWood(0.55f, 0.52f, 0.48f);

// A board or a wall panel spanned by two edges.
Mesh::Grain grainOf(glm::vec3 d);  // the way the grain of a piece this long would run
void slab(Mesh& m, glm::vec3 corner, glm::vec3 u, glm::vec3 v, float thick, Material mat, glm::vec3 tint, float wet = 0.6f);
void beam(Mesh& m, glm::vec3 a, glm::vec3 b, float r, Material mat, glm::vec3 tint, float wet = 0.6f);

struct House {
    float w, d, wall, roof;  // meters: along x, along z, height to the eaves, eaves to ridge
    float wallsLost, roofLost;
    int windows;
    float tower = 0;         // height of a square tower on the front, 0 for none
    glm::vec3 paint = kGrayWood;
};
Mesh house(const House& h, uint32_t seed);
Mesh chimney(float height, uint32_t seed, int detail);
void bareRoots(Mesh& m, glm::vec3 p, float r, int count, int sides, uint32_t id);  // round the foot of a trunk, where the ground was
void drownedTree(Mesh& m, glm::vec3 p, glm::vec3 dir, float r, float len, int depth, uint32_t id);

// A building near enough to see the nails: clapboards, frame, what is left of the roof.
struct Opening { float x0, y0, x1, y1; };  // on a wall; a door when it starts at the floor
struct Framed {
    float w, d, high, peak;       // along the street, away from it, to the eaves, and up to the ridge
    bool gableFront;              // the ridge runs away from the street
    glm::vec3 paint;
    float lost, roofLost[2];      // how much of the siding has gone, and of each side of the roof
    std::vector<Opening> front, left, right, back;  // seen from outside, each from its own left
    bool lined = false;           // boards on the inside too
    bool fresh = false;           // as it was before the water: glass, paint and no weed
    glm::vec4 shaft{0};           // x0, z0, x1, z1 where a tower comes up through the roof, when the ridge runs away from the street
};
// The front runs along +x from the origin and faces +z. The floor is at 0.
Mesh framed(const Framed& f, uint32_t seed);
Mesh doorLeaf(float w, float h, glm::vec3 paint);  // hinge at the origin, runs along +x
void hangWeed(Mesh& m, glm::vec3 from, float len, float width, uint32_t seed);

Mesh wheel(float r, int spokes, Material mat, glm::vec3 tint);
Mesh truck();  // nose at +z
Mesh stove();
Mesh barrel(Rng& rng);
Mesh transit();
Mesh bedstead();
