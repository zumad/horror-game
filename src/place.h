// Somewhere the player can walk: its shapes, what can be looked at, and what is in the way.
// Meters, y up.
#pragma once
#include <string>
#include <vector>

#include <glm/glm.hpp>

#include "face.h"
#include "figure.h"
#include "geometry.h"
#include "lightfield.h"

struct Heightmap {
    int w = 0, h = 0;
    glm::vec2 lo{0}, hi{0};
    std::vector<glm::vec2> data;  // x: height, y: how wet (0 damp, 1 standing water)

    float cell() const { return (hi.x - lo.x) / static_cast<float>(w); }
    bool contains(glm::vec2 p) const { return p.x > lo.x && p.y > lo.y && p.x < hi.x && p.y < hi.y; }
    float height(glm::vec2 p) const;
    // Presses a boot into the ground. A print that has had days to fill holds water: 1 is full.
    // Returns the touched texels as x0, y0, x1, y1.
    glm::ivec4 boot(glm::vec2 at, float yaw, bool left, float depth, float water = 0);
};

struct Decal {
    std::string text;
    glm::mat4 transform;  // unit quad in xy, facing +z
    float height;         // of the letters, meters
    glm::vec3 color;
    Face face = Face::Type;
    std::vector<glm::vec2> shape = {};  // in place of words, one flat ink: triangles, meters
};

// Laid over the walls once they are drawn: it changes their color, and takes the light they have.
struct Stain {
    enum Kind { Runs, Leak, Hands, Peeling, Rim, Cup } kind;  // Rim comes with Peeling, by itself
    glm::mat4 at;     // its middle, facing +z
    glm::vec2 size;   // meters
    glm::vec3 color;  // what it does to a white wall. Peeling: of what is under the paint
    float seed;
};

// Something off a printing press, a snapshot, or a card somebody wrote: assets/prints/NAME.jpg, laid over what it is
// pinned to once that is drawn. It takes the light that has.
struct Printed {
    std::string name;
    glm::mat4 at;      // its middle, facing +z
    glm::vec2 size;    // meters
    float curl;        // how far its foot has come away from the wall, meters
    float shine;       // 0: paper, 1: enamel
    float dim;         // 1: as it was printed
};

struct Thing {
    std::string id;     // matches ExamineDef::id
    glm::vec3 at;       // what the player looks at
    float size;         // how close the look has to be, meters
    float reach;        // how near the player has to stand
    glm::vec3 eye;      // where Walt leans in to; ignored when lean is false
    bool lean;
    bool inside;        // only from indoors, or only from outside
};

struct Hit {
    float distance;
    glm::vec3 point, normal, albedo;
};

struct Glow {
    glm::vec3 at, color;
    bool keyed = false;  // brightens and fails with the great light
    int side = 0;        // 1: walls keep it in the house, -1: they keep it out
};

struct Place {
    enum class Air { Valley, Room, Water };

    Air air = Air::Valley;
    Mesh solid, terrain, horizon, floor, figure;
    std::vector<Mesh> props;         // things that can be picked up, drawn where the View says
    std::vector<Figure> people;      // drawn where, and how, the View says
    Heightmap ground, silt;
    std::vector<Decal> decals;
    std::vector<Stain> stains;
    std::vector<Printed> prints;
    std::vector<Thing> things;
    std::vector<glm::vec3> pillars;  // x, z, radius: round things you cannot walk through
    std::vector<glm::vec4> blocks;   // x0, z0, x1, z1
    glm::vec3 start{0};              // x, yaw, z
    glm::vec3 lamp{0};               // a far lamp, valley only
    std::vector<glm::vec4> lights;   // far windows: x, y, z, how red
    std::vector<Glow> glows;         // soft light with no shadows, at most ten

    // The one great light, with shadows that never move. w = 0: a direction,
    // 1: a position far off, 2: a position close by.
    glm::vec4 key{0, 1, 0, 0};
    glm::mat4 keyView{1};
    int keySize = 4096;
    float keySoft = 0.009f;          // how wide the lamp is, meters
    Lightfield light;                // what the lamps of a room come to, once it has bounced about
    float grime = 0;                 // how long since anybody scrubbed, 0 to 1
    bool movers = false;             // props throw its shadow too
    // A second one, for a house whose windows light the ground outside. Same kind as the first.
    glm::vec4 spill{0};              // w = 0: there is none
    glm::mat4 spillView{1};
    // What chrome in the house reflects when the picture itself does not have it.
    struct Shine { glm::vec3 top{0}, side{0}, floor{0}; glm::vec4 lamps{0, 0, 0, 1}; } shine;
    // The valley. When the great light is not the moon, the moon is still up there somewhere.
    glm::vec3 moon{0, 1, 0}, moonlight{0};
    float fogThick = 1, fogLevel = 0;  // how thick it is, and the height it lies at
    glm::vec3 houseAt{0}, houseHalf{3.75f, 2.75f, 3.75f};  // the one building with an inside
    float houseOpen = 0;             // how much of its roof has gone: 0 none, 1 all of it
    glm::vec4 window{0};             // x0, y0, x1, y1 of a pane in the plane z = windowZ
    float windowZ = 0;

    virtual ~Place() = default;
    virtual bool inside(glm::vec3) const { return true; }
    virtual float groundAt(glm::vec2) const { return 0; }
    // Slides a walker of radius r from one spot toward another.
    virtual glm::vec2 walk(glm::vec2 from, glm::vec2 to, float r) const = 0;
    virtual Hit cast(glm::vec3 origin, glm::vec3 dir) const = 0;
    const Thing* thing(const std::string& id) const;

protected:
    void stain(Stain::Kind kind, glm::vec3 middle, float yaw, glm::vec2 size, glm::vec3 color);  // on a wall that faces yaw
    void ceilingStain(Stain::Kind kind, glm::vec3 middle, float turn, glm::vec2 size, glm::vec3 color);
    // Prints are so many meters wide, and as high as that makes them. They give back how high.
    float pin(const std::string& name, glm::vec3 middle, float yaw, float wide, float curl = 0.008f, float tilt = 0);
    float lay(const std::string& name, glm::vec3 middle, float yaw, float wide, float curl = 0.004f);  // flat on something
    float print(const std::string& name, glm::mat4 at, float wide, float curl = 0, float shine = 0, float dim = 1);
    float tin(const std::string& name, glm::mat4 at, float wide, float dim = 1);  // a sign, and the iron it is on
    void lakeView(glm::mat4 at);  // the picture on the calendars
    glm::vec2 around(glm::vec2 p, float r) const;  // out of every pillar and block
};
