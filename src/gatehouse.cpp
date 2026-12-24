#include "gatehouse.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include <glm/gtc/matrix_transform.hpp>

#include "game.h"
#include "util.h"

using glm::mat4;
using glm::vec2;
using glm::vec3;
using glm::vec4;
using P = GatehousePlace;

namespace {
constexpr float kKeyOff = 8.0f, kGetOut = 12.6f;  // when he turns the engine off, and when he has had enough of sitting
constexpr float kSwing = 1.75f;                   // how far a door opens, radians
const vec3 kHood(3.2f, 0.7f, 5.3f), kFrontAt(-1.10f, 1.05f, 2.42f), kStairAt(-1.45f, 1.05f, -2.24f);
}  // namespace

Gatehouse::Gatehouse(GatehousePlace& place) : place_(place), cleanGround_(place.ground), things_(place.things.size()) {}

void Gatehouse::enter(Game& g) {
    place_.ground = cleanGround_;
    if (g.renderer()) g.renderer()->groundChanged(place_, false, {0, 0, place_.ground.w, place_.ground.h});
    place_.things.resize(things_);
    place_.frontOpen = place_.stairOpen = false;
    frontOpen_ = stairOpen_ = drawerOpen_ = entered_ = thorough_ = false;
    front_ = stair_ = drawer_ = dim_ = 0;
    headlights_ = lamp_ = 1;
    eye_ = 1.5f;
    key_ = 0;
    tickIn_ = kKeyOff + 1.6f;
    tickEvery_ = 0.5f;
    groanIn_ = 38;
    notYetIn_ = 0;
    hintIn_ = 120;
    go(State::Car);
    g.audio().play(Sound::Engine, 0.8f);
    g.hush(1.8f);
}

bool Gatehouse::use(Game& g, const std::string& id) {
    if (id == "frontdoor") {
        frontOpen_ = true;
        g.audio().playAt(Sound::Door, kFrontAt, 0.9f);
        return true;
    }
    if (id == "drawer") {
        drawerOpen_ = true;
        g.audio().playAt(Sound::Drawer, place_.money, 0.9f, 0.85f);
        place_.things.push_back({"money", place_.money, 0.10f, 1.5f, place_.money + vec3(0.02f, 0.60f, 0.10f), true, true});
        place_.things.push_back({"list", place_.list, 0.10f, 1.5f, place_.list + vec3(0.0f, 0.60f, 0.10f), true, true});
        return true;
    }
    if (id.rfind("hook", 0) == 0) {
        const int k = id.back() - '0';
        g.audio().playAt(Sound::Keys, place_.hooks[k - 1], 0.55f, chance(0.94f, 1.06f));
        key_ = key_ == k ? 0 : k;
        if (key_ == stairHook()) {
            ringIn_ = 1.3f;
            go(State::Ringing);
        }
        return true;
    }
    if (id == "stairdoor") {
        if (state_ == State::Open && !g.story().examined("list") && !std::exchange(thorough_, true)) {
            g.aside("no-list");
        } else if (state_ == State::Open) {
            stairOpen_ = true;
            g.audio().playAt(Sound::KeyTurn, kStairAt, 0.9f);
            since_ = 0;
        } else if (state_ == State::Ringing) {
            g.remark(g.story().examine("ringing"));
        } else {
            g.audio().playAt(Sound::KeyStuck, kStairAt, 0.8f, key_ ? 1.0f : 0.8f);
            g.remark(g.story().examine(!key_ ? "stairdoor" : key_ == 4 ? "wrongfour" : "wrongkey"));
            g.hush(0.5f);
        }
        return true;
    }
    if (id == "phone" && state_ == State::Ringing) {
        g.audio().stop(Sound::Ring);
        g.audio().play(Sound::PickUp, 0.7f);
        g.say(script().call.opening);
        g.hush(1.6f);
        go(State::Call);
        return true;
    }
    if (id == "coffee") g.audio().playAt(Sound::Metal, place_.thing(id)->at, 0.25f, 1.6f);
    if (id == "milk" || id == "log" || id == "list" || id == "money" || id == "newspaper") g.audio().play(Sound::Page, 0.5f, 0.9f);
    return false;
}

std::string Gatehouse::prompt(const Game& g, const std::string& id) const {
    if (id == "phone" && state_ == State::Ringing) return "Answer the green telephone";
    if (id.rfind("hook", 0) == 0) {
        const int k = id.back() - '0';
        const std::string from = "from hook " + std::to_string(k);
        return k == key_ ? "Put it back on hook " + std::to_string(k) : key_ ? "Take the one " + from : "Take the key " + from;
    }
    if (id == "stairdoor") return state_ == State::Open ? "Unlock the iron door" : key_ ? "Try the key from hook " + std::to_string(key_) : "Try the iron door";
    return Chapter::prompt(g, id);
}

void Gatehouse::targets(const Game&, std::vector<Thing>& out) const {
    if (!frontOpen_) out.push_back({"frontdoor", kFrontAt, 0.62f, 1.9f, {}, false, false});
    if (!stairOpen_) out.push_back({"stairdoor", kStairAt, 0.50f, 1.6f, {}, false, true});
    if (!drawerOpen_) out.push_back({"drawer", vec3(place_.drawer[3]) + vec3(0, 0.11f, 0.02f), 0.16f, 1.5f, {}, false, true});
    if (state_ == State::Looking)
        for (int k = 1; k <= 5; ++k) out.push_back({"hook" + std::to_string(k), place_.hooks[k - 1] - vec3(0, 0.03f, 0), 0.085f, 1.5f, {}, false, true});
}

void Gatehouse::step(Game& g, vec2 foot, bool left) {
    Heightmap& map = place_.ground;
    const float loud = 0.26f + 0.06f * g.speed();
    if (g.position().y < P::kZ + 0.9f && place_.groundAt(g.position()) > -0.05f) {
        g.audio().play(Sound::StepStone, loud * 1.25f, chance(0.94f, 1.06f));
        return;
    }
    if (g.position().y < 0) {  // the weedy steps
        g.audio().play(Sound::StepSilt, loud, chance(0.92f, 1.08f));
        return;
    }
    float wet = 0;
    if (map.contains(foot)) {
        const vec2 cell = (foot - map.lo) / map.cell();
        const int x = glm::clamp(static_cast<int>(cell.x), 0, map.w - 1), y = glm::clamp(static_cast<int>(cell.y), 0, map.h - 1);
        wet = map.data[static_cast<size_t>(y) * map.w + x].y;
        const glm::ivec4 box = map.boot(foot, g.heading().x, left, 0.016f);
        if (g.renderer()) g.renderer()->groundChanged(place_, false, box);
    }
    g.audio().play(wet > 0.9f ? Sound::StepSplash : Sound::StepMud, loud * chance(0.8f, 1.05f), chance(0.95f, 1.12f));
}

void Gatehouse::update(Game& g, float dt) {
    since_ += dt;
    const float before = since_ - dt;
    const auto passed = [&](float t) { return before < t && since_ >= t; };
    const bool inside = place_.inside(vec3(g.position().x, 1, g.position().y));
    entered_ |= inside;

    switch (state_) {
        case State::Car:
            if (since_ > kGetOut && !g.speaking()) {
                g.audio().play(Sound::CarDoor, 0.8f);
                go(State::Out);
            }
            break;
        case State::Out:
            g.fade(ss(1.0f, 0.75f, since_));
            if (since_ > 3.0f) go(State::Looking);
            break;
        case State::Looking:
            g.fade(ss(0, 1.6f, since_));
            break;
        case State::Ringing:
            if ((ringIn_ -= dt) <= 0) {
                g.audio().playAt(Sound::Ring, place_.phone, 1.1f);
                g.caption("(The green telephone.)", 2.4f);
                dim_ = 1;
                ringIn_ = 4.6f;
            }
            break;
        case State::Call:
            if (!g.speaking() && since_ > 0.5f) go(State::Pause);
            break;
        case State::Pause:
            if (passed(0.6f)) g.caption("(Water, moving in a large space.)", 3.2f);
            if (since_ > 4.2f) {
                g.say(script().call.closing);
                go(State::Closing);
            }
            break;
        case State::Closing:
            if (g.speaking()) break;
            g.audio().play(Sound::HangUp, 0.7f);
            if (!g.story().examined("log")) g.show("log");  // it has been lying open beside the telephone all this time
            hintIn_ = 80;
            go(State::Open);
            break;
        case State::Open:
            if (stairOpen_ && passed(0.9f)) g.audio().playAt(Sound::IronDoor, kStairAt, 1.0f);
            if (g.position().y < -3.9f) go(State::Leaving);
            break;
        case State::Leaving:
            g.fade(ss(2.6f, 0.4f, since_));
            if (since_ > 3.4f) {
                g.moveOn(g.wellhouse());
                return;
            }
            break;
    }

    // Doors have weight: slow to start, and they stop against something.
    const auto swing = [dt](float& at, bool open, float seconds) { at = std::min(1.0f, at + (open ? dt / seconds : 0.0f)); };
    swing(front_, frontOpen_, 1.5f);
    swing(stair_, stairOpen_ && since_ > 0.9f, 2.4f);
    swing(drawer_, drawerOpen_, 0.7f);
    place_.frontOpen = front_ > 0.45f;
    place_.stairOpen = stair_ > 0.5f;

    headlights_ = ease(headlights_, state_ == State::Car && since_ < kKeyOff + 0.35f ? 1.0f : 0.0f, 16, dt);
    dim_ = ease(dim_, 0, 1.3f, dt);
    const float t = g.clock();
    lamp_ = (0.97f + 0.03f * std::sin(t * 11) * std::sin(t * 3.7f)) * (1 - 0.75f * dim_ * (0.5f + 0.5f * std::sin(t * 37)));

    if ((tickIn_ -= dt) <= 0 && tickEvery_ < 9) {  // the engine, getting cold
        g.audio().playAt(Sound::Tick, kHood, state_ == State::Car ? 1.0f : 0.8f, chance(0.9f, 1.15f));
        tickIn_ = tickEvery_ * chance(0.6f, 1.5f);
        tickEvery_ *= 1.09f;
    }
    if (!driving() && (groanIn_ -= dt) <= 0) {
        groanIn_ = chance(40, 75);
        g.audio().playAt(Sound::Groan, {0, -20, -30}, 3.2f, chance(0.75f, 0.9f));
    }
    if ((state_ == State::Looking || state_ == State::Open) && !g.speaking() && !g.looking() && !g.bookOpen() && (hintIn_ -= dt) <= 0) {
        hintIn_ = 80;
        if (state_ == State::Looking && entered_) g.aside(g.story().examined("card") ? "no-luck" : "no-card");
        else g.say(script().notYet);
    }
    if (g.position().x > 9.0f && notYetIn_ <= 0 && !g.speaking()) g.say(script().notYet), notYetIn_ = 25;
    notYetIn_ -= dt;

    const bool line = state_ == State::Call || state_ == State::Pause || state_ == State::Closing;
    const float out = state_ == State::Leaving ? ss(3.0f, 1.0f, since_) : 1.0f;
    Ambience a;
    a.wind = (driving() ? 0.08f : line ? 0.05f : inside ? 0.10f + 0.10f * stair_ : 0.24f) * out;
    a.drone = (0.05f + (state_ == State::Open || state_ == State::Leaving ? 0.07f : 0.0f)) * out;
    a.line = line ? 0.09f : 0.0f;
    a.water = state_ == State::Pause ? 0.34f : line ? 0.05f : 0.0f;
    a.room = state_ == State::Pause ? 0.9f : inside ? 0.14f : 0.0f;
    g.audio().ambience(a);
    g.dread(line || state_ == State::Open || state_ == State::Leaving ? 0.35f : 0.0f, dt);
}

void Gatehouse::light(Game& g, View& v, float dt) {
    v.key = vec3(1.0f, 0.66f, 0.36f) * (8.5f * lamp_);
    v.water = -400;
    v.figureY = -100;
    if (driving()) {
        v.eye = place_.seat + vec3(0, 0.004f * std::sin(g.clock() * 47) * headlights_, 0);  // she shakes a little
        v.roll = 0;
        v.torchPos = place_.headlights;
        v.torchDir = glm::normalize(vec3(place_.car * vec4(0.0f, -0.06f, 1.0f, 0)));
        v.torchHit = place_.cast(v.torchPos, v.torchDir);
        v.torchWide = 1.5f;
        v.torchTint = {1, 0.86f, 0.62f};
        v.torch = headlights_ < 0.01f ? 0.0f : 4.5f * headlights_;
        v.exposure = eye_ = ease(eye_, headlights_ > 0.3f ? 1.3f : 2.3f, 0.8f, dt);
    }
    v.props.clear();
    const auto hinge = [](float x, float z, float by) { return glm::rotate(glm::translate(mat4(1), {x, 0, z}), kSwing * ss(0, 1, by), vec3(0, 1, 0)); };
    v.props.push_back({P::FrontDoor, hinge(P::kDoor0 + 0.05f, P::kZ + 0.15f, front_)});
    v.props.push_back({P::StairDoor, hinge(P::kStair0 + 0.05f, -P::kZ - 0.15f, stair_)});
    v.props.push_back({P::Drawer, glm::translate(place_.drawer, {0, 0, 0.27f * ss(0, 1, drawer_)})});
    for (int k = 1; k <= 5; ++k)
        if (k != key_) v.props.push_back({P::Key, glm::translate(mat4(1), place_.hooks[k - 1])});
    if (!(state_ == State::Call || state_ == State::Pause || state_ == State::Closing)) v.props.push_back({P::Receiver, place_.cradle});
    v.props.push_back({P::CarDoor, place_.car});
    if (headlights_ > 0.05f) v.props.push_back({P::Lenses, place_.car});
}

// ---------------------------------------------------------------- what he reads

void Gatehouse::card(Ui& ui, const std::string& name, float t) {
    const float cx = ui.width() / 2, lift = (1 - t) * 60;
    ui.panel(Panel::Flat, 0, 0, ui.width(), 1080, {0, 0, 0, 0.55f * t});
    const vec4 ink(0.10f, 0.09f, 0.08f, t), blue(0.10f, 0.13f, 0.30f, t);
    if (name == "milk") {
        const float w = 560, h = 400, x = cx - w / 2, y = 270 + lift;
        ui.panel(Panel::Paper, x, y, w, h, {0.72f, 0.69f, 0.60f, t});
        float ly = y + 88;
        for (const auto& row : ui.wrap(Face::Jim, 66, "Weds. Fog so thick I walked past your gate twice. Knocked, no answer.", w - 100)) ui.text(Face::Jim, 66, x + 52, ly, row, kPencil * vec4(1, 1, 1, t), Ink::Paper), ly += 64;
        ui.text(Face::Jim, 74, x + 390, y + 330, "Jim", kPencil * vec4(1, 1, 1, t), Ink::Paper);
    } else if (name == "keys") {
        const float w = 520, h = 620, x = cx - w / 2, y = 160 + lift;
        ui.panel(Panel::Paper, x, y, w, h, {0.74f, 0.70f, 0.58f, t});
        ui.centered(Face::Type, 40, cx, y + 88, "KEYS", ink, Ink::Paper);
        for (size_t k = 0; k < keyCard().size(); ++k) ui.text(Face::Type, 36, x + 96, y + 176 + 68.0f * static_cast<float>(k), std::to_string(k + 1) + "  " + keyCard()[k], ink, Ink::Paper);
    } else if (name == "map") {
        const float w = 1000, h = 740, x = cx - w / 2, y = 90 + lift;
        ui.panel(Panel::Map, x, y, w, h, {1, 1, 1, t});
        const vec4 brown(0.20f, 0.11f, 0.05f, t);
        ui.text(Face::Type, 22, x + 497, y + 352, "WELL HO.", ink, Ink::Paper);
        ui.text(Face::Type, 18, x + 530, y + 520, "MEETING HO.", ink, Ink::Paper);
        ui.text(Face::Type, 18, x + 520, y + 490, "SCHOOL", ink, Ink::Paper);
        ui.text(Face::Type, 18, x + 64, y + 306, "DAM", ink, Ink::Paper);
        ui.text(Face::Type, 24, x + 640, y + 672, "HARKEN VALLEY, 1926", ink, Ink::Paper);
        ui.text(Face::Type, 16, x + 640, y + 700, "Contours at ten feet", brown, Ink::Paper);
    } else if (name == "lastday") {
        const float w = 1060, h = 760, x = cx - w / 2, y = 70 + lift;
        ui.panel(Panel::Flat, x - 26, y - 26, w + 52, h + 52, {0.035f, 0.025f, 0.018f, t});
        ui.panel(Panel::Paper, x, y, w, h, {0.66f, 0.61f, 0.50f, t});
        ui.print("assets/people/lastday.jpg", x + 40, y + 40, w - 80, 600, {1, 1, 1, t});
        ui.centered(Face::Italic, 42, cx, y + 710, "Last Day, Harken, 1928", ink, Ink::Paper);
    } else if (name == "log") {
        const float w = 1240, h = 800, x = cx - w / 2, y = 60 + lift;
        ui.panel(Panel::Flat, x - 14, y - 10, w + 28, h + 22, {0.05f, 0.035f, 0.03f, t});
        ui.panel(Panel::Paper, x, y, w / 2 - 1, h, {0.72f, 0.70f, 0.60f, t});
        ui.panel(Panel::Paper, x + w / 2 + 1, y, w / 2 - 1, h, {0.72f, 0.70f, 0.60f, t});
        for (int side = 0; side < 2; ++side)
            for (int k = 0; k < 14; ++k) ui.panel(Panel::Flat, x + 34 + side * w / 2, y + 104 + 50.0f * static_cast<float>(k), w / 2 - 68, 1.3f, {0.25f, 0.33f, 0.42f, 0.28f * t});
        struct Entry { const char *day, *words; };
        const auto page = [&](float px, std::vector<Entry> entries) {
            float ly = y + 96;
            for (const Entry& e : entries) {
                ui.text(Face::Pask, 54, px, ly, e.day, ink, Ink::Paper);
                ly += 50;
                for (const auto& row : ui.wrap(Face::Pask, 54, e.words, w / 2 - 88)) ui.text(Face::Pask, 54, px, ly, row, blue, Ink::Paper), ly += 50;
                ly += 50;
            }
        };
        page(x + 44, {{"Thurs. Nov 7", "Crane key snapped off in the lock. Threw it out and closed the others up on the board so there's no gap to look at."},
                      {"Mon. Nov 11", "Water right down. The town's standing. Crew sent home till Friday, so it's me and the crows."}});
        page(x + w / 2 + 44, {{"Tues. Nov 12", "Down to the well house with the big cutters. Lead seal on the door, stamped 1928, never touched. Took it off clean. Wish I'd left it on."},
                              {"Tues. Nov 12, evening", "Going back down to sit with her. It isn't right, her being alone."}});
    } else if (name == "list") {
        const float w = 1360, h = 850, x = cx - w / 2, y = 30 + lift;
        ui.panel(Panel::Flat, x - 14, y - 10, w + 28, h + 22, {0.05f, 0.07f, 0.12f, t});
        ui.panel(Panel::Paper, x, y, w / 2 - 1, h, {0.74f, 0.72f, 0.64f, t});
        ui.panel(Panel::Paper, x + w / 2 + 1, y, w / 2 - 1, h, {0.74f, 0.72f, 0.64f, t});
        float size = 44, step = 42;
        const auto put = [&](float px, float& ly, const std::string& words, vec4 color, float gap) {
            for (const auto& row : ui.wrap(Face::Pask, size, words, w / 2 - 90)) ui.text(Face::Pask, size, px, ly, row, color, Ink::Paper), ly += step;
            ly += gap;
        };
        float ly = y + 70;
        ui.text(Face::Pask, 54, x + 46, ly, "PEOPLE WHO AREN'T HERE", ink, Ink::Paper);
        ly += 44;
        put(x + 46, ly, "Started June 1956", ink, 14);
        put(x + 46, ly, "Carl Voigt. His brother says he's an only child.", blue, 8);
        put(x + 46, ly, "Betty Dodd. I ate her pie at Easter. Earl says he never married. He isn't covering up. I'd swear to it. He asked me what she was like.", blue, 8);
        put(x + 46, ly, "Frank Tully.", blue, 8);
        put(x + 46, ly, "Sonny Reese, nineteen. His mother has turned his room into a sewing room and can't say why it has a baseball glove in it.", blue, 12);
        const char* rest[][2] = {{"Alma Crewe", "Feb 9"}, {"Joe Haskell", "Mar 30"}, {"The older Lunt boy", "May 2"}, {"Ruth Pomeroy", "June 21"}, {"Lester Cobb", "Aug 8"}, {"Mrs. Amory at the library", "Sept 15"}, {"Pete Sawyer", "Oct 27"}};
        for (const auto& r : rest) {
            ui.text(Face::Pask, size, x + 46, ly, r[0], blue, Ink::Paper);
            ui.text(Face::Pask, size, x + w / 2 - 150, ly, r[1], blue, Ink::Paper);
            ly += step;
        }
        const float px = x + w / 2 + 44;
        size = 53, step = 55;
        ly = y + 74;
        put(px, ly, "Eleven since I came. I went to the state police. A trooper drove out, asked every family, and every family said nobody was missing. He told me to take a vacation.", ink, 22);
        put(px, ly, "They go down to the shore and talk to the water when they're low. It's just manners here. Then they come back up cheerful, and there's one less.", ink, 22);
        put(px, ly, "I've lived here a year and a half and I've never told that lake a thing. I think that's the only difference between me and them.", ink, 22);
        put(px, ly, "When the water's down I'm going to go and look for them.", ink, 0);
    }
}
