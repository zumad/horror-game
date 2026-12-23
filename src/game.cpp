#include "game.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <random>

using glm::vec2;
using glm::vec3;
using glm::vec4;

namespace {
constexpr float kPi = 3.14159265f, kEye = 1.68f, kRadius = 0.24f;
const vec4 kPale(0.86f, 0.84f, 0.78f, 1), kDim(0.62f, 0.61f, 0.57f, 1), kInk(0.10f, 0.10f, 0.13f, 1), kPencil(0.17f, 0.17f, 0.20f, 1);

float ss(float a, float b, float x) {
    const float t = glm::clamp((x - a) / (b - a), 0.0f, 1.0f);
    return t * t * (3 - 2 * t);
}
float ease(float from, float to, float rate, float dt) { return to + (from - to) * std::exp(-rate * dt); }
vec3 aimDir(float yaw, float pitch) { return {-std::sin(yaw) * std::cos(pitch), std::sin(pitch), -std::cos(yaw) * std::cos(pitch)}; }
vec4 alpha(vec4 c, float a) { return {vec3(c), c.a * a}; }
float chance(float a, float b) {
    static std::minstd_rand r(1957);
    return std::uniform_real_distribution<float>(a, b)(r);
}
float reading(const std::string& s) { return 1.5f + 0.058f * static_cast<float>(s.size()); }
bool inside(vec4 box, vec2 p) { return p.x >= box.x && p.y >= box.y && p.x <= box.x + box.z && p.y <= box.y + box.w; }
}  // namespace

void Settings::load(const std::string& path) {
    std::ifstream f(path);
    std::string key;
    float v;
    while (f >> key >> v) {
        if (key == "look") look = glm::clamp(v, 0.2f, 3.0f);
        if (key == "volume") volume = glm::clamp(v, 0.0f, 1.0f);
        if (key == "brightness") brightness = glm::clamp(v, 0.6f, 1.8f);
        if (key == "detail") detail = glm::clamp(static_cast<int>(v), 0, 2);
        if (key == "fullscreen") fullscreen = v != 0;
    }
}
void Settings::save(const std::string& path) const {
    std::ofstream f(path);
    f << "look " << look << "\nvolume " << volume << "\nbrightness " << brightness << "\ndetail " << detail << "\nfullscreen " << fullscreen << "\n";
}

Game::Game(World& world, Audio& audio, Renderer* renderer, Settings& settings)
    : world_(world), audio_(audio), renderer_(renderer), settings_(settings), story_(wellhouseScript()),
      cleanGround_(world.ground), cleanSilt_(world.silt) {
    pillar_ = world_.pillars.size();
    world_.pillars.push_back(vec3(0));
    begin();
    screen_ = Screen::Title;
}

void Game::begin() {
    story_ = Story(wellhouseScript());
    world_.ground = cleanGround_;
    world_.silt = cleanSilt_;
    if (renderer_) {
        renderer_->groundChanged(world_.ground, false, {0, 0, world_.ground.w, world_.ground.h});
        renderer_->groundChanged(world_.silt, true, {0, 0, world_.silt.w, world_.silt.h});
    }
    at_ = {world_.start.x, world_.start.z};
    yaw_ = 0;
    pitch_ = -0.03f;
    height_ = world_.groundAt(at_);
    stride_ = bob_ = speed_ = lean_ = 0;
    leaning_ = nullptr;
    torch_ = true;
    torchDir_ = aimDir(yaw_, pitch_);
    lines_.clear();
    card_.clear();
    book_ = choosing_ = false;
    bookShown_ = inkFade_ = cardShown_ = 0;
    noteAge_ = 99;
    captionLeft_ = 0;
    gap_ = choice_ = 0;
    reasonHint_ = false;
    figureWants_ = 0;
    behindYou_ = floodSeen_ = reported_ = false;
    water_ = -9;
    dread_ = 0;
    fade_ = 0;
    sinceStage_ = 0;
    placeAge_ = 0;
    lastStage_ = Stage::Searching;
    moveFigure(0);
    say(story_.script().arrival);
    lineAge_ = -2.2f;
    screen_ = Screen::Playing;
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
    if (screen_ == Screen::Title || screen_ == Screen::Ended || (screen_ == Screen::Options && optionsFrom_ == Screen::Title)) {
        // Behind the title: the well house, and nobody at it.
        view_ = View{};
        const float drift = 0.10f * std::sin(clock_ * 0.09f);
        view_.eye = {2.6f + drift, 1.45f + world_.groundAt({2.6f, 11.6f}), 11.6f};
        view_.forward = aimDir(0.30f + 0.02f * std::sin(clock_ * 0.07f), 0.045f);
        view_.torch = 0;
        view_.torchHit = {};
        view_.figure = vec3(-6.4f, -9.5f, 0.6f);
        view_.figureY = world_.groundAt({-6.4f, -9.5f});
        view_.exposure = 2.9f;
        view_.time = clock_;
        view_.fade = ss(0, 3, titleAge_) * (screen_ == Screen::Ended ? 0.0f : 1.0f);
        Ambience a;
        a.wind = 0.34f;
        a.drone = 0.16f;
        audio_.ambience(a);
    }
    view_.gamma = settings_.brightness;
}

void Game::play(float dt, const Input& in) {
    if (in.back) {
        if (book_) book_ = false, audio_.play(Sound::Page, 0.7f, 0.9f);
        else {
            screen_ = Screen::Paused;
            menuItem_ = 0;
            return;
        }
    }
    placeAge_ += dt;
    noteAge_ += dt;
    lineAge_ += dt;
    captionLeft_ -= dt;
    fade_ = story_.stage() == Stage::Left ? ease(fade_, 0, sinceStage_ > 3.5f ? 0.9f : 0.0f, dt) : ss(0.6f, 5.0f, placeAge_);

    if (in.torch && !book_) {
        torch_ = !torch_;
        audio_.play(Sound::Click, 0.8f);
    }
    if (in.book && !choosing_ && story_.stage() != Stage::OnCall && story_.stage() != Stage::Left && card_.empty()) {
        book_ = !book_;
        audio_.play(Sound::Page, 0.8f, book_ ? 1.0f : 0.9f);
    }

    if (book_) notebook(in);
    else if (choosing_) hold(dt, in);
    else {
        if (!leaning_ && story_.stage() != Stage::OnCall) {
            aim();
            const bool pressed = in.use || in.click;
            if (pressed && !aimed_.empty()) use();
            else if (pressed && !lines_.empty() && lineAge_ > 0.35f) nextLine();
        } else if (in.use || in.click) {
            if (!lines_.empty() && lineAge_ > 0.35f) nextLine();
            else if (lines_.empty() && !card_.empty()) {
                card_.clear();
                audio_.play(Sound::Page, 0.4f, 0.8f);
            }
        }
    }
    if (!lines_.empty() && lineAge_ > reading(lines_.front().text)) nextLine();
    if (leaning_ && lines_.empty() && card_.empty()) leaning_ = nullptr;

    walk(dt, in);
    events(dt);
    compose(dt);
}

void Game::walk(float dt, const Input& in) {
    const bool still = book_ || leaning_ || choosing_ || story_.stage() == Stage::OnCall;
    if (!still || story_.stage() == Stage::OnCall) {
        // On the telephone you can look around, as far as the cord goes.
        yaw_ -= book_ || choosing_ ? 0.0f : in.look.x;
        pitch_ = glm::clamp(pitch_ + (book_ || choosing_ ? 0.0f : in.look.y), -1.35f, 1.35f);
    }
    vec2 want(0);
    if (!still && glm::length(in.move) > 0.01f) {
        const vec2 m = in.move / std::max(1.0f, glm::length(in.move));
        const vec2 f(-std::sin(yaw_), -std::cos(yaw_)), r(std::cos(yaw_), -std::sin(yaw_));
        const bool in_ = World::indoors(vec3(at_.x, 0, at_.y));
        const float pace = in_ ? 1.35f : in.run ? 2.7f : 1.75f;
        want = (f * m.y + r * m.x) * pace * (m.y < -0.1f ? 0.75f : 1.0f);
    }
    const float moving = glm::length(want);
    speed_ = ease(speed_, moving, 7, dt);
    if (moving > 0) {
        const vec2 from = at_;
        at_ = world_.walk(at_, at_ + want / moving * speed_ * dt, kRadius);
        at_.x = glm::clamp(at_.x, -14.5f, 14.5f);
        const float went = glm::distance(from, at_);
        stride_ += went;
        bob_ += went;
        const float length = in.run ? 0.95f : 0.74f;
        if (stride_ > length) {
            stride_ -= length;
            leftFoot_ = !leftFoot_;
            step(leftFoot_);
        }
    }
    height_ = ease(height_, world_.groundAt(at_), 12, dt);
}

void Game::step(bool left) {
    const vec2 r(std::cos(yaw_), -std::sin(yaw_));
    const vec2 foot = at_ + r * (left ? -0.10f : 0.10f);
    const bool indoors = World::indoors(vec3(at_.x, 0, at_.y));
    Heightmap& map = indoors ? world_.silt : world_.ground;
    float wet = 0;
    if (map.contains(foot)) {
        const vec2 cell = (foot - map.lo) / map.cell();
        const int x = glm::clamp(static_cast<int>(cell.x), 0, map.w - 1), y = glm::clamp(static_cast<int>(cell.y), 0, map.h - 1);
        wet = map.data[static_cast<size_t>(y) * map.w + x].y;
        const glm::ivec4 box = map.boot(foot, yaw_, left, indoors ? 0.016f : 0.026f);
        if (renderer_) renderer_->groundChanged(map, indoors, box);
    }
    const bool pool = !indoors && (wet > 0.9f || world_.groundAt(foot) < water_);
    const float loud = 0.26f + 0.06f * speed_;
    audio_.play(pool ? Sound::StepSplash : indoors ? Sound::StepSilt : Sound::StepMud, loud * chance(0.8f, 1.05f), chance(0.92f, 1.08f));
}

void Game::aim() {
    aimed_.clear();
    const vec3 eye(at_.x, height_ + kEye, at_.y), dir = aimDir(yaw_, pitch_);
    const bool indoors = World::indoors(eye);
    float best = 1;
    auto consider = [&](const std::string& id, vec3 at, float size, float reach) {
        const vec3 to = at - eye;
        const float along = glm::dot(to, dir);
        if (along < 0.05f || glm::length(vec2(to.x, to.z)) > reach) return;
        const float off = glm::length(to - dir * along) / size;
        if (off < best) best = off, aimed_ = id;
    };
    for (const Thing& t : world_.things)
        if (t.inside == indoors) consider(t.id, t.at, t.size, t.reach);
    if (!indoors) consider("figure", vec3(figure_.x, view_.figureY + 1.2f, figure_.y), 0.65f, 2.3f);
}

void Game::use() {
    const Stage stage = story_.stage();
    if (aimed_ == "phone" && stage == Stage::Ringing) {
        audio_.stop(Sound::Ring);
        audio_.play(Sound::PickUp, 0.8f);
        say(story_.pickUp());
        lineAge_ = -1.6f;
        leaning_ = nullptr;
        return;
    }
    const size_t had = story_.notes().size();
    const auto lines = story_.examine(aimed_);
    if (lines.empty()) return;
    const bool arriving = placeAge_ < 20 && !lines_.empty();  // the case comes first
    say(lines, !arriving);
    if (story_.notes().size() > had) noteAge_ = 0, audio_.play(Sound::Pencil, 0.55f);
    const Thing* t = world_.thing(aimed_);
    if (t && t->lean) {
        leaning_ = t;
        leanEye_ = t->eye;
        leanAt_ = t->at;
        audio_.play(Sound::Cloth, 0.5f, 0.9f);
        lineAge_ = -0.7f;
    }
    card_ = story_.find(aimed_)->card;
    if (aimed_ == "lead" || aimed_ == "box" || aimed_ == "lantern") audio_.play(Sound::Metal, 0.35f, aimed_ == "lead" ? 0.55f : 1.0f);
    said_ = aimed_;
    aimed_.clear();
}

void Game::say(const std::vector<Line>& lines, bool replace) {
    if (replace) lines_.clear();
    if (lines_.empty()) lineAge_ = 0;
    lines_.insert(lines_.end(), lines.begin(), lines.end());
}
void Game::caption(const std::string& text, float seconds) {
    caption_ = text;
    captionLeft_ = captionFor_ = seconds;
}
void Game::nextLine() {
    lines_.pop_front();
    lineAge_ = 0;
}

// The telephone, waiting for an answer.
void Game::hold(float, const Input& in) {
    const auto& choices = story_.script().call.choices;
    const int n = static_cast<int>(choices.size());
    if (in.up || in.left) choice_ = (choice_ + n - 1) % n;
    if (in.down || in.right) choice_ = (choice_ + 1) % n;
    bool pressed = in.use;
    for (int k = 0; k < static_cast<int>(hot_.size()) && k < n; ++k)
        if (inside(hot_[k], in.cursor)) {
            if (in.cursorMoved) choice_ = k;
            if (in.click) choice_ = k, pressed = true;
        }
    if (in.number >= 1 && in.number <= n) choice_ = in.number - 1, pressed = true;
    if (!pressed) return;
    const CallChoice& c = story_.choose(choice_);
    reported_ = c.reports;
    choosing_ = false;
    say(c.lines);
    water_ = World::kFlood;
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
    say(a.lines);
}

bool Game::seen(vec3 p) const {
    const vec3 to = p - view_.eye;
    if (World::indoors(view_.eye) && p.z > World::kHouse && std::abs(to.x / std::max(to.z, 0.1f)) > 0.45f) return false;
    return glm::dot(glm::normalize(to), view_.forward) > 0.42f;  // wider than the widest screen
}

void Game::moveFigure(size_t spot) {
    figureSpot_ = spot;
    figure_ = world_.figureSpots[spot];
    world_.pillars[pillar_] = {figure_.x, figure_.y, 0.34f};
}

void Game::events(float dt) {
    const Stage stage = story_.stage();
    if (stage != lastStage_) {
        lastStage_ = stage;
        sinceStage_ = 0;
        if (stage == Stage::Reasoning) reasonHint_ = true;
        if (stage == Stage::Solved) figureWants_ = 1;
        if (stage == Stage::OnCall) figureWants_ = 2;
    }
    sinceStage_ += dt;
    ringIn_ -= dt;
    notYetIn_ -= dt;

    // It only ever moves when nobody is watching either place.
    if (figureWants_ > static_cast<int>(figureSpot_)) {
        const vec3 to = world_.figureSpots[static_cast<size_t>(figureWants_)];
        if (!seen({figure_.x, 1.2f, figure_.y}) && !seen({to.x, 1.2f, to.y}) && glm::distance(at_, vec2(to)) > 1.2f)
            moveFigure(static_cast<size_t>(figureWants_));
    }
    if (figureSpot_ == 2 && !behindYou_ && glm::dot(glm::normalize(vec3(figure_.x, 1.3f, figure_.y) - view_.eye), view_.forward) > 0.86f) {
        behindYou_ = true;
        audio_.play(Sound::Swell, 0.75f);
    }

    if (stage == Stage::Solved) {
        if (book_ && sinceStage_ > 1.6f) book_ = false, audio_.play(Sound::Page, 0.6f, 0.9f);
        // The laugh comes when Walt has finished talking, then nothing at all, then the bell.
        if (!lines_.empty()) sinceStage_ = std::min(sinceStage_, 2.0f);
        else if (sinceStage_ < 100) {
            sinceStage_ = 100;  // the place goes quiet first
            laughed_ = false;
        } else if (!laughed_ && sinceStage_ > 101.8f) {
            // It has to be heard wherever Walt was standing when he worked it out.
            laughed_ = true;
            const vec3 to = vec3(0, 0.1f, 0) - view_.eye;
            const float far = glm::length(to);
            audio_.playAt(Sound::Laugh, view_.eye + to / far * std::min(far, 2.2f), 1.9f);
            caption("(A child laughs, down in the well.)", 4.0f);
            flicker_ = 2.4f;
        } else if (sinceStage_ > 109.0f) {
            story_.ring();
            ringIn_ = 0;
        }
    }
    if (stage == Stage::Ringing && ringIn_ <= 0) {
        audio_.playAt(Sound::Ring, world_.phone, 1.5f);
        if (sinceStage_ < 1) caption(World::indoors(view_.eye) ? "(A telephone is ringing outside.)" : "(A telephone is ringing.)", 4.0f);
        ringIn_ = 4.4f;
    }
    if (stage == Stage::OnCall && !choosing_ && lines_.empty()) {
        choosing_ = true;
        choice_ = 0;
        hot_.clear();
    }
    if (stage == Stage::Called && sinceStage_ > 0 && lines_.empty() && sinceStage_ < 900) {
        audio_.play(Sound::HangUp, 0.7f);
        sinceStage_ = 1000;
    }
    if (stage == Stage::Called) {
        if (!floodSeen_ && at_.y > 33.5f) {
            floodSeen_ = true;
            say(story_.script().stairFlooded);
        }
        if (at_.y < World::kNorth + 1.0f && story_.leave()) say(story_.script().leaving);
    } else if (stage != Stage::Left && at_.y < World::kNorth + 1.6f && notYetIn_ <= 0) {
        say(story_.script().notYet);
        notYetIn_ = 12;
    }
    if (stage == Stage::Left && sinceStage_ > 9.0f && lines_.empty()) {
        screen_ = Screen::Ended;
        titleAge_ = 0;
        menuItem_ = 0;
    }
    // What was told goes out of the notebook while Walt looks at it.
    if (story_.findingState() == FindingState::Told && book_) inkFade_ += dt / 7.0f;

    // Sound of the place.
    const vec3 ear = view_.eye;
    const bool in = World::indoors(ear);
    const float toWell = glm::length(ear - vec3(0, 0.4f, 0));
    const float hush = stage == Stage::Solved && sinceStage_ > 100 ? 0.06f : 1.0f;
    Ambience a;
    a.wind = (in ? 0.10f : 0.40f) * hush;
    a.drone = (in ? 0.30f : 0.13f) * hush + 0.16f * dread_;
    a.well = (in ? 0.55f / (0.5f + toWell) : 0.02f) * hush;
    a.room = in ? 1.0f : 0.0f;
    a.line = stage == Stage::OnCall || (stage == Stage::Called && sinceStage_ < 900) ? 0.13f : 0.0f;
    a.water = water_ > -5 && !in ? 0.22f * ss(-6, 34, at_.y) : 0.0f;
    if (stage == Stage::Left) a.wind *= fade_, a.drone *= fade_;
    audio_.ambience(a);
    dripIn_ -= dt;
    groanIn_ -= dt;
    if (dripIn_ <= 0) {
        dripIn_ = in ? chance(0.7f, 4.5f) : chance(3, 9);
        const float ang = chance(0, 2 * kPi);
        if (hush == 1.0f) audio_.playAt(Sound::Drip, in ? vec3(2.4f * std::cos(ang), 0, 2.4f * std::sin(ang)) : vec3(at_.x + 4 * std::cos(ang), 0, at_.y + 4 * std::sin(ang)), in ? 0.7f : 0.4f, chance(0.8f, 1.25f));
    }
    if (groanIn_ <= 0) {
        groanIn_ = chance(28, 70);
        if (hush == 1.0f) audio_.playAt(Sound::Groan, {chance(-20, 20), 8, 44}, 2.6f, chance(0.85f, 1.1f));
    }

    const float want = stage == Stage::Solved ? 0.75f : stage == Stage::Ringing ? 0.45f : stage == Stage::OnCall ? 0.55f : stage == Stage::Called ? 0.35f
                     : in ? 0.28f * ss(2.4f, 0.9f, toWell) : 0.0f;
    dread_ = ease(dread_, want, 0.7f, dt);
}

void Game::compose(float dt) {
    // Walking, breathing, and the weight of a flashlight in a tired hand.
    const float gait = kPi * bob_ / 0.74f, amount = ss(0, 1.6f, speed_);
    const vec3 eye(at_.x + 0.018f * amount * std::cos(gait) * std::cos(yaw_), height_ + kEye + 0.032f * amount * std::abs(std::sin(gait)) - 0.016f * amount + 0.006f * std::sin(clock_ * 1.3f),
                   at_.y - 0.018f * amount * std::cos(gait) * std::sin(yaw_));
    lean_ = glm::clamp(lean_ + (leaning_ ? dt : -dt) / 0.9f, 0.0f, 1.0f);
    const float t = ss(0, 1, lean_);
    const vec3 ahead = aimDir(yaw_, pitch_);
    view_.eye = glm::mix(eye, leanEye_, t * 0.94f);
    const vec3 toThing = glm::normalize(leanAt_ - view_.eye + vec3(1e-5f));
    view_.forward = lean_ > 0 ? glm::normalize(glm::mix(ahead, toThing, t)) : ahead;
    view_.roll = 0.0045f * amount * std::sin(gait) + 0.03f * t * (leanAt_.x > leanEye_.x ? 1.0f : -1.0f);
    view_.fov = 1.10f - 0.10f * t;

    const vec3 side = glm::normalize(glm::cross(view_.forward, vec3(0, 1, 0))), up = glm::cross(side, view_.forward);
    view_.torchPos = view_.eye + side * (0.17f + 0.008f * amount * std::sin(gait)) - up * (0.17f + 0.01f * amount * std::cos(2 * gait)) + view_.forward * 0.12f;
    const vec3 drift = side * (0.007f * std::sin(clock_ * 0.9f) + 0.010f * amount * std::sin(gait)) + up * (0.006f * std::sin(clock_ * 1.37f) + 0.008f * amount * std::cos(2 * gait));
    const vec3 aimAt = glm::normalize(view_.eye + view_.forward * glm::mix(5.0f, 1.2f, t) - view_.torchPos + drift * 5.0f);
    torchDir_ = glm::normalize(glm::mix(aimAt, torchDir_, std::exp(-11.0f * dt)));
    view_.torchDir = torchDir_;
    flicker_ = std::max(0.0f, flicker_ - dt);
    const float shake = flicker_ > 0 ? 0.55f + 0.45f * std::sin(clock_ * 31) * std::sin(clock_ * 17.3f) : 1.0f;
    torchLevel_ = ease(torchLevel_, torch_ ? shake : 0.0f, torch_ ? 26.0f : 34.0f, dt);
    view_.torch = torchLevel_ < 0.01f ? 0.0f : torchLevel_ * (1 + 0.02f * std::sin(clock_ * 9.1f));
    view_.torchHit = world_.cast(view_.torchPos, view_.torchDir);
    {   // The one thing out here that is not part of the ground.
        const vec3 to = vec3(figure_.x, view_.figureY + 1.1f, figure_.y) - view_.torchPos;
        const float along = glm::dot(vec2(to.x, to.z), glm::normalize(vec2(torchDir_.x, torchDir_.z)));
        const float off = std::sqrt(std::max(0.0f, to.x * to.x + to.z * to.z - along * along));
        if (along > 0.3f && off < 0.40f && along < view_.torchHit.distance)
            view_.torchHit = {along - 0.2f, view_.torchPos + torchDir_ * (along - 0.2f), -torchDir_, vec3(0.09f, 0.08f, 0.06f)};
    }

    view_.figure = figure_;
    view_.figureY = world_.groundAt({figure_.x, figure_.y}) - 0.03f;
    view_.water = water_;
    view_.time = clock_;
    // The eye opens in the dark and closes against a lit wall.
    const float lit = t > 0 ? std::min(view_.torchHit.distance, glm::mix(60.0f, glm::distance(leanAt_, view_.torchPos), t)) : view_.torchHit.distance;
    const float want = torch_ ? glm::mix(0.52f, 1.75f, ss(0.3f, 3.6f, lit)) : 3.4f;
    exposure_ = ease(exposure_, want, want > exposure_ ? 0.9f : 2.4f, dt);
    view_.exposure = exposure_;
    view_.dread = dread_;
    view_.fade = fade_;
    audio_.listener(view_.eye, side);

    bookShown_ = glm::clamp(bookShown_ + (book_ ? dt : -dt) / 0.28f, 0.0f, 1.0f);
    cardShown_ = glm::clamp(cardShown_ + (!card_.empty() && lean_ > 0.75f ? dt : -dt) / 0.35f, 0.0f, 1.0f);
}

// ---------------------------------------------------------------- menus

std::vector<Game::Item> Game::menuItems() const {
    char look[16], volume[16], bright[16];
    std::snprintf(look, sizeof look, "%.1f", settings_.look);
    std::snprintf(volume, sizeof volume, "%d%%", static_cast<int>(std::lround(settings_.volume * 100)));
    std::snprintf(bright, sizeof bright, "%.1f", settings_.brightness);
    const char* detail[] = {"Low", "Medium", "High"};
    switch (screen_) {
        case Screen::Title: return {{"Begin", ""}, {"Options", ""}, {"Quit", ""}};
        case Screen::Paused: return {{"Go on", ""}, {"Options", ""}, {"Start again", ""}, {"Leave", ""}};
        case Screen::Options:
            return {{"Look speed", look}, {"Volume", volume}, {"Brightness", bright}, {"Detail", detail[settings_.detail]},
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
        else if (screen_ == Screen::Options) choose(n - 1, 1);
    }
}

// direction: 1 pressed, -1 left, 2 right. Only the options care for left and right.
void Game::choose(int item, int direction) {
    if (screen_ != Screen::Options && direction != 1) return;
    audio_.play(Sound::Click, 0.35f, 1.3f);
    if (screen_ == Screen::Title) {
        if (item == 0) begin();
        if (item == 1) optionsFrom_ = screen_, screen_ = Screen::Options, menuItem_ = 0;
        if (item == 2) quit_ = true;
    } else if (screen_ == Screen::Paused) {
        if (item == 0) screen_ = Screen::Playing;
        if (item == 1) optionsFrom_ = screen_, screen_ = Screen::Options, menuItem_ = 0;
        if (item == 2) begin();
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
        if (item == 2) turn(settings_.brightness, 0.1f, 0.6f, 1.8f);
        if (item == 3) settings_.detail = (settings_.detail + d + 3) % 3;
        if (item == 4) settings_.fullscreen = !settings_.fullscreen;
        if (item == 5) {
            if (direction == 1) screen_ = optionsFrom_, menuItem_ = 1;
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
    width_ = ui.width();
    hot_.clear();
    if (screen_ != Screen::Playing) return drawMenu(ui);

    const float cx = ui.width() / 2;
    if (placeAge_ < 6.5f) {
        const float a = ss(0.4f, 1.4f, placeAge_) * ss(6.2f, 5.0f, placeAge_);
        ui.centered(Face::Type, 44, cx, 520, story_.script().place, alpha(kPale, a));
        ui.centered(Face::Type, 24, cx, 572, story_.script().time, alpha(kDim, a));
    }
    drawPrompt(ui);
    if (cardShown_ > 0) drawCard(ui);
    if (bookShown_ > 0) drawBook(ui);
    if (choosing_) drawCall(ui);
    drawSubtitle(ui);
}

void Game::drawSubtitle(Ui& ui) {
    if (lines_.empty() && captionLeft_ > 0) {
        const float a = ss(0, 0.4f, captionFor_ - captionLeft_) * ss(0, 0.6f, captionLeft_), w = ui.measure(Face::Italic, 32, caption_);
        ui.panel(Panel::Flat, ui.width() / 2 - w / 2 - 22, 930, w + 44, 52, {0, 0, 0, 0.36f * a});
        ui.centered(Face::Italic, 32, ui.width() / 2, 966, caption_, alpha(kDim, a));
        return;
    }
    if (lines_.empty() || lineAge_ < 0) return;
    const Line& l = lines_.front();
    const float total = reading(l.text), a = ss(0, 0.25f, lineAge_) * ss(total, total - 0.35f, lineAge_);
    const Face face = l.who == Voice::Narration ? Face::Italic : Face::Serif;
    const vec4 color = l.who == Voice::Helen ? vec4(0.70f, 0.78f, 0.80f, 1) : l.who == Voice::Narration ? vec4(0.80f, 0.78f, 0.72f, 1) : vec4(0.93f, 0.90f, 0.82f, 1);
    const float size = 36, step = 46;
    const auto rows = ui.wrap(face, size, l.who == Voice::Helen ? "Helen: " + l.text : l.text, std::min(1150.0f, ui.width() - 120));
    float y = 968 - step * static_cast<float>(rows.size() - 1);
    float widest = 0;
    for (const auto& row : rows) widest = std::max(widest, ui.measure(face, size, row));
    ui.panel(Panel::Flat, ui.width() / 2 - widest / 2 - 26, y - 42, widest + 52, step * static_cast<float>(rows.size()) + 14, {0, 0, 0, (book_ || choosing_ || cardShown_ > 0 ? 0.66f : 0.36f) * a});
    for (const auto& row : rows) {
        const float x = ui.width() / 2 - ui.measure(face, size, row) / 2;
        ui.text(face, size, x + 2, y + 2, row, {0, 0, 0, 0.85f * a});
        ui.text(face, size, x, y, row, alpha(color, a));
        y += step;
    }
}

void Game::drawPrompt(Ui& ui) {
    const float cx = ui.width() / 2;
    const bool free = !book_ && !leaning_ && !choosing_ && story_.stage() != Stage::OnCall && story_.stage() != Stage::Left && placeAge_ > 4;
    if (free) {
        const float s = aimed_.empty() ? 2.0f : 3.0f;
        ui.panel(Panel::Flat, cx - s, 540 - s, 2 * s, 2 * s, {0.85f, 0.83f, 0.77f, aimed_.empty() ? 0.22f : 0.75f});
        if (!aimed_.empty() && (lines_.empty() || said_ != aimed_)) {
            const std::string what = aimed_ == "phone" && story_.stage() == Stage::Ringing ? "Answer the telephone" : story_.find(aimed_)->prompt;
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
    if (story_.stage() == Stage::Reasoning && noteAge_ > 2 && !book_ && !leaning_ && reasonHint_) {
        hint = "Tab   That's enough to write it down";
        a = 0.75f + 0.25f * std::sin(clock_ * 2.2f);
    } else if (noteAge_ < 3.6f && !book_) {
        hint = "Written in the notebook   Tab";
        a = ss(0, 0.4f, noteAge_) * ss(3.6f, 2.8f, noteAge_);
    } else if (!card_.empty() && lines_.empty() && cardShown_ >= 1) {
        hint = "E   Put it back";
        a = 0.9f;
    } else if (free && placeAge_ > 17 && placeAge_ < 30 && story_.notes().empty() && lines_.empty()) {
        hint = "W A S D  walk     Shift  hurry     F  flashlight     Tab  notebook";
        a = ss(17, 18, placeAge_) * ss(30, 28.5f, placeAge_);
    }
    if (!hint.empty()) {
        const float w = ui.measure(Face::Type, 21, hint);
        ui.panel(Panel::Flat, cx - w / 2 - 14, 1010, w + 28, 36, {0, 0, 0, 0.36f * a});
        ui.centered(Face::Type, 21, cx + 1, 1035, hint, {0, 0, 0, 0.8f * a});
        ui.centered(Face::Type, 21, cx, 1034, hint, alpha(kPale, 0.85f * a));
    }
}

void Game::drawBook(Ui& ui) {
    const float t = ss(0, 1, bookShown_), W = 1080, H = 880, x = ui.width() / 2 - W / 2, y = 58 + (1 - t) * 1000;
    ui.panel(Panel::Flat, 0, 0, ui.width(), 1080, {0, 0, 0, 0.5f * t});
    ui.panel(Panel::Flat, x - 14, y - 6, W + 28, H + 18, {0.02f, 0.018f, 0.015f, 0.9f});
    ui.panel(Panel::Paper, x, y, W, H, {0.66f, 0.62f, 0.52f, 1});
    for (int k = 0; k < 15; ++k) ui.panel(Panel::Flat, x + 70, y + 136 + 48 * k, W - 130, 1.4f, {0.25f, 0.33f, 0.42f, 0.22f});
    ui.panel(Panel::Flat, x + 58, y + 24, 1.6f, H - 48, {0.55f, 0.15f, 0.12f, 0.30f});
    ui.text(Face::Hand, 62, x + 84, y + 78, "Pask, H.    the well house", kInk, Ink::Paper);

    float ly = y + 130;
    if (story_.notes().empty()) ui.text(Face::Hand, 46, x + 84, ly, "Nothing yet.", kPencil, Ink::Paper);
    for (const std::string& note : story_.notes())
        for (const std::string& row : ui.wrap(Face::Hand, 47, note, W - 150)) {
            ui.text(Face::Hand, 47, x + 84, ly, row, kInk, Ink::Paper);
            ly += 48;
        }

    const FindingState state = story_.findingState();
    if (state == FindingState::Hidden) {
        ui.centered(Face::Type, 19, ui.width() / 2, y + H + 44, "Tab   put it away", alpha(kDim, t));
        return;
    }
    const FindingDef& f = story_.script().finding;
    const float fy = std::max(ly + 16, y + 590);
    ui.panel(Panel::Flat, x + 84, fy - 34, W - 170, 1.6f, {0.1f, 0.1f, 0.13f, 0.5f});
    const float size = 60, step = 78, left = x + 84, right = x + W - 84;
    float px = left, py = fy + 42;
    const float faded = state == FindingState::Told ? glm::clamp(inkFade_, 0.0f, 1.0f) : 0.0f;
    if (faded >= 1) {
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
            ui.text(Face::Hand, size, px, py, word, kInk, Ink::Paper, faded);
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
        if (sel >= 0) {
            const std::string& o = g.options[static_cast<size_t>(sel)];
            ui.text(Face::Hand, size, px + (w - ui.measure(Face::Hand, size, o)) / 2, py, o, state == FindingState::Open ? kPencil : kInk, Ink::Paper, faded);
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

void Game::drawCard(Ui& ui) {
    static std::string last;
    if (!card_.empty()) last = card_;
    const float t = ss(0, 1, cardShown_), cx = ui.width() / 2, lift = (1 - t) * 60;
    ui.panel(Panel::Flat, 0, 0, ui.width(), 1080, {0, 0, 0, 0.55f * t});
    if (last == "lead") {
        const float w = 860, h = 190, x = cx - w / 2, y = 400 + lift;
        ui.panel(Panel::Lead, x + 8, y + 12, w, h, {0, 0, 0, 0.6f * t});
        ui.panel(Panel::Lead, x, y, w, h, {0.50f, 0.52f, 0.55f, t});
        for (vec2 o : {vec2(2, 2), vec2(0, 0)})
            ui.centered(Face::Type, 92, cx - 40 + o.x, y + 126 + o.y, "OCT 7 1928", o.x > 0 ? vec4(0.72f, 0.74f, 0.77f, 0.6f * t) : vec4(0.12f, 0.12f, 0.14f, 0.9f * t));
        ui.panel(Panel::Flat, x + w - 9, y + 5, 7, h - 10, {0.88f, 0.90f, 0.94f, 0.95f * t});  // one bright cut
        return;
    }
    // The maker's label can be read. The name tape sewn under it cannot, and that is not the ink's fault.
    const float x = cx - 380, y = 270 + lift;
    ui.panel(Panel::Cloth, x, y, 760, 430, {0.20f, 0.30f, 0.42f, t});
    ui.panel(Panel::Cloth, x + 190, y + 60, 380, 150, {0.72f, 0.70f, 0.64f, t});
    ui.centered(Face::Type, 54, cx, y + 124, "Orlon", {0.10f, 0.13f, 0.30f, t}, Ink::Paper);
    ui.centered(Face::Type, 24, cx, y + 170, "Machine wash warm", {0.10f, 0.13f, 0.30f, t}, Ink::Paper);
    ui.panel(Panel::Cloth, x + 90, y + 262, 580, 104, {0.80f, 0.78f, 0.71f, t});
    const float nx = x + 126;
    const float w = ui.text(Face::Type, 60, nx, y + 336, "N. D", {0.42f, 0.08f, 0.08f, t}, Ink::Paper);
    ui.smeared(Face::Type, 60, nx + w, y + 336, "unning", {0.42f, 0.08f, 0.08f, t});
}

void Game::drawCall(Ui& ui) {
    const auto& choices = story_.script().call.choices;
    float y = 560;
    const float x = ui.width() / 2 - 250;
    ui.panel(Panel::Flat, x - 40, y - 60, 580, 90.0f * static_cast<float>(choices.size()) + 60, {0, 0, 0, 0.55f});
    for (int k = 0; k < static_cast<int>(choices.size()); ++k, y += 90) {
        const bool on = k == choice_;
        if (on) ui.panel(Panel::Flat, x - 22, y - 34, 4, 62, kPale);
        ui.text(Face::Type, 30, x, y, std::to_string(k + 1) + ".  " + choices[static_cast<size_t>(k)].label, on ? kPale : alpha(kDim, 0.8f));
        ui.text(Face::Italic, 24, x + 52, y + 30, choices[static_cast<size_t>(k)].reports ? "Tell her how the child got in." : "Keep it to yourself.", alpha(on ? kPale : kDim, 0.75f));
        hot_.push_back({x - 40, y - 44, 580, 84});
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
        ui.text(Face::Type, 24, left + 4, 476, "First playable scene: the well house", alpha(kDim, a));
    } else if (screen_ == Screen::Ended) {
        const float in = ss(0.5f, 2.5f, titleAge_), cx = ui.width() / 2;
        ui.centered(Face::Type, 24, cx, 330, "What the water was told", alpha(kDim, in));
        const FindingDef& f = story_.script().finding;
        std::string told = f.text[0];
        for (size_t k = 0; k < f.gaps.size(); ++k) told += f.gaps[k].options[static_cast<size_t>(f.gaps[k].correct)] + f.text[k + 1];
        float ty = 400;
        for (const auto& row : ui.wrap(reported_ ? Face::Hand : Face::Italic, reported_ ? 60 : 40, reported_ ? told : "Nothing. Not yet.", 900)) {
            ui.centered(reported_ ? Face::Hand : Face::Italic, reported_ ? 60 : 40, cx, ty, row, alpha(kPale, in));
            ty += 70;
        }
        ui.centered(Face::Type, 24, cx, 650, "Next: Main Street", alpha(kDim, ss(2, 3.5f, titleAge_)));
        const float w = ui.measure(Face::Type, 28, "Back to the title");
        ui.text(Face::Type, 28, cx - w / 2, 800, "Back to the title", alpha(kPale, ss(2.5f, 4, titleAge_)));
        hot_.push_back({cx - w / 2 - 20, 764, w + 40, 52});
        return;
    } else {
        y = 380;
        ui.text(Face::Type, 46, left, 270, screen_ == Screen::Paused ? "Paused" : "Options", kPale);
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
