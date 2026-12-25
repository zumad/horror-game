// The meetinghouse at the top of the hill, twice over: a box with the lid off, and the box as it was
// in 1928 with the lake inside. Meters, y up, the floor at 0. The doors are in the front wall, toward
// +z and down the hill, under the tower. The pool and the pulpit are at the other end, and past them
// the road goes on up to the Hale place.
#pragma once
#include <vector>

#include <glm/glm.hpp>

#include "place.h"
#include "valley.h"

struct MeetingPlace : Place {
    static constexpr float kX = 4.4f, kBack = -7.0f, kFront = 6.0f, kWall = 0.19f, kHigh = 5.0f, kPeak = 3.4f;  // inside its walls
    static constexpr float kDoorHalf = 0.80f, kDoorTop = 2.45f;
    static constexpr float kSouth = 22.5f, kNorth = -36.0f, kWest = -8.0f, kEast = 9.8f;  // as far as he can walk
    static constexpr float kPorch = 7.85f, kPorchHalf = 1.65f;                           // the edge of its floor
    static constexpr float kPool0 = -1.25f, kPool1 = 0.75f, kStair = 2.45f, kPoolBack = -5.10f, kPoolFront = -3.60f, kDeep = -2.13f;  // the steps go up toward +x
    static constexpr int kSteps = 6;
    static constexpr float kAisle = 0.72f, kPewEnd = 3.42f, kLastRow = 2.70f, kRowStep = 0.95f, kSeat = 0.44f;
    static constexpr int kRows = 6;
    static constexpr float kChestW = 0.80f, kChestD = 0.46f, kChestH = 0.32f;  // without its lid

    enum Prop : size_t { Bell, BellRope, SlackRope, Chest, ChestLid, Papers, Pulp, Bar, Coil, Moored, FromChest, FromRing, Line, Trail, Receiver, Dust, Dust2 };

    // Who sits where. kind: which figure, its lighter self comes right after it.
    struct Seat { size_t kind; glm::vec3 at; float turn, tilt, size; };
    std::vector<Seat> seats;
    Seat small{};                  // and the one that takes his

    explicit MeetingPlace(bool high) : high_(high) {}
    void build();
    bool high() const { return high_; }

    static constexpr glm::vec3 kRope{0.85f, 0, 4.25f}, kBell{0, 10.05f, 4.70f};    // where the rope comes down, and what the bell hangs from
    static constexpr glm::vec3 kChest{-0.72f, kDeep, -4.80f}, kRing{-0.72f, 0.03f, -5.44f};
    static constexpr glm::vec3 kHandle{0, 0.28f, -0.245f};                         // where a hook goes, on the chest
    static constexpr float kReach = 2.10f;                                         // what is left of eight feet of rope with a hook at each end
    glm::vec3 phone{0};
    glm::mat4 cradle{1};
    glm::vec3 hale{0};             // the door of the Hale place

    bool inside(glm::vec3 p) const override { return p.x > -kX && p.x < kX && p.z > kBack && p.z < kFront + 0.05f; }
    float groundAt(glm::vec2 p) const override;
    glm::vec2 walk(glm::vec2 from, glm::vec2 to, float r) const override;
    Hit cast(glm::vec3 origin, glm::vec3 dir) const override;

private:
    Valley valley() const;        // the hills, from here
    struct Solid { glm::vec3 lo, hi, albedo; };
    std::vector<Solid> boxes_;    // for the flashlight to land on
    bool high_;

    void buildGround();
    void buildHouse();
    void buildTower();
    void buildPorch();
    void buildPool();
    void buildPews();
    void buildPulpit();
    void buildRest();           // and what hangs on the wall behind it
    void buildYard();
    void buildHill();             // the other houses, the trees and the Hale place
    void buildLoose();            // what moves
    void look(const char* id, glm::vec3 at, float size, float reach, bool in = true);
    void lean(const char* id, glm::vec3 at, float size, float reach, glm::vec3 eye, bool in = true);
};
