// Scene 8, the script's seventh: the Hale place. The only warm room in the game, and there is nobody in it.
// A box with ten pegs, a letter, and then the house goes back to being a hole in the ground.
#pragma once
#include <string>
#include <vector>

#include "chapter.h"
#include "hale_world.h"
#include "meeting_world.h"

class Hale : public Chapter {
public:
    Hale(HalePlace& home, MeetingPlace& hollow);
    Place& place() override { return gone_ ? static_cast<Place&>(hollow_) : home_; }
    const SceneScript& script() const override { return haleScript(); }
    void enter(Game& g) override;
    void update(Game& g, float dt) override;
    void light(Game& g, View& v, float dt) override;
    void step(Game& g, glm::vec2 foot, bool left) override;
    bool use(Game& g, const std::string& id) override;
    std::string prompt(const Game& g, const std::string& id) const override;
    void targets(const Game& g, std::vector<Thing>& out) const override;
    bool held() const override { return dark_ > 0; }
    bool canOpenBook() const override { return !pegging_ && dark_ <= 0; }
    bool handling() const override { return pegging_; }
    void hands(Game& g, const Input& in) override;
    void overlay(const Game& g, Ui& ui) override;
    std::string hint() const override;
    std::string missing(const Game& g) const override;
    glm::vec3 mouthOf(Voice who) const override { return {who == Voice::Girl ? -0.9f : 1.3f, 1.0f, HalePlace::kZ + 1.0f}; }  // under the window
    void card(Ui& ui, const std::string& name, float shown) override;
    bool morePages() const override { return reading_ && page_ < 1; }
    void turnPage(Game& g) override;
    void ending(Ui& ui, float age) override;

    // For the self-playing test.
    int chosen() const { return at_; }
    bool canPress() const { return pegging_ && !open_ && popIn_ <= 0; }
    bool open() const { return open_ && lid_ > 0.9f; }
    bool outside() const { return gone_; }  // there is no house

private:
    void press(Game& g);
    void children(Game& g, float dt);
    void sounds(Game& g, float dt);
    bool seen(const Game& g, const char* id) const;
    glm::mat4 box() const;

    HalePlace& home_;
    MeetingPlace& hollow_;

    float plate_ = 0, pillow_ = 0, lid_ = 0, rock_ = 0;
    bool straight_ = false, found_ = false, reading_ = false;
    int page_ = 0;

    bool pegging_ = false, open_ = false;
    int at_ = 0, tries_ = 0;
    std::vector<int> pressed_;
    float down_[HalePlace::kPegs] = {}, popIn_ = 0;

    bool registerShown_ = false, heard_ = false, gone_ = false;
    float cleared_ = 0, sinceSolved_ = 0, dark_ = 0, runIn_ = 0, sinceGone_ = 0;
    float lamp_ = 1, fire_ = 1, flame_ = 1;
    bool well_ = false, post_ = false, told_ = false;
};
