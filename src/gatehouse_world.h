// The gatehouse on the end of the dam: a yard in the fog, one lamp over a door, one room.
// The room is around the origin. The yard is in front (+z), the drained valley behind (-z).
#pragma once
#include <cmath>

#include "place.h"

struct GatehousePlace : Place {
    static constexpr float kX = 2.5f, kZ = 2.2f, kHigh = 2.6f, kWall = 0.3f;  // inside: half width, half depth, height
    static constexpr float kDoor0 = -1.55f, kDoor1 = -0.65f;                  // the front door, in the +z wall
    static constexpr float kStair0 = -1.90f, kStair1 = -1.00f;                // the door to the foot stair, -z wall
    static constexpr float kYard = -0.17f, kDesk = 0.76f, kDoorTop = 2.05f;
    enum Prop : size_t { FrontDoor, StairDoor, Key, Receiver, Drawer, Lenses, CarDoor, Footprints };  // Footprints: on the seat of it, the last time he sees it

    glm::vec3 phone{0}, wallPhone{0}, hooks[6], money{0}, list{0};  // money and list with the drawer open
    glm::mat4 car{1}, cradle{1}, drawer{1};
    glm::vec3 seat{0}, beside{0}, headlights{0};  // the driver's eyes, where he stands when he gets out
    bool frontOpen = false, stairOpen = false;

    void build();
    bool inside(glm::vec3 p) const override { return std::abs(p.x) < kX + 0.1f && std::abs(p.z) < kZ + 0.12f; }
    float groundAt(glm::vec2 p) const override;
    glm::vec2 walk(glm::vec2 from, glm::vec2 to, float r) const override;
    Hit cast(glm::vec3 origin, glm::vec3 dir) const override;

private:
    void buildGround();
    void buildHouse();
    void buildRoom();
    void buildDesk();
    void buildClutter();
    void buildYard();
    void buildCar();
};
