// Scene 7, the script's sixth: the meetinghouse. From here on the water comes and goes when he rings
// for it, and there is a chest at the bottom of a pool that has to come up with it.
#pragma once
#include <string>
#include <vector>

#include "chapter.h"
#include "meeting_world.h"

class Meetinghouse : public Chapter {
public:
    Meetinghouse(MeetingPlace& hollow, MeetingPlace& meeting);
    Place& place() override { return here(); }
    const SceneScript& script() const override { return meetingScript(); }
    void enter(Game& g) override;
    void update(Game& g, float dt) override;
    void light(Game& g, View& v, float dt) override;
    void step(Game& g, glm::vec2 foot, bool left) override;
    bool use(Game& g, const std::string& id) override;
    void chose(Game& g, int choice) override;
    std::string prompt(const Game& g, const std::string& id) const override;
    void targets(const Game& g, std::vector<Thing>& out) const override;
    bool held() const override { return onCall_; }
    bool canOpenBook() const override { return !onCall_ && !holding_ && !left_; }
    bool handling() const override { return holding_; }
    void hands(Game& g, const Input& in) override;
    std::string hint() const override;
    std::string missing(const Game& g) const override;
    void card(Ui& ui, const std::string& name, float shown) override;
    bool morePages() const override { return page_ < 2; }
    void turnPage(Game& g) override;
    void ending(Ui& ui, float age) override;

    enum class Lake { Away, Coming, Here, Going };
    Lake lake() const { return lake_; }
    bool settled() const { return lake_ == Lake::Away || (lake_ == Lake::Here && since_ > 8.5f); }
    bool turnedRound() const { return turned_; }  // they have all had a look at him
    bool canPull() const { return holding_ && pulls_ < 3 && sincePull_ > 1.15f; }
    bool ringing() const { return ringIn_ > -90 && ringing_; }
    bool reported() const { return reported_; }   // what she is

private:
    // Eight feet of rope, and what each end of it is on.
    struct Rope { bool his = false, chest = false, ring = false; bool tied() const { return chest && ring; } };

    MeetingPlace& here() const { return lake_ == Lake::Here || (lake_ == Lake::Going && since_ < 0) ? meeting_ : hollow_; }
    void take(Game& g);        // hold of the bell rope
    void letGo(Game& g);
    void pull(Game& g);
    void bell(Game& g, float dt);
    void water(Game& g, float dt);
    void chest(Game& g, float dt);
    void pews(Game& g, float dt);
    void telephone(Game& g, float dt);
    void sounds(Game& g, float dt);
    glm::mat4 afloat(float t) const;  // where the chest is, seconds after the water has come
    bool seen(const Game& g, const char* id) const;
    glm::vec3 headOf(const MeetingPlace::Seat& s) const;
    void meetEye(const Game& g, size_t who);

    MeetingPlace &hollow_, &meeting_;
    Heightmap cleanGround_, cleanSilt_;

    Lake lake_ = Lake::Away;
    float since_ = 100;           // the lake last changed its mind
    float fill_ = 1000, murk_ = 0, pass_ = 100, passIn_ = 30;

    // The bell
    bool holding_ = false, rung_ = false, slack_ = false, turned_ = false;
    int pulls_ = 0, times_ = 0;   // this time, and how often the water has moved
    float sincePull_ = 100, swing_ = 0, quiet_ = 0, slackFor_ = 0, used_ = 0;

    // The chest
    Rope rope_;
    bool bar_ = true, pulp_ = false, book_ = false, up_ = false, knocked_ = false, taut_ = false;
    float barOut_ = 0, lid_ = 0;
    int page_ = 0;
    bool reading_ = false;

    // Who comes
    struct Look { float left = 0, up = 0, tilt = 0; };
    std::vector<Look> looks_;
    bool sat_ = false, taken_ = false;

    bool ringing_ = false, onCall_ = false, reported_ = false, left_ = false;
    float sinceStage_ = 0, ringIn_ = 0, dripIn_ = 2, groanIn_ = 20, notYetIn_ = 0;
    Stage lastStage_ = Stage::Searching;
    bool well_ = false, post_ = false;
};
