// What every scene shares: walking, looking, talking, the notebook, the menus.
#pragma once
#include <deque>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

#include <glm/glm.hpp>

#include "audio.h"
#include "chapter.h"
#include "diner.h"
#include "endings.h"
#include "gatehouse.h"
#include "hale.h"
#include "meetinghouse.h"
#include "office.h"
#include "postoffice.h"
#include "school.h"
#include "telling.h"
#include "wellhouse.h"

struct Settings {
    float look = 1.0f, volume = 0.8f, voices = 1.0f, weather = 1.0f, brightness = 1.0f;
    int detail = 2;  // 0 low, 1 medium, 2 high
    bool fullscreen = true;
    float renderScale() const { return detail == 0 ? 0.6f : detail == 1 ? 0.8f : 1.0f; }
    void load(const std::filesystem::path& path);
    void save(const std::filesystem::path& path) const;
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

struct Scenes {  // in the order they are played
    Office& office;
    Diner& diner;
    Gatehouse& gatehouse;
    WellHouse& wellhouse;
    PostOffice& postoffice;
    School& school;
    Meetinghouse& meetinghouse;
    Hale& hale;
    Telling& telling;
    Endings& endings;
};

class Game {
public:
    enum class Screen { Title, Scenes, Options, Playing, Paused, Ended };

    Game(Scenes scenes, Audio& audio, Renderer* renderer, Settings& settings);
    void update(float dt, const Input& in);
    void draw(Renderer& r, Ui& ui, int width, int height, GLuint output);

    bool wantsCursor() const { return screen_ != Screen::Playing || book_ || !choices_.empty(); }
    bool quit() const { return quit_; }
    bool settingsChanged() { return std::exchange(settingsChanged_, false); }

    // For the chapters, and for the self-playing test.
    void begin(Chapter& c);
    void end();  // the last scene there is, so far
    Chapter& chapter() const { return *chapter_; }
    Office& office() const { return scenes_.office; }
    Diner& diner() const { return scenes_.diner; }
    Gatehouse& gatehouse() const { return scenes_.gatehouse; }
    WellHouse& wellhouse() const { return scenes_.wellhouse; }
    PostOffice& postoffice() const { return scenes_.postoffice; }
    School& school() const { return scenes_.school; }
    Meetinghouse& meetinghouse() const { return scenes_.meetinghouse; }
    Hale& hale() const { return scenes_.hale; }
    Telling& telling() const { return scenes_.telling; }
    Endings& endings() const { return scenes_.endings; }
    Screen screen() const { return screen_; }
    Story& story() { return story_; }
    const Story& story() const { return story_; }
    Audio& audio() { return audio_; }
    Renderer* renderer() { return renderer_; }
    float clock() const { return clock_; }

    glm::vec3 eye() const { return view_.eye; }
    glm::vec3 forward() const { return view_.forward; }
    glm::vec2 heading() const { return {yaw_, pitch_}; }
    glm::vec2 position() const { return at_; }
    float speed() const { return speed_; }
    const std::string& aimedAt() const { return aimed_; }

    void say(const std::vector<Line>& lines, bool replace = true);
    void hush(float seconds) { lineAge_ = -seconds; }  // a pause before the next line
    bool speaking() const { return !lines_.empty(); }
    bool looking() const { return leaning_; }
    const std::string& subtitle() const;
    const Line* line() const { return lines_.empty() || lineAge_ < 0 ? nullptr : &lines_.front(); }  // being said now
    float lineAge() const { return lineAge_; }
    float lineLasts() const { return voiced_; }  // how long the recording is, 0 when the line is only a subtitle
    float mouth() const;  // how far open the mouth of whoever is speaking is, 0 to 1
    const std::string& card() const { return card_; }
    void caption(const std::string& text, float seconds);  // a sound, for those who can't hear it
    void ask(std::vector<Choice> choices, int first = 0) { choices_ = std::move(choices), choice_ = first, choiceSize_ = 1, hot_.clear(); }  // first -1: none of them is lit yet
    bool choosing() const { return !choices_.empty(); }
    void swell(float size) { choiceSize_ = size; }  // of the choices on the screen
    void withdraw() { choices_.clear(); }           // he has waited long enough
    void letGo() { leaning_ = false; }
    void leanOn(const Thing& t) { leaning_ = true, leanedOn_ = t; }  // without a word
    void face(float yaw, float pitch) { yaw_ = yaw, pitch_ = pitch; }
    void stand(glm::vec2 at);  // somewhere else, while he can't see
    void show(const std::string& id);  // as if he had just used it
    void aside(const std::string& id) { say(story_.script().asides.at(id), false); }
    void notYet();  // he will not go, and says what he still has to do here
    void jot(const std::string& note);
    void learn(const std::string& id);  // as if he had looked at it: only what it adds to the notebook
    float lean() const { return lean_; }
    glm::vec2 onScreen(glm::vec3 p, float width) const;  // in layout pixels

    void openBook(bool open);
    bool bookOpen() const { return book_; }
    void write(const std::string& note);  // Walt writes it down while the player watches
    bool writing() const { return written_ < writtenFor_; }
    void fadeInk(float by) { inkFade_ += by; }

    void since(float seconds) { placeAge_ = seconds; }  // below zero: the screen stays black that long
    float since() const { return placeAge_; }
    void fade(float to) { fade_ = to; }
    float dread() const { return dread_; }
    void dread(float to, float dt);
    void flicker(float seconds) { flicker_ = seconds; }

private:
    struct Item { std::string label, value; };

    void play(float dt, const Input& in);
    void walk(float dt, const Input& in);
    void aim();
    void use();
    void nextLine();
    void voice();  // the recording, in step with the subtitle
    float lineTime() const;  // how long the line at the front stays
    void hold(const Input& in);
    void notebook(const Input& in);
    void compose(float dt);
    void menu(const Input& in);
    std::vector<Item> menuItems() const;
    void choose(int item, int direction);
    bool atTitle() const { return screen_ == Screen::Title || screen_ == Screen::Scenes || (screen_ == Screen::Options && optionsFrom_ == Screen::Title); }

    void drawSubtitle(Ui& ui);
    void drawPrompt(Ui& ui);
    void drawBook(Ui& ui);
    void drawChoices(Ui& ui);
    void drawMenu(Ui& ui);

    Scenes scenes_;
    Chapter* chapter_;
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
    glm::vec3 torchDir_{0, 0, -1};

    std::string aimed_, said_;
    Thing leanedOn_{};
    bool leaning_ = false;
    float lean_ = 0;
    std::string card_, lastCard_;
    float cardShown_ = 0;

    std::deque<Line> lines_;
    float lineAge_ = 0, voiced_ = 0;
    bool begun_ = false;  // the line at the front has started to be said
    std::string caption_;
    float captionLeft_ = 0, captionFor_ = 1;

    std::vector<Choice> choices_;
    int choice_ = 0;
    float choiceSize_ = 1;

    bool book_ = false;
    float bookShown_ = 0, inkFade_ = 0, noteAge_ = 99, shaken_ = 0;
    float written_ = 0, writtenFor_ = 0;  // letters of the last note, while it is being written
    int gap_ = 0, menuItem_ = 0;
    bool reasonHint_ = false;
    bool nudge();  // says what is still missing. False when there is nothing to name
    float stuck_ = 0;  // seconds since anything new was found
    bool nudging_ = false;  // what is being said is only a hint

    float clock_ = 0, titleAge_ = 0, placeAge_ = 0;
    View view_;
    std::vector<glm::vec4> hot_;  // where the mouse can press, as drawn last frame
};
