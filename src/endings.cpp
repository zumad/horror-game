#include "endings.h"

#include <algorithm>
#include <cmath>

#include <glm/gtc/matrix_transform.hpp>

#include "furniture.h"
#include "game.h"
#include "keepsakes.h"
#include "office.h"
#include "util.h"

using glm::mat4;
using glm::vec2;
using glm::vec3;
using glm::vec4;

namespace {
constexpr float kPi = 3.14159265f;
constexpr float kEvery = 3.7f;                 // he is counting
const vec3 kStreet(0, 0.5f, -4.5f);
const vec3 kAmbulance(-0.6f, 0.9f, 15.4f);     // the road, behind the booth, where it goes by
vec3 along(const mat4& m, vec3 p) { return vec3(m * vec4(p, 1)); }
}  // namespace

Place& Endings::place() {
    switch (act_) {
        case Act::Booth: case Act::Ringing: case Act::Her: return diner_;
        case Act::Car: return yard_;
        case Act::Kitchen: return kitchen_;
        case Act::Done: return how_ == Telling::Act::False ? static_cast<Place&>(kitchen_) : office_;
        default: return office_;
    }
}

void Endings::enter(Game& g) {
    since_ = black_ = turn_ = 0;
    stir_ = sign_ = 1;
    eye_ = 2.6f;
    rings_ = 0;
    ringIn_ = 0;
    dripIn_ = 1.2f;
    falling_ = -1;
    carIn_ = 9;
    shown_ = taken_ = spoke_ = rolled_ = false;
    if (how_ == Telling::Act::Kept) {
        go(Act::Booth);
        g.stand({diner_.booth.x + 0.03f, diner_.booth.z + 0.08f});
        g.face(-0.01f, -0.02f);
        g.since(-2.4f);
    } else if (how_ == Telling::Act::False) {
        go(Act::Car);
        const vec3 beside = along(yard_.car, {-1.9f, 0, 0.9f});
        g.stand({beside.x, beside.z});
        g.since(-0.6f);
    } else {
        go(Act::Wallet);
        const vec3 p = office_.phone;
        g.stand(office_.walk({0.2f, 0.8f}, {p.x + 0.42f, p.z + 0.98f}, 0.27f));
        const vec2 at = g.position();
        g.face(std::atan2(-(p.x - at.x), -(p.z - at.y)), -0.42f);
        g.since(-3.0f);
    }
}

std::string Endings::called(Voice who, const std::string& name) const { return who == Voice::Lorraine ? "" : name; }  // nobody has to say who that is
std::string Endings::prompt(const Game& g, const std::string& id) const { return act_ == Act::Rings && id == "phone" && rings_ >= 4 ? Chapter::prompt(g, id) : ""; }
void Endings::step(Game& g, vec2, bool left) { g.audio().play(Sound::StepWood, 0.42f + 0.06f * g.speed(), left ? 1.0f : 1.05f); }

bool Endings::use(Game& g, const std::string& id) {
    if (id != "phone" || act_ != Act::Rings || rings_ < 4) return true;
    g.audio().stop(Sound::Bell);
    g.audio().play(Sound::PickUp, 0.7f);
    g.aside("dad");
    g.hush(1.5f);
    go(Act::Child);
    return true;
}

void Endings::update(Game& g, float dt) {
    const float before = since_;
    since_ += dt;
    const auto at = [&](float t) { return before < t && since_ >= t; };
    const auto cut = [&](Act to) { black_ = 1, go(to); };
    Ambience a;

    switch (act_) {
        // ---- Told. It rains, and he is good at this.
        case Act::Wallet:
            if (!shown_ && g.since() > 3.4f) {
                shown_ = true;
                g.show("photo");
            }
            if (shown_ && !spoke_ && since_ > 3.0f && (g.card().empty() || g.lean() > 0.95f)) spoke_ = true, g.aside("old-case"), g.hush(2.0f);
            if (spoke_ && !g.speaking() && g.card().empty() && !g.looking()) go(Act::Rings), ringIn_ = 2.2f;
            break;
        case Act::Rings:
            if ((ringIn_ -= dt) <= 0) {
                ringIn_ += rings_ < 4 ? kEvery : 5.4f;
                ++rings_;
                g.audio().playAt(Sound::Bell, office_.phone, 1.2f);
                if (rings_ == 1) g.caption("(A telephone.)", 1.6f);
            }
            break;
        case Act::Child:
            if (g.speaking() || since_ < 2) break;
            g.audio().play(Sound::Page, 0.5f);
            cut(Act::Done);
            g.end(which());
            return;

        // ---- Kept. A dime.
        case Act::Booth:
            if (at(3.2f)) g.audio().play(Sound::Metal, 0.35f, 1.9f);
            if (at(3.5f)) g.audio().play(Sound::Click, 0.5f, 1.5f);
            if (at(4.6f)) g.audio().play(Sound::Dial, 0.6f);
            if (at(7.4f)) g.audio().play(Sound::Dial, 0.6f, 1.04f);
            if (at(9.6f)) g.audio().playAt(Sound::Car, kAmbulance, 4.0f, 1.15f), g.audio().playAt(Sound::Siren, kAmbulance + vec3(20, 0, 10), 1.6f, 1.35f);
            if (since_ > 10.4f) go(Act::Ringing), ringIn_ = 0;
            break;
        case Act::Ringing:
            if ((ringIn_ -= dt) <= 0) {
                ringIn_ += 4.6f;
                if (++rings_ > 3) {
                    g.audio().play(Sound::PickUp, 0.45f, 0.9f);
                    g.aside("lorraine");
                    g.hush(1.2f);
                    go(Act::Her);
                    break;
                }
                g.audio().play(Sound::Ring, 0.20f, 0.8f);
                if (rings_ == 1) g.caption("(It rings, a long way off.)", 2.4f);
            }
            break;
        case Act::Her:
            if (g.speaking()) break;
            if (!spoke_) {
                spoke_ = true;
                g.aside(g.telling().nameTold() ? "her-name-first" : "what-was-she-like");
                g.hush(4.2f);  // she can't speak
            } else if (!shown_) {
                shown_ = true;
                g.aside("she-tells-him");
                g.hush(2.2f);
            } else {
                cut(Act::Credits);
            }
            break;
        case Act::Credits:
            if (since_ > 15.0f) {
                black_ = 0;
                rings_ = 0;
                ringIn_ = 2.6f;
                go(Act::Later);
                const vec3 p = office_.phone;
                g.stand(office_.walk({0.2f, 0.8f}, {p.x + 0.55f, p.z + 1.45f}, 0.27f));
                const vec2 here = g.position();
                g.face(std::atan2(-(p.x - here.x), -(p.z - here.y)), -0.36f);
                g.fade(0);
            }
            break;
        case Act::Later:  // he knows exactly who it will sound like
            if ((ringIn_ -= dt) <= 0) {
                ringIn_ += kEvery;
                g.audio().playAt(Sound::Bell, office_.phone, 1.2f);
                ++rings_;
            }
            if (rings_ == 7 && ringIn_ < kEvery - 1.0f) {
                g.audio().stop(Sound::Bell);
                cut(Act::Done);
                g.end(which());
                return;
            }
            break;

        // ---- False. She got out.
        case Act::Car:
            if (at(1.2f)) g.audio().playAt(Sound::Drip, along(yard_.car, {-0.4f, 0.5f, 0}), 0.7f, 0.9f);
            if (at(3.1f)) g.audio().playAt(Sound::Drip, along(yard_.car, {-0.4f, 0.5f, 0}), 0.7f, 1.1f);
            if (at(6.0f)) g.audio().playAt(Sound::Drip, along(yard_.car, {-0.4f, 0.5f, 0}), 0.7f, 1.0f);
            if (since_ > 8.5f) {
                go(Act::Kitchen);
                g.stand({kitchen_.start.x, kitchen_.start.z});
                g.face(kitchen_.start.y, -0.12f);
            }
            break;
        case Act::Kitchen: {
            if (!spoke_ && since_ > 5.0f) spoke_ = true, g.aside("breakfast");
            const Line* l = g.line();
            if (spoke_ && since_ > 6 && (!l || l->who == Voice::Walt || g.lineAge() > (g.lineLasts() > 0 ? g.lineLasts() : 0.058f * static_cast<float>(l->text.size())) + 0.4f)) shown_ = true;  // she has asked
            stir_ = ease(stir_, shown_ ? 0.0f : 1.0f, 9, dt);
            turn_ += dt * stir_;
            if ((dripIn_ -= dt) <= 0) dripIn_ = shown_ ? 1.9f : 2.7f, falling_ = 0;
            if (falling_ >= 0 && (falling_ += dt) > 0.29f) falling_ = -1, g.audio().playAt(Sound::Drip, {kitchen_.hem.x, 0, kitchen_.hem.z}, 0.8f, chance(0.9f, 1.15f));
            if (spoke_ && !g.speaking() && since_ > 7) {
                cut(Act::Done);
                g.end(which());
                return;
            }
            break;
        }
        case Act::Done: break;
    }

    if (act_ == Act::Wallet || act_ == Act::Rings || act_ == Act::Child || act_ == Act::Later) {
        const bool line = act_ == Act::Child, dark = g.since() < 0;
        a.rain = line ? 0.24f : 0.40f;
        a.buzz = dark ? 0.0f : 0.09f * sign_ * (line ? 0.6f : 1.0f);
        a.line = line ? 0.09f : 0.0f;
        a.drone = line ? 0.10f : 0.03f;
        a.room = 0.12f;
        if ((carIn_ -= dt) <= 0) carIn_ = chance(16, 34), g.audio().playAt(Sound::Car, kStreet, 1.4f, chance(0.88f, 1.1f));
        const float t = g.clock(), mood = std::sin(t * 1.7f) + std::sin(t * 2.93f + 1) + std::sin(t * 0.53f);
        sign_ = ease(sign_, (mood > 2.05f && std::sin(t * 43) > 0.1f ? 0.25f : 1.0f) * (0.96f + 0.04f * std::sin(t * 97)), 26, dt);
    } else if (act_ == Act::Booth || act_ == Act::Ringing || act_ == Act::Her) {
        const float in = ss(-2.4f, 1.0f, g.since()), out = act_ == Act::Her && shown_ ? ss(3.6f, 1.2f, std::max(g.lineAge(), 0.0f)) : 1.0f;  // it goes before we can hear
        a.rain = 0.20f * in * out;
        a.wind = 0.12f * in * out;
        a.line = act_ == Act::Booth ? 0.0f : 0.10f * out;
    } else if (act_ == Act::Car) {
        a.rain = 0.12f, a.wind = 0.10f, a.drone = 0.16f, a.water = 0.10f;
    } else if (act_ == Act::Kitchen) {
        a.juke = 0.30f, a.wall = 0.75f, a.grill = 0.55f, a.room = 0.10f;
    }
    g.audio().ambience(a);
    g.dread(act_ == Act::Car ? 0.3f : 0.0f, dt);
}

// ---------------------------------------------------------------- how it looks

void Endings::office(View& v, float dt) {
    officeLight(office_, v, 1, sign_, eye_, act_ == Act::Wallet, dt);
    if (act_ != Act::Child) v.props.push_back({0, office_.cradle});
}

// First light, through the wall of the booth: her mug, off its hook.
void Endings::booth(Game& g, View& v) {
    using D = DinerPlace;
    const float t = g.clock();
    v.eye = {diner_.booth.x + 0.09f + 0.004f * std::sin(t * 0.7f), D::kLot + 1.60f, diner_.booth.z + 0.36f};
    const vec3 stool = vec3(diner_.stand[D::Earl][3]);
    v.forward = glm::normalize(vec3(stool.x - 0.22f + 0.01f * std::sin(t * 0.31f), 1.13f, stool.z) - v.eye);
    v.fov = 0.64f - 0.12f * ss(0, 30, g.since());
    v.roll = 0;
    v.key = vec3(1.0f, 0.80f, 0.52f) * 2.4f;
    v.spill = vec3(1.0f, 0.80f, 0.55f) * 40.0f;
    v.water = -400;
    v.figureY = -100;
    v.dawn = 0.85f;
    v.rain = 0;
    v.exposure = 1.75f;
    // The sky, coming up over the lot, as much of it as gets in at the window.
    v.torchPos = {stool.x + 1.3f, 1.75f, 4.1f};
    v.torchDir = glm::normalize(stool + vec3(0, 1.1f, 0) - v.torchPos);
    v.torchWide = 1.0f;
    v.torchTint = vec3(0.70f, 0.84f, 1.0f);
    v.torch = 1.3f;
    v.torchHit = {};
    // An ambulance, going the other way. Its lamps cross the front of the diner, and then the red one does, twice.
    const float by = act_ == Act::Booth ? (since_ - 9.2f) / 3.4f : act_ == Act::Ringing ? (since_ + 1.2f) / 3.4f : 9;
    if (by > 0 && by < 1) {
        const bool red = by > 0.45f && std::sin(by * 34) > 0;
        v.torchPos = {glm::mix(17.0f, -17.0f, by), 1.1f, kAmbulance.z};
        v.torchDir = glm::normalize(vec3(-0.25f, 0.02f, -1.0f));
        v.torchWide = 1.7f;
        v.torchTint = red ? vec3(1.0f, 0.05f, 0.03f) : vec3(1.0f, 0.90f, 0.72f) * (by < 0.45f ? 1.0f : 0.15f);
        v.torch = 7.0f * ss(0, 0.2f, by) * ss(1, 0.8f, by);
        v.torchHit = {14, {v.torchPos.x, 1, 2.4f}, {0, 0, 1}, vec3(0.1f)};
    }

    D::Acting pose;
    pose.dot = diner_.dotHome;
    for (int k = 0; k < 3; ++k) {
        const float beat = std::fmod(t + 1.7f * k, 4.3f + 0.6f * k);
        pose.face[k].blink = std::sin(kPi * std::min(beat / 0.2f, 1.0f));
        pose.face[k].gaze = along(diner_.standing(pose, k), diner_.eyes[k] + vec3(0, -0.2f, 1.5f));
    }
    std::vector<View::Person> all = diner_.pose(pose);
    // He has turned his back on the counter, and he can't work out whose it is.
    const Figure& f = diner_.people[D::Husband];
    const mat4 body = ::place(stool, 0.12f);
    const float roll = 0.30f * std::sin(t * 0.55f) + 0.12f * std::sin(t * 1.3f);
    const vec3 rest(0, 1.075f, 0.350f), mug = rest + vec3(0.012f * std::sin(t * 0.6f), 0.008f * std::sin(t * 0.9f), 0);  // rest: MUG in tools/people/family.py
    const glm::mat3 turn = glm::mat3(glm::rotate(mat4(1), roll, vec3(0, 1, 0)));
    Figure::Pose p = f.still();
    p.blink = pose.face[D::Earl].blink;
    f.face(p, 0.03f * std::sin(t * 0.3f), 0.02f * std::sin(t * 0.4f), 0.05f * std::sin(t * 0.25f), mug);
    for (char side : {'l', 'r'}) {  // both hands go round with it
        const Figure::Bone& hand = f.bones[static_cast<size_t>(f.bone(std::string("hand_") + side))];
        f.arm(p, side, mug + turn * (hand.at - rest), turn * hand.frame[1], turn * hand.frame[0], {side == 'l' ? 0.9f : -0.9f, -0.6f, -0.2f}, 0);
    }
    for (View::Person& who : all)
        if (who.which == static_cast<size_t>(D::Earl)) who = {static_cast<size_t>(D::Husband), body, std::move(p)};
    v.people = std::move(all);
    v.props.clear();
    v.props.push_back({D::FrontDoor, glm::rotate(glm::translate(mat4(1), {D::kDoor1 - 0.055f, 0, D::kFront + D::kWall / 2}), kPi, vec3(0, 1, 0))});
    v.props.push_back({D::Pot, diner_.standing(pose, D::Dot) * ::place({-0.205f, 0.965f, 0.262f})});
    v.props.push_back({D::Named, body * ::place(mug - vec3(0, 0.046f, 0), roll, vec3(1), -0.12f)});
    if (black_ > 0) v.fade = 0;
    if (act_ == Act::Her && shown_) v.fade *= ss(4.2f, 1.6f, std::max(g.lineAge(), 0.0f));
}

// The passenger's door is open, and somebody has been sitting there.
void Endings::car(Game& g, View& v) {
    using Y = GatehousePlace;
    const float t = ss(0, 8.5f, since_);
    v.eye = along(yard_.car, glm::mix(vec3(-2.35f, 1.52f, 1.05f), vec3(-1.12f, 1.30f, 0.22f), t)) + vec3(0, 0.004f * std::sin(g.clock() * 1.3f), 0);
    v.forward = glm::normalize(along(yard_.car, glm::mix(vec3(-0.55f, 0.86f, 0.02f), vec3(-0.40f, 0.76f, -0.20f), t)) - v.eye);
    v.fov = glm::mix(0.95f, 0.72f, t);
    v.roll = 0;
    v.key = vec3(1.0f, 0.66f, 0.36f) * 1.0f;
    v.water = -400;
    v.figureY = -100;
    v.dawn = 0.80f;
    v.rain = 0.25f;
    v.exposure = 4.2f - 2.5f * t;
    v.torchPos = v.eye + vec3(0.12f, -0.22f, 0);
    v.torchDir = glm::normalize(along(yard_.car, {-0.36f, 0.76f, -0.20f}) - v.torchPos);
    v.torch = 0.55f;
    v.torchHit = {1.2f, along(yard_.car, {-0.36f, 0.78f, -0.20f}), {0, 1, 0}, vec3(0.16f, 0.14f, 0.12f)};
    v.props.clear();
    v.people.clear();
    const auto hinge = [](float x, float z) { return glm::translate(mat4(1), {x, 0, z}); };
    v.props.push_back({Y::FrontDoor, hinge(Y::kDoor0 + 0.05f, Y::kZ + 0.15f)});
    v.props.push_back({Y::StairDoor, hinge(Y::kStair0 + 0.05f, -Y::kZ - 0.15f)});
    v.props.push_back({Y::CarDoor, yard_.car * glm::translate(mat4(1), Sedan::kHinge) * glm::rotate(mat4(1), 1.12f, vec3(0, 1, 0)) * glm::translate(mat4(1), -Sedan::kHinge)});
    v.props.push_back({Y::Footprints, yard_.car});
}

void Endings::morning(Game& g, View& v, float dt) {
    using K = KitchenPlace;
    const float t = g.clock(), in = act_ == Act::Kitchen ? since_ : 30.0f;
    v.eye = glm::mix(vec3(0.62f, 1.52f, 2.12f), vec3(0.34f, 1.42f, 1.86f), ss(0, 18, in)) + vec3(0, 0.003f * std::sin(t * 1.1f), 0);
    v.forward = glm::normalize(vec3(0.05f, 0.98f, -0.60f) - v.eye);
    v.fov = 0.92f;
    v.roll = 0;
    v.torch = 0;
    v.torchHit = {};
    v.key = vec3(1.0f, 0.80f, 0.54f) * 5.0f;
    v.steady = vec3(3.2f);
    v.exposure = 1.65f;
    v.water = -9;
    v.figureY = -100;
    v.grain = 0.026f;
    v.props.clear();
    v.people.clear();
    v.people.push_back({K::Nancy, kitchen_.seat, kitchen_.people[K::Nancy].still()});  // quite still

    const Figure& f = kitchen_.people[K::Cook];
    Figure::Pose p = f.still();
    const float a = turn_ * 3.1f, reach = 0.045f;
    const vec3 hand = vec3(-0.170f, 1.045f, 0.300f) + vec3(reach * std::sin(a), 0.008f * std::sin(a * 2), 0.8f * reach * std::cos(a));
    f.face(p, 0.015f * std::sin(turn_ * 0.7f), -0.22f, 0.02f, {-0.1f, 0.9f, 0.6f});
    f.arm(p, 'r', hand, {0.15f, -0.10f, 1}, {0.9f, -0.3f, 0}, {-0.8f, -0.6f, -0.3f}, 0);
    v.people.push_back({K::Cook, kitchen_.stand, p});
    // The spoon, from his fist to the pan.
    const vec3 fist = along(kitchen_.stand, hand + vec3(0.022f, -0.020f, 0.085f)), to = kitchen_.pan + vec3(0.050f * std::cos(a), 0.0f, 0.045f * std::sin(a));
    const vec3 way = glm::normalize(to - fist), side = glm::normalize(glm::cross(vec3(0, 1, 0), way)), up = glm::cross(way, side);
    v.props.push_back({K::Spoon, mat4(vec4(side, 0), vec4(up, 0), vec4(way, 0), vec4(fist, 1))});
    if (falling_ >= 0) v.props.push_back({K::Drop, ::place(kitchen_.hem - vec3(0, 4.9f * falling_ * falling_, 0))});
    v.fade = ss(0, 0.5f, in);
    (void)dt;
}

void Endings::light(Game& g, View& v, float dt) {
    v.people.clear();
    switch (act_) {
        case Act::Booth: case Act::Ringing: case Act::Her: booth(g, v); break;
        case Act::Car: car(g, v); break;
        case Act::Kitchen: morning(g, v, dt); break;
        case Act::Done: how_ == Telling::Act::False ? morning(g, v, dt) : office(v, dt); break;
        default: office(v, dt);
    }
    if (act_ == Act::Later) v.fade = ss(0.2f, 2.4f, since_);
    if (black_ > 0) v.fade = 0;
}

// ---------------------------------------------------------------- words

void Endings::card(Ui& ui, const std::string& name, float t) {
    if (name != "photo") return;
    ui.panel(Panel::Flat, 0, 0, ui.width(), 1080, {0, 0, 0, 0.55f * t});
    keepsakes::photo(ui, ui.width() / 2 - 235, 160 + (1 - t) * 60, 640, t, 0);
}

void Endings::overlay(const Game&, Ui& ui) {
    if (act_ == Act::Credits) credits(ui, ss(1.2f, 3.0f, since_) * ss(14.6f, 13.2f, since_));
}

void Endings::credits(Ui& ui, float in) const {
    const float cx = ui.width() / 2;
    ui.centered(Face::Type, 60, cx, 190, "What the Water Was Told", alpha(kPale, in));
    float y = 290;
    const std::pair<const char*, const char*> rows[] = {{"Voices", "made from written descriptions with Qwen3-TTS, Apache 2.0. Nobody's was copied"},
                                                        {"Sounds", "built from recordings by Erdie, AGFX, bennstir and HazMatt, CC BY 3.0, and by Kenney, worthahep88, Ryding, mhtaylor67, Yuval and iankath, CC0"},
                                                        {"People", "made in Blender, from the MakeHuman base meshes and skins, CC0"},
                                                        {"Surfaces", "from photographs by ambientCG and Poly Haven, CC0"},
                                                        {"Letters", "Special Elite and Crimson Text. The handwriting is La Belle Aurore, Architects Daughter, Homemade Apple, Meddon, Beth Ellen, Cedarville Cursive, Oooh Baby, Playwrite, Swanky and Moo Moo, Reenie Beanie, Zeyada, Pinyon Script, Nothing You Could Do, Just Me Again Down Here and Kristi"},
                                                        {"Everything else", "worked out by the computer it is running on"}};
    for (const auto& [what, who] : rows) {
        ui.centered(Face::Type, 22, cx, y, what, alpha(kDim, in));
        for (const std::string& row : ui.even(Face::Serif, 30, who, 1240)) y += 37, ui.centered(Face::Serif, 30, cx, y, row, alpha(kPale, 0.9f * in));
        y += 48;
    }
}

// All of it, in the order he said it, and nobody's to remember now but the player's.
void Endings::told(const Game& g, Ui& ui, float age) const {
    std::vector<std::string> all;
    if (g.told(g.wellhouse())) all.push_back(inFull(wellhouseScript().finding));
    if (g.told(g.postoffice())) all.push_back(inFull(postScript().finding));
    all.push_back("Helen Pask is dead.");
    if (g.told(g.meetinghouse())) all.push_back(inFull(meetingScript().finding));
    if (g.telling().nameTold() || how_ == Telling::Act::Told) all.push_back(inFull(tellingScript().finding));
    all.push_back(how_ == Telling::Act::Told ? "And everything else." : how_ == Telling::Act::Kept ? "Nothing else." : "She got out.");

    const float cx = ui.width() / 2;
    ui.centered(Face::Type, 60, cx, 190, "What the Water Was Told", alpha(kPale, ss(1.0f, 3.0f, age)));
    float y = 300, from = 3.0f;
    for (const std::string& what : all) {
        for (const std::string& row : ui.even(Face::Hand, 58, what, std::min(1400.0f, ui.width() - 120))) ui.centered(Face::Hand, 58, cx, y, row, alpha(kPale, 0.95f * ss(from, from + 1.4f, age))), y += 62;
        y += 26;
        from += 1.1f;
    }
}

void Endings::ending(const Game& g, Ui& ui, float age) {
    if (rolled_) credits(ui, ss(0.2f, 1.6f, age));
    else told(g, ui, age);
    if (morePages()) return;
    // There is more than one way to answer it, and one of them has to be thought of in time.
    const unsigned seen = g.progress().endings;
    const int left = 3 - static_cast<int>((seen & 1) + (seen >> 1 & 1) + (seen >> 2 & 1));
    if (left == 0) return;
    const bool earlier = !(seen & 4) && g.told(g.meetinghouse());
    std::string more = left == 1 ? "It has one more ending." : "It has two more endings.";
    if (left == 2 || !earlier) more += " Choose a scene, and then the telling.";
    if (earlier) more += left == 1 ? " It begins at the meetinghouse." : " One of them begins at the meetinghouse.";
    ui.centered(Face::Italic, 30, ui.width() / 2, 1016, more, alpha(kDim, ss(5.0f, 7.0f, age)));
}
