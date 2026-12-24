// Scene 6, the script's fifth: the schoolroom. Howard Pask sits at the teacher's table, and the
// client is on the telephone. Then the lake comes back, and it is 1928.
#pragma once
#include <string>
#include <vector>

#include "chapter.h"
#include "school_world.h"

class School : public Chapter {
public:
    School(SchoolPlace& ruin, SchoolPlace& lesson);
    Place& place() override { return here(); }
    const SceneScript& script() const override { return schoolScript(); }
    void enter(Game& g) override;
    void update(Game& g, float dt) override;
    void light(Game& g, View& v, float dt) override;
    void step(Game& g, glm::vec2 foot, bool left) override;
    bool use(Game& g, const std::string& id) override;
    void chose(Game& g, int choice) override;
    std::string prompt(const Game& g, const std::string& id) const override;
    void targets(const Game& g, std::vector<Thing>& out) const override;
    bool held() const override { return talking_; }
    bool canOpenBook() const override { return !talking_ && !chalking_ && !breaking_ && lake_ != Lake::Coming && lake_ != Lake::Going && !left_; }
    bool handling() const override { return chalking_; }
    bool canLetGo() const override { return false; }  // the chalk is not his to put down
    void hands(Game&, const Input&) override {}
    std::string missing(const Game& g) const override;
    glm::vec3 mouthOf(Voice) const override { return glm::vec3(here().seat * glm::vec4(here().eyes - glm::vec3(0, 0.08f, 0), 1)); }
    void card(Ui& ui, const std::string& name, float shown) override;

    enum class Lake { Away, Coming, Here, Going, Gone };  // Gone: it has left the hill, and stays in the street
    Lake lake() const { return lake_; }
    bool ringing() const { return ringing_; }
    bool keyTaken() const { return keyTaken_; }

private:
    SchoolPlace& here() const { return lake_ == Lake::Here || (lake_ == Lake::Going && since_ < 0) ? lesson_ : ruin_; }
    void askAgain(Game& g);
    void hang(Game& g);
    void water(Game& g, float dt);
    void chalk(Game& g, float dt);
    void howard(Game& g, float dt);
    void sounds(Game& g, float dt);
    bool seen(const Game& g, const char* id) const;

    SchoolPlace &ruin_, &lesson_;
    Heightmap cleanGround_, cleanSilt_;
    std::vector<Thing> things_;   // the ruin's own, before the lake took the desks
    std::vector<Glow> glows_;     // and before the last scene lit it its own way

    Lake lake_ = Lake::Away;
    float since_ = 0;             // the lake last changed its mind
    float fill_ = 1000, murk_ = 0, pass_ = 100, passIn_ = 0;
    float door_ = 0, watch_ = 0, lids_[6] = {0, 0, 0, 0, 0, 0};
    bool wantsDoor_ = false, entered_ = false, met_ = false, ringing_ = false, talking_ = false, hanging_ = false, left_ = false, floodSeen_ = false;
    std::vector<int> asked_;      // what the choices on the screen stand for
    glm::vec3 hatFrom_{0};
    float hatFor_ = -1;

    bool chalking_ = false, breaking_ = false, keyTaken_ = false, named_ = false;
    int name_ = -1;
    float written_ = 0, wiped_ = 0;
    size_t letters_ = 0;

    // Howard
    float onHim_ = 0, lowered_ = 0;  // how much of the flashlight he has in his face, and how far Walt has let it sink
    float jaw_ = 0, blink_ = 0, blinkIn_ = 3, grief_ = 0, give_ = -1, turned_ = 0;
    glm::vec3 gaze_{0};

    bool well_ = false, post_ = false;  // what he told her before he got here
    float sinceStage_ = 0, ringIn_ = 0, dripIn_ = 2, groanIn_ = 20, notYetIn_ = 0, hintIn_ = 40;
    Stage lastStage_ = Stage::Searching;
};
