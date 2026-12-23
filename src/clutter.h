// What people leave lying about. Everything stands on y = 0 round the origin, unless it says otherwise.
#pragma once
#include "geometry.h"

Mesh cigarette(bool smoked, uint32_t seed = 1);        // lies along x, the end toward +x
Mesh ashtray(uint32_t seed, int butts, glm::vec3 glass = glm::vec3(0.10f, 0.055f, 0.02f));
Mesh smokes(uint32_t seed);                            // a pack torn open, and a book of matches
Mesh newspaper(uint32_t seed);                         // folded twice, read by several people. 0.31 wide, 0.20 deep
Mesh papers(int sheets, uint32_t seed, glm::vec3 tint = glm::vec3(0.86f, 0.80f, 0.66f));  // a pile nobody squared up
Mesh crumpled(uint32_t seed);                          // a ball of paper
Mesh bottle(float tall, glm::vec3 glass, glm::vec3 label, float full);
Mesh can(float r, float tall, glm::vec3 label);
Mesh carton(glm::vec3 size, uint32_t seed);            // cardboard, its flaps never quite down
Mesh crate(uint32_t seed);                             // two dozen bottles of pop, some gone. 0.46 x 0.31
Mesh rag(glm::vec3 color, uint32_t seed, float size = 0.26f);
Mesh mop();                                            // in its bucket, against a wall behind it (-z)
Mesh pan(float r);                                     // hangs from the origin by the end of its handle, its back to the wall (-z)
Mesh ladle();                                          // the same
Mesh flyPaper(uint32_t seed);                          // hangs from the origin, and has done its work
Mesh radio();                                          // faces +z, 0.30 wide
Mesh extinguisher();                                   // brass, on a bracket, its back to the wall (-z)
Mesh drips(float wide, float tall, uint32_t seed, glm::vec3 tint);  // what ran down a wall and dried: in the xy plane, downward from y = 0
Mesh peeling(float wide, float tall, uint32_t seed, glm::vec3 paint, glm::vec3 under);  // where the paint has let go of a wall: in the xy plane, facing +z, its middle at the origin
Mesh crumbs(float wide, float deep, int n, uint32_t seed);
