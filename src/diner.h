// Scene 1, part two: the diner. Every light on, a girl who isn't one, and a coffee for nobody.
#pragma once
#include "chapter.h"
#include "diner_world.h"

class Diner : public Chapter {
public:
    explicit Diner(DinerPlace& place) : place_(place) {}
    DinerPlace& place() override { return place_; }
    const SceneScript& script() const override { return dinerScript(); }
    void enter(Game& g) override;
    void update(Game& g, float dt) override;
    void light(Game& g, View& v, float dt) override;
    void step(Game& g, glm::vec2 foot, bool left) override;
    bool use(Game& g, const std::string& id) override;
    std::string prompt(const Game& g, const std::string& id) const override;
    void targets(const Game& g, std::vector<Thing>& out) const override;
    bool held() const override { return state_ == State::Arriving || state_ == State::Talking || state_ == State::Glance || state_ == State::Leaving; }
    bool canOpenBook() const override { return state_ == State::Free || state_ == State::Told; }
    bool hasTorch() const override { return false; }
    glm::vec3 mouthOf(Voice who) const override;
    std::string missing(const Game& g) const override;
    void card(Ui& ui, const std::string& name, float shown) override;

    enum class State {
        Arriving,  // black, and a car door
        Outside,   // the lot, the sign, the valley
        Inside,    // they have all turned to look
        Talking,   // on the stool
        Free,      // the mugs, the cup, the picture
        Told,      // he knows the way
        Glance,    // one look back from the door
        Leaving,
    };
    State state() const { return state_; }

private:
    using Who = DinerPlace::Who;
    void go(State s) { state_ = s, since_ = 0; }
    const char* asks(const Game& g, const std::string& who) const;
    void look(const Game& g, float dt);   // where the three of them look, and who is talking
    void serve(Game& g, float dt);        // Dot, a pot and a mug
    void begin(glm::vec3 at, bool clear, bool watching);

    DinerPlace& place_;
    State state_ = State::Arriving;
    float since_ = 0, notYetIn_ = 0, front_ = 0, sit_ = 0, eye_ = 1.9f, groanIn_ = 0;
    bool frontOpen_ = false, offered_ = false, quiet_ = false;
    std::string cued_;

    struct Mind {
        glm::vec2 turn{0};
        glm::vec3 gaze{0}, idle{0};
        float idleIn = 0, blinkIn = 2, blink = 0, jaw = 0;
    } mind_[3];
    float stare_ = 0, chuckle_ = 0, ring_ = 0;

    // Dot, serving. Times are from when she starts; without a cup to clear she starts later.
    float served_ = -1, dotX_ = 0, dotTurn_ = 0;
    bool clear_ = false, watching_ = false;
    glm::vec3 serveAt_{0};
    struct Mug { glm::vec3 at{0}; float full = 0; bool there = false, held = false; } mugs_[2];  // the cold one, and his
    float stream_ = 0;
    glm::mat4 pot_{1};
    DinerPlace::Acting acting_;
};
