// The office: third floor, Boston, a red sign across the street. Meters, y up.
// The window is in the north wall (-z), the door to the hall in the south wall (+z).
#pragma once
#include "place.h"

struct OfficePlace : Place {
    static constexpr float kX = 2.6f, kZ = 3.0f, kHigh = 2.9f;  // half the width, half the depth, the ceiling
    static constexpr float kDesk = 0.777f;                      // height of the desk top

    glm::vec3 phone{0}, hatAt{0}, bulb{0}, bulbAim{0, -1, 0};
    glm::vec3 lampLight{0};                                     // what the desk lamp lays on a thing a meter off
    glm::mat4 cradle{1};  // where the receiver lies: prop 0, with its cord

    void build();
    glm::vec2 walk(glm::vec2 from, glm::vec2 to, float r) const override;
    Hit cast(glm::vec3 origin, glm::vec3 dir) const override;

private:
    void buildRoom();
    void buildStreet();
    void buildFurniture();
    void buildClutter();
    void buildDesk();
};
