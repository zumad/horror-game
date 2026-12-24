// Scene 1: the office. It rains, the telephone rings, and Walt takes a case.
#pragma once
#include "chapter.h"
#include "office_world.h"

// How the office looks with the lamp and the sign this bright. eye: what the eye has got used to, kept from one frame to the next.
void officeLight(const OfficePlace& place, View& v, float lamp, float sign, float& eye, bool near, float dt);

class Office : public Chapter {
public:
    explicit Office(OfficePlace& place) : place_(place) {}
    Place& place() override { return place_; }
    const SceneScript& script() const override { return officeScript(); }
    void enter(Game& g) override;
    void update(Game& g, float dt) override;
    void light(Game& g, View& v, float dt) override;
    void step(Game& g, glm::vec2 foot, bool left) override;
    bool use(Game& g, const std::string& id) override;
    void chose(Game& g, int choice) override;
    std::string prompt(const Game& g, const std::string& id) const override;
    bool held() const override { return state_ == State::Call || state_ == State::Asking || state_ == State::Closing || state_ == State::Writing || state_ == State::Leaving; }
    bool canOpenBook() const override { return state_ == State::Ringing || state_ == State::Ready; }
    bool hasTorch() const override { return false; }
    std::string missing(const Game&) const override { return state_ == State::Ready && !packing_ ? "no-hat" : kNothing; }
    void card(Ui& ui, const std::string& name, float shown) override;

    enum class State {
        Dark,     // rain and a telephone
        Ringing,  // free to look around for as long as it rings
        Call,
        Asking,   // one question, or both
        Closing,  // her last words
        Writing,  // the case goes into the notebook
        Ready,    // his hat, and the door
        Leaving,
    };
    State state() const { return state_; }

private:
    void go(State s) { state_ = s, since_ = 0; }
    void offer(Game& g);

    OfficePlace& place_;
    State state_ = State::Dark;
    float since_ = 0, ringIn_ = 0, carIn_ = 0, knockIn_ = 0, pencilIn_ = 0, sign_ = 1, lamp_ = 1, eye_ = 2.6f;
    bool asked_[2] = {false, false}, packing_ = false;
    std::vector<std::string> toWrite_;
    std::vector<int> offered_;  // which question each line on the screen is, -1 to stop asking
};
