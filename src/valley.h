// The valley every outdoor scene of Harken stands in: its hills, the woods above the old
// shoreline, the town on the ridge, and what the lake left lying on its bed.
#pragma once
#include <functional>
#include <vector>

#include "geometry.h"

float broadGround(glm::vec2 p);  // the lie of the land, without its lumps; the well house is at the origin
float pathX(float z);            // where the way runs, dam to Main Street
constexpr float kShore = 30.0f;  // how high the water stood for twenty-nine years

// The valley as one scene sees it: its own origin, its own ground.
struct Valley {
    std::function<float(glm::vec2)> height;  // the ground, lumps and all, at a point of this scene
    glm::vec2 lo, hi;                        // what to cover
    glm::vec4 kept;                          // x0, z0, x1, z1: where the scene does its own furnishing
    float shore;                             // the old waterline
    float village;                           // z of the middle of New Harken
};
// The far ground, down to the edge of what can be seen. Under `near` (x0, z0, x1, z1) finer ground lies over it.
Mesh farGround(const Valley& v, glm::vec4 near);
// Mud below the old waterline, a bleached band of stones along it, and leaves under the trees above.
void tintGround(Mesh& ground, float shore);
void woods(Mesh& m, const Valley& v, int trees, uint32_t seed);
void lakeBed(Mesh& m, const Valley& v, uint32_t seed);  // stumps, boulders, field walls, dead trees, all the way up
// Houses on the ridge, most of them dark. Adds a light for each window that is lit; the red one is the diner's sign.
void newHarken(Mesh& m, std::vector<glm::vec4>& lights, const Valley& v, uint32_t seed);
// A power pole that stood in the lake. The company took its wire before the water came.
void deadPole(Mesh& m, const glm::mat4& at, float high, Rng& rng);
// The dam, `o` being where the well house stands: the stair up its face from the ground at `foot`, which gives
// where it ends, and the crest with the gatehouse on it, which gives where its lamp hangs.
glm::vec3 damStair(Mesh& m, glm::vec3 o, float foot, bool close);
glm::vec3 damTop(Mesh& m, glm::vec3 o, glm::vec3 stairTop, bool close);
