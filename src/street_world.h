// Main Street in Harken, and the post office. Meters, y up: the post office floor is at 0.
// The street climbs toward -z, away from the well house and the dam. The post office stands on
// the left going up, its door toward +x.
#pragma once
#include <cmath>
#include <vector>

#include <glm/glm.hpp>

#include "place.h"
#include "valley.h"

struct StreetPlace : Place {
    static constexpr float kX0 = -10.75f, kX1 = -4.5f, kZ0 = -17.5f, kZ1 = -10.5f;  // the post office, inside its walls
    static constexpr float kDoorZ = -14.0f, kDoorHalf = 0.5f, kDoorTop = 2.08f, kWall = 0.19f;
    static constexpr float kSouth = 31.0f, kNorth = -37.0f;                          // as far as he can walk
    static constexpr float kCounter0 = -7.72f, kCounter1 = -7.12f, kCounterTop = 1.03f, kGap = -12.0f;
    static constexpr float kWellHouse = 56.0f, kDown = -4.1f;                        // where the valley's own origin lies

    enum Prop : size_t { Receiver, Drawer, Dial, Register, SchoolKey, OldMan, OldWoman, Wife, Bowler, Tall, Small, FarOff };
    static constexpr size_t kFarOff = FarOff - OldMan;  // the same figures again, lighter, for when they stand far off

    // One of the Told: on its step, a yard out from the door, and in the road.
    struct Stand {
        size_t who;
        glm::vec2 step, out, road;
        float high;  // of the step
        float turn;  // how far off the well house it faces, radians
        const char* id;
    };
    std::vector<Stand> stands;
    glm::vec3 ring{0};             // on the Wife's hand
    std::vector<glm::vec3> crowd;  // x, z, turn: more of them, farther down, once they have come out

    float south = kSouth;          // as far down as he can walk just now
    glm::vec3 phone{0};
    glm::mat4 cradle{1}, drawer{1};
    glm::vec3 wheel[5];            // the lock, in the drawer's own space

    void build();
    bool inside(glm::vec3 p) const override { return p.x > kX0 && p.x < kX1 + 0.05f && p.z > kZ0 && p.z < kZ1; }
    float groundAt(glm::vec2 p) const override;
    glm::vec2 walk(glm::vec2 from, glm::vec2 to, float r) const override;
    Hit cast(glm::vec3 origin, glm::vec3 dir) const override;
    float toWell(glm::vec2 p) const { return std::atan2(-p.x, kWellHouse - p.y); }  // the way to face
    glm::ivec4 drag(glm::vec2 a, glm::vec2 b, float width);                           // something heavy came along here

private:
    Valley valley() const;  // the hills, from here
    struct Solid { glm::vec3 lo, hi, albedo; };
    std::vector<Solid> walls_;     // for the flashlight to land on
    struct Deck { glm::vec4 at; float y; };
    std::vector<Deck> decks_;      // steps and floors to stand on: x0, z0, x1, z1, and how high

    void buildGround();
    void buildPostOffice();
    void buildLots();
    void buildClutter();
    void buildFar();
    void buildPeople();
    void look(const char* id, glm::vec3 at, float size, float reach, bool in = false);
    void lean(const char* id, glm::vec3 at, float size, float reach, glm::vec3 eye, bool in);
};
