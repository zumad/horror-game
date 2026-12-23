#include "office.h"

#include <algorithm>
#include <cmath>

#include "game.h"
#include "util.h"

using glm::vec2;
using glm::vec3;
using glm::vec4;

namespace {
constexpr float kFourRings = 12.6f, kEvery = 3.7f, kLater = 5.4f;  // he is counting the first four
const vec3 kStreet(0, 0.5f, -4.5f);  // where the street is heard from: under the window
}  // namespace

void Office::enter(Game& g) {
    go(State::Dark);
    asked_[0] = asked_[1] = false;
    ringIn_ = 1.3f;
    carIn_ = kFourRings + 7;
    knockIn_ = kFourRings + 16;
    sign_ = lamp_ = 1;
    eye_ = 2.6f;
    g.since(-kFourRings);
    g.hush(2.8f);
}

bool Office::use(Game& g, const std::string& id) {
    if (id == "phone" && state_ == State::Ringing) {
        g.audio().stop(Sound::Bell);
        g.audio().play(Sound::PickUp, 0.7f);
        g.say(script().call.opening);
        g.hush(1.3f);
        go(State::Call);
        return true;
    }
    if (id == "hat" && state_ == State::Ready) {
        g.audio().play(Sound::Cloth, 0.7f, 0.85f);
        g.openBook(false);
        go(State::Leaving);
        return true;
    }
    if (id == "door" && state_ == State::Ready) {
        g.say(g.story().examine("rain"));
        return true;
    }
    if (id == "bottle") g.audio().playAt(Sound::Glass, place_.thing(id)->at, 0.6f);
    if (id == "citation") g.audio().playAt(Sound::Drawer, place_.thing(id)->at, 0.8f);
    if (id == "letter" || id == "photo" || id == "notebooks") g.audio().play(Sound::Page, 0.5f, 0.9f);
    return false;
}

std::string Office::prompt(const Game& g, const std::string& id) const {
    if (id == "phone" && state_ != State::Ringing) return "Look at the telephone";
    return Chapter::prompt(g, id);
}

// One question, or both. After the first, he may leave it there.
void Office::offer(Game& g) {
    std::vector<Choice> choices;
    offered_.clear();
    for (int k = 0; k < 2; ++k)
        if (!asked_[k]) {
            choices.push_back({script().call.choices[static_cast<size_t>(k)].label, ""});
            offered_.push_back(k);
        }
    if (offered_.size() == 1) choices.push_back({"That's all I need.", ""}), offered_.push_back(-1);
    g.ask(std::move(choices));
    go(State::Asking);
}

void Office::chose(Game& g, int choice) {
    const int k = offered_[static_cast<size_t>(choice)];
    if (k < 0) {
        g.say(script().call.closing);
        go(State::Closing);
        return;
    }
    asked_[k] = true;
    g.say(script().call.choices[static_cast<size_t>(k)].lines);
    go(State::Call);
}

void Office::step(Game& g, vec2, bool left) { g.audio().play(Sound::StepWood, 0.42f + 0.06f * g.speed(), left ? 1.0f : 1.05f); }

void Office::update(Game& g, float dt) {
    since_ += dt;
    ringIn_ -= dt;
    const bool dark = state_ == State::Dark;
    if (dark && g.since() >= 0) go(State::Ringing);
    if ((dark || state_ == State::Ringing) && ringIn_ <= 0) {
        g.audio().playAt(Sound::Bell, place_.phone, dark ? 1.0f : 1.25f);
        if (dark && g.since() < -kFourRings + 3) g.caption("(A telephone.)", 1.6f);
        ringIn_ += dark ? kEvery : kLater;
    }

    switch (state_) {
        case State::Call:
            if (g.speaking() || since_ < 0.3f) break;
            if (asked_[0] && asked_[1]) g.say(script().call.closing), go(State::Closing);
            else offer(g);
            break;
        case State::Closing:
            if (g.speaking()) break;
            g.audio().play(Sound::HangUp, 0.7f);
            pencilIn_ = 0;
            go(State::Writing);
            break;
        case State::Writing:
            // His hand does it. He hardly has to look.
            if (since_ > 1.0f && !g.bookOpen() && g.story().notes().empty()) {
                g.openBook(true);
                g.write(script().call.note);
            }
            if (since_ > 1.6f && g.writing()) {
                since_ = 1.7f;
                pencilIn_ -= dt;
                if (pencilIn_ <= 0) g.audio().play(Sound::Pencil, 0.5f, chance(0.92f, 1.08f)), pencilIn_ = 0.8f;
            }
            if (since_ > 4.2f) {
                g.openBook(false);
                g.say(script().leaving);
                g.hush(0.9f);
                go(State::Ready);
            }
            break;
        case State::Leaving: {
            const float before = since_ - dt;
            if (before < 1.1f && since_ >= 1.1f) g.audio().playAt(Sound::Click, place_.bulb, 1.0f, 0.8f);
            if (before < 2.9f && since_ >= 2.9f) g.audio().playAt(Sound::SignOff, kStreet, 1.6f);
            if (before < 4.4f && since_ >= 4.4f) g.audio().playAt(Sound::HangUp, {0, 1, 3}, 1.1f, 0.55f);
            g.fade(ss(4.6f, 3.3f, since_));
            if (since_ > 7.0f && !g.speaking()) {
                g.begin(g.diner());
                return;
            }
            break;
        }
        default: break;
    }

    // Transformers get tired. Every so often the sign forgets a stroke.
    const float t = g.clock(), mood = std::sin(t * 1.7f) + std::sin(t * 2.93f + 1) + std::sin(t * 0.53f);
    float want = mood > 2.05f && std::sin(t * 43) > 0.1f ? 0.25f : 1.0f;
    if (state_ == State::Leaving && since_ > 2.9f) want = 0;
    sign_ = ease(sign_, want * (0.96f + 0.04f * std::sin(t * 97)), 26, dt);
    lamp_ = ease(lamp_, state_ == State::Leaving && since_ > 1.1f ? 0.0f : 1.0f, 18, dt);

    // Boston, on a wet night.
    const float out = state_ == State::Leaving ? ss(7.0f, 4.4f, since_) : 1.0f;
    const bool line = state_ == State::Call || state_ == State::Asking || state_ == State::Closing;
    Ambience a;
    a.rain = (dark ? 0.50f : line ? 0.24f : 0.38f) * out;
    a.buzz = dark ? 0.0f : 0.09f * sign_ * (line ? 0.6f : 1.0f);
    a.line = line ? 0.09f : 0.0f;
    a.drone = (line ? 0.07f : 0.03f) * out;
    a.room = 0.12f;
    g.audio().ambience(a);
    if ((carIn_ -= dt) <= 0) {
        carIn_ = chance(16, 34);
        if (state_ != State::Leaving) g.audio().playAt(Sound::Car, kStreet, 1.5f, chance(0.88f, 1.1f));
    }
    if ((knockIn_ -= dt) <= 0) {
        knockIn_ = chance(22, 45);
        if (state_ != State::Leaving) g.audio().playAt(Sound::Pipe, {0, 0.4f, -2.8f}, 0.8f, chance(0.9f, 1.1f));
    }
    g.dread(0, dt);
}

void Office::light(Game& g, View& v, float dt) {
    v.torchPos = place_.bulb;
    v.torchDir = place_.bulbAim;
    v.torchHit = {1, place_.bulb, {0, 1, 0}, vec3(0)};  // what it throws back is in the room already
    v.torchWide = 2;
    v.torchTint = place_.lampLight / 9.5f;
    v.torch = lamp_ < 0.01f ? 0.0f : lamp_;
    v.steady = vec3(0.35f + 2.25f * lamp_);  // a room gives back more than the light alone, to an eye that has sat in it since six
    v.key = vec3(1.0f, 0.185f, 0.085f) * (0.55f * sign_);
    // The eye opens in the corners, where neither the sign nor the lamp reaches.
    const float aside = 1 - ss(0.45f, 0.85f, std::abs(v.forward.z) / std::max(0.05f, glm::length(vec2(v.forward.x, v.forward.z))));
    const float want = g.looking() ? 2.3f : 3.0f + 0.7f * aside * ss(-0.65f, -0.35f, v.forward.y);
    v.exposure = eye_ = ease(eye_, want, 1.6f, dt);
    v.water = -9;
    v.figure = {place_.hatAt.x, place_.hatAt.z, 2.6f};
    v.props.clear();
    const bool off = state_ == State::Call || state_ == State::Asking || state_ == State::Closing;  // it is at his ear
    if (!off) v.props.push_back({0, place_.cradle});
    v.figureY = state_ == State::Leaving ? -100.0f : place_.hatAt.y;
}

void Office::card(Ui& ui, const std::string& name, float t) {
    const float cx = ui.width() / 2, lift = (1 - t) * 60;
    ui.panel(Panel::Flat, 0, 0, ui.width(), 1080, {0, 0, 0, 0.55f * t});
    if (name == "letter") {
        const float w = 800, h = 700, x = cx - w / 2, y = 130 + lift;
        ui.panel(Panel::Paper, x, y, w, h, {0.70f, 0.67f, 0.60f, t});
        const vec4 blue(0.10f, 0.13f, 0.30f, t);
        const char* rows[] = {"Walt.", "She'd be nine on Thursday. I'm taking", "flowers out to the water. You don't have", "to come. I know you'll say you don't know",
                              "who I mean. I just can't be the only one", "who"};
        float ly = y + 104;
        for (const char* row : rows) ui.text(Face::Hand, 50, x + 76, ly, row, blue, Ink::Paper), ly += 66;
        const float after = x + 76 + ui.measure(Face::Hand, 50, "who ") + 12;
        ui.smeared(Face::Hand, 50, after, ly - 66, "remembers her. You used to carry", blue);
        ui.smeared(Face::Hand, 50, x + 76, ly, "her up the stairs asleep in her coat", blue);
        ui.smeared(Face::Hand, 50, x + 76, ly + 66, "and now you ask me whose it is.", blue);
        ui.smeared(Face::Hand, 50, x + 420, ly + 150, "Lorraine", blue);
    } else if (name == "photo") {
        const float w = 470, h = 640, x = cx - w / 2;
        ui.print("assets/people/girl.jpg", x, 160 + lift, w, h, {1, 1, 1, t}, Print::Wallet);
    } else if (name == "drawing") {
        const float w = 940, h = 690, x = cx - w / 2;
        ui.panel(Panel::Crayon, x, 140 + lift, w, h, {1, 1, 1, t});
    } else if (name == "citation") {
        const float w = 900, h = 640, x = cx - w / 2, y = 150 + lift;
        ui.panel(Panel::Flat, x - 34, y - 34, w + 68, h + 68, {0.035f, 0.025f, 0.018f, t});
        ui.panel(Panel::Flat, x - 8, y - 8, w + 16, h + 16, {0.30f, 0.23f, 0.11f, t});
        ui.panel(Panel::Paper, x, y, w, h, {0.72f, 0.69f, 0.60f, t});
        const vec4 ink(0.11f, 0.09f, 0.08f, t);
        ui.centered(Face::Serif, 34, cx, y + 96, "City of Boston", ink, Ink::Paper);
        ui.centered(Face::Serif, 52, cx, y + 158, "POLICE DEPARTMENT", ink, Ink::Paper);
        ui.panel(Panel::Flat, cx - 190, y + 186, 380, 2, alpha(ink, 0.7f * t));
        ui.centered(Face::Italic, 40, cx, y + 252, "Commendation", ink, Ink::Paper);
        ui.centered(Face::Italic, 28, cx, y + 306, "awarded to", ink, Ink::Paper);
        ui.centered(Face::Hand, 66, cx, y + 382, "Det. Walter Dunning", {0.08f, 0.09f, 0.20f, t}, Ink::Paper);
        ui.centered(Face::Italic, 28, cx, y + 446, "for meritorious service in the finding", ink, Ink::Paper);
        ui.centered(Face::Italic, 28, cx, y + 484, "of persons lost", ink, Ink::Paper);
        ui.text(Face::Type, 24, x + 90, y + 566, "March 9, 1953", alpha(ink, 0.85f * t), Ink::Paper);
        ui.panel(Panel::Flat, x + w - 330, y + 566, 240, 1.6f, alpha(ink, 0.7f * t));
    }
}
