#include "game.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>

#include "util.h"

using glm::vec2;
using glm::vec3;
using glm::vec4;

namespace {
constexpr float kPi = 3.14159265f, kEye = 1.68f, kRadius = 0.24f;

float reading(const std::string& s) { return 1.5f + 0.058f * static_cast<float>(s.size()); }
bool inside(vec4 box, vec2 p) { return p.x >= box.x && p.y >= box.y && p.x <= box.x + box.z && p.y <= box.y + box.w; }
}  // namespace

void Settings::load(const std::filesystem::path& path) {
    std::ifstream f(path);
    std::string key;
    float v;
    while (f >> key >> v) {
        if (key == "look") look = glm::clamp(v, 0.2f, 3.0f);
        if (key == "volume") volume = glm::clamp(v, 0.0f, 1.0f);
        if (key == "voices") voices = glm::clamp(v, 0.0f, 1.0f);
        if (key == "weather") weather = glm::clamp(v, 0.0f, 2.0f);
        if (key == "brightness") brightness = glm::clamp(v, 0.6f, 1.8f);
        if (key == "detail") detail = glm::clamp(static_cast<int>(v), 0, 2);
        if (key == "fullscreen") fullscreen = v != 0;
    }
}
void Settings::save(const std::filesystem::path& path) const {
    std::ofstream f(path);
    f << "look " << look << "\nvolume " << volume << "\nvoices " << voices << "\nweather " << weather << "\nbrightness " << brightness << "\ndetail " << detail << "\nfullscreen " << fullscreen << "\n";
}

std::string Chapter::prompt(const Game& g, const std::string& id) const {
    const ExamineDef* def = g.story().find(id);
    return def ? def->prompt : "";
}

Game::Game(Scenes scenes, Audio& audio, Renderer* renderer, Settings& settings)
    : scenes_(scenes), chapter_(&scenes.office), audio_(audio), renderer_(renderer), settings_(settings), story_(scenes.office.script()) {
    begin(scenes_.office);
    screen_ = Screen::Title;
}

void Game::begin(Chapter& c) {
    chapter_ = &c;
    story_ = Story(c.script());
    const Place& p = c.place();
    at_ = {p.start.x, p.start.z};
    yaw_ = p.start.y;
    pitch_ = -0.03f;
    height_ = p.groundAt(at_);
    stride_ = bob_ = speed_ = lean_ = 0;
    leaning_ = false;
    torch_ = true;
    torchDir_ = aimDir(yaw_, pitch_);
    aimed_.clear();
    said_.clear();
    lines_.clear();
    begun_ = false;
    voiced_ = 0;
    audio_.hush();
    card_.clear();
    choices_.clear();
    book_ = false;
    bookShown_ = inkFade_ = cardShown_ = written_ = writtenFor_ = 0;
    noteAge_ = 99;
    captionLeft_ = 0;
    gap_ = 0;
    reasonHint_ = false;
    stuck_ = 0;
    dread_ = fade_ = flicker_ = shaken_ = 0;
    placeAge_ = 0;
    exposure_ = 1.6f;
    view_ = View{};
    view_.place = &p;
    view_.fade = 0;
    screen_ = Screen::Playing;
    say(c.script().arrival);
    c.enter(*this);
}

void Game::stand(vec2 at) {
    at_ = at;
    height_ = chapter_->place().groundAt(at);
}

void Game::end() {
    screen_ = Screen::Ended;
    titleAge_ = 0;
    menuItem_ = 0;
}

const std::string& Game::subtitle() const {
    static const std::string none;
    return lines_.empty() ? none : lines_.front().text;
}

// ---------------------------------------------------------------- each frame

void Game::update(float dt, const Input& in) {
    clock_ += dt;
    titleAge_ += dt;
    if (screen_ == Screen::Playing) play(dt, in);
    else menu(in);
    if (atTitle() || screen_ == Screen::Ended) {
        view_ = View{};
        scenes_.wellhouse.titleView(view_, clock_);
        view_.time = clock_;
        view_.fade = ss(0, 3, titleAge_) * (screen_ == Screen::Ended ? 0.0f : 1.0f);
        Ambience a;
        a.wind = 0.34f;
        a.drone = 0.16f;
        audio_.ambience(a);
    }
    view_.gamma = settings_.brightness;
    voice();
}

void Game::voice() {
    const bool paused = screen_ == Screen::Paused || (screen_ == Screen::Options && optionsFrom_ == Screen::Paused);
    audio_.holdSpeech(paused);
    if (paused) return;
    if (screen_ != Screen::Playing) return audio_.hush();
    if (begun_ || lines_.empty() || lineAge_ < 0) return;
    const Line& l = lines_.front();
    voiced_ = audio_.speak(voiceName(l), l.cue == "wire" ? Heard::Wire : chapter_->heard(l.who), chapter_->mouthOf(l.who), l.loud);
    begun_ = true;
}

float Game::lineTime() const {
    const Line& l = lines_.front();
    if (voiced_ <= 0) return reading(l.text);
    // Nobody takes turns to a metronome. A breath between thoughts, less before an answer.
    float breath = 0.55f;
    if (lines_.size() > 1) {
        const bool same = lines_[1].who == l.who;
        breath = same ? (l.who == Voice::Narration ? 0.58f : 0.36f) : l.text.back() == '?' ? 0.42f : 0.30f;
        breath += 0.012f * static_cast<float>(l.text.size() * 7 % 13) - 0.07f;
    }
    return std::max(voiced_ + breath, 1.4f);
}

float Game::mouth() const {
    if (lines_.empty() || lineAge_ < 0) return 0;
    if (voiced_ > 0) return audio_.mouth();
    const float t = lineAge_, length = 0.055f * static_cast<float>(lines_.front().text.size()) + 0.15f;
    if (t > length) return 0;
    const float beat = std::abs(std::sin(t * 8.3f + 1.7f * std::sin(t * 3.7f)));
    return (0.17f + 0.83f * beat * (0.55f + 0.45f * std::sin(t * 2.9f + 1))) * ss(length, length - 0.25f, t);
}

void Game::play(float dt, const Input& in) {
    if (in.back) {
        if (book_ && chapter_->canOpenBook()) openBook(false);
        else if (!chapter_->handling()) {
            screen_ = Screen::Paused;
            menuItem_ = 0;
            return;
        }
    }
    placeAge_ += dt;
    noteAge_ += dt;
    lineAge_ += dt;
    captionLeft_ -= dt;
    shaken_ = std::max(0.0f, shaken_ - dt / 0.6f);
    fade_ = ss(0.6f, 5.0f, placeAge_);
    if (writing()) written_ += dt * 15;

    if (in.torch && !book_ && chapter_->hasTorch()) {
        torch_ = !torch_;
        audio_.play(Sound::Click, 0.8f);
    }
    if (in.book && !choosing() && chapter_->canOpenBook() && placeAge_ > 0 && card_.empty()) openBook(!book_);

    if (book_) notebook(in);
    else if (choosing()) hold(in);
    else if (chapter_->handling()) chapter_->hands(*this, in);
    else {
        if (!leaning_ && !chapter_->held() && placeAge_ > 0) {
            aim();
            const bool pressed = in.use || in.click;
            if (pressed && !aimed_.empty()) use();
            else if (pressed && !lines_.empty() && lineAge_ > 0.35f) nextLine();
        } else if (in.use || in.click) {
            if (!lines_.empty() && lineAge_ > 0.35f) nextLine();
            else if (lines_.empty() && !card_.empty() && chapter_->morePages()) chapter_->turnPage(*this);
            else if (lines_.empty() && !card_.empty() && (cardShown_ >= 1 || !leaning_)) {  // not before he has seen it
                card_.clear();
                audio_.play(Sound::Page, 0.4f, 0.8f);
            }
        }
    }
    if (!lines_.empty() && lineAge_ > lineTime()) nextLine();
    if (leaning_ && lines_.empty() && card_.empty() && !chapter_->handling()) leaning_ = false;

    walk(dt, in);
    if (story_.stage() == Stage::Reasoning && !reasonHint_) reasonHint_ = true;
    if (noteAge_ < 1 || book_) stuck_ = 0;
    else if (lines_.empty() && !leaning_ && !choosing() && !chapter_->held() && !chapter_->handling() && (stuck_ += dt) > 80) stuck_ = 0, nudging_ = nudge();
    Chapter* now = chapter_;
    chapter_->update(*this, dt);
    if (chapter_ == now && screen_ == Screen::Playing) compose(dt);
}

void Game::walk(float dt, const Input& in) {
    const Place& place = chapter_->place();
    const bool held = chapter_->held(), still = book_ || leaning_ || choosing() || held || placeAge_ < 0;
    if (!still || held) {
        // On the telephone you can look around, as far as the cord goes.
        yaw_ -= book_ || choosing() ? 0.0f : in.look.x;
        pitch_ = glm::clamp(pitch_ + (book_ || choosing() ? 0.0f : in.look.y), -1.35f, 1.35f);
    }
    vec2 want(0);
    if (!still && glm::length(in.move) > 0.01f) {
        const vec2 m = in.move / std::max(1.0f, glm::length(in.move));
        const vec2 f(-std::sin(yaw_), -std::cos(yaw_)), r(std::cos(yaw_), -std::sin(yaw_));
        const bool in_ = place.inside(vec3(at_.x, 0, at_.y));
        const float pace = in_ ? 1.35f : in.run ? 2.7f : 1.75f;
        want = (f * m.y + r * m.x) * pace * chapter_->pace() * (m.y < -0.1f ? 0.75f : 1.0f);
    }
    const float moving = glm::length(want);
    speed_ = ease(speed_, moving, 7, dt);
    if (speed_ < 0.05f) stride_ = 0.5f;  // from a standstill the first foot has half as far to go
    if (moving > 0) {
        const vec2 from = at_;
        at_ = place.walk(at_, at_ + want / moving * speed_ * dt, kRadius);
        at_.x = glm::clamp(at_.x, -14.5f, 14.5f);
        const float went = glm::distance(from, at_);
        // The faster he goes the longer his legs get: 112 steps a minute indoors, 127 on the road, 158 at a run.
        const float strides = went / std::sqrt(0.39f * glm::clamp(speed_, 0.8f, 2.7f));
        stride_ += strides;
        bob_ += strides;
        if (stride_ > 1) {
            stride_ -= 1;
            leftFoot_ = !leftFoot_;
            const vec2 r(std::cos(yaw_), -std::sin(yaw_));
            chapter_->step(*this, at_ + r * (leftFoot_ ? -0.10f : 0.10f), leftFoot_);
        }
    }
    height_ = ease(height_, place.groundAt(at_), 12, dt);
}

void Game::aim() {
    aimed_.clear();
    const vec3 eye(at_.x, height_ + kEye, at_.y), dir = aimDir(yaw_, pitch_);
    const Place& place = chapter_->place();
    const bool inside = place.inside(eye);
    std::vector<Thing> all = place.things;
    chapter_->targets(*this, all);
    float best = 1;
    for (const Thing& t : all) {
        if (t.inside != inside) continue;
        const vec3 to = t.at - eye;
        const float along = glm::dot(to, dir);
        if (along < 0.05f || glm::length(vec2(to.x, to.z)) > t.reach) continue;
        const float off = glm::length(to - dir * along) / t.size;
        if (off < best) best = off, aimed_ = t.id;
    }
}

void Game::use() {
    const std::string id = aimed_;
    if (nudging_) say({});  // he found it himself, in the middle of saying so
    if (!chapter_->use(*this, id)) show(id);
    aimed_.clear();
}

void Game::show(const std::string& id) {
    const size_t had = story_.notes().size();
    const auto lines = story_.examine(id);
    const ExamineDef* def = story_.find(id);
    if (!def || (lines.empty() && def->card.empty())) return;
    const bool arriving = placeAge_ < 20 && !lines_.empty();  // the case comes first
    if (!lines.empty()) say(lines, !arriving);
    if (story_.notes().size() > had) noteAge_ = 0, audio_.play(Sound::Pencil, 0.55f);
    std::vector<Thing> all = chapter_->place().things;
    chapter_->targets(*this, all);
    const auto t = std::find_if(all.begin(), all.end(), [&](const Thing& a) { return a.id == id; });
    if (t != all.end() && t->lean) {
        leaning_ = true;
        leanedOn_ = *t;
        audio_.play(Sound::Cloth, 0.5f, 0.9f);
        lineAge_ = -0.7f;
    }
    card_ = def->card;
    said_ = id;
}

void Game::learn(const std::string& id) {
    const size_t had = story_.notes().size();
    story_.examine(id);
    if (story_.notes().size() > had) noteAge_ = 0, audio_.play(Sound::Pencil, 0.55f);
}

bool Game::nudge() {
    const SceneScript& s = story_.script();
    if (const std::string id = chapter_->missing(*this); !id.empty()) return say(s.asides.at(id)), true;
    if (story_.stage() == Stage::Reasoning) return say(s.addUp), true;
    if (const auto a = s.asides.find("no-answer"); story_.stage() == Stage::Ringing && a != s.asides.end()) return say(a->second), true;
    if (story_.stage() != Stage::Searching) return false;
    for (const std::string& need : s.finding.needs)
        if (const auto a = s.asides.find("no-" + need); a != s.asides.end() && !story_.examined(need)) return say(a->second), true;
    return false;
}

void Game::notYet() {
    stuck_ = 0;
    if (!nudge()) say(story_.script().notYet);
    if (story_.stage() == Stage::Reasoning && chapter_->canOpenBook()) openBook(true);
}

void Game::jot(const std::string& note) {
    story_.note(note);
    noteAge_ = 0;
    audio_.play(Sound::Pencil, 0.55f);
}

vec2 Game::onScreen(vec3 p, float width) const {
    const vec3 side = glm::normalize(glm::cross(view_.forward, vec3(0, 1, 0))), up = glm::cross(side, view_.forward), to = p - view_.eye;
    const float by = Ui::height() / 2 / std::tan(view_.fov / 2) / std::max(glm::dot(to, view_.forward), 0.01f);
    return {width / 2 + by * glm::dot(to, side), Ui::height() / 2 - by * glm::dot(to, up)};
}

void Game::openBook(bool open) {
    if (open == book_) return;
    book_ = open;
    audio_.play(Sound::Page, 0.8f, open ? 1.0f : 0.9f);
}
void Game::write(const std::string& note) {
    story_.note(note);
    written_ = -9;  // the page has to open first
    writtenFor_ = static_cast<float>(note.size());
}
void Game::dread(float to, float dt) { dread_ = ease(dread_, to, 0.7f, dt); }

void Game::say(const std::vector<Line>& lines, bool replace) {
    if (replace) lines_.clear(), begun_ = false, voiced_ = 0, audio_.hush();
    nudging_ = false;
    const bool first = lines_.empty();
    lines_.insert(lines_.end(), lines.begin(), lines.end());
    if (first && !lines_.empty()) lineAge_ = -lines_.front().pause;
}
void Game::caption(const std::string& text, float seconds) {
    caption_ = text;
    captionLeft_ = captionFor_ = seconds;
}
void Game::nextLine() {
    lines_.pop_front();
    begun_ = false;
    voiced_ = 0;
    audio_.hush();
    lineAge_ = lines_.empty() ? 0.0f : -lines_.front().pause;
}

// Somebody is waiting for an answer.
void Game::hold(const Input& in) {
    const int n = static_cast<int>(choices_.size());
    if (in.up || in.left) choice_ = (std::max(choice_, 0) + n - 1) % n;
    if (in.down || in.right) choice_ = (choice_ + 1) % n;
    bool pressed = in.use;
    for (int k = 0; k < static_cast<int>(hot_.size()) && k < n; ++k)
        if (inside(hot_[k], in.cursor)) {
            if (in.cursorMoved) choice_ = k;
            if (in.click) choice_ = k, pressed = true;
        }
    if (in.number >= 1 && in.number <= n) choice_ = in.number - 1, pressed = true;
    if (!pressed || choice_ < 0) return;
    const int k = choice_;
    choices_.clear();
    chapter_->chose(*this, k);
}

void Game::notebook(const Input& in) {
    if (story_.findingState() != FindingState::Open) return;
    const int n = static_cast<int>(story_.script().finding.gaps.size());
    if (in.left) gap_ = (gap_ + n) % (n + 1);
    if (in.right) gap_ = (gap_ + 1) % (n + 1);
    int turn = in.up ? -1 : in.down ? 1 : 0;
    bool write = in.use && gap_ == n;
    if (in.use && gap_ < n) turn = 1;
    for (int k = 0; k < static_cast<int>(hot_.size()) && k <= n; ++k)
        if (inside(hot_[k], in.cursor)) {
            if (in.cursorMoved) gap_ = k;
            if (in.click && k < n) gap_ = k, turn = 1;
            if (in.click && k == n) write = true;
        }
    if (turn && gap_ < n) {
        story_.cycle(gap_, turn);
        audio_.play(Sound::Pencil, 0.25f, 1.5f);
    }
    if (!write || !story_.complete()) return;
    audio_.play(Sound::Pencil, 0.6f);
    const Attempt a = story_.attempt();
    if (!a.solved) shaken_ = 1;
    say(a.lines);
}

void Game::compose(float dt) {
    // Walking, breathing, and the weight of a flashlight in a tired hand.
    const float gait = kPi * bob_, amount = ss(0, 1.6f, speed_);
    const vec3 eye(at_.x + 0.018f * amount * std::cos(gait) * std::cos(yaw_), height_ + kEye + 0.032f * amount * std::abs(std::sin(gait)) - 0.016f * amount + 0.006f * std::sin(clock_ * 1.3f),
                   at_.y - 0.018f * amount * std::cos(gait) * std::sin(yaw_));
    lean_ = glm::clamp(lean_ + (leaning_ ? dt : -dt) / 0.9f, 0.0f, 1.0f);
    const float t = ss(0, 1, lean_);
    const vec3 ahead = aimDir(yaw_, pitch_);
    const vec3 near = leanedOn_.eye, mark = leanedOn_.at;
    view_.eye = glm::mix(eye, near, t * 0.94f);
    const vec3 toThing = glm::normalize(mark - view_.eye + vec3(1e-5f));
    view_.forward = lean_ > 0 ? glm::normalize(glm::mix(ahead, toThing, t)) : ahead;
    view_.roll = 0.0045f * amount * std::sin(gait) + 0.03f * t * (mark.x > near.x ? 1.0f : -1.0f);
    view_.fov = 1.10f - 0.10f * t;
    view_.steady = vec3(1);

    const vec3 side = glm::normalize(glm::cross(view_.forward, vec3(0, 1, 0))), up = glm::cross(side, view_.forward);
    view_.torchPos = view_.eye + side * (0.17f + 0.008f * amount * std::sin(gait)) - up * (0.17f + 0.01f * amount * std::cos(2 * gait)) + view_.forward * 0.12f;
    const vec3 drift = side * (0.007f * std::sin(clock_ * 0.9f) + 0.010f * amount * std::sin(gait)) + up * (0.006f * std::sin(clock_ * 1.37f) + 0.008f * amount * std::cos(2 * gait));
    const vec3 aimAt = glm::normalize(view_.eye + view_.forward * glm::mix(5.0f, glm::clamp(glm::distance(mark, view_.eye), 0.3f, 1.2f), t) - view_.torchPos + drift * 5.0f);
    torchDir_ = glm::normalize(glm::mix(aimAt, torchDir_, std::exp(-11.0f * dt)));
    view_.torchDir = torchDir_;
    flicker_ = std::max(0.0f, flicker_ - dt);
    const float shake = flicker_ > 0 ? 0.55f + 0.45f * std::sin(clock_ * 31) * std::sin(clock_ * 17.3f) : 1.0f;
    torchLevel_ = ease(torchLevel_, torch_ ? shake : 0.0f, torch_ ? 26.0f : 34.0f, dt);
    view_.torch = torchLevel_ < 0.01f ? 0.0f : torchLevel_ * (1 + 0.02f * std::sin(clock_ * 9.1f));
    view_.torchHit = chapter_->place().cast(view_.torchPos, view_.torchDir);
    view_.place = &chapter_->place();
    view_.time = clock_;
    // The eye opens in the dark and closes against a lit wall.
    const float lit = t > 0 ? std::min(view_.torchHit.distance, glm::mix(60.0f, glm::distance(mark, view_.torchPos), t)) : view_.torchHit.distance;
    const float want = torch_ ? glm::mix(0.52f, 1.75f, ss(0.3f, 3.6f, lit)) : 3.4f;
    exposure_ = ease(exposure_, want, want > exposure_ ? 0.9f : 2.4f, dt);
    view_.exposure = exposure_;
    view_.dread = dread_;
    view_.fade = fade_;
    chapter_->light(*this, view_, dt);
    audio_.listener(view_.eye, side);

    bookShown_ = glm::clamp(bookShown_ + (book_ ? dt : -dt) / 0.28f, 0.0f, 1.0f);
    cardShown_ = glm::clamp(cardShown_ + (!card_.empty() && lean_ > 0.75f ? dt : -dt) / 0.35f, 0.0f, 1.0f);
}

// ---------------------------------------------------------------- menus

std::vector<Game::Item> Game::menuItems() const {
    char look[16], volume[16], voices[16], weather[16], bright[16];
    std::snprintf(look, sizeof look, "%.1f", settings_.look);
    std::snprintf(volume, sizeof volume, "%d%%", static_cast<int>(std::lround(settings_.volume * 100)));
    std::snprintf(voices, sizeof voices, "%d%%", static_cast<int>(std::lround(settings_.voices * 100)));
    std::snprintf(weather, sizeof weather, "%d%%", static_cast<int>(std::lround(settings_.weather * 100)));
    std::snprintf(bright, sizeof bright, "%.1f", settings_.brightness);
    const char* detail[] = {"Low", "Medium", "High"};
    switch (screen_) {
        case Screen::Title: return {{"Begin", ""}, {"Choose a scene", ""}, {"Options", ""}, {"Quit", ""}};
        case Screen::Scenes: return {{officeScript().place, ""}, {dinerScript().place, ""}, {gatehouseScript().place, ""}, {wellhouseScript().place, ""}, {postScript().place, ""}, {schoolScript().place, ""}, {meetingScript().place, ""}, {haleScript().place, ""}, {tellingScript().place, ""}, {"Back", ""}};
        case Screen::Paused: return {{"Go on", ""}, {"Options", ""}, {"Start again", ""}, {"Leave", ""}};
        case Screen::Options:
            return {{"Look speed", look}, {"Volume", volume}, {"Voices", voices}, {"Rain and wind", weather}, {"Brightness", bright}, {"Detail", detail[settings_.detail]},
                    {"Full screen", settings_.fullscreen ? "Yes" : "No"}, {"Back", ""}};
        case Screen::Ended: return {{"Back to the title", ""}};
        default: return {};
    }
}

void Game::menu(const Input& in) {
    const int n = static_cast<int>(menuItems().size());
    if (screen_ == Screen::Ended && titleAge_ < 2.5f) return;
    if (in.up) menuItem_ = (menuItem_ + n - 1) % n;
    if (in.down) menuItem_ = (menuItem_ + 1) % n;
    for (int k = 0; k < static_cast<int>(hot_.size()) && k < n; ++k)
        if (inside(hot_[k], in.cursor)) {
            if (in.cursorMoved) menuItem_ = k;
            if (in.click) return choose(k, 1);
        }
    if (in.left) choose(menuItem_, -1);
    else if (in.right) choose(menuItem_, 2);
    else if (in.use) choose(menuItem_, 1);
    else if (in.back) {
        if (screen_ == Screen::Paused) screen_ = Screen::Playing;
        else if (screen_ == Screen::Options || screen_ == Screen::Scenes) choose(n - 1, 1);
    }
}

// direction: 1 pressed, -1 left, 2 right. Only the options care for left and right.
void Game::choose(int item, int direction) {
    if (screen_ != Screen::Options && direction != 1) return;
    if ((screen_ == Screen::Paused && item >= 2) || screen_ == Screen::Ended) audio_.stopAll();  // no siren over the title
    audio_.play(Sound::Click, 0.35f, 1.3f);
    if (screen_ == Screen::Title) {
        if (item == 0) begin(scenes_.office);
        if (item == 1) screen_ = Screen::Scenes, menuItem_ = 0;
        if (item == 2) optionsFrom_ = screen_, screen_ = Screen::Options, menuItem_ = 0;
        if (item == 3) quit_ = true;
    } else if (screen_ == Screen::Scenes) {
        if (item == 0) begin(scenes_.office);
        if (item == 1) begin(scenes_.diner);
        if (item == 2) begin(scenes_.gatehouse);
        if (item == 3) begin(scenes_.wellhouse);
        if (item == 4) begin(scenes_.postoffice);
        if (item == 5) begin(scenes_.school);
        if (item == 6) begin(scenes_.meetinghouse);
        if (item == 7) begin(scenes_.hale);
        if (item == 8) begin(scenes_.telling);
        if (item == 9) screen_ = Screen::Title, menuItem_ = 1;
    } else if (screen_ == Screen::Paused) {
        if (item == 0) screen_ = Screen::Playing;
        if (item == 1) optionsFrom_ = screen_, screen_ = Screen::Options, menuItem_ = 0;
        if (item == 2) begin(*chapter_);
        if (item == 3) screen_ = Screen::Title, titleAge_ = 0, menuItem_ = 0;
    } else if (screen_ == Screen::Ended) {
        screen_ = Screen::Title;
        titleAge_ = 0;
    } else if (screen_ == Screen::Options) {
        const int d = direction < 0 ? -1 : 1;
        // A press goes round; the arrows stop at the ends.
        auto turn = [&](float& v, float by, float lo, float hi) {
            v += by * static_cast<float>(d);
            if (v > hi + 0.01f) v = direction == 1 ? lo : hi;
            v = std::max(v, lo);
        };
        if (item == 0) turn(settings_.look, 0.1f, 0.2f, 3.0f);
        if (item == 1) turn(settings_.volume, 0.1f, 0.0f, 1.0f);
        if (item == 2) turn(settings_.voices, 0.1f, 0.0f, 1.0f);
        if (item == 3) turn(settings_.weather, 0.1f, 0.0f, 2.0f);
        if (item == 4) turn(settings_.brightness, 0.1f, 0.6f, 1.8f);
        if (item == 5) settings_.detail = (settings_.detail + d + 3) % 3;
        if (item == 6) settings_.fullscreen = !settings_.fullscreen;
        if (item == 7) {
            if (direction == 1) screen_ = optionsFrom_, menuItem_ = optionsFrom_ == Screen::Title ? 2 : 1;
        } else {
            settingsChanged_ = true;
        }
    }
    hot_.clear();
}

// ---------------------------------------------------------------- drawing

void Game::draw(Renderer& r, Ui& ui, int width, int height, GLuint output) {
    r.draw(view_, output);
    ui.begin(width, height, clock_);
    hot_.clear();
    if (screen_ != Screen::Playing) return drawMenu(ui);

    const float cx = ui.width() / 2;
    if (placeAge_ < 6.5f) {
        const float a = ss(0.4f, 1.4f, placeAge_) * ss(6.2f, 5.0f, placeAge_);
        for (float d : {2.0f, 0.0f}) {
            ui.centered(Face::Type, 44, cx + d, 520 + d, story_.script().place, d > 0 ? vec4(0, 0, 0, 0.8f * a) : alpha(kPale, a));
            ui.centered(Face::Type, 24, cx + d, 572 + d, story_.script().time, d > 0 ? vec4(0, 0, 0, 0.8f * a) : alpha(kPale, a));
        }
    }
    drawPrompt(ui);
    if (!card_.empty()) lastCard_ = card_;
    if (cardShown_ > 0) chapter_->card(ui, lastCard_, ss(0, 1, cardShown_));
    if (!book_) chapter_->overlay(*this, ui);
    if (bookShown_ > 0) drawBook(ui);
    if (choosing()) drawChoices(ui);
    drawSubtitle(ui);
}

void Game::drawSubtitle(Ui& ui) {
    if (lines_.empty() && captionLeft_ > 0 && bookShown_ <= 0) {
        const float a = ss(0, 0.4f, captionFor_ - captionLeft_) * ss(0, 0.6f, captionLeft_), w = ui.measure(Face::Italic, 32, caption_);
        ui.panel(Panel::Flat, ui.width() / 2 - w / 2 - 22, 930, w + 44, 52, {0, 0, 0, 0.36f * a});
        ui.centered(Face::Italic, 32, ui.width() / 2, 966, caption_, alpha(kDim, a));
        return;
    }
    if (lines_.empty() || lineAge_ < 0) return;
    const Line& l = lines_.front();
    const float total = lineTime(), a = ss(0, 0.25f, lineAge_) * ss(total, total - 0.35f, lineAge_) * std::min(1.0f, 0.15f + 0.85f * l.loud);
    const Face face = l.who == Voice::Narration ? Face::Italic : Face::Serif;
    struct Speaker { const char* name; vec4 color; };
    const Speaker speakers[] = {  // in the order of Voice
                                {"", {0.80f, 0.78f, 0.72f, 1}}, {"", {0.93f, 0.90f, 0.82f, 1}}, {"Helen: ", {0.70f, 0.78f, 0.80f, 1}}, {"Dot: ", {0.90f, 0.79f, 0.68f, 1}}, {"Earl: ", {0.74f, 0.80f, 0.70f, 1}}, {"Harry: ", {0.80f, 0.76f, 0.86f, 1}}, {"Howard: ", {0.82f, 0.80f, 0.70f, 1}}, {"Boy: ", {0.86f, 0.80f, 0.66f, 1}}, {"Girl: ", {0.76f, 0.82f, 0.86f, 1}},
                                {"Edith: ", {0.84f, 0.78f, 0.66f, 1}}, {"Nancy: ", {0.76f, 0.82f, 0.86f, 1}}, {"Your own voice: ", {0.66f, 0.68f, 0.66f, 1}}, {"Lorraine: ", {0.88f, 0.80f, 0.76f, 1}}, {"A child: ", {0.80f, 0.82f, 0.84f, 1}}};
    const Speaker& speaker = speakers[static_cast<size_t>(l.who)];
    const vec4 color = speaker.color;
    const float size = 36, step = 46;
    const auto rows = ui.wrap(face, size, chapter_->called(l.who, speaker.name) + l.text, std::min(1150.0f, ui.width() - 120));
    float y = 968 - step * static_cast<float>(rows.size() - 1);
    float widest = 0;
    for (const auto& row : rows) widest = std::max(widest, ui.measure(face, size, row));
    ui.panel(Panel::Flat, ui.width() / 2 - widest / 2 - 26, y - 42, widest + 52, step * static_cast<float>(rows.size()) + 14, {0, 0, 0, (book_ || choosing() || cardShown_ > 0 ? 0.66f : 0.36f) * a});
    for (const auto& row : rows) {
        const float x = ui.width() / 2 - ui.measure(face, size, row) / 2;
        ui.text(face, size, x + 2, y + 2, row, {0, 0, 0, 0.85f * a});
        ui.text(face, size, x, y, row, alpha(color, a));
        y += step;
    }
}

void Game::drawPrompt(Ui& ui) {
    const float cx = ui.width() / 2;
    const bool free = !book_ && !leaning_ && !choosing() && !chapter_->held() && placeAge_ > 4;
    if (free) {
        const float s = aimed_.empty() ? 2.0f : 3.0f;
        ui.panel(Panel::Flat, cx - s, 540 - s, 2 * s, 2 * s, {0.85f, 0.83f, 0.77f, aimed_.empty() ? 0.22f : 0.75f});
        const std::string what = aimed_.empty() || (!lines_.empty() && said_ == aimed_) ? "" : chapter_->prompt(*this, aimed_);
        if (!what.empty()) {
            const float w = ui.measure(Face::Type, 22, what) + 52, x = cx - w / 2;
            const vec4 frame(0.85f, 0.83f, 0.77f, 0.75f);
            ui.panel(Panel::Flat, x - 12, 577, w + 26, 56, {0, 0, 0, 0.55f});
            for (vec4 e : {vec4(x, 588, 34, 2), vec4(x, 620, 34, 2), vec4(x, 588, 2, 34), vec4(x + 32, 588, 2, 34)}) ui.panel(Panel::Flat, e.x, e.y, e.z, e.w, frame);
            ui.centered(Face::Type, 22, x + 17, 613, "E", kPale);
            ui.text(Face::Type, 22, x + 53, 614, what, {0, 0, 0, 0.8f});
            ui.text(Face::Type, 22, x + 52, 613, what, alpha(kPale, 0.95f));
        }
    }
    // Hints, only until they have been used once.
    std::string hint;
    float a = 0;
    if (chapter_->handling() && !book_) {
        hint = chapter_->hint();
        a = 0.9f;
    } else if (story_.stage() == Stage::Reasoning && noteAge_ > 2 && !book_ && !leaning_ && reasonHint_) {
        hint = "Tab   Open the notebook and finish the sentence";
        a = 0.75f + 0.25f * std::sin(clock_ * 2.2f);
    } else if (noteAge_ < 3.6f && !book_) {
        hint = "Written in the notebook   Tab";
        a = ss(0, 0.4f, noteAge_) * ss(3.6f, 2.8f, noteAge_);
    } else if (!card_.empty() && lines_.empty() && cardShown_ >= 1) {
        hint = chapter_->morePages() ? "E   Turn the page" : "E   Put it back";
        a = 0.9f;
    } else if (const float from = chapter_->hasTorch() ? 17.0f : 7.0f; free && placeAge_ > from && placeAge_ < from + 13 && story_.notes().empty() && lines_.empty()) {
        hint = chapter_->hasTorch() ? "W A S D  walk     Shift  hurry     F  flashlight     Tab  notebook" : "W A S D  walk     Mouse  look around     E  use";
        a = ss(from, from + 1, placeAge_) * ss(from + 13, from + 11.5f, placeAge_);
    }
    if (!hint.empty()) {
        const float w = ui.measure(Face::Type, 21, hint);
        ui.panel(Panel::Flat, cx - w / 2 - 14, 1010, w + 28, 36, {0, 0, 0, 0.36f * a});
        ui.centered(Face::Type, 21, cx + 1, 1035, hint, {0, 0, 0, 0.8f * a});
        ui.centered(Face::Type, 21, cx, 1034, hint, alpha(kPale, 0.85f * a));
    }
}

void Game::drawBook(Ui& ui) {
    const float t = ss(0, 1, bookShown_), W = 1080, H = 880, x = ui.width() / 2 - W / 2 + 14 * shaken_ * shaken_ * std::sin(shaken_ * 21), y = 58 + (1 - t) * 1000;
    ui.panel(Panel::Flat, 0, 0, ui.width(), 1080, {0, 0, 0, 0.5f * t});
    ui.panel(Panel::Flat, x - 14, y - 6, W + 28, H + 18, {0.02f, 0.018f, 0.015f, 0.9f});
    ui.panel(Panel::Paper, x, y, W, H, {0.66f, 0.62f, 0.52f, 1});
    for (int k = 0; k < 15; ++k) ui.panel(Panel::Flat, x + 70, y + 136 + 48 * k, W - 130, 1.4f, {0.25f, 0.33f, 0.42f, 0.22f});
    ui.panel(Panel::Flat, x + 58, y + 24, 1.6f, H - 48, {0.55f, 0.15f, 0.12f, 0.30f});
    ui.text(Face::Hand, 62, x + 84, y + 78, story_.script().book, kInk, Ink::Paper);

    float ly = y + 130;
    if (story_.notes().empty() && !story_.script().book.empty()) ui.text(Face::Hand, 46, x + 84, ly, "Nothing yet.", kPencil, Ink::Paper);
    for (size_t k = 0; k < story_.notes().size(); ++k) {
        std::string note = story_.notes()[k];
        const bool now = writing() && k + 1 == story_.notes().size();
        size_t left = now ? static_cast<size_t>(std::max(0.0f, written_)) : note.size();
        for (std::string row : ui.wrap(Face::Hand, 47, note, W - 150)) {
            const bool here = left < row.size();  // the pencil is on this line
            if (here) row.resize(left);
            left -= row.size() + (here ? 0 : std::min<size_t>(1, left - row.size()));
            const float w = ui.text(Face::Hand, 47, x + 84, ly, row, kInk, Ink::Paper);
            ly += 48;
            if (!here) continue;
            const float px = x + 84 + w + 2 * std::sin(written_ * 2.9f), py = ly - 52 + 5 * std::sin(written_ * 4.3f);
            ui.panel(Panel::Pencil, px - 20, py - 380, 460, 460, {1, 1, 1, t});
            break;
        }
    }

    const FindingState state = story_.findingState();
    if (state == FindingState::Hidden) {
        if (chapter_->canOpenBook()) ui.centered(Face::Type, 19, ui.width() / 2, y + H + 44, "Tab   put it away", alpha(kDim, t));
        return;
    }
    const FindingDef& f = story_.script().finding;
    const float fy = std::max(ly + 16, y + 590);
    ui.panel(Panel::Flat, x + 84, fy - 34, W - 170, 1.6f, {0.1f, 0.1f, 0.13f, 0.5f});
    const float size = 60, step = 78, left = x + 84, right = x + W - 84;
    float px = left, py = fy + 42;
    const float gone = state == FindingState::Told ? glm::clamp(inkFade_, 0.0f, 1.0f) : 0.0f;
    bool going = f.fades.empty();  // from here on the ink is going
    if (going && gone >= 1) {
        ui.centered(Face::Type, 19, ui.width() / 2, y + H + 44, "Tab   put it away", alpha(kDim, t));
        return;
    }
    const float space = ui.measure(Face::Hand, size, "n") * 0.8f;
    auto words = [&](const std::string& s) {
        std::string word;
        auto put = [&] {
            if (word.empty()) return;
            const float w = ui.measure(Face::Hand, size, word);
            const bool stop = word == "." || word == ",";
            if (stop) px -= space;
            else if (px + w > right) px = left, py += step;
            going |= word == f.fades;
            if (!going || gone < 1) ui.text(Face::Hand, size, px, py, word, kInk, Ink::Paper, going ? gone : 0.0f);
            px += w + space;
            word.clear();
        };
        for (char c : s) {
            if (c == ' ') put();
            else word += c;
        }
        put();
    };
    const int n = static_cast<int>(f.gaps.size());
    for (int k = 0; k <= n; ++k) {
        words(f.text[static_cast<size_t>(k)]);
        if (k == n) break;
        const Gap& g = f.gaps[static_cast<size_t>(k)];
        const int sel = story_.selected(k);
        float w = 90;
        for (const auto& o : g.options) w = std::max(w, ui.measure(Face::Hand, size, o));
        if (state != FindingState::Open) w = ui.measure(Face::Hand, size, g.options[static_cast<size_t>(sel)]);
        if (state == FindingState::Open) px += 10;
        if (px + w > right) px = left + 6, py += step;
        if (state == FindingState::Open) {
            const bool on = gap_ == k;
            ui.panel(Panel::Flat, px - 6, py - 44, w + 12, 60, {0.1f, 0.1f, 0.13f, on ? 0.16f : 0.05f});
            ui.panel(Panel::Flat, px - 6, py + 14, w + 12, on ? 3.0f : 1.6f, {0.1f, 0.1f, 0.13f, 0.7f});
            hot_.push_back({px - 6, py - 40, w + 12, 60});
        }
        if (sel >= 0 && !(going && gone >= 1)) {
            const std::string& o = g.options[static_cast<size_t>(sel)];
            ui.text(Face::Hand, size, px + (w - ui.measure(Face::Hand, size, o)) / 2, py, o, state == FindingState::Open ? kPencil : kInk, Ink::Paper, going ? gone : 0.0f);
        }
        px += w + space;
    }
    if (state == FindingState::Open) {
        const bool ready = story_.complete(), on = gap_ == n;
        const std::string label = "Write it in ink";
        const float w = ui.measure(Face::Type, 26, label), bx = right - w - 14, by = y + H - 44;
        ui.panel(Panel::Flat, bx - 18, by - 34, w + 36, 48, {0.1f, 0.1f, 0.13f, on ? (ready ? 0.85f : 0.30f) : 0.08f});
        ui.text(Face::Type, 26, bx, by, label, on && ready ? kPale : alpha(kInk, ready ? 1.0f : 0.4f), on && ready ? Ink::Screen : Ink::Paper);
        hot_.push_back({bx - 18, by - 34, w + 36, 48});
        if (!speaking()) ui.centered(Face::Type, 19, ui.width() / 2, y + H + 44, "Left and right  pick a gap     Up and down  change it     E  write     Tab  put it away", alpha(kDim, t));
    } else if (!speaking()) {
        ui.centered(Face::Type, 19, ui.width() / 2, y + H + 44, "Tab   put it away", alpha(kDim, t));
    }
}

void Game::drawChoices(Ui& ui) {
    const float big = choiceSize_;
    float wide = 500 * big, step = 62 * big;
    for (const Choice& c : choices_) {
        wide = std::max(wide, ui.measure(Face::Type, 30 * big, "0.  " + c.label) + 30 * big);
        if (!c.detail.empty()) step = 90 * big, wide = std::max(wide, 52 + ui.measure(Face::Italic, 24, c.detail) + 20);
    }
    const float n = static_cast<float>(choices_.size()), x = ui.width() / 2 - wide / 2;
    float y = 830 - step * n + 30 * (big - 1);
    ui.panel(Panel::Flat, x - 40, y - 60 * big, wide + 80, step * n + (step > 62 * big ? 60.0f : 80.0f) * big, {0, 0, 0, 0.55f});
    for (int k = 0; k < static_cast<int>(choices_.size()); ++k, y += step) {
        const Choice& c = choices_[static_cast<size_t>(k)];
        const bool on = k == choice_;
        if (on) ui.panel(Panel::Flat, x - 22, y - 34 * big, 4, (c.detail.empty() ? 42.0f : 62.0f) * big, kPale);
        ui.text(Face::Type, 30 * big, x, y, std::to_string(k + 1) + ".  " + c.label, on ? kPale : alpha(kDim, 0.8f));
        if (!c.detail.empty()) ui.text(Face::Italic, 24, x + 52, y + 30, c.detail, alpha(on ? kPale : kDim, 0.75f));
        hot_.push_back({x - 40, y - 44 * big, wide + 80, step - 6});
    }
}

void Game::drawMenu(Ui& ui) {
    const float left = ui.width() * 0.5f - 700;
    float y = 640;
    if (screen_ == Screen::Paused || (screen_ == Screen::Options && optionsFrom_ == Screen::Paused)) ui.panel(Panel::Flat, 0, 0, ui.width(), 1080, {0, 0, 0, 0.62f});
    const float a = screen_ == Screen::Title ? ss(1.5f, 4, titleAge_) : 1.0f;
    if (screen_ == Screen::Title) {
        ui.text(Face::Type, 82, left, 330, "What the Water", alpha(kPale, a));
        ui.text(Face::Type, 82, left, 420, "Was Told", alpha(kPale, a));
        ui.text(Face::Type, 24, left + 4, 476, "Harken, 1957", alpha(kDim, a));
    } else if (screen_ == Screen::Ended) {
        const float cx = ui.width() / 2;
        chapter_->ending(ui, titleAge_);
        const float w = ui.measure(Face::Type, 28, "Back to the title");
        ui.text(Face::Type, 28, cx - w / 2, 800, "Back to the title", alpha(kPale, ss(2.5f, 4, titleAge_)));
        hot_.push_back({cx - w / 2 - 20, 764, w + 40, 52});
        return;
    } else {
        y = 380;
        ui.text(Face::Type, 46, left, 270, screen_ == Screen::Paused ? "Paused" : screen_ == Screen::Scenes ? "Choose a scene" : "Options", kPale);
    }
    const auto items = menuItems();
    for (int k = 0; k < static_cast<int>(items.size()); ++k, y += 62) {
        const bool on = k == menuItem_;
        const Item& it = items[static_cast<size_t>(k)];
        if (on) ui.panel(Panel::Flat, left - 24, y - 26, 4, 34, alpha(kPale, a));
        ui.text(Face::Type, 32, left, y, it.label, alpha(on ? kPale : kDim, a * (on ? 1.0f : 0.8f)));
        if (!it.value.empty()) ui.text(Face::Type, 32, left + 360, y, on ? "<  " + it.value + "  >" : "   " + it.value, alpha(on ? kPale : kDim, a));
        hot_.push_back({left - 30, y - 40, 620, 58});
    }
    if (screen_ != Screen::Options)
        ui.text(Face::Type, 19, left, 1000, "W A S D  walk    Mouse  look    E  use    F  flashlight    Tab  notebook    Shift  hurry    Esc  pause", alpha(kDim, 0.8f * a));
}
