// What comes of it: the office again, a telephone by the road, or a kitchen. Which one it is goes by the last
// thing he said to the well, or did not say.
#pragma once
#include "chapter.h"
#include "diner_world.h"
#include "gatehouse_world.h"
#include "kitchen_world.h"
#include "office_world.h"
#include "telling.h"

class Endings : public Chapter {
public:
    enum class Act {
        Wallet, Rings, Child,  // Told: a photograph, four rings, and the next case
        Booth, Ringing, Her,   // Kept: a dime, a number he still knows, and the one who remembers
        Credits, Later,        // and after them the office, at night
        Car, Kitchen,          // False
        Done,                  // black
    };
    Endings(OfficePlace& office, DinerPlace& diner, GatehousePlace& yard, KitchenPlace& kitchen) : office_(office), diner_(diner), yard_(yard), kitchen_(kitchen) {}

    Place& place() override;
    const SceneScript& script() const override { return how_ == Telling::Act::Kept ? keptScript() : how_ == Telling::Act::False ? falseScript() : toldScript(); }
    void enter(Game& g) override;
    void update(Game& g, float dt) override;
    void light(Game& g, View& v, float dt) override;
    void step(Game& g, glm::vec2 foot, bool left) override;
    bool use(Game& g, const std::string& id) override;
    std::string prompt(const Game& g, const std::string& id) const override;
    bool held() const override { return act_ != Act::Rings; }
    bool canOpenBook() const override { return false; }
    bool hasTorch() const override { return false; }
    void overlay(const Game& g, Ui& ui) override;
    void card(Ui& ui, const std::string& name, float shown) override;
    bool morePages() const override { return act_ == Act::Done && how_ != Telling::Act::Kept && !rolled_; }  // she let them go by before the end of it
    void turnPage(Game&) override { rolled_ = true; }
    void ending(const Game& g, Ui& ui, float age) override;
    std::string called(Voice who, const std::string& name) const override;
    glm::vec3 mouthOf(Voice) const override { return glm::vec3(kitchen_.seat * glm::vec4(0, 1.05f, 0.15f, 1)); }  // hers

    void choose(Telling::Act how) {  // before it begins
        how_ = how;
        act_ = how == Telling::Act::Kept ? Act::Booth : how == Telling::Act::False ? Act::Car : Act::Wallet;
    }

    Act act() const { return act_; }  // for the self-playing test

private:
    void go(Act a) { act_ = a, since_ = 0; }
    void office(View& v, float dt);
    void booth(Game& g, View& v);
    void car(Game& g, View& v);
    void morning(Game& g, View& v, float dt);
    void credits(Ui& ui, float in) const;
    void told(const Game& g, Ui& ui, float age) const;
    int which() const { return static_cast<int>(how_) - static_cast<int>(Telling::Act::Told); }  // of the three, counting from 0

    OfficePlace& office_;
    DinerPlace& diner_;
    GatehousePlace& yard_;
    KitchenPlace& kitchen_;

    Telling::Act how_ = Telling::Act::Told;
    Act act_ = Act::Wallet;
    float since_ = 0, ringIn_ = 0, eye_ = 2.6f, sign_ = 1, black_ = 0, stir_ = 1, turn_ = 0, dripIn_ = 0, falling_ = -1, carIn_ = 9;
    int rings_ = 0;
    bool shown_ = false, taken_ = false, spoke_ = false, rolled_ = false;
};
