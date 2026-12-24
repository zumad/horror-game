// The schoolroom at the top of Main Street, twice over: what is left of it, and the room as it was
// in 1928 with the lake inside. Meters, y up, the floor at 0. The door is in the front wall, toward
// +z and down the hill; the teacher's table is at the other end. Windows at -x, stove at +x.
#pragma once
#include <array>
#include <vector>

#include <glm/glm.hpp>

#include "place.h"
#include "valley.h"

struct SchoolPlace : Place {
    static constexpr float kX = 3.6f, kBack = -4.9f, kFront = 4.2f, kWall = 0.19f, kHigh = 3.3f;  // inside its walls
    static constexpr float kDoorHalf = 0.55f, kDoorTop = 2.15f;
    static constexpr float kSouth = 16.5f, kNorth = -19.0f;  // as far as he can walk
    static constexpr float kTable = 0.745f, kSeatZ = -3.80f;  // the table top, and where Howard's own middle is
    static constexpr float kColumns = 1.70f, kFrontRow = -1.25f, kBackRow = 0.55f;
    static constexpr float kLidY = 0.735f, kLidZ = -0.13f;    // the hinge, from the middle of a desk
    static constexpr float kFlooded = -1.02f;                 // how high the street is under water afterward

    enum Prop : size_t { Door, Receiver, WatchLid, Lid, HaleLid, Flame, Dust, Dust2, Hat, Chalk, Pool, Letters };
    enum Desk { Annie, Joan, Tom, Hale, William, Peter };     // front row from the window, then the back row

    explicit SchoolPlace(bool high) : high_(high) {}
    void build();
    bool high() const { return high_; }

    bool open = false;            // the door
    float south = kSouth;
    glm::vec3 phone{0}, watch{0}, eyes{0}, meetinghouse{0};
    glm::mat4 cradle{1}, dangling{1}, hinge{1}, watchHinge{1}, seat{1};  // the receiver on its hook and hanging by its cord, the door, the watch, Howard
    std::array<glm::vec3, 6> desks;
    std::vector<std::vector<size_t>> names;  // for each name he might write: the props of its letters, one after the other
    std::vector<std::vector<glm::vec3>> ends; // and where the chalk is when each is done

    bool inside(glm::vec3 p) const override { return p.x > -kX && p.x < kX && p.z > kBack && p.z < kFront + 0.05f; }
    float groundAt(glm::vec2 p) const override;
    glm::vec2 walk(glm::vec2 from, glm::vec2 to, float r) const override;
    Hit cast(glm::vec3 origin, glm::vec3 dir) const override;
    glm::vec2 facing(glm::vec3 point) const;  // how far left and up Howard's head would turn to look at it

private:
    Valley valley() const;  // the hills, from here
    struct Solid { glm::vec3 lo, hi, albedo; };
    std::vector<Solid> boxes_;    // for the flashlight to land on
    bool high_;

    void buildGround();
    void buildHouse();
    void buildFront();            // the teacher's end: board, table, telephone, Howard
    void buildDesks();
    void buildStove();
    void buildPegs();
    void buildOutside();
    void buildLoose();            // what moves
    void look(const char* id, glm::vec3 at, float size, float reach, bool in = true);
    void lean(const char* id, glm::vec3 at, float size, float reach, glm::vec3 eye);
    size_t chalked(const std::string& text, glm::vec3 at, float high, std::vector<Mesh>* apart);
};
