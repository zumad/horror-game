// One scene of the story: a place, its words, and what happens in it. The Game does the walking,
// looking, talking and drawing that every scene shares.
#pragma once
#include <string>
#include <vector>

#include <glm/glm.hpp>

#include "place.h"
#include "renderer.h"
#include "story.h"
#include "ui.h"

class Game;

struct Choice {
    std::string label, detail;
};

class Chapter {
public:
    virtual ~Chapter() = default;
    virtual Place& place() = 0;
    virtual const SceneScript& script() const = 0;

    virtual void enter(Game& g) = 0;
    virtual void update(Game& g, float dt) = 0;       // events and the sound of the place
    virtual void light(Game&, View&, float /*dt*/) {}  // last say in how it looks
    virtual void step(Game& g, glm::vec2 foot, bool left) = 0;

    // The player pressed "use" while looking at something. True when the chapter dealt with it.
    virtual bool use(Game&, const std::string& /*id*/) { return false; }
    virtual void chose(Game&, int /*choice*/) {}
    // What the prompt says, empty for no prompt.
    virtual std::string prompt(const Game& g, const std::string& id) const;
    // Things that move, and so are not in the place's own list.
    virtual void targets(const Game&, std::vector<Thing>&) const {}
    virtual bool held() const { return false; }        // may look, may not walk
    virtual bool canOpenBook() const { return true; }
    virtual bool hasTorch() const { return true; }
    virtual void card(Ui&, const std::string& /*name*/, float /*shown*/) {}
    virtual void ending(Ui&, float /*age*/) {}
};
