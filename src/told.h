// The Told: lake silt, pondweed and mussel shells in the shape of whoever was given away.
// They never move while anybody is looking.
#pragma once
#include "geometry.h"

struct Told {
    float tall = 1;          // 1 is the one at the well house, a man of 1.79
    float shoulders = 1;
    float skirt = 1;         // how much mud it stands in
    float worn = 0;          // 0: you could nearly say who, 1: a post with a head
    float bowed = 0;         // meters the head hangs forward
    int shells = 46, weeds = 120;
    uint32_t seed = 0;       // 0 is the one at the well house
    enum Keeps { Nothing, Ring, Shirt } keeps = Nothing;  // what the newer ones still have on
};
Mesh told(const Told& t);     // stands at the origin and faces +z
glm::vec3 toldRing();         // where the ring is, on the one who has it
