// Scene 3: the well house. Something stands in the mud, and only moves when nobody is looking.
#pragma once
#include "chapter.h"
#include "wellhouse_world.h"

class WellHouse : public Chapter {
public:
    explicit WellHouse(World& world);
    Place& place() override { return world_; }
    const SceneScript& script() const override { return wellhouseScript(); }
    void enter(Game& g) override;
    void update(Game& g, float dt) override;
    void light(Game& g, View& v, float dt) override;
    void step(Game& g, glm::vec2 foot, bool left) override;
    bool use(Game& g, const std::string& id) override;
    void chose(Game& g, int choice) override;
    std::string prompt(const Game& g, const std::string& id) const override;
    void targets(const Game& g, std::vector<Thing>& out) const override;
    bool held() const override { return onCall_; }
    // Not while the place goes quiet around what he has just worked out: it would only be shut again.
    bool canOpenBook() const override { return !onCall_ && !left_ && !(lastStage_ == Stage::Solved && sinceStage_ > 1.6f); }
    void card(Ui& ui, const std::string& name, float shown) override;

    void titleView(View& v, float clock) const;  // behind the title: the well house, and nobody at it
    bool reported() const { return reported_; }                      // and so forgot it
    const std::vector<std::string>& notes() const { return notes_; }  // the page as he left it
    glm::vec3 figure() const { return figure_; }
    const glm::vec3& phone() const { return world_.phone; }

private:
    void moveFigure(size_t spot);
    bool seen(const Game& g, glm::vec3 p) const;

    World& world_;
    Heightmap cleanGround_, cleanSilt_;
    glm::vec3 figure_{0};
    size_t figureSpot_ = 0, pillar_ = 0;
    int figureWants_ = 0;
    bool behindYou_ = false, floodSeen_ = false, reported_ = false, laughed_ = false, onCall_ = false, left_ = false;
    float water_ = -9, sinceStage_ = 0, ringIn_ = 0, dripIn_ = 2, groanIn_ = 14, notYetIn_ = 0;
    std::vector<std::string> notes_;
    Stage lastStage_ = Stage::Searching;
};
