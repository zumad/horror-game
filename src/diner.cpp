#include "diner.h"

#include <algorithm>
#include <cmath>

#include <glm/gtc/matrix_transform.hpp>

#include "game.h"
#include "util.h"

using glm::mat4;
using glm::vec2;
using glm::vec3;
using glm::vec4;
using P = DinerPlace;
using Arm = DinerPlace::Acting::Arm;

namespace {
constexpr float kPi = 3.14159265f, kLine = P::kFront + P::kWall / 2;
const vec3 kSeat(0.60f, 1.27f, 0.14f), kBack(3.72f, 1.60f, 1.62f);  // his eyes on the stool, and at the door
const vec3 kPotRest(-0.205f, 1.052f, 0.262f);                       // the handle, in Dot's own frame
const vec3 kUnder(0.24f, 0.80f, 0.13f);                             // where the clean mugs are

// What Dot's hands do.
const Arm kRest{{0.115f, 0.994f, 0.315f}, {-0.62f, -0.05f, 1}, {0, -1, 0}, 0};
Arm onHandle(vec3 grip) { return {grip - vec3(0.030f, 0, 0.088f), {0, 0, 1}, {1, 0, 0}, 0}; }
Arm onMug(vec3 foot) { return {foot + vec3(0.047f, 0.046f, -0.086f), {-0.12f, 0, 1}, {-1, 0, -0.12f}, 1}; }
Arm between(const Arm& a, const Arm& b, float t) { return {glm::mix(a.wrist, b.wrist, t), glm::normalize(glm::mix(glm::normalize(a.fingers), glm::normalize(b.fingers), t)), glm::normalize(glm::mix(glm::normalize(a.palm), glm::normalize(b.palm), t)), glm::mix(a.grip, b.grip, t)}; }
}  // namespace

void Diner::enter(Game& g) {
    go(State::Arriving);
    notYetIn_ = front_ = sit_ = stare_ = chuckle_ = ring_ = stream_ = dotTurn_ = 0;
    groanIn_ = 22;
    eye_ = 1.9f;
    frontOpen_ = offered_ = quiet_ = clear_ = watching_ = false;
    place_.open = false;
    cued_.clear();
    served_ = -1;
    dotX_ = place_.dotHome.x;
    mugs_[0] = {place_.cold + vec3(0, 0.006f, 0), 0.92f, true, false};
    mugs_[1] = {};
    acting_ = {};
    for (int k = 0; k < 3; ++k) mind_[k] = {}, mind_[k].blinkIn = chance(1, 4), mind_[k].idle = mind_[k].gaze = vec3(place_.stand[k] * vec4(place_.eyes[k] + vec3(0, 0, 1.5f), 1));
    g.audio().play(Sound::CarDoor, 0.7f);
    g.since(-1.6f);
    g.hush(5.2f);
}

void Diner::begin(vec3 at, bool clear, bool watching) {
    served_ = clear ? 0.0f : 2.4f;
    serveAt_ = at;
    clear_ = clear;
    watching_ = watching;
}

bool Diner::use(Game& g, const std::string& id) {
    if (state_ == State::Inside && id != "stool") return true;
    if (id == "enter") {
        frontOpen_ = true;
        g.audio().playAt(Sound::Door, {3.95f, 1.1f, kLine}, 0.55f, 1.25f);
        g.audio().playAt(Sound::ShopBell, {3.95f, 2.0f, 2.1f}, 1.1f);
        return true;
    }
    if (id == "stool") {
        g.audio().play(Sound::Cloth, 0.6f, 0.8f);
        std::vector<Line> talk = script().talk;
        if (offered_) talk.erase(talk.begin());
        const bool offering = offered_ && g.speaking();
        g.say(talk, !offering);
        if (!offering) g.hush(1.6f);
        go(State::Talking);
        return true;
    }
    if (id == "door") {
        if (state_ == State::Told) {
            g.audio().playAt(Sound::Door, {3.95f, 1.1f, kLine}, 0.5f, 1.25f);
            g.audio().playAt(Sound::ShopBell, {3.95f, 2.0f, 2.1f}, 1.0f, 0.97f);
            frontOpen_ = true;
            begin(place_.cold + vec3(0, 0.006f, 0), true, true);
            go(State::Glance);
        } else if (g.story().stage() == Stage::Solved) {
            g.remark(g.story().examine("lost"));
        } else {
            g.notYet();
        }
        return true;
    }
    if (id == "dot" && g.story().stage() == Stage::Solved && state_ == State::Free) {
        g.say(g.story().examine("way"));
        g.audio().play(Sound::Pencil, 0.4f);
        go(State::Told);
        return true;
    }
    // Whoever only talks to people hears about all of it too.
    if (const char* asked = asks(g, id)) {
        g.show(asked);
        if (std::string(asked) == "team") g.learn("photo");
        return true;
    }
    if (id == "photo") g.audio().play(Sound::Cloth, 0.2f);
    return false;
}

// What there still is to ask one of them about.
const char* Diner::asks(const Game& g, const std::string& who) const {
    const Story& s = g.story();
    if (s.stage() != Stage::Searching) return nullptr;
    if (who == "dot" && !s.examined("mugs")) return "mugs";
    if (who == "earl" && !s.examined("cup")) return "cup";
    if (who == "earl" && !s.examined("photo")) return "team";
    return nullptr;
}

std::string Diner::prompt(const Game& g, const std::string& id) const {
    if (state_ == State::Inside && id != "stool") return "";
    if (g.speaking() && (id == "dot" || id == "earl" || id == "harry")) return "";  // let them finish
    if (id == "enter") return "Open the door";
    if (id == "door") return "Go out to the car";
    if (id == "stool") return "Sit down";
    if (id == "dot" && g.story().stage() == Stage::Solved && state_ == State::Free) return Chapter::prompt(g, "way");
    if (const char* about = asks(g, id)) return std::string(about) == "mugs" ? "Ask Dot about all those mugs" : std::string(about) == "cup" ? "Ask Earl about the second coffee" : "Ask Earl about the picture by the door";
    return Chapter::prompt(g, id);
}

std::string Diner::missing(const Game& g) const {
    if (state_ == State::Outside) return "no-diner";
    if (state_ == State::Inside) return "no-seat";
    if (state_ != State::Free) return kNothing;
    return g.story().stage() == Stage::Solved ? "no-way" : "";
}

void Diner::targets(const Game&, std::vector<Thing>& out) const {
    if (!frontOpen_ && state_ == State::Outside) out.push_back({"enter", {3.95f, 1.05f, kLine}, 0.70f, 2.0f, {}, false, false});
    if (state_ == State::Inside) out.push_back({"stool", {kSeat.x, 0.60f, kSeat.z}, 0.42f, 1.7f, {}, false, true});
    if (state_ != State::Free && state_ != State::Told) return;
    out.push_back({"door", {3.95f, 1.10f, kLine}, 0.55f, 1.8f, {}, false, true});
    const float size[3] = {0.24f, 0.24f, 0.24f}, reach[3] = {2.4f, 1.6f, 1.6f};
    const char* id[3] = {"dot", "earl", "harry"};
    for (int k = 0; k < 3; ++k) out.push_back({id[k], vec3(place_.standing(acting_, k) * vec4(place_.eyes[k] - vec3(0, 0.05f, 0.07f), 1)), size[k], reach[k], {}, false, true});
}

void Diner::step(Game& g, vec2 foot, bool left) {
    const float loud = 0.24f + 0.06f * g.speed();
    if (place_.groundAt(g.position()) > -0.30f) {
        g.audio().play(Sound::StepStone, loud * 1.05f, chance(0.98f, 1.10f));
        return;
    }
    Heightmap& map = place_.ground;
    float wet = 0;
    if (map.contains(foot)) {
        const vec2 cell = (foot - map.lo) / map.cell();
        const int x = glm::clamp(static_cast<int>(cell.x), 0, map.w - 1), y = glm::clamp(static_cast<int>(cell.y), 0, map.h - 1);
        wet = map.data[static_cast<size_t>(y) * map.w + x].y;
        const glm::ivec4 box = map.boot(foot, g.heading().x, left, 0.007f);
        if (g.renderer()) g.renderer()->groundChanged(place_, false, box);
    }
    g.audio().play(wet > 0.9f ? Sound::StepSplash : Sound::StepMud, loud * chance(0.75f, 1.0f), chance(1.0f, 1.15f));
}

void Diner::update(Game& g, float dt) {
    since_ += dt;
    const float before = since_ - dt;
    const auto passed = [&](float t) { return before < t && since_ >= t; };
    const bool inside = place_.inside(vec3(g.position().x, 1, g.position().y));

    switch (state_) {
        case State::Arriving:
            if (g.since() > 0) go(State::Outside);
            break;
        case State::Outside:
            if (inside && g.position().y < kLine - 0.75f) {
                frontOpen_ = false;
                stare_ = 3.2f;
                go(State::Inside);
            }
            break;
        case State::Inside:  // she does not wait all night for him to sit
            if (!offered_ && since_ > 18 && !g.speaking()) g.aside("no-seat");
            offered_ |= g.line() && g.line()->who == Voice::Dot;
            break;
        case State::Talking:
            if (const Line* l = g.line(); l && l->cue != cued_) {
                cued_ = l->cue;
                if (cued_ == "pour") {
                    mugs_[1].there = false;
                    begin({kSeat.x + 0.02f, P::kCounter, place_.cold.z}, false, false);
                } else if (cued_ == "laugh") {
                    chuckle_ = 0;
                } else if (cued_ == "quiet") {
                    quiet_ = true;
                    g.audio().playAt(Sound::RunOut, place_.juke, 2.0f);
                }
            }
            if (quiet_ && g.line() && g.line()->who != Voice::Dot) stare_ = 1.0f;
            if (quiet_ && !g.line() && g.speaking()) stare_ = std::max(stare_, 0.3f);
            if (!g.speaking() && since_ > 3) go(State::Free);
            break;
        case State::Free:
        case State::Told: break;
        case State::Glance:
            if (since_ > 9.4f) {
                g.audio().play(Sound::CarDoor, 0.55f);
                go(State::Leaving);
            }
            break;
        case State::Leaving:
            g.fade(ss(1.4f, 0.0f, since_));
            if (since_ > 3.0f) {
                g.moveOn(g.gatehouse());
                return;
            }
            break;
    }
    (void)passed;

    sit_ = glm::clamp(sit_ + (state_ == State::Talking ? dt : -dt) / 1.3f, 0.0f, 1.0f);
    front_ = glm::clamp(front_ + (frontOpen_ ? dt / 0.9f : -dt / 1.6f), 0.0f, 1.0f);
    place_.open = front_ > 0.45f;
    notYetIn_ -= dt;
    look(g, dt);
    serve(g, dt);

    if ((groanIn_ -= dt) <= 0) {  // the dam, down there in the dark
        groanIn_ = chance(50, 80);
        if (!inside) g.audio().playAt(Sound::Groan, {10, -20, 60}, 2.6f, chance(0.75f, 0.9f));
    }
    const vec2 at = g.position();
    const float near = 1.6f / (1.6f + 0.32f * glm::distance(vec2(place_.juke.x, place_.juke.z), sit_ > 0.5f ? vec2(kSeat.x, kSeat.z) : at));
    const float out = state_ == State::Leaving ? ss(2.6f, 0.2f, since_) : state_ == State::Arriving ? 0.6f : 1.0f, shut = inside ? 0.0f : 1.0f - 0.6f * front_;
    Ambience a;
    a.wind = (inside ? 0.03f + 0.10f * front_ : 0.24f) * out;
    a.buzz = (inside ? 0.0f : 0.10f * 2.0f / (2.0f + glm::distance(at, vec2(0, 2.4f)))) * out;
    a.juke = quiet_ ? 0.0f : (inside ? 0.86f : 0.42f) * near * out;
    a.grill = (inside ? (quiet_ ? 0.15f : 0.20f) : 0.04f) * out;
    a.wall = shut;
    a.room = inside ? 0.16f : 0.0f;
    a.drone = (quiet_ ? 0.05f : 0.02f) * out;
    g.audio().ambience(a);
    g.dread(0, dt);
}

vec3 Diner::mouthOf(Voice who) const {
    const int k = who == Voice::Earl ? P::Earl : who == Voice::Harry ? P::Harry : P::Dot;
    return vec3(place_.standing(acting_, k) * vec4(place_.eyes[k] - vec3(0, 0.08f, 0), 1));
}

void Diner::look(const Game& g, float dt) {
    const vec3 walt = g.eye();
    const Line* l = g.line();
    const int speaker = !l ? -1 : l->who == Voice::Dot ? P::Dot : l->who == Voice::Earl ? P::Earl : l->who == Voice::Harry ? P::Harry : -1;
    const bool asked = l && l->who == Voice::Walt, seen = state_ != State::Arriving && state_ != State::Outside;
    const auto face = [&](int who) { return vec3(place_.standing(acting_, who) * vec4(place_.eyes[who], 1)); };
    stare_ = std::max(0.0f, stare_ - dt);
    chuckle_ += dt;

    for (int k = 0; k < 3; ++k) {
        Mind& m = mind_[k];
        // Left alone, each has their own places to look.
        if ((m.idleIn -= dt) <= 0) {
            m.idleIn = chance(2.5f, 7);
            const float r = chance(0, 1);
            const vec3 dot(dotX_, 0, place_.dotHome.z);
            if (k == P::Dot) m.idle = r < 0.35f && seen ? walt : r < 0.6f ? face(P::Earl) : r < 0.8f ? dot + vec3(0.1f, 0.95f, 0.45f) : vec3(dotX_ - 1.0f, 1.5f, 6);
            if (k == P::Earl) m.idle = r < 0.5f ? vec3(-0.52f, 1.0f, -0.42f) : r < 0.75f ? vec3(-0.80f, 1.02f, -0.30f) : r < 0.9f ? vec3(-0.7f, 1.5f, -2) : face(P::Dot);
            if (k == P::Harry) m.idle = r < 0.55f ? vec3(-3.4f, 1.25f, 5.5f) : r < 0.8f ? vec3(-4.53f, 0.80f, 1.6f) : vec3(0, 1.3f, 0.6f);
        }
        vec3 want = m.idle;
        const bool looksUp = seen && (stare_ > 0 || asked || speaker == k);
        if (looksUp) want = walt;
        else if (speaker >= 0) want = face(speaker);
        if (k == P::Dot && served_ >= 0) want = watching_ ? walt : served_ > 3.0f && served_ < 7.4f ? serveAt_ + vec3(0, 0.06f, 0) : walt;
        vec2 to = place_.facing(acting_, k, want);
        if (std::abs(to.x) > (k == P::Harry ? 1.7f : 2.0f)) want = m.idle, to = place_.facing(acting_, k, want);  // it would mean turning round
        const vec2 reach(k == P::Dot ? 1.05f : 1.15f, 0.42f), head = glm::clamp(to * vec2(0.86f, 0.70f), -reach, reach);
        const float pace = 1 - std::exp(-(stare_ > 0 ? 2.6f : 3.4f) * dt);
        m.turn += (head - m.turn) * pace;
        m.gaze += (want - m.gaze) * (1 - std::exp(-15 * dt));

        // The mouth, while there is something to say.
        const float age = g.lineAge(), length = !l ? 0.0f : g.lineLasts() > 0 ? g.lineLasts() : 0.055f * static_cast<float>(l->text.size()) + 0.15f;
        const bool talking = speaker == k && age < length;
        m.jaw = ease(m.jaw, talking ? 0.72f * g.mouth() : 0.0f, 20, dt);

        if ((m.blinkIn -= dt) <= 0 && stare_ <= 0) m.blink = 0.17f, m.blinkIn = chance(1.6f, 5.5f);
        m.blink = std::max(0.0f, m.blink - dt);

        P::Acting::Face& f = acting_.face[k];
        const float nod = talking ? 1.0f : 0.0f, shake = k == P::Earl && l && l->cue == "laugh" && age > std::min(2.6f, length) ? std::sin(age * 24) * 0.012f : 0.0f;
        f.turn = m.turn + nod * vec2(0.022f * std::sin(age * 2.7f), 0.026f * std::sin(age * 4.6f)) + vec2(0, shake);
        f.gaze = m.gaze;
        f.jaw = m.jaw;
        f.blink = std::sin(kPi * m.blink / 0.17f);
        f.breath = std::sin(g.clock() * 1.5f + 2 * static_cast<float>(k));
    }
    // Earl turns the ring when he is not thinking about it.
    const float t = g.clock();
    ring_ = ease(ring_, 0.30f * std::sin(t * 1.9f) * ss(-0.35f, 0.25f, std::sin(t * 0.43f)), 6, dt);
    acting_.ring = ring_;
}

void Diner::serve(Game& g, float dt) {
    const float before = served_;
    if (served_ >= 0) served_ += dt;
    const float t = served_;
    const auto passed = [&](float at) { return before >= 0 && before < at && t >= at; };
    const bool on = t >= 0;
    Mug& mug = mugs_[clear_ ? 0 : 1];

    // Along the counter to wherever it is wanted, no hurry.
    const float home = on ? serveAt_.x + 0.10f : place_.dotHome.x, step = glm::clamp((home - dotX_) * 3.0f, -0.55f, 0.55f) * dt;
    dotX_ += step;
    dotTurn_ = ease(dotTurn_, 0.30f * acting_.face[P::Dot].turn.x, 2.0f, dt);
    const float reaching = !on ? 0.0f : std::max(clear_ ? ss(0.6f, 1.3f, t) * ss(2.3f, 1.7f, t) : 0.0f, ss(3.0f, 3.7f, t) * ss(8.2f, 7.4f, t));
    acting_.dot = {dotX_, 0.004f * std::abs(std::sin(dotX_ * 9)), place_.dotHome.z + 0.045f * reaching};
    acting_.dotTurn = dotTurn_ * (1 - reaching);
    acting_.lean = 0.10f * reaching;

    const mat4 back = glm::inverse(place_.standing(acting_, P::Dot));
    const vec3 there = vec3(back * vec4(serveAt_, 1));
    P::Acting upright = acting_;
    upright.lean = 0;
    Arm rest = kRest;  // on the counter, however far she leans
    rest.wrist = vec3(back * place_.standing(upright, P::Dot) * vec4(kRest.wrist, 1));
    Arm left = rest, right = onHandle(kPotRest);
    vec3 grip = kPotRest;
    float tilt = 0;
    stream_ = 0;
    if (on) {
        const float carry = clear_ ? ss(1.65f, 2.45f, t) : 1.0f, bring = ss(2.9f, 3.8f, t);
        const vec3 arc(0, 0.05f, 0), held = t < 2.7f ? glm::mix(there, kUnder, carry) + arc * std::sin(kPi * carry) : glm::mix(kUnder, there, bring) + arc * std::sin(kPi * bring);
        if (clear_ && t < 2.7f) left = between(rest, onMug(held), ss(0.7f, 1.5f, t));
        else left = between(t < 3.4f ? onMug(kUnder) : rest, onMug(held), t < 3.4f ? ss(2.4f, 3.0f, t) : ss(4.7f, 4.0f, t));
        mug.held = (clear_ && t > 1.55f && t < 2.55f) || (t > 2.75f && t < 3.85f);
        if (clear_ && passed(2.55f)) mug.there = false, mug.full = 0;
        if (passed(2.75f)) mug.there = true, mug.full = 0;
        if (mug.held) mug.at = vec3(place_.standing(acting_, P::Dot) * vec4(held, 1));
        if (passed(3.85f)) mug.at = serveAt_, g.audio().playAt(Sound::China, serveAt_, 1.1f);

        // The pot: up, over, and back where it was.
        const float raise = ss(4.0f, 4.9f, t) * ss(8.4f, 7.5f, t);
        tilt = 0.80f * ss(4.8f, 5.3f, t) * ss(7.7f, 7.3f, t);
        const vec3 spout = vec3(glm::rotate(mat4(1), 0.80f, vec3(1, 0, 0)) * vec4(0, 0.053f, 0.207f, 0)), over = there + vec3(0, 0.135f, 0) - spout;
        grip = glm::mix(kPotRest, over, raise) + vec3(0, 0.09f * std::sin(kPi * raise), 0);
        right = onHandle(grip);
        if (passed(5.2f)) g.audio().playAt(Sound::Pour, serveAt_, 1.3f);
        stream_ = ss(5.22f, 5.32f, t) * ss(7.32f, 7.22f, t);
        if (t > 5.3f && t < 7.4f) mug.full = 0.95f * ss(5.1f, 7.5f, t);
        if (passed(8.4f)) g.audio().playAt(Sound::China, {dotX_ - 0.2f, P::kCounter, -0.65f}, 0.25f, 0.7f);
        if (t > 9.0f) served_ = -1;
    } else {
        grip.y += std::min(0.02f, std::abs(step / std::max(dt, 1e-4f)) * 0.06f);  // she does not drag it
        right = onHandle(grip);
    }
    acting_.arm[0] = left;
    acting_.arm[1] = right;
    pot_ = place_.standing(acting_, P::Dot) * glm::translate(mat4(1), grip) * glm::rotate(mat4(1), tilt - acting_.lean * (1 - tilt / 0.8f), vec3(1, 0, 0));
}

void Diner::light(Game& g, View& v, float dt) {
    const vec3 walking = v.eye;
    if (sit_ > 0) {
        const float t = ss(0, 1, sit_);
        v.eye = glm::mix(walking, kSeat + vec3(0, 0.004f * std::sin(g.clock() * 1.3f), 0), t) + vec3(0, 0.05f, 0) * std::sin(kPi * t);
    }
    if (state_ == State::Glance || state_ == State::Leaving) {
        const float t = ss(0.3f, 1.9f, state_ == State::Glance ? since_ : 9.0f);
        const vec3 to = glm::normalize(place_.cold + vec3(0.02f, 0.17f, 0) - kBack);
        v.eye = glm::mix(walking, kBack, t);
        v.forward = glm::normalize(glm::mix(v.forward, to, t) + vec3(0, 1e-4f, 0));
        v.fov = glm::mix(1.10f, 0.40f, ss(0.6f, 6.5f, state_ == State::Glance ? since_ : 9.0f));
        v.roll = 0;
    }
    const bool inside = place_.inside(v.eye);
    v.torch = 0;
    v.key = vec3(1.0f, 0.80f, 0.52f) * 2.4f;
    v.spill = vec3(1.0f, 0.80f, 0.55f) * 82.0f;
    v.water = -400;
    v.figureY = -100;
    v.grain = inside ? 0.022f : 0.032f;
    v.exposure = eye_ = ease(eye_, !inside ? 1.95f : g.studying() ? 1.95f : 1.34f, inside ? 1.6f : 0.8f, dt);

    v.people = place_.pose(acting_);
    v.props.clear();
    v.props.push_back({P::FrontDoor, glm::rotate(glm::translate(mat4(1), {P::kDoor1 - 0.055f, 0, kLine}), kPi - 1.45f * ss(0, 1, front_), vec3(0, 1, 0))});
    v.props.push_back({P::Pot, pot_});
    for (const Mug& m : mugs_) {
        if (!m.there) continue;
        v.props.push_back({P::Cup, glm::rotate(glm::translate(mat4(1), m.at), 0.5f, vec3(0, 1, 0))});
        if (m.full > 0.02f) v.props.push_back({P::Coffee, glm::translate(mat4(1), m.at + vec3(0, 0.012f + 0.068f * m.full, 0))});
    }
    if (stream_ > 0) {
        const vec3 lip = vec3(pot_ * vec4(0, 0.053f, 0.207f, 1));
        const float drop = std::max(0.01f, lip.y - mugs_[clear_ ? 0 : 1].at.y - 0.012f - 0.068f * mugs_[clear_ ? 0 : 1].full);
        v.props.push_back({P::Stream, glm::scale(glm::translate(mat4(1), lip), vec3(stream_, drop, stream_))});
    }
}

// ---------------------------------------------------------------- what he looks at

void Diner::card(Ui& ui, const std::string& name, float t) {
    if (name != "bowling") return;
    ui.panel(Panel::Flat, 0, 0, ui.width(), 1080, {0, 0, 0, 0.55f * t});
    const float w = 1060, h = 760, x = (ui.width() - w) / 2, y = 70 + (1 - t) * 60, pw = w - 80;
    ui.panel(Panel::Flat, x - 26, y - 26, w + 52, h + 52, {0.045f, 0.028f, 0.018f, t});
    ui.panel(Panel::Paper, x, y, w, h, {0.74f, 0.71f, 0.62f, t});
    ui.print("assets/people/team.jpg", x + 40, y + 40, pw, pw * 900 / 1470, {1, 1, 1, t});
    const std::pair<const char*, float> men[] = {{"Carl", 0.165f}, {"Earl", 0.335f}, {"Frank", 0.480f}, {"Lou", 0.680f}, {"Sonny", 0.825f}};
    for (const auto& [man, at] : men) ui.centered(Face::Dot, 60, x + 40 + at * pw, y + h - 74, man, {0.10f, 0.12f, 0.22f, 0.9f * t}, Ink::Paper);
    ui.centered(Face::Italic, 32, x + w / 2, y + h - 22, "New Harken Lanes, 1955", {0.10f, 0.09f, 0.08f, t}, Ink::Paper);
}
