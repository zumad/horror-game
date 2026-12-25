// What stands about in rooms people live and work in. Everything stands on y = 0 round the origin and faces +z, unless it
// says otherwise.
#pragma once
#include <cstdint>

#include "geometry.h"

Mesh books(float run, float tall, uint32_t seed, int kind = 0);  // a row of them from x = 0 to run, their backs to +z. Kind 1: ledgers and directories
Mesh bookcase(float wide, float tall, int shelves, uint32_t seed);  // open at the front, its back to the wall (-z), and full
Mesh fan();                      // an electric one, in its cage. 0.36 high
Mesh hotplate();                 // one ring, and the flex
Mesh percolator(glm::vec3 metal);
Mesh suitcase(glm::vec3 size, glm::vec3 hide, uint32_t seed);  // lying flat
Mesh boots(glm::vec3 tint, uint32_t seed);     // a pair of rubber ones, 0.36 high, one fallen against the other
Mesh toolbox(uint32_t seed);     // open, with what is in it. 0.46 wide
Mesh cot(uint32_t seed, glm::vec3 blanket);    // an army cot along z, 1.9 long, slept in
Mesh gauge(float r, float reading);            // a dial on a wall behind it (-z), the needle 0 to 1
Mesh handwheel(float r, int spokes, glm::vec3 paint);          // in the plane z = 0, its hub at the origin
Mesh lantern(glm::vec3 paint, bool lit = false);               // a barn lantern, 0.36 high to the bail
Mesh coil(float r, int turns, float thick, uint32_t seed);     // rope, dropped in a ring
Mesh hooks(int n, float gap);    // a board with coat hooks along x, its back to the wall, middle at the origin
Mesh oilskin(uint32_t seed);     // on a hook at the origin, like coat(): stiff, yellow once
Mesh sack(glm::vec3 tint, uint32_t seed);      // half full, slumped, 0.55 high
Mesh bucket(glm::vec3 metal);    // 0.26 high, its bail down
Mesh shovel();                   // leans on nothing: its blade at the origin, along +y
Mesh cans(int n, float run, uint32_t seed);    // tins with labels, along x from 0
Mesh clock(float r, float hours);              // on a wall behind it
Mesh mirror(float wide, float tall);           // framed, on a wall behind it, the silver going
Mesh crockery(int plates, uint32_t seed);      // a pile of plates and a cup on it
Mesh basket(uint32_t seed);      // split ash, 0.42 long
Mesh chestOf(float wide, float tall, float deep, int drawers, glm::vec3 wood, glm::vec3 pull);  // of drawers
Mesh washstand(uint32_t seed);   // with a jug and basin
Mesh gasPump(glm::vec3 paint);   // the old kind, with a glass on top that he fills by hand. 2.75 high
Mesh pike();                     // stuffed, 0.74 long, on its board on a wall behind it
Mesh churn();                    // a milk can, 0.62 high
Mesh ashcan(uint32_t seed);      // dented, its lid on crooked. 0.72 high
Mesh piano(uint32_t seed);       // upright, 1.45 long, its back to the wall, some of its teeth gone
Mesh reedOrgan(uint32_t seed);   // a meetinghouse one, 1.16 long, its back to the wall
Mesh boxStove(glm::vec3 iron);   // long and low along x, 0.78 long, its pipe hole on top at x = 0.24, y = 0.66
Mesh shutter(float wide, float high, glm::vec3 paint, bool broken, uint32_t seed);  // flat on a wall behind it, its hinge edge at x = 0, its foot at y = 0
Mesh sofa(glm::vec3 cloth);      // horsehair, 1.7 long, a carved back
Mesh globe(uint32_t seed);       // a school one, 0.42 high, the sea gone brown
Mesh knitCap(glm::vec3 wool, uint32_t seed);   // on a peg at the origin
Mesh mittens(glm::vec3 wool, uint32_t seed);   // a pair on their string, over a hook at the origin, hanging 0.5 down
Mesh scarf(glm::vec3 wool, uint32_t seed);     // over a hook at the origin, 0.75 down
Mesh pail(glm::vec3 metal);      // a lard pail with a lid, somebody's dinner. 0.17 high
Mesh drowned(Mesh m, uint32_t seed);  // anything that has been twenty-nine years at the bottom: silt where it is flat, slime where it is not
