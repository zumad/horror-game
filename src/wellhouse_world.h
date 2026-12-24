// The place: foot of the dam, the mud, and the well house. Meters, y up.
// The well is at the origin. The door faces +z, toward the dam. Main Street goes off to -z.
#pragma once
#include <string>
#include <vector>

#include <glm/glm.hpp>

#include "place.h"
#include "renderer.h"
#include "valley.h"

struct World : Place {
    static constexpr float kRoom = 3.0f;       // inner radius
    static constexpr float kHouse = 3.95f;     // half the outer width
    static constexpr float kDoorHalf = 0.53f;
    static constexpr float kDoorTop = 2.02f;
    static constexpr float kCeiling = 2.3f;
    static constexpr float kFlood = -0.17f;    // water level after the call
    static constexpr float kNorth = -27.0f;    // where Main Street begins
    static constexpr float kSouth = 41.6f;     // the foot of the stair

    // Covered: the canvas, his coat, and what is under them. Bare and Laid: the canvas, and the coat, with nothing under them.
    // Bundle: what a man sees of a coat with somebody in it, held against his chest. It hangs from the eye.
    enum Prop : size_t { Covered, Bare, Laid, Sweater, BoxLid, Padlock, Papers, Brim, Shine, Bundle, Walter, OldMan, OldWoman, Wife, Bowler, Tall, Small, FarOff };
    static constexpr size_t kFarOff = FarOff - OldMan;  // the Told again, lighter, for when they stand far off

    glm::vec3 phone{0};
    glm::vec3 coat{0}, sweater{0}, papers{0};   // where they lie. Papers: the box they are in
    glm::mat4 boxAt{1}, lidHinge{1};         // the lid turns about x, up and back
    void asFound(View& v) const;             // everything in the room the way Pask left it
    std::vector<glm::vec3> figureSpots;  // x, z, yaw

    void build();
    static bool indoors(glm::vec3 p);
    bool inside(glm::vec3 p) const override { return indoors(p); }
    float groundAt(glm::vec2 p) const override;
    glm::vec2 walk(glm::vec2 from, glm::vec2 to, float r) const override;
    Hit cast(glm::vec3 origin, glm::vec3 dir) const override;

private:
    Valley valley() const;
    glm::vec3 stairTop{0};

    void buildGround();
    void buildHouse();
    void buildContents();
    void buildOutside();
    void buildFigure();
    void buildScenery();  // scenery.cpp
};
