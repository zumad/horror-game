// What every scene shares: walking, looking, talking, the notebook, the menus.
#pragma once
#include <array>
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
#include "progress.h"
#include "school.h"
#include "telling.h"
#include "wellhouse.h"

struct Settings {
    float look = 1.0f, volume = 0.8f, voices = 1.0f, weather = 1.0f, brightness = 1.0f;
    int detail = 2;     // 0 low, 1 medium, 2 high
    int subtitles = 1;  // 0 off, 1 on, 2 large
    bool plain = false;     // printed letters where somebody wrote by hand
    bool inverted = false;  // looking up and down
    bool fullscreen = true;
    float renderScale() const { return detail == 0 ? 0.6f : detail == 1 ? 0.8f : 1.0f; }
    void load(const std::filesystem::path& path);
    void save(const std::filesystem::path& path) const;
};

// A page of the notebook, with the corner at x, y. t: how much of it is there.
constexpr glm::vec2 kPage(1080, 880);
void drawPage(Ui& ui, const Page& page, float x, float y, float t);

struct Input {
    glm::vec2 move{0};           // x: right, y: forward
    glm::vec2 look{0};           // radians, right and up
    bool run = false;
    bool use = false, torch = false, book = false, back = false;  // pressed this frame
    bool older = false, letters = false;                          // the page before, and printed letters instead of handwriting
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

    // How far he has come, for whoever keeps it between one evening and the next.
    const Progress& progress() const { return kept_; }
    void resume(const Progress& p) { kept_ = p; }
    bool progressChanged() { return std::exchange(progressChanged_, false); }

    // For the chapters, and for the self-playing test.
    void begin(Chapter& c);      // at its beginning, whatever came before
    void moveOn(Chapter& next);  // he has done with this one, and turns the page
    void end(int which);         // it is over, one way or another
    const Page& page(const Chapter& c) const { return run_.pages[number(c)]; }  // of the notebook, as he left that place
    bool told(const Chapter& c) const { return page(c).told; }                  // what he found out there, and so forgot it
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

    void say(const std::vector<Line>& lines, bool replace = true);  // the story: nothing he looks at cuts it short
    void remark(const std::vector<Line>& lines);                    // about something he is looking at
    void hush(float seconds) { lineAge_ = -seconds; }  // a pause before the next line
    bool speaking() const { return !lines_.empty(); }
    bool looking() const { return leaning_; }
    bool studying() const { return leaning_ && toRead_; }  // until he has had enough of it
    const std::string& subtitle() const;
    const Line* line() const { return lines_.empty() || lineAge_ < 0 ? nullptr : &lines_.front(); }  // being said now
    float lineAge() const { return lineAge_; }
    float lineLasts() const { return voiced_; }  // how long the recording is, 0 when the line is only a subtitle
    float mouth() const;  // how far open the mouth of whoever is speaking is, 0 to 1
    const std::string& card() const { return card_; }
    void caption(const std::string& text, float seconds);  // a sound, for those who can't hear it
    void ask(std::vector<Choice> choices, int first = 0);  // first -1: none of them is lit yet
    void askToTell(const std::string& what);               // on the telephone: tell her that, or keep it
    bool choosing() const { return !choices_.empty(); }
    void swell(float size) { choiceSize_ = size; }  // of the choices on the screen
    void withdraw() { choices_.clear(); }           // he has waited long enough
    void letGo() { leaning_ = false; }
    void leanOn(const Thing& t) { leaning_ = true, toRead_ = false, leanedOn_ = t; }  // without a word
    void face(float yaw, float pitch) { yaw_ = yaw, pitch_ = pitch; }
    void lookAt(glm::vec3 p);  // from where he stands
    void watch(glm::vec3 eye, glm::vec3 at) { watching_ = true, watchFrom_ = eye, watchAt_ = at; }  // for pictures: from where nobody stands
    void stand(glm::vec2 at);  // somewhere else, while he can't see
    void show(const std::string& id);  // as if he had just used it
    void aside(const std::string& id);
    void notYet();  // he will not go, and says what he still has to do here
    void jot(const std::string& note);
    void learn(const std::string& id);  // as if he had looked at it: only what it adds to the notebook
    float lean() const { return lean_; }
    glm::vec2 onScreen(glm::vec3 p, float width) const;  // in layout pixels

    void openBook(bool open);
    bool bookOpen() const { return book_; }
    int pagesBack() const { return leaf_; }  // from the one he is on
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
    enum class Does { GoOn, Begin, Scenes, Scene, Options, Quit, Resume, Again, Leave, Back, More, Title, Look, Inverted, Volume, Voices, Weather, Brightness, Detail, Subtitles, Letters, Screen };
    struct Item { Does does; std::string label, value; };

    void play(float dt, const Input& in);
    void walk(float dt, const Input& in);
    void aim();
    std::string offer() const;  // what the key would do with what he is looking at, if anything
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
    void start(int scene, bool counts);
    size_t number(const Chapter& c) const;       // counting from 0
    std::vector<const Page*> earlier() const;    // the pages behind the open one, the last first
    void leaf(int by);                           // through the notebook: 1 a page back, -1 forward again
    bool atTitle() const { return screen_ == Screen::Title || screen_ == Screen::Scenes || (screen_ == Screen::Options && optionsFrom_ == Screen::Title); }

    void drawSubtitle(Ui& ui);
    void drawPrompt(Ui& ui);
    void drawHint(Ui& ui, const std::string& hint, float a);
    void drawBook(Ui& ui);
    void drawChoices(Ui& ui);
    void drawMenu(Ui& ui);

    Scenes scenes_;
    std::array<Chapter*, Progress::kScenes + 1> order_;  // the same, and the ending last
    Chapter* chapter_;
    Audio& audio_;
    Renderer* renderer_;
    Settings& settings_;
    Story story_;
    Screen screen_ = Screen::Title, optionsFrom_ = Screen::Title;
    bool quit_ = false, settingsChanged_ = false, progressChanged_ = false;
    Progress run_, kept_;  // this time, and the one that can be gone on with
    bool counts_ = false;  // they are the same one

    glm::vec2 at_{0};
    float yaw_ = 0, pitch_ = 0, stride_ = 0, bob_ = 0, height_ = 0, speed_ = 0;
    bool leftFoot_ = false, torch_ = true;
    float torchLevel_ = 1, flicker_ = 0, exposure_ = 1.6f, dread_ = 0, fade_ = 0;
    glm::vec3 torchDir_{0, 0, -1};

    bool watching_ = false;
    glm::vec3 watchFrom_{0}, watchAt_{0};

    std::string aimed_, said_;
    Thing leanedOn_{};
    bool leaning_ = false, toRead_ = false;
    float lean_ = 0;
    std::string card_, lastCard_;
    float cardShown_ = 0;

    std::deque<Line> lines_;
    size_t mustHear_ = 0;  // how many of them, from the first, are the story
    float lineAge_ = 0, voiced_ = 0;
    bool begun_ = false;  // the line at the front has started to be said
    std::string caption_;
    float captionLeft_ = 0, captionFor_ = 1;

    std::vector<Choice> choices_;
    std::string choiceHint_;
    int choice_ = 0;
    float choiceSize_ = 1, choiceAge_ = 0;

    bool book_ = false;
    int leaf_ = 0;  // how many pages back it is open
    float bookShown_ = 0, inkFade_ = 0, noteAge_ = 99, shaken_ = 0;
    float written_ = 0, writtenFor_ = 0;  // letters of the last note, while it is being written
    int gap_ = 0, menuItem_ = 0, wasOn_ = 0;  // the menu before this one was left at
    bool reasonHint_ = false;
    const std::vector<Line>* advice() const;  // what is still missing here, if there is a name for it
    bool nudge();                             // says so. False when there is nothing to say
    float stuck_ = 0, patience_ = 0;  // seconds since anything new was found, and how many before he says something
    bool nudging_ = false;  // what is being said is only a hint

    float clock_ = 0, titleAge_ = 0, placeAge_ = 0;
    View view_;
    std::vector<glm::vec4> hot_;       // where the mouse can press, as drawn last frame
    glm::vec4 older_{0}, newer_{0};    // and where it turns a page
};
