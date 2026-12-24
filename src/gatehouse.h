// Scene 2: the gatehouse. A lamp in the fog, a room somebody walked out of, and a telephone
// that cannot be ringing.
#pragma once
#include "chapter.h"
#include "gatehouse_world.h"

class Gatehouse : public Chapter {
public:
    explicit Gatehouse(GatehousePlace& place);
    Place& place() override { return place_; }
    const SceneScript& script() const override { return gatehouseScript(); }
    void enter(Game& g) override;
    void update(Game& g, float dt) override;
    void light(Game& g, View& v, float dt) override;
    void step(Game& g, glm::vec2 foot, bool left) override;
    bool use(Game& g, const std::string& id) override;
    std::string prompt(const Game& g, const std::string& id) const override;
    void targets(const Game& g, std::vector<Thing>& out) const override;
    bool held() const override { return driving() || state_ == State::Call || state_ == State::Pause || state_ == State::Closing; }
    bool canOpenBook() const override { return !held() && state_ != State::Leaving; }
    bool hasTorch() const override { return !driving(); }
    void card(Ui& ui, const std::string& name, float shown) override;

    enum class State {
        Car,      // behind the wheel, until he turns it off
        Out,      // black, and a car door
        Looking,  // the yard, the room, the key board
        Ringing,  // he has the right key in his hand
        Call,
        Pause,    // water, moving in a large space
        Closing,
        Open,     // the foot stair
        Leaving,
    };
    State state() const { return state_; }
    int carrying() const { return key_; }

private:
    void go(State s) { state_ = s, since_ = 0; }
    bool driving() const { return state_ == State::Car || state_ == State::Out; }

    GatehousePlace& place_;
    Heightmap cleanGround_;
    size_t things_;  // how many there are before the drawer is opened
    State state_ = State::Car;
    float since_ = 0, headlights_ = 1, lamp_ = 1, dim_ = 0, front_ = 0, stair_ = 0, drawer_ = 0, eye_ = 1.5f;
    float ringIn_ = 0, tickIn_ = 0, tickEvery_ = 0.5f, groanIn_ = 0, hintIn_ = 0, notYetIn_ = 0;
    int key_ = 0;  // the hook it came from, 0 for none
    bool frontOpen_ = false, stairOpen_ = false, drawerOpen_ = false;
    bool entered_ = false, thorough_ = false;  // he has thought once of what he left unread in there
};
