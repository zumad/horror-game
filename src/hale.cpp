#include "hale.h"

#include <algorithm>
#include <cmath>

#include <glm/gtc/matrix_transform.hpp>

#include "game.h"
#include "util.h"

using glm::mat4;
using glm::vec2;
using glm::vec3;
using glm::vec4;
using P = HalePlace;

namespace {
constexpr float kPi = 3.14159265f;
const std::vector<int> kByTheLid = {6, 5, 7}, kByTheDoor = {5, 6, 7};  // the tooth, the dog, the day; and the way the years went
// Two pages, in the hand of the second half of the Keeper's book.
const char* const kLetter[2][5] = {
    {"My lamb,", "You won't get this, because you won't know to come for it. That's how I want it. If you are reading it then something has gone wrong, so listen.",
     "I had you tell the well about me. You were very good. You told it about the bread, and the song, and my cold hands. Then you looked up at me and asked was I the lady for the truck.", "", ""},
    {"I'd do it again. A child that misses nobody is a child it can't call. But you left something down there, and I heard it that same night after they'd all gone. It has your voice now. It's got a little boy's voice and it wants somebody to play with.",
     "Don't bring a child here. Whatever else you do.", "Your ma, Edith Hale", "", ""}};
}  // namespace

Hale::Hale(HalePlace& home, MeetingPlace& hollow) : home_(home), hollow_(hollow) {}

void Hale::enter(Game& g) {
    plate_ = pillow_ = lid_ = 0;
    straight_ = found_ = reading_ = false;
    page_ = 0;
    pegging_ = open_ = false;
    at_ = tries_ = 0;
    pressed_.clear();
    for (float& d : down_) d = 0;
    popIn_ = 0;
    registerShown_ = heard_ = gone_ = false;
    cleared_ = sinceSolved_ = dark_ = sinceGone_ = 0;
    runIn_ = 24;
    lamp_ = fire_ = flame_ = rock_ = 1;
    well_ = g.wellhouse().reported();
    post_ = g.postoffice().reported();
    told_ = g.meetinghouse().reported();
    g.hush(3.0f);
}

bool Hale::seen(const Game& g, const char* id) const { return g.story().examined(id); }

void Hale::step(Game& g, vec2 foot, bool) {
    const float loud = (0.24f + 0.05f * g.speed()) * chance(0.8f, 1.05f);
    const bool rug = glm::length((foot - vec2(0.02f, -0.86f)) / vec2(0.86f, 0.52f)) < 1;
    if (gone_) g.audio().play(Sound::StepMud, loud);
    else g.audio().play(rug ? Sound::Cloth : Sound::StepWood, (rug ? 0.5f : 0.9f) * loud, chance(0.86f, 1.0f));
}

// ---------------------------------------------------------------- the box

mat4 Hale::box() const { return glm::translate(mat4(1), vec3(0, 0, 0.17f * pillow_)) * home_.boxAt; }  // he draws it out from under

void Hale::targets(const Game& g, std::vector<Thing>& out) const {
    if (gone_ || !found_) return;
    const vec3 at(box() * vec4(0, 0.09f, 0, 1));
    if (!open_) out.push_back({"box", at, 0.44f, 2.0f, at + vec3(0.10f, 0.40f, 0.27f), true, true});
    else if (lid_ > 0.8f) out.push_back({"letter", at, 0.44f, 2.0f, at + vec3(0.16f, 0.44f, 0.32f), true, true});
    (void)g;
}

std::string Hale::prompt(const Game& g, const std::string& id) const {
    if (gone_) return "";
    if (id == "bed" && found_) return "";
    if (id == "letter" && seen(g, "letter")) return "Read it again";
    if (id == "register") return "";
    return Chapter::prompt(g, id);
}

bool Hale::use(Game& g, const std::string& id) {
    if (id == "plates" && !straight_) {
        straight_ = true;
        g.audio().playAt(Sound::China, home_.plateAt, 0.25f, 1.1f);
    }
    if (id == "bed") {
        found_ = true;
        g.audio().play(Sound::Cloth, 0.8f, 0.8f);
    }
    if (id == "box") {  // without a word: his hands know it
        g.learn(id);
        std::vector<Thing> here;
        targets(g, here);
        g.leanOn(here.front());
        g.audio().play(Sound::Cloth, 0.5f, 0.9f);
        pegging_ = true;
        return true;
    }
    if (id == "letter") {
        reading_ = true;
        page_ = 0;
        g.audio().play(Sound::Page, 0.7f, 0.85f);
    }
    if (id == "chair") rock_ = 1;
    if (id == "door") g.audio().playAt(Sound::KeyStuck, {0.3f, 1.05f, P::kZ}, 0.35f, 0.7f);
    return false;
}

std::string Hale::hint() const { return open_ ? "" : "A D  choose a peg     E  press it     Tab  notebook     Esc  leave it"; }

void Hale::hands(Game& g, const Input& in) {
    if (open_) return;
    if (in.back) {
        pegging_ = false;
        g.letGo();
        return;
    }
    if (g.lean() < 0.6f || popIn_ > 0) return;
    const int was = at_;
    if (in.left) at_ = (at_ + P::kPegs - 1) % P::kPegs;
    if (in.right) at_ = (at_ + 1) % P::kPegs;
    if (in.number > 0) at_ = in.number - 1;
    if (at_ != was) g.audio().play(Sound::Tick, 0.25f, 1.2f);
    if (in.use || in.click) press(g);
}

void Hale::press(Game& g) {
    const int number = at_ + 1;
    if (std::find(pressed_.begin(), pressed_.end(), number) != pressed_.end()) return;
    pressed_.push_back(number);
    g.audio().play(Sound::Dial, 0.6f, 0.8f + 0.03f * static_cast<float>(number));
    if (pressed_.size() < 3) return;
    if (pressed_ == kByTheLid) {
        open_ = true;
        g.say({});
        g.audio().play(Sound::Dial, 0.9f, 0.55f);
        g.audio().play(Sound::Lid, 0.7f, 1.25f);
        return;
    }
    popIn_ = 0.9f;
    ++tries_;
    const Story& s = g.story();
    if (pressed_ == kByTheDoor) g.aside(told_ ? "wrong-lid" : "wrong-order");
    else if (tries_ % 2 == 0) g.aside(!s.examined("sampler") ? "no-sampler" : !s.examined("marks") ? "no-marks" : "no-box");
}

void Hale::overlay(const Game& g, Ui& ui) {
    if (!pegging_ || open_ || g.lean() < 0.9f) return;
    const vec3 p = home_.peg(at_);
    const auto on = [&](vec3 q) { return g.onScreen(vec3(box() * vec4(q, 1)), ui.width()); };
    const vec2 a = on(p + vec3(-0.010f, 0, 0.014f)), b = on(p + vec3(0.010f, 0, 0.014f));
    const float beat = 0.7f + 0.3f * std::sin(g.clock() * 4);
    ui.panel(Panel::Flat, std::min(a.x, b.x), std::max(a.y, b.y) + 6, std::abs(b.x - a.x), 4, alpha(kPale, 0.9f * beat));
    // What is burned into the lid.
    const float x = ui.width() / 2;
    ui.panel(Panel::Flat, x - 330, 118, 660, 148, {0, 0, 0, 0.42f});
    ui.centered(Face::Type, 27, x, 160, "Your box, your numbers.", kPale);
    ui.centered(Face::Type, 27, x, 200, "The tooth. The dog.", kPale);
    ui.centered(Face::Type, 27, x, 240, "The day we had to go.", kPale);
}

std::string Hale::missing(const Game& g) const {
    if (g.story().stage() != Stage::Searching) return "";
    if (!found_) return "no-bed";
    if (open_) return "no-letter";
    return !seen(g, "sampler") ? "no-sampler" : !seen(g, "marks") ? "no-marks" : "no-box";
}

void Hale::turnPage(Game& g) {
    ++page_;
    g.audio().play(Sound::Page, 0.6f, chance(0.9f, 1.05f));
}

// ---------------------------------------------------------------- what happens

void Hale::update(Game& g, float dt) {
    plate_ = ease(plate_, straight_ ? 1.0f : 0.0f, 5, dt);
    pillow_ = ease(pillow_, found_ ? 1.0f : 0.0f, 3, dt);
    lid_ = ease(lid_, open_ ? 1.0f : 0.0f, 2.4f, dt);
    rock_ = std::max(0.0f, rock_ - dt / 14);
    for (int k = 0; k < P::kPegs; ++k) down_[k] = ease(down_[k], std::find(pressed_.begin(), pressed_.end(), k + 1) != pressed_.end() ? 1.0f : 0.0f, 22, dt);
    if (popIn_ > 0 && (popIn_ -= dt) <= 0) {
        pressed_.clear();
        g.audio().play(Sound::Tick, 0.7f, 0.7f);
    }
    if (open_ && pegging_ && lid_ > 0.6f) {
        pegging_ = false;
        g.letGo();
    }
    if (reading_ && !g.looking()) reading_ = false;
    if (g.card() == "register") cleared_ = std::min(1.0f, cleared_ + dt / 3.5f);

    if (g.story().stage() == Stage::Solved && !g.bookOpen()) {
        const bool quiet = !g.speaking() && !g.looking();
        if (quiet) sinceSolved_ += dt;
        if (quiet && !registerShown_ && sinceSolved_ > 1.2f) {
            registerShown_ = true;
            sinceSolved_ = 0;
            g.show("register");
            const vec2 at = g.position(), to(-std::sin(g.heading().x), -std::cos(g.heading().x));
            g.leanOn({"register", vec3(at.x + 0.45f * to.x, g.eye().y - 0.55f, at.y + 0.45f * to.y), 0.1f, 1, g.eye(), true, true});
        } else if (quiet && registerShown_ && !heard_ && sinceSolved_ > 4.0f) {
            heard_ = true;
            sinceSolved_ = 0;
            g.aside("outside");
        } else if (quiet && heard_ && sinceSolved_ > 1.8f && dark_ <= 0) {
            dark_ = 1e-4f;
        }
    }
    children(g, dt);
    if (dark_ > 0) {
        const float was = dark_;
        dark_ += dt;
        const auto at = [&](float t) { return was < t && dark_ >= t; };
        if (at(0.2f)) g.audio().playAt(Sound::Gasp, home_.wick, 0.25f, 2.0f);
        if (at(1.6f)) g.audio().playAt(Sound::Swell, home_.fire, 0.5f, 1.4f);
        lamp_ = 1 - ss(0.15f, 0.40f, dark_);
        fire_ = 1 - ss(1.5f, 2.4f, dark_);
        if (at(4.2f)) {
            gone_ = true;
            const vec3 sill = hollow_.hale;
            g.stand({sill.x, sill.z + 0.52f});
            g.face(kPi, -0.06f);
        }
    }
    if (gone_) {
        sinceGone_ += dt;
        if (sinceGone_ > 12.0f) {
            g.end();
            return;
        }
    }
    g.dread(gone_ ? 0.6f : dark_ > 1.5f ? 0.7f : heard_ ? 0.35f : 0.05f, dt);
    sounds(g, dt);
}

// Bare feet, going by outside, and never the same way twice.
void Hale::children(Game& g, float dt) {
    if (dark_ > 0 || g.speaking() || g.looking()) return;
    if ((runIn_ -= dt) > 0) return;
    runIn_ = chance(38, 65);
    const float side = chance(0, 1) < 0.5f ? -1.0f : 1.0f;
    g.audio().playAt(Sound::Feet, {side * chance(1.0f, 2.6f), 0.2f, P::kZ + 1.6f}, 1.5f, chance(0.95f, 1.08f));
    g.caption("(Bare feet run past the window.)", 3.0f);
}

void Hale::sounds(Game& g, float dt) {
    (void)dt;
    Ambience a;
    if (gone_) {
        const float out = ss(9.5f, 12.0f, sinceGone_);
        g.fade(ss(0.7f, 2.4f, sinceGone_) * (1 - out));
        a.wind = 0.42f * (1 - out), a.rain = 0.75f * (1 - out), a.drone = 0.14f * (1 - out);
    } else {
        const float dark = dark_ > 0 ? ss(0.0f, 2.4f, dark_) : 0.0f;
        a.hearth = 0.85f * fire_;
        a.room = 0.25f;
        a.under = 0.30f + 0.5f * dark;
        a.drone = 0.03f + 0.10f * dark;
    }
    g.audio().ambience(a);
}

// ---------------------------------------------------------------- how it looks

void Hale::light(Game& g, View& v, float dt) {
    const float t = g.clock();
    v.figure = {0, -500, 0};
    v.figureY = -100;
    v.props.clear();
    v.people.clear();
    if (gone_) {  // a doorstep, and a hole behind it
        v.water = -400.0f;
        v.wet = 0;
        v.rain = 0.9f;
        v.key = vec3(0.28f, 0.34f, 0.43f);
        v.steady = vec3(1);
        return;
    }
    v.water = -400.0f;
    v.wet = 0.55f;
    // It gutters, and it breathes.
    const float lively = 0.82f + 0.10f * noise3(vec3(t * 2.3f, 1, 0)) + 0.13f * noise3(vec3(t * 7.1f, 2, 0)) + 0.05f * noise3(vec3(t * 17.0f, 3, 0));
    flame_ = ease(flame_, lively, 18, dt);
    v.key = vec3(1.0f, 0.46f, 0.16f) * (4.6f * flame_ * fire_);
    v.steady = vec3(2.2f * lamp_ + 0.12f);
    v.exposure = glm::mix(1.55f, 2.2f, dark_ > 0 ? ss(0.0f, 2.0f, dark_) : 0.0f);
    v.torch *= 1 - 0.65f * std::min(lamp_, fire_);  // hardly any use for it in here

    const auto put = [&](size_t which, const mat4& at) {
        if (!home_.props[which].i.empty()) v.props.push_back({which, at});
    };
    const float askew = 1 - plate_;
    put(P::Plate, ::place(home_.plateAt + vec3(0.034f, 0, 0.022f) * askew, 0.5f * askew));
    put(P::Pillow, glm::translate(mat4(1), vec3(0.03f, 0.135f, -0.140f) * pillow_ + vec3(0, 0.05f * std::sin(pillow_ * kPi), 0)) * home_.pillowAt * ::place({0, 0, 0}, 0.06f * pillow_, vec3(1), 1.22f * pillow_));
    put(P::Chair, home_.rocked(0.055f * rock_ * rock_ * std::sin(t * 2.7f)));  // it had not quite stopped
    put(P::Box, box());
    const mat4 lid = box() * home_.lid * glm::rotate(mat4(1), -1.75f * lid_, vec3(1, 0, 0));
    put(P::BoxLid, lid);
    const mat4 pegs = lid * glm::inverse(home_.lid);
    for (int k = 0; k < P::kPegs; ++k) put(static_cast<size_t>(P::Peg) + static_cast<size_t>(k), pegs * glm::translate(mat4(1), home_.peg(k) - vec3(0, 0.0045f * down_[k], 0)));
    if (lid_ > 0.02f) put(P::Letter, box() * ::place({0, 0.012f, 0}, 0.04f));
    if (fire_ > 0.04f) put(P::Flame, ::place(home_.fire + vec3(0, -0.17f, 0), 0, vec3(1, (0.50f + 0.55f * flame_) * fire_, 1)));
    for (size_t k = 0; k < 2; ++k) {
        const float a = t * 0.13f + static_cast<float>(k) * 2.1f;
        put(P::Dust + k, glm::translate(mat4(1), vec3(0.14f * std::sin(a), 0.08f * std::sin(a * 1.7f + 1), 0.14f * std::cos(a * 0.8f))));
    }
}

// ---------------------------------------------------------------- what he reads

void Hale::card(Ui& ui, const std::string& name, float t) {
    const float cx = ui.width() / 2, lift = (1 - t) * 60;
    ui.panel(Panel::Flat, 0, 0, ui.width(), 1080, {0, 0, 0, 0.50f * t});
    const vec4 ink(0.09f, 0.08f, 0.07f, t), blue(0.09f, 0.11f, 0.24f, t);
    const auto written = [&](float size, float step, float x, float y, const std::string& words, float wide, vec4 color) {
        for (const auto& row : ui.wrap(Face::Hand, size, words, wide)) ui.text(Face::Hand, size, x, y, row, color, Ink::Paper), y += step;
        return y;
    };
    if (name == "sampler") {
        const float w = 980, h = 640, x = cx - w / 2, y = 130 + lift;
        ui.panel(Panel::Flat, x - 26, y - 26, w + 52, h + 52, {0.10f, 0.055f, 0.03f, t});
        ui.panel(Panel::Cloth, x, y, w, h, {0.62f, 0.53f, 0.37f, t});
        const vec4 red(0.36f, 0.07f, 0.05f, t), navy(0.08f, 0.11f, 0.24f, t);
        const char* const words[] = {"yan", "tan", "tethera", "methera", "pip", "sethera", "lethera", "hovera", "dovera", "dick"};
        for (int k = 0; k < 10; ++k) {
            const float px = x + (k < 5 ? 110.0f : 540.0f), py = y + 178 + 82.0f * static_cast<float>(k % 5);
            ui.text(Face::Serif, 50, px, py, words[k], k % 2 ? navy : red, Ink::Paper);
            const std::string n = std::to_string(k + 1);
            ui.text(Face::Serif, 50, px + 320 - ui.measure(Face::Serif, 50, n), py, n, k % 2 ? navy : red, Ink::Paper);
        }
        ui.centered(Face::Italic, 34, cx, y + 86, "Counting sheep, as my people did in Yorkshire", navy, Ink::Paper);
        for (float py : {y + 34, y + h - 38}) ui.panel(Panel::Flat, x + 40, py, w - 80, 3, alpha(red, 0.7f * t));
    } else if (name == "marks") {
        const float w = 1040, h = 800, x = cx - w / 2, y = 60 + lift;
        ui.panel(Panel::Paper, x, y, w, h, {0.40f, 0.46f, 0.40f, t});
        ui.panel(Panel::Flat, x, y, 16, h, {0.08f, 0.09f, 0.08f, 0.7f * t});
        const struct { const char* word; const char* what; float at; } rows[] = {{"lethera", "today", 96}, {"sethera", "first tooth out", 206}, {"pip", "Tige died, cried two days", 316}, {"methera", "", 426}, {"tethera", "walked to meeting by himself", 520}, {"tan", "", 640}, {"yan", "", 748}};
        for (const auto& r : rows) {
            ui.panel(Panel::Flat, x + 16, y + r.at + 14, *r.what ? 230.0f : 150.0f, 4, {0.74f, 0.58f, 0.38f, 0.9f * t});
            ui.text(Face::Hand, 70, x + 56, y + r.at, r.word, ink, Ink::Paper);
            if (*r.what) ui.text(Face::Hand, 70, x + 300, y + r.at, r.what, ink, Ink::Paper);
        }
    } else if (name == "letter") {
        const float w = 960, h = 830, x = cx - w / 2, y = 56 + lift;
        ui.panel(Panel::Paper, x, y, w, h, {0.76f, 0.69f, 0.53f, t});
        ui.panel(Panel::Flat, x, y + h / 2, w, 2, {0.25f, 0.18f, 0.10f, 0.28f * t});
        float ly = y + 104;
        for (const char* row : kLetter[page_]) {
            if (!*row) continue;
            const std::string s = row;
            if (s.rfind("Your ma", 0) == 0) ui.text(Face::Hand, 62, x + w - 520, ly + 14, s, blue, Ink::Paper);
            else ly = written(54, 60, x + 72, ly, s, w - 140, blue) + 30;
        }
    } else if (name == "register") {
        const float w = 1000, h = 460, x = cx - w / 2, y = 250 + lift, clear = ss(0.15f, 1.0f, cleared_);
        ui.panel(Panel::Flat, x - 14, y - 10, w + 28, h + 22, {0.05f, 0.035f, 0.03f, t});
        ui.panel(Panel::Paper, x, y, w, h, {0.72f, 0.69f, 0.58f, t});
        ui.text(Face::Type, 27, x + 60, y + 72, "OCTOBER 7, 1928", ink, Ink::Paper);
        ui.text(Face::Type, 30, x + 60, y + 158, "Hale place", ink, Ink::Paper);
        ui.text(Face::Type, 34, x + w - 90, y + 158, "1", ink, Ink::Paper);
        ui.panel(Panel::Flat, x + 60, y + 170, w - 120, 1.6f, alpha(ink, 0.55f * t));
        if (clear < 0.98f) ui.smeared(Face::Hand, 76, x + 80, y + 270, "Walter", alpha(blue, t * (1 - clear)));
        ui.text(Face::Hand, 76, x + 80, y + 270, "Walter", alpha(blue, t * clear), Ink::Paper);
        ui.text(Face::Hand, 76, x + 238, y + 270, "Hale", blue, Ink::Paper);
        ui.text(Face::Type, 28, x + 80, y + 356, "aged 7, signed for by the driver", ink, Ink::Paper);
    }
}

void Hale::ending(Ui& ui, float age) {
    const float in = ss(0.5f, 2.5f, age), cx = ui.width() / 2;
    const auto told = [](const FindingDef& f) {
        std::string s = f.text[0];
        for (size_t k = 0; k < f.gaps.size(); ++k) s += f.gaps[k].options[static_cast<size_t>(f.gaps[k].correct)] + f.text[k + 1];
        return s;
    };
    std::vector<std::string> all;
    if (well_) all.push_back(told(wellhouseScript().finding));
    if (post_) all.push_back(told(postScript().finding));
    all.push_back("Helen Pask is dead.");
    if (told_) all.push_back(told(meetingScript().finding));
    ui.centered(Face::Type, 24, cx, 190, "What the water was told", alpha(kDim, in));
    float y = 262;
    for (const std::string& s : all) {
        for (const auto& row : ui.wrap(Face::Hand, 50, s, 1000)) ui.centered(Face::Hand, 50, cx, y, row, alpha(kPale, in)), y += 54;
        y += 26;
    }
    ui.centered(Face::Type, 24, cx, 745, "Next: the telling", alpha(kDim, ss(2, 3.5f, age)));
}
