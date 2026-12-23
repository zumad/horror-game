// The place: foot of the dam, the mud, and the well house. Meters, y up.
// The well is at the origin. The door faces +z, toward the dam. Main Street goes off to -z.
#pragma once
#include <string>
#include <vector>

#include <glm/glm.hpp>

#include "place.h"

float broadGround(glm::vec2 p);  // the lie of the land, without its lumps
float pathX(float z);            // where the way runs, dam to Main Street

struct World : Place {
    static constexpr float kRoom = 3.0f;       // inner radius
    static constexpr float kHouse = 3.95f;     // half the outer width
    static constexpr float kDoorHalf = 0.53f;
    static constexpr float kDoorTop = 2.02f;
    static constexpr float kCeiling = 2.3f;
    static constexpr float kFlood = -0.17f;    // water level after the call
    static constexpr float kNorth = -27.0f;    // where Main Street begins
    static constexpr float kSouth = 41.6f;     // the foot of the stair

    glm::vec3 phone{0};
    std::vector<glm::vec3> figureSpots;  // x, z, yaw

    void build();
    static bool indoors(glm::vec3 p);
    bool inside(glm::vec3 p) const override { return indoors(p); }
    float groundAt(glm::vec2 p) const override;
    glm::vec2 walk(glm::vec2 from, glm::vec2 to, float r) const override;
    Hit cast(glm::vec3 origin, glm::vec3 dir) const override;

private:
    void buildGround();
    void buildHouse();
    void buildContents();
    void buildOutside();
    void buildFigure();
    void buildScenery();  // scenery.cpp
};
