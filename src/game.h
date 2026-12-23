// The well house as a game: walking, looking, the notebook, the telephone.
#pragma once
#include <deque>
#include <string>
#include <utility>
#include <vector>

#include <glm/glm.hpp>

#include "audio.h"
#include "renderer.h"
#include "story.h"
#include "ui.h"
#include "wellhouse_world.h"

struct Settings {
    float look = 1.0f, volume = 0.8f, brightness = 1.0f;
    int detail = 2;  // 0 low, 1 medium, 2 high
    bool fullscreen = true;
    float renderScale() const { return detail == 0 ? 0.6f : detail == 1 ? 0.8f : 1.0f; }
    void load(const std::string& path);
    void save(const std::string& path) const;
};

struct Input {
    glm::vec2 move{0};           // x: right, y: forward
    glm::vec2 look{0};           // radians, right and up
    bool run = false;
    bool use = false, torch = false, book = false, back = false;  // pressed this frame
    bool up = false, down = false, left = false, right = false;
    int number = 0;              // 1 to 9 when a number key was pressed
    glm::vec2 cursor{0};         // layout pixels
    bool cursorMoved = false, click = false;
};

class Game {
public:
    enum class Screen { Title, Options, Playing, Paused, Ended };

    Game(World& world, Audio& audio, Renderer* renderer, Settings& settings);
    void update(float dt, const Input& in);
    void draw(Renderer& r, Ui& ui, int width, int height, GLuint output);

    bool wantsCursor() const { return screen_ != Screen::Playing || book_ || choosing_; }
    bool quit() const { return quit_; }
    bool settingsChanged() { return std::exchange(settingsChanged_, false); }

    void begin();
    // For the self-playing test.
    Screen screen() const { return screen_; }
    const Story& story() const { return story_; }
    glm::vec3 eye() const { return view_.eye; }
    glm::vec2 heading() const { return {yaw_, pitch_}; }
    glm::vec2 position() const { return at_; }
    bool speaking() const { return !lines_.empty(); }
    bool choosing() const { return choosing_; }
    bool bookOpen() const { return book_; }
    bool looking() const { return leaning_ != nullptr; }
    const std::string& aimedAt() const { return aimed_; }
    const std::string& card() const { return card_; }
    const std::string& subtitle() const;
    glm::vec3 figure() const { return figure_; }
    float water() const { return water_; }

private:
    struct Item { std::string label, value; };

    void play(float dt, const Input& in);
    void walk(float dt, const Input& in);
    void step(bool left);
    void aim();
    void use();
    void say(const std::vector<Line>& lines, bool replace = true);
    void nextLine();
    void caption(const std::string& text, float seconds);  // a sound, for those who can't hear it
    void hold(float dt, const Input& in);
    void notebook(const Input& in);
    void events(float dt);
    void moveFigure(size_t spot);
    bool seen(glm::vec3 p) const;
    void compose(float dt);
    void menu(const Input& in);
    std::vector<Item> menuItems() const;
    void choose(int item, int direction);
    float menuTop() const;

    void drawSubtitle(Ui& ui);
    void drawPrompt(Ui& ui);
    void drawBook(Ui& ui);
    void drawCard(Ui& ui);
    void drawCall(Ui& ui);
    void drawMenu(Ui& ui);

    World& world_;
    Audio& audio_;
    Renderer* renderer_;
    Settings& settings_;
    Story story_;
    Screen screen_ = Screen::Title, optionsFrom_ = Screen::Title;
    bool quit_ = false, settingsChanged_ = false;

    glm::vec2 at_{0};
    float yaw_ = 0, pitch_ = 0, stride_ = 0, bob_ = 0, height_ = 0, speed_ = 0;
    bool leftFoot_ = false, torch_ = true;
    float torchLevel_ = 1, flicker_ = 0, exposure_ = 1.6f, dread_ = 0, fade_ = 0;
    glm::vec2 lag_{0};
    glm::vec3 torchDir_{0, 0, -1};

    std::string aimed_, said_;
    const Thing* leaning_ = nullptr;
    float lean_ = 0;
    glm::vec3 leanEye_{0}, leanAt_{0};
    std::string card_;
    float cardShown_ = 0;

    std::deque<Line> lines_;
    float lineAge_ = 0;
    std::string caption_;
    float captionLeft_ = 0, captionFor_ = 1;
    bool laughed_ = false;
    bool wasSolved_ = false;

    bool book_ = false, choosing_ = false;
    float bookShown_ = 0, inkFade_ = 0, noteAge_ = 99;
    int gap_ = 0, choice_ = 0, menuItem_ = 0;
    bool reasonHint_ = false;

    glm::vec3 figure_{0};
    size_t figureSpot_ = 0, pillar_ = 0;
    int figureWants_ = 0;
    bool behindYou_ = false, floodSeen_ = false, reported_ = false;
    float water_ = -9, sinceStage_ = 0, ringIn_ = 0, clock_ = 0, dripIn_ = 2, groanIn_ = 14, notYetIn_ = 0, titleAge_ = 0, placeAge_ = 0;
    Stage lastStage_ = Stage::Searching;
    View view_;
    Heightmap cleanGround_, cleanSilt_;
    float width_ = 1920;
    mutable std::vector<glm::vec4> hot_;  // where the mouse can press, as drawn last frame
};
