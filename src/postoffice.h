// Scene 5, the script's fourth: up Main Street to the post office. The Told stand on their
// doorsteps, and are never quite where they were.
#pragma once
#include <vector>

#include "chapter.h"
#include "progress.h"
#include "street_world.h"

class PostOffice : public Chapter {
public:
    explicit PostOffice(StreetPlace& place);
    Place& place() override { return place_; }
    const SceneScript& script() const override { return postScript(); }
    void enter(Game& g) override;
    void update(Game& g, float dt) override;
    void light(Game& g, View& v, float dt) override;
    void step(Game& g, glm::vec2 foot, bool left) override;
    bool use(Game& g, const std::string& id) override;
    void chose(Game& g, int choice) override;
    std::string prompt(const Game& g, const std::string& id) const override;
    void targets(const Game& g, std::vector<Thing>& out) const override;
    bool held() const override { return onCall_; }
    bool canOpenBook() const override { return !onCall_ && !left_ && !drawerMoving() && !(lastStage_ == Stage::Solved && sinceStage_ > 1.6f); }
    bool handling() const override { return dialing_; }
    bool canLetGo() const override { return !open_; }
    void hands(Game& g, const Input& in) override;
    void overlay(const Game& g, Ui& ui) override;
    std::string hint() const override;
    std::string missing(const Game& g) const override;
    void card(Ui& ui, const std::string& name, float shown) override;

    void emptied();  // nobody of its own is standing in the road any more

    // For the self-playing test.
    bool open() const { return open_; }
    int wheel(int k) const { return ((turns_[k] % 10) + 10) % 10; }
    int chosen() const { return at_; }
    glm::vec2 small() const { return small_; }

private:
    enum Spot { Step, Out, Road };
    struct Figure {
        size_t who;
        Spot spot = Step;
        glm::vec3 at{0};     // its feet
        float yaw = 0;
        bool here = true;
        bool seenSince = true;  // since it last moved
    };

    bool drawerMoving() const { return open_ && drawer_ < 1; }
    bool seen(const Game& g, glm::vec2 p) const;
    bool move(Game& g, size_t k, glm::vec2 to, float width, float loud, float pitch);
    void people(Game& g, float dt);
    void tryDrawer(Game& g);
    const char* toOpenIt(const Story& s) const;
    void sounds(Game& g, float dt);
    glm::vec3 inDrawer(glm::vec3 p) const;
    void addThing(const char* id, glm::vec3 at, float size, float reach, glm::vec3 eye, bool lean);
    void dropThing(const char* id);

    StreetPlace& place_;
    Heightmap cleanGround_, cleanSilt_;
    size_t things_, pillars_;       // how many there are before anything has happened
    std::vector<Figure> figures_;   // those with a doorstep, then the others, and the small one last
    Page before_;                   // the one he comes to when he looks back
    glm::vec2 small_{0};
    int turns_[5] = {0, 0, 0, 0, 0}, at_ = 0, tries_ = 0, crept_ = 0;
    float shown_[5] = {0, 0, 0, 0, 0}, drawer_ = 0, rattle_ = 0, level_ = -9;
    bool dialing_ = false, open_ = false, keyTaken_ = false, onCall_ = false, left_ = false;
    std::string note_;              // what he is going to write down of the call
    bool entered_ = false, faced_ = false, noticed_ = false, roadSeen_ = false, floodSeen_ = false, page_ = false, dragged_ = false;
    float sinceStage_ = 0, ringIn_ = 0, dripIn_ = 2, groanIn_ = 20, notYetIn_ = 0, creepIn_ = 0;
    Stage lastStage_ = Stage::Searching;
};
