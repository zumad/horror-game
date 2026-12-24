// One scene of the story: a place, its words, and what happens in it. The Game does the walking,
// looking, talking and drawing that every scene shares.
#pragma once
#include <string>
#include <vector>

#include <glm/glm.hpp>

#include "audio.h"
#include "place.h"
#include "renderer.h"
#include "story.h"
#include "ui.h"

class Game;
struct Input;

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
    virtual float pace() const { return 1; }           // slower, with something in his arms
    virtual bool canOpenBook() const { return true; }
    virtual bool hasTorch() const { return true; }
    // His hands are on something. The keys go there until he lets go of it.
    virtual bool handling() const { return false; }
    virtual void hands(Game&, const Input&) {}
    // Esc takes his hands off it. Where it cannot, Esc is the menu, as it is everywhere else.
    virtual bool canLetGo() const { return true; }
    virtual void overlay(const Game&, Ui&) {}
    virtual std::string hint() const { return ""; }    // the line at the bottom, empty for none
    virtual glm::vec3 mouthOf(Voice) const { return glm::vec3(0); }  // where somebody in the place speaks from
    virtual Heard heard(Voice who) const {                            // and how that sounds
        switch (who) {
            case Voice::Narration: return Heard::Inside;
            case Voice::Walt: return Heard::Self;
            case Voice::Helen: case Voice::Lorraine: case Voice::Child: return Heard::Wire;
            case Voice::Boy: case Voice::Girl: return Heard::Behind;
            default: return Heard::There;
        }
    }
    virtual void card(Ui&, const std::string& /*name*/, float /*shown*/) {}
    virtual bool morePages() const { return false; }   // of the card he is holding
    virtual void turnPage(Game&) {}
    static constexpr const char* kNothing = "-";
    virtual std::string missing(const Game&) const { return ""; }  // the aside that says what to do next, empty to go by what the finding needs, kNothing for not a word
    virtual void ending(const Game&, Ui&, float /*age*/) {}
    virtual std::string called(Voice, const std::string& name) const { return name; }  // who the words under the picture say is talking
};
