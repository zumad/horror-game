// The Told: lake silt, pondweed and mussel shells in the shape of whoever was given away.
// They never move while anybody is looking. Made in Blender by tools/people/told.py.
#pragma once
#include <string>

#include "geometry.h"

struct Told {
    Mesh mesh;                    // stands at the origin and faces +z
    glm::vec3 ring{0}, finger{0};  // on the one who still has it: where it is, and which way the finger goes
};
Told told(const std::string& who);  // assets/people/told-<who>.fig
