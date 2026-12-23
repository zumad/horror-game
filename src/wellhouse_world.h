// The place: foot of the dam, the mud, and the well house. Meters, y up.
// The well is at the origin. The door faces +z, toward the dam. Main Street goes off to -z.
#pragma once
#include <string>
#include <vector>

#include <glm/glm.hpp>

#include "geometry.h"

struct Heightmap {
    int w = 0, h = 0;
    glm::vec2 lo{0}, hi{0};
    std::vector<glm::vec2> data;  // x: height, y: how wet (0 damp, 1 standing water)

    float cell() const { return (hi.x - lo.x) / static_cast<float>(w); }
    bool contains(glm::vec2 p) const { return p.x > lo.x && p.y > lo.y && p.x < hi.x && p.y < hi.y; }
    float height(glm::vec2 p) const;
    // Presses a boot into the ground. Returns the touched texels as x0, y0, x1, y1.
    glm::ivec4 boot(glm::vec2 at, float yaw, bool left, float depth);
};

float broadGround(glm::vec2 p);  // the lie of the land, without its lumps
float pathX(float z);            // where the way runs, dam to Main Street

struct Decal {
    std::string text;
    glm::mat4 transform;  // unit quad in xy, facing +z
    float height;         // of the letters, meters
    glm::vec3 color;
};

struct Thing {
    std::string id;     // matches ExamineDef::id
    glm::vec3 at;       // what the player looks at
    float size;         // how close the look has to be, meters
    float reach;        // how near the player has to stand
    glm::vec3 eye;      // where Walt leans in to; ignored when lean is false
    bool lean;
    bool inside;        // only from inside the well house, or only from outside
};

struct Hit {
    float distance;
    glm::vec3 point, normal, albedo;
};

struct World {
    static constexpr float kRoom = 3.0f;       // inner radius
    static constexpr float kHouse = 3.95f;     // half the outer width
    static constexpr float kDoorHalf = 0.53f;
    static constexpr float kDoorTop = 2.02f;
    static constexpr float kCeiling = 2.3f;
    static constexpr float kFlood = -0.17f;    // water level after the call
    static constexpr float kNorth = -27.0f;    // where Main Street begins
    static constexpr float kSouth = 41.6f;     // the foot of the stair

    Mesh solid, terrain, horizon, floor, figure;
    Heightmap ground, silt;
    std::vector<Decal> decals;
    std::vector<Thing> things;
    std::vector<glm::vec3> pillars;  // x, z, radius: round things you cannot walk through
    std::vector<glm::vec4> blocks;   // x0, z0, x1, z1
    glm::vec3 start{0.6f, 0, 40.4f};
    glm::vec3 phone{0}, lamp{0};
    std::vector<glm::vec3> figureSpots;  // x, z, yaw
    std::vector<glm::vec4> lights;       // windows up on the ridge: x, y, z, how red

    void build();
    static bool indoors(glm::vec3 p);
    float groundAt(glm::vec2 p) const;
    // Slides a walker of radius r from one spot toward another.
    glm::vec2 walk(glm::vec2 from, glm::vec2 to, float r) const;
    Hit cast(glm::vec3 origin, glm::vec3 dir) const;
    const Thing* thing(const std::string& id) const;

private:
    void buildGround();
    void buildHouse();
    void buildContents();
    void buildOutside();
    void buildFigure();
    void buildScenery();  // scenery.cpp
};
