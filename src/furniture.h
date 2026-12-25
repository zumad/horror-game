// Things more than one place needs, and the small tools they are made with.
#pragma once
#include <string>

#include "geometry.h"

// A box from corner to corner.
void block(Mesh& m, glm::vec3 lo, glm::vec3 hi, Material mat, glm::vec3 tint = glm::vec3(1), float wet = 0, float bevel = 0);
void rod(Mesh& m, std::vector<glm::vec3> way, float r, Material mat, glm::vec3 tint = glm::vec3(1), float wet = 0, int sides = 8);
Mesh ball(float r, int sides = 14);
Mesh picture(const std::string& asset, float w, float h, int across = 210);  // a photograph, facing +z, that many dots wide: good enough for across a room
Mesh sheetOfPaper(float w, float d, glm::vec3 tint);

Mesh cushion(glm::vec3 size, float round, float puff);  // for anything upholstered: puff is how full the middle is
Mesh chair(bool swivel);
// The desk telephone of 1957: black, heavy, a dial with ten holes. Faces +z.
void telephone(Mesh& set, Mesh& receiver);
// An army field set in its leather case, 0.21 wide. Faces +z.
void fieldTelephone(Mesh& set, Mesh& receiver);
Mesh hat();  // his: a gray felt one, its brim round the origin
enum class Coat { Canvas, Wool, Child, Plaid };
// On a hook at the origin, its back to -z. A man's is 1.12 long; a child's is cut to be scaled down to one.
Mesh coat(Coat kind = Coat::Canvas, glm::vec3 cloth = glm::vec3(0.75f, 0.66f, 0.50f), uint32_t seed = 1);
Mesh conifer(float tall, float wide, Rng& rng, int near = 0);  // near: 1 across a yard, 2 close enough to touch
// A black Ford of 1949, nose at +z, wheels on y = 0. The lenses are only drawn when it is awake.
// The passenger's door is a piece of its own, shut where it is.
struct Sedan {
    Mesh body, lenses, door;
    static constexpr glm::vec3 kHinge{-0.88f, 0, 0.62f};  // it turns about this, by a positive angle
};
Sedan sedan();
// A child's sandal, toe toward +z, standing on y = 0: a crepe sole, a bar up the middle and a buckle on the outer side.
Mesh sandal(bool left);
// Where two small feet have stood, one in a sandal and one bare: wet, toes toward -z, the left one behind. Flat on y = 0.
Mesh footprints(uint32_t seed, glm::vec3 tint, float wet = 1);
