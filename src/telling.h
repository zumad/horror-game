// Scene 9, the script's eighth: back down the hill with everybody watching, the box, her name, and the well.
// Nobody tells the story over it. What tells it wakes up at the end, and he is the one who has to answer.
#pragma once
#include <string>
#include <vector>

#include "chapter.h"
#include "school_world.h"
#include "street_world.h"
#include "wellhouse_world.h"

class Telling : public Chapter {
public:
    enum class Where { School, Street, Valley };
    enum class Act {
        Road,      // down, past all of them
        Box,       // it is open: what is in it, and one line in the notebook
        Named,     // everything with her in it comes clear
        Voices,    // the well, in turn
        Last,      // the voice that tells the story, and then only hers
        Told, Kept, False,
    };
    Telling(World& valley, StreetPlace& street, SchoolPlace& ruin);

    Place& place() override;
    const SceneScript& script() const override { return tellingScript(); }
    void enter(Game& g) override;
    void update(Game& g, float dt) override;
    void light(Game& g, View& v, float dt) override;
    void step(Game& g, glm::vec2 foot, bool left) override;
    bool use(Game& g, const std::string& id) override;
    void chose(Game& g, int choice) override;
    std::string prompt(const Game& g, const std::string& id) const override;
    void targets(const Game& g, std::vector<Thing>& out) const override;
    bool held() const override;
    float pace() const override { return carrying_ ? 0.60f : 1.0f; }
    bool canOpenBook() const override { return act_ == Act::Box && !asking_; }
    bool hasTorch() const override { return act_ == Act::Road || act_ == Act::Box; }
    bool handling() const override { return beside_ || brink_; }
    bool canLetGo() const override { return false; }
    void overlay(const Game& g, Ui& ui) override;
    void card(Ui& ui, const std::string& name, float shown) override;
    bool morePages() const override { return page_ < 2; }
    void turnPage(Game& g) override;
    std::string missing(const Game& g) const override;
    std::string called(Voice who, const std::string& name) const override;
    glm::vec3 mouthOf(Voice) const override { return {0, 0.3f, 0}; }  // all of them
    Heard heard(Voice who) const override { return who == Voice::Walt || who == Voice::Narration ? Chapter::heard(who) : Heard::Well; }

    // How he answered, for what comes after.
    Act answer() const { return act_; }
    bool nameTold() const { return nameTold_; }  // he gave it her name before the end, and does not have it now
    void suppose(Act answer, bool nameTold) { act_ = answer, nameTold_ = nameTold; }  // for looking at an ending on its own

    // For the self-playing test.
    Where where() const { return where_; }
    Act act() const { return act_; }
    bool waiting() const { return asking_; }  // for him to say something
    bool carrying() const { return carrying_; }
    glm::vec2 small() const { return small_.at; }

private:
    struct Someone {  // one of the Told
        size_t who;
        glm::vec2 at;
        float yaw = 0;
        float back = 0;       // how far round he has turned again to the well
        bool heard = false;
    };
    enum class Shot { Face, Page, Room, Under, Stands };  // of him, once he has told it

    void cross(Game& g, Where to, glm::vec2 at);  // while the flashlight fails
    void crowd();                                 // who lines the road in this place
    std::vector<glm::vec2> spots() const;         // and where the small one goes, one place after the other
    bool seen(const Game& g, glm::vec2 p, float high = 1.1f) const;
    void lead(Game& g);                           // the small one
    void people(Game& g, float dt);
    void go(Act a) { act_ = a, since_ = 0, step_ = 0; }
    void named(Game& g, float dt);
    void voices(Game& g, float dt);
    void last(Game& g, float dt);
    void told(Game& g, float dt);
    void kept(Game& g, float dt);
    void lied(Game& g, float dt);
    void ask(Game& g, const Choice& tell, const Choice& lie, int first);
    void sounds(Game& g, float dt);
    void leave(Game& g);
    void howard(View& v, float t) const;
    void standing(View& v, float past) const;     // everybody, as far off as this
    void talking(View& v, float t) const;
    void lit(View& v, glm::vec2 at, float ground, float tall) const;  // the flashlight lands on somebody

    World& valley_;
    StreetPlace& street_;
    SchoolPlace& ruin_;
    Heightmap cleanStreet_;
    size_t streetPillars_, valleyPillars_;

    Where where_ = Where::School;
    Act act_ = Act::Road;
    float since_ = 0;            // in this act
    int step_ = 0;               // how far along in it
    float dark_ = 0, darkFor_ = 1;  // the flashlight is out
    std::vector<Someone> crowd_;
    Someone small_{0, {0, 0}};
    size_t spot_ = 0;            // where the small one has got to
    bool smallHere_ = true;

    bool unlocked_ = false, read_ = false, spoke_ = false, hinted_ = false;
    float lid_ = 0;
    int page_ = 0, wrong_ = 0;
    bool no_ = false;

    bool beside_ = false, brink_ = false;  // leaning over the sweater, or over the well
    float clear_[4] = {0, 0, 0, 0};        // tape, letter, drawing, photograph
    float level_ = -9;                     // the water outside

    bool asking_ = false, nameTold_ = false, swallowed_ = false;
    float smear_ = 0;                      // the tape going back to what it was
    std::vector<std::string> says_;        // what each choice on the screen makes him say
    std::vector<std::string> turns_;       // whose voice it is, one after the other
    int phase_ = 0;                        // of the one whose turn it is
    Shot shot_ = Shot::Face;

    bool canLie_ = true, carrying_ = false, gone_ = false, flat_ = false, siren_ = false;
    float lift_ = 0, brim_ = 0, jaw_ = 0, stillFor_ = 0, eye_ = 1.6f, dripIn_ = 2, groanIn_ = 15, out_ = 0;
    glm::vec2 side_{0, 1};                 // of the well that he is on
};
