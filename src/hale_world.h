// The Hale place: one room of a small white farmhouse at the top of the road, as it was on an October
// night in 1928, with the lake outside the windows. Meters, y up, the floor at 0. He has just come in
// by the door, at +z; the hearth is across from it, the child's bed to the left of that.
#pragma once
#include <vector>

#include <glm/glm.hpp>

#include "place.h"

struct HalePlace : Place {
    static constexpr float kX = 3.05f, kZ = 2.35f, kHigh = 2.32f, kWall = 0.19f;  // inside its walls
    static constexpr float kDoorHalf = 0.46f, kDoorTop = 1.98f;
    static constexpr float kHearth = 0.62f, kArch = 0.86f, kBreast = 0.95f, kFace = -1.93f;  // half the opening, how high it is, half the chimney, and how far it stands out
    static constexpr int kPegs = 10;

    enum Prop : size_t { Pillow, Box, BoxLid, Letter, Plate, Flame, Chair, Peg, Dust = Peg + kPegs, Dust2, Count };

    void build();

    glm::vec3 fire{0}, wick{0}, plateAt{0}, chairAt{0};
    glm::mat4 boxAt{1}, pillowAt{1};       // where they are when nobody has touched them
    glm::mat4 lid{1};                      // its hinge, in the box's own space
    glm::vec3 peg(int k) const;            // the top of it, in the box's own space
    glm::mat4 rocked(float back) const;     // rocked by that much, radians

    float groundAt(glm::vec2) const override { return 0; }
    glm::vec2 walk(glm::vec2 from, glm::vec2 to, float r) const override;
    Hit cast(glm::vec3 origin, glm::vec3 dir) const override;

private:
    struct Solid { glm::vec3 lo, hi, albedo; };
    std::vector<Solid> boxes_;             // for the flashlight to land on
    std::vector<glm::vec4> panes_;         // x0, y0, x1, y1 in the front wall

    void buildRoom();
    void buildHearth();
    void buildTable();
    void buildBed();
    void buildDoor();                      // the marks on its frame, the collar, what hangs beside it
    void buildDresser();
    void buildThings();
    void buildOutside();
    void buildLoose();                     // what moves
    void look(const char* id, glm::vec3 at, float size, float reach);
    void lean(const char* id, glm::vec3 at, float size, float reach, glm::vec3 eye);
};
