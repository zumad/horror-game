// The bowling team, for the photograph in the diner. (The people in the room come from tools/people.)
#pragma once
#include "people.h"

// Five men against a wall, looking at whoever holds the camera.
struct Team {
    struct Man { Head head; glm::vec3 at; glm::vec3 turn; float jaw; } men[5];
    Mesh rest;  // shirts, hands on shoulders, the wall
};
Team bowlingTeam();
