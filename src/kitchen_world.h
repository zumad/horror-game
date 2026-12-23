// A kitchen in a rented house, at a quarter past seven on a bright morning. Meters, y up. The window over the
// sink and the stove are in the back wall (-z); whoever is looking stands behind the table, by the hall.
#pragma once
#include "place.h"

struct KitchenPlace : Place {
    static constexpr float kX = 1.80f, kBack = -1.75f, kFront = 2.35f, kHigh = 2.50f;
    static constexpr float kTop = 0.90f, kTable = 0.745f;  // the counter, the table
    enum Who : size_t { Nancy, Cook };
    enum Prop : size_t { Spoon, Drop, Count };

    glm::mat4 seat{1}, stand{1};   // hers, facing the stove, and his, facing it too
    glm::vec3 pan{0}, hem{0};      // the middle of it, and where she drips from

    void build();
    glm::vec2 walk(glm::vec2 from, glm::vec2, float) const override { return from; }  // nobody walks about in here
    Hit cast(glm::vec3 origin, glm::vec3 dir) const override;

private:
    void buildRoom();
    void buildCounter();
    void buildStove();
    void buildTable();
    void buildWalls();
};
