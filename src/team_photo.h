// The photograph on the diner's wall. The men in it are modelled like anybody else in the
// game, photographed once when the game starts, and put away again.
#pragma once
#include "diner_people.h"
#include "place.h"
#include "renderer.h"
#include "ui.h"

class TeamPhoto {
public:
    void build();                            // no graphics yet: can run beside other work
    GLuint develop(Renderer& r, Ui& ui);     // takes the picture
    void draw(Ui& ui, float x, float y, float w, float h, float shown) const;

private:
    struct Studio : Place {
        glm::vec2 walk(glm::vec2, glm::vec2 to, float) const override { return to; }
        Hit cast(glm::vec3 o, glm::vec3 d) const override { return {3, o + d * 3.0f, -d, glm::vec3(0.3f)}; }
    } studio_;
    std::vector<View::Prop> men_;
    glm::vec3 chest_[5];
    glm::vec2 names_[5];  // where each name is stitched, 0 to 1 across the print
    GLuint print_ = 0;
};
