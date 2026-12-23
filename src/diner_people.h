// The three people in the diner at twenty past two in the morning.
#pragma once
#include "people.h"

// Built where they stand or sit: x, z at the middle of them, y = 0 the floor, facing +z.
struct Person {
    Head head;             // with hair, and whatever is worn on it
    glm::vec3 headAt{0};   // where its chin is
    float stoop = 0;       // how far the head hangs forward, radians
    Mesh body;             // all of them that never moves
    glm::vec3 ring{0}, ringAxis{0}, shoulder{0};  // Earl's: his ring, and where the other arm hangs from
};
Person dot();
Person earl();
Person harry();

// The bowling team, for the photograph: five men against a wall, looking at whoever holds the camera.
struct Team {
    struct Man { Head head; glm::vec3 at; glm::vec3 turn; float jaw; } men[5];
    Mesh rest;  // shirts, hands on shoulders, the wall
};
Team bowlingTeam();

// Dot's arms move, and one of Earl's hands does. Everything hangs along -y, as in people.h.
constexpr float kDotUpper = 0.275f, kDotLower = 0.235f;
const glm::vec3 kDotShoulder(0.158f, 1.292f, -0.020f);  // her left; mirror x for the right
struct DotArm { Mesh upper, lower, hold, rest; };       // hold: a hand round something. rest: a hand lying on something
DotArm dotArm();

constexpr float kEarlUpper = 0.300f, kEarlLower = 0.255f;
struct EarlArm { Mesh upper, lower, hand; };            // his right, with the ring between finger and thumb
const glm::vec3 kEarlPinch(-0.027f, -0.118f, 0.066f);   // where those meet, from the wrist
EarlArm earlArm();
