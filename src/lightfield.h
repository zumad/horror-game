// How light ends up in a room once it has bounced about: worked out ray by ray with the real shapes, kept in
// assets/light, and drawn with them. The game only reads it; `--light` works it out again after a room has changed.
#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include <glm/glm.hpp>

struct Place;
struct Vertex;

struct Bulb {
    glm::vec3 at;  // a ball of light
    float r;
    glm::vec3 color;     // what it lays on a surface a meter off that faces it
    bool drawn = false;  // it has a shadow map and draws itself. Only what the room throws back is kept
};

struct Lightfield {
    // What to work out. No name: the place has none of this.
    std::string name;
    glm::vec3 lo{0}, hi{0};    // the room
    std::vector<Bulb> bulbs;   // steady lamps. The place's great light is not one of them: it has a shadow of its own,
                               // and only what it throws back from the walls is counted here, in the second layer
    glm::vec3 sky{0};          // what comes in through the holes
    float finest = 0.0973f;      // meters from one point to the next on a wide flat wall
    float closer = 1;          // that much of it right beside a lamp, where the light falls off fast
    float cell = 0.22f;        // and in the air

    // What came out: for every vertex of the solid, two layers of light, the cube root of it, as parts of `most`.
    // The fourth byte of the first is how open the spot is, from a crack to a wide room.
    float most[2] = {1, 1};
    std::vector<uint8_t> laid;               // 8 for each vertex, or nothing
    glm::ivec3 cells{0};
    std::vector<glm::vec4> air[2];           // 3 pictures of `cells`, one behind the other: red, green, blue; each the light from all sides, then the way it leans

    bool any() const { return !laid.empty(); }
    // Cuts up the big faces of the room and reads its light, or works it out when it is not there or not of these shapes.
    // `wear` gets to change the tint of every point of it first.
    void lay(Place& place, const std::function<void(Vertex&)>& wear = nullptr);
    std::string pack() const;
    static int again;                        // work it out with so many rays from every point, whatever is on file

private:
    bool unpack(const std::string& bytes, size_t vertices, glm::vec3 middle);
    void solve(const Place& place, int rays, int steps);
    glm::vec3 middle_{0};                    // of all the vertices: do the shapes still match?
};
