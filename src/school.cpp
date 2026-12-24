#include "school.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <utility>

#include <glm/gtc/matrix_transform.hpp>

#include "game.h"
#include "util.h"

using glm::mat3;
using glm::mat4;
using glm::vec2;
using glm::vec3;
using glm::vec4;
using P = SchoolPlace;

namespace {
constexpr float kPi = 3.14159265f, kTop = 6.6f, kBottom = -1.6f;  // where the lake starts and stops, coming down
constexpr float kComing = 11.0f, kThins = 6.0f, kGoing = 3.0f, kLifts = 7.0f;  // seconds
const char* const kAsk[] = {"ask-where", "ask-found", "ask-night", "ask-board", "ask-watch"};
const char* const kDesk[] = {"desk-annie", "desk-joan", "desk-tom", "desk-hale", "desk-william", "desk-peter"};
const char* const kNames[] = {"HOWARD PASK", "JIM DOLAN", "HARRY METCALF"};
const vec3 kBeside(-0.84f, 1.40f, -3.14f);  // where Walt leans in to hear him
const vec3 kPropped(-0.62f, P::kTable + 0.045f, -3.06f);  // where he puts the flashlight down, on the edge of the daybook
}  // namespace

School::School(SchoolPlace& ruin, SchoolPlace& lesson)
    : ruin_(ruin), lesson_(lesson), cleanGround_(ruin.ground), cleanSilt_(ruin.silt), things_(ruin.things), glows_(ruin.glows) {}

void School::enter(Game& g) {
    ruin_.ground = cleanGround_;
    ruin_.silt = cleanSilt_;
    if (g.renderer()) {
        g.renderer()->groundChanged(ruin_, false, {0, 0, ruin_.ground.w, ruin_.ground.h});
        g.renderer()->groundChanged(ruin_, true, {0, 0, ruin_.silt.w, ruin_.silt.h});
    }
    ruin_.things = things_;
    ruin_.open = lesson_.open = false;
    ruin_.south = P::kSouth;
    ruin_.glows = glows_;
    lake_ = Lake::Away;
    onHim_ = lowered_ = 0;
    since_ = murk_ = door_ = watch_ = written_ = wiped_ = jaw_ = blink_ = grief_ = turned_ = 0;
    fill_ = 1000, pass_ = 100, passIn_ = 0, hatFor_ = give_ = -1, blinkIn_ = 3;
    for (float& l : lids_) l = 0;
    wantsDoor_ = entered_ = met_ = ringing_ = talking_ = hanging_ = left_ = floodSeen_ = chalking_ = breaking_ = keyTaken_ = named_ = false;
    asked_.clear();
    name_ = -1, letters_ = 0;
    gaze_ = vec3(0, 1.40f, 8);
    well_ = g.wellhouse().reported();
    post_ = g.postoffice().reported();
    sinceStage_ = ringIn_ = notYetIn_ = 0, hintIn_ = 40;
    lastStage_ = Stage::Searching;
    // Out in the yard, whichever room this was when he was last in it.
    g.stand({ruin_.start.x, ruin_.start.z});
    g.face(ruin_.start.y, -0.03f);
    g.hush(2.2f);
}

bool School::seen(const Game& g, const char* id) const { return g.story().examined(id); }

void School::step(Game& g, vec2 foot, bool left) {
    const float loud = 0.26f + 0.06f * g.speed();
    const auto play = [&](Sound s, float gain, float pitch = 1) { g.audio().play(s, gain * loud * chance(0.8f, 1.05f), pitch * chance(0.92f, 1.08f)); };
    if (here().high()) return play(Sound::StepStone, 1.25f, 0.70f);  // the water takes the top off everything
    if (ruin_.inside(vec3(foot.x, 0, foot.y))) {
        if (ruin_.silt.height(foot) < 0.004f) return play(Sound::StepStone, 0.9f);
        const glm::ivec4 box = ruin_.silt.boot(foot, g.heading().x, left, 0.012f);
        if (g.renderer()) g.renderer()->groundChanged(ruin_, true, box);
        return play(Sound::StepSilt, 1);
    }
    if (std::abs(foot.x) < 1.1f && foot.y > 0 && foot.y < P::kFront + P::kWall + 1.06f) return play(Sound::StepStone, 0.9f);
    float wet = 0;
    Heightmap& map = ruin_.ground;
    if (map.contains(foot)) {
        const vec2 cell = (foot - map.lo) / map.cell();
        const int x = glm::clamp(static_cast<int>(cell.x), 0, map.w - 1), y = glm::clamp(static_cast<int>(cell.y), 0, map.h - 1);
        wet = map.data[static_cast<size_t>(y) * map.w + x].y;
        const glm::ivec4 box = map.boot(foot, g.heading().x, left, 0.024f);
        if (g.renderer()) g.renderer()->groundChanged(ruin_, false, box);
    }
    play(wet > 0.9f || (lake_ == Lake::Gone && ruin_.groundAt(foot) < P::kFlooded) ? Sound::StepSplash : Sound::StepMud, 1);
}

// ---------------------------------------------------------------- what he can lay his hands on

void School::targets(const Game& g, std::vector<Thing>& out) const {
    if (here().high()) {
        if (breaking_) out.push_back({"face", vec3(lesson_.seat * vec4(lesson_.eyes - vec3(0, 0.05f, 0), 1)), 0.01f, 9, kBeside, true, true});
        return;
    }
    // The hill is there to be looked at when the school is not in the way.
    if (lake_ == Lake::Away || lake_ == Lake::Gone) {
        const vec3 e = g.eye(), d = ruin_.meetinghouse - e;
        bool hidden = ruin_.inside(e);
        for (float z = P::kBack; z <= P::kFront; z += 0.4f)
            if (const float t = (z - e.z) / d.z; t > 0) hidden |= std::abs(e.x + d.x * t) < P::kX + 0.6f && e.y + d.y * t < 6.6f;
        if (!hidden) out.push_back({"meetinghouse", ruin_.meetinghouse, 5.0f, 60, {}, false, false});
    }
    if (!met_ || lake_ != Lake::Away) return;
    const Stage stage = g.story().stage();
    if (ringing_ || hanging_) out.push_back({"phone", ruin_.phone, 0.34f, 1.8f, {}, false, true});
    if (stage < Stage::Ringing) out.push_back({seen(g, "ask-watch") ? "watch-open" : "watch", ruin_.watch, 0.13f, 1.9f, ruin_.watch + vec3(0.02f, 0.40f, 0.30f), true, true});
}

std::string School::prompt(const Game& g, const std::string& id) const {
    if (id == "phone") return ringing_ ? "Answer the telephone" : g.story().stage() == Stage::Solved ? "Pick it up" : "Listen";
    if (id == "door") return "Open the door";
    if (id == "schooldoor" && (wantsDoor_ || lake_ != Lake::Away)) return "";
    return Chapter::prompt(g, id);
}

bool School::use(Game& g, const std::string& id) {
    const Stage stage = g.story().stage();
    if (id == "schooldoor") {
        if (wantsDoor_ || lake_ != Lake::Away) return true;
        g.audio().play(Sound::KeyTurn, 0.6f);
        g.say(g.story().examine(id));
        wantsDoor_ = true;
        return true;
    }
    if (id == "phone") {
        if (ringing_) {
            ringing_ = false;
            talking_ = true;
            g.audio().stop(Sound::Ring);
            g.audio().play(Sound::PickUp, 0.8f);
            g.say(script().asides.at("answer"));
            g.hush(1.6f);
            return true;
        }
        if (stage != Stage::Solved) return false;
        hanging_ = false;
        talking_ = true;
        g.audio().play(Sound::PickUp, 0.6f, 1.1f);
        g.story().ring();
        g.say(g.story().pickUp());
        g.hush(1.8f);
        return true;
    }
    if (id == "door") {
        if (lake_ != Lake::Here) return true;
        const char* missing = !seen(g, "desk-hale") ? (seen(g, "daybook") ? "no-card" : "no-daybook") : !keyTaken_ ? "no-name" : nullptr;
        if (missing) {
            g.audio().play(Sound::KeyStuck, 0.5f, 0.6f);
            g.say(script().asides.at(missing));
            return true;
        }
        g.say({});
        g.audio().play(Sound::Door, 0.9f, 0.7f);
        g.audio().play(Sound::Swell, 0.8f, 0.8f);
        lake_ = Lake::Going;
        since_ = -kGoing;
        return true;
    }
    if (id == "watch-open") g.audio().play(Sound::Click, 0.6f, 1.6f);
    if (id == "daybook") g.audio().play(Sound::Page, 1.3f, 0.7f);
    if (id == "chalkboard") {
        if (named_) return true;
        chalking_ = true;
        name_ = -1;
        return false;
    }
    if (id.rfind("desk-", 0) == 0 && !seen(g, id.c_str())) g.audio().play(Sound::Lid, 0.7f, chance(0.92f, 1.05f));
    return false;
}

void School::askAgain(Game& g) {
    asked_.clear();
    std::vector<Choice> choices;
    for (int k = 0; k < 5; ++k)
        if (!seen(g, kAsk[k])) asked_.push_back(k), choices.push_back({g.story().find(kAsk[k])->prompt, ""});
    if (!choices.empty()) g.ask(std::move(choices));
}

void School::chose(Game& g, int choice) {
    if (talking_) {
        g.show(kAsk[asked_.at(static_cast<size_t>(choice))]);
        return;
    }
    if (choice > 2) {
        chalking_ = false;
        g.letGo();
        return;
    }
    name_ = choice;
    letters_ = 0;
    written_ = wiped_ = 0;
}

// He puts it back on the hook. After that she doesn't need the telephone.
void School::hang(Game& g) {
    g.audio().play(Sound::HangUp, 0.7f);
    talking_ = hanging_ = false;
}

// ---------------------------------------------------------------- what happens

void School::update(Game& g, float dt) {
    const Stage stage = g.story().stage();
    const vec2 at = g.position();
    if (stage != lastStage_) lastStage_ = stage, sinceStage_ = 0;
    sinceStage_ += dt;
    since_ += dt;
    ringIn_ -= dt;
    notYetIn_ -= dt;

    // In.
    if (wantsDoor_ && !g.speaking() && !ruin_.open && stage < Stage::OnCall) {  // after the call it is shut, and stays shut
        ruin_.open = true;
        g.audio().playAt(Sound::Door, {0, 1.2f, P::kFront}, 0.9f);
    }
    const bool shut = lake_ != Lake::Away && lake_ != Lake::Gone && !(lake_ == Lake::Going && since_ >= 0);
    door_ = ease(door_, ruin_.open && !shut ? 1.0f : 0.0f, ruin_.open ? 1.8f : 5.0f, dt);
    if (!met_ && ruin_.inside({at.x, 0, at.y}) && at.y < 1.4f && !g.speaking()) met_ = true, sinceStage_ = 0, g.aside("found");
    // The telephone does not let him finish.
    if (met_ && !entered_ && ((g.line() && g.line()->who == Voice::Walt && g.lineAge() > (g.lineLasts() > 0 ? g.lineLasts() : 2.1f)) || !g.speaking())) {
        entered_ = ringing_ = true;
        ringIn_ = 0;
        g.say({});
    }
    if (ringing_ && ringIn_ <= 0) {
        g.audio().playAt(Sound::Ring, ruin_.phone, 1.4f, 0.93f);
        if (!g.speaking()) g.caption("(The telephone on the wall behind him is ringing.)", 4.0f);
        ringIn_ = 4.4f;
    }
    if (talking_ && !g.speaking() && !g.choosing()) {
        if (stage == Stage::OnCall) {
            g.story().choose(0);
            hang(g);
            ruin_.open = false;  // before he can be anywhere near it
            g.audio().playAt(Sound::Door, {0, 1.2f, P::kFront}, 0.9f, 1.3f);
        } else if (std::all_of(std::begin(kAsk), std::end(kAsk), [&](const char* id) { return seen(g, id); })) {
            talking_ = false;
            hanging_ = true;
            g.audio().play(Sound::Cloth, 0.5f);
            g.aside("hold");
        } else {
            askAgain(g);
        }
    }
    if (stage == Stage::Solved && sinceStage_ > 1.6f && sinceStage_ - dt <= 1.6f) g.openBook(false);
    watch_ = ease(watch_, seen(g, "watch-open") ? 1.0f : 0.0f, 5, dt);
    for (int k = 0; k < 6; ++k) lids_[k] = ease(lids_[k], seen(g, kDesk[k]) ? 1.0f : 0.0f, 3.4f, dt);

    water(g, dt);
    chalk(g, dt);
    howard(g, dt);

    // Up the hill.
    left_ = stage == Stage::Left;
    if (lake_ == Lake::Gone) {
        if (!floodSeen_ && since_ > 4 && !ruin_.inside({at.x, 0, at.y}) && at.y > P::kFront + 0.8f && !g.speaking()) floodSeen_ = true, g.aside("flooded");
        if (at.y < P::kNorth + 3.0f && g.story().leave()) g.say(script().leaving);
        if (stage == Stage::Left && sinceStage_ > 8.0f && !g.speaking()) {
            g.begin(g.meetinghouse());
            return;
        }
    } else if (lake_ == Lake::Away && at.y < -9.0f && notYetIn_ <= 0) {
        g.say(script().notYet);
        notYetIn_ = 12;
    }
    // The last of what he found out goes, whatever he did.
    if (g.story().findingState() == FindingState::Told && g.bookOpen()) g.fadeInk(dt / 6.0f);
    sounds(g, dt);
}

void School::water(Game& g, float dt) {
    const Stage stage = g.story().stage();
    if (lake_ == Lake::Away && stage == Stage::Called) {
        if (sinceStage_ > 3.0f && sinceStage_ - dt <= 3.0f) {
            g.audio().play(Sound::DeepBell, 0.95f);
            g.caption("(Up the valley, a bell rings once, under the ground.)", 5.0f);
            g.flicker(2.2f);
        }
        if (sinceStage_ > 5.6f) {
            lake_ = Lake::Coming;
            since_ = 0;
            g.openBook(false);
        }
    }
    if (lake_ == Lake::Coming) {
        fill_ = glm::mix(kTop, kBottom, std::pow(glm::clamp(since_ / (kComing - 1.0f), 0.0f, 1.0f), 0.8f));
        murk_ = 1.7f * ss(kComing - 3.2f, kComing, since_);
        if (since_ > kComing) {
            lake_ = Lake::Here;
            since_ = 0;
            fill_ = 1000;
            passIn_ = 26;
            hatFor_ = 0;
            hatFrom_ = g.eye() + g.forward() * vec3(1, 0, 1) * 0.34f + vec3(0, 0.10f, 0);
            g.letGo();
        }
    } else if (lake_ == Lake::Here) {
        murk_ = 1.7f * (1 - ss(0.0f, kThins, since_));
        if (hatFor_ >= 0) hatFor_ += dt;
        if (since_ > 1.2f && since_ - dt <= 1.2f) g.audio().play(Sound::Gasp, 0.6f), g.caption("(He breathes in.)", 3.0f);
        if (since_ > 7.0f && since_ - dt <= 7.0f) g.aside("breath");
        passIn_ -= dt;
        if (passIn_ <= 0 && pass_ > 90) pass_ = -17, g.audio().play(Sound::Groan, 0.8f, 0.55f);
        if (pass_ < 90) {
            pass_ += 1.9f * dt;
            if (pass_ > 17) pass_ = 100, passIn_ = chance(45, 80);
        }
        // Nothing found for a while: a word to himself.
        if (g.speaking() || g.looking() || g.bookOpen() || chalking_ || breaking_) hintIn_ = std::max(hintIn_, 25.0f);
        else if ((hintIn_ -= dt) <= 0) {
            hintIn_ = 70;
            if (!seen(g, "daybook")) g.aside("no-daybook");
            else if (!seen(g, "desk-hale")) g.aside("no-card");
            else if (!keyTaken_) g.aside("no-name");
        }
    } else if (lake_ == Lake::Going) {
        if (since_ < 0) murk_ = 1.7f * ss(-kGoing, -0.2f, since_);
        else {
            pass_ = 100;
            murk_ = 1.7f * (1 - ss(0.0f, 3.5f, since_));
            fill_ = glm::mix(kBottom, kTop + 3, ss(0.5f, kLifts, since_));
            ruin_.open = true;
            if (since_ - dt < 0) {
                door_ = 1;
                std::erase_if(ruin_.things, [](const Thing& t) { return t.id == "frames"; });
                ruin_.south = P::kFront + 1;
                while (ruin_.south < P::kSouth && ruin_.groundAt({0.4f, ruin_.south}) > P::kFlooded - 0.17f) ruin_.south += 0.1f;
            }
            if (since_ > kLifts) lake_ = Lake::Gone, since_ = 0, fill_ = 1000, murk_ = 0;
        }
    }
    const float deep = lake_ == Lake::Here || lake_ == Lake::Coming ? 0.35f : 0.0f;
    const float want = breaking_ ? 0.15f : pass_ < 90 ? 0.6f : stage == Stage::Solved ? 0.35f : talking_ ? 0.4f : ringing_ ? 0.25f : deep;
    g.dread(want, dt);
}

// ---------------------------------------------------------------- his name

void School::chalk(Game& g, float dt) {
    if (chalking_ && name_ < 0 && !g.speaking() && !g.choosing()) {
        std::vector<Choice> names;
        for (const char* n : kNames) names.push_back({n, ""});
        names.push_back({"Put the chalk down", ""});
        g.ask(std::move(names));
    }
    if (name_ < 0) return;
    const size_t all = lesson_.names[static_cast<size_t>(name_)].size();
    if (letters_ < all) {
        written_ += dt;
        if (written_ > 0.6f + 0.30f * static_cast<float>(letters_)) {
            ++letters_;
            g.audio().play(Sound::Chalk, 1.6f, chance(0.9f, 1.12f));
        }
        return;
    }
    wiped_ += dt;
    if (chalking_ && wiped_ > 0.9f) {
        chalking_ = false;
        g.letGo();
        if (name_ == 0) named_ = true;
        else g.say(script().asides.at("not-him"));
    }
    if (named_ && !breaking_ && !keyTaken_ && wiped_ > 2.0f) {
        breaking_ = true;
        g.show("face");
        g.audio().play(Sound::Swell, 0.35f, 1.2f);
    }
    if (!named_ && wiped_ > 6.0f) name_ = -1;  // the board does not keep it
}

void School::howard(Game& g, float dt) {
    const Line* l = g.line();
    const bool his = l && l->who == Voice::Howard;
    // What is about to be said counts too: the smile is on its way back before he speaks.
    const std::string& next = g.subtitle();
    const auto& face = g.story().find("face")->lines;
    const bool over = next == face.back().text || next.empty();
    const bool offering = breaking_ && next == face[4].text;
    grief_ = ease(grief_, breaking_ && !over ? 1.0f : 0.0f, breaking_ && !over ? 2.2f : 1.5f, dt);
    if (offering && give_ < 0 && !keyTaken_) give_ = 0;
    if (give_ >= 0) {
        const float before = give_;
        give_ += dt;
        if (before < 0.95f && give_ >= 0.95f) g.audio().play(Sound::Cloth, 1.4f, 1.2f);
        if (before < 2.4f && give_ >= 2.4f) {
            keyTaken_ = true;
            g.audio().play(Sound::Keys, 1.8f, 0.8f);
            g.jot("Pask's key. \"It's written down in my box, who she is.\"");
        }
        if (give_ > 4.2f) give_ = -1;
    }
    if (breaking_ && !g.speaking()) breaking_ = false;

    float open = 0;
    if (his) open = 0.80f * g.mouth();
    jaw_ = ease(jaw_, std::max(open, 0.0f), 20, dt);
    if ((blinkIn_ -= dt) <= 0) blink_ = 0.19f, blinkIn_ = here().high() ? chance(2.5f, 6) : chance(9, 16);
    blink_ = std::max(0.0f, blink_ - dt);
    // He looks at whoever speaks to him. The rest of the time he is expecting somebody.
    const bool to = here().high() && (breaking_ || his || (g.looking() && g.aimedAt().empty() && next == face.back().text));
    turned_ = ease(turned_, to ? 1.0f : 0.0f, to ? 2.6f : 1.1f, dt);
    const vec3 want = to ? vec3(glm::inverse(lesson_.seat) * vec4(g.eye(), 1)) : vec3(0.05f * std::sin(g.clock() * 0.23f), 1.40f, 8.0f);
    gaze_ += (want - gaze_) * (1 - std::exp(-(to ? 4.0f : 1.2f) * dt));
}

void School::sounds(Game& g, float dt) {
    const vec2 at = g.position();
    const bool in = ruin_.inside(g.eye()), high = here().high();
    const float wet = high ? 1.0f : lake_ == Lake::Coming ? ss(g.eye().y + 1.2f, g.eye().y - 0.4f, fill_) : lake_ == Lake::Going ? 1 - ss(g.eye().y - 0.4f, g.eye().y + 1.2f, fill_) : 0.0f;
    Ambience a;
    a.wind = (in ? 0.20f : 0.34f) * (1 - wet);
    a.drone = (in ? 0.17f : 0.12f) + 0.16f * g.dread() + 0.10f * wet;
    a.room = in ? 0.55f : 0.0f;
    a.under = wet;
    a.line = talking_ ? 0.13f : hanging_ && lake_ == Lake::Away ? 0.05f * ss(4.0f, 0.8f, glm::distance(g.eye(), ruin_.phone)) : 0.0f;
    if (lake_ == Lake::Coming) a.water = 0.55f * ss(0, 4, since_) * (1 - 0.6f * wet);
    if (lake_ == Lake::Going) a.water = since_ < 0 ? 0.4f : 0.7f;
    if (lake_ == Lake::Gone) a.water = 0.20f + 0.55f * ss(-12.0f, 9.0f, at.y);
    if (left_) {
        const float fade = std::exp(-0.9f * std::max(0.0f, sinceStage_ - 3.0f));
        g.fade(fade);
        a.wind *= fade, a.drone *= fade, a.water *= fade;
    }
    g.audio().ambience(a);

    dripIn_ -= dt;
    groanIn_ -= dt;
    if (dripIn_ <= 0) {
        dripIn_ = in ? chance(1.2f, 5) : chance(3, 9);
        const float ang = chance(0, 2 * kPi);
        if (wet < 0.1f) g.audio().playAt(Sound::Drip, vec3(at.x + 3 * std::cos(ang), 0, at.y + 3 * std::sin(ang)), in ? 0.55f : 0.35f, chance(0.8f, 1.25f));
    }
    if (groanIn_ <= 0) {
        groanIn_ = chance(35, 80);
        g.audio().playAt(Sound::Groan, {chance(-20, 20), 8, 60}, high ? 5.0f : 2.6f, high ? chance(0.55f, 0.7f) : chance(0.8f, 1.0f));
    }
}

// ---------------------------------------------------------------- how it looks

void School::light(Game& g, View& v, float dt) {
    const SchoolPlace& p = here();
    const float t = g.clock();
    v.figure = {0, -500, 0};
    v.figureY = -100;
    v.water = lake_ == Lake::Gone || (lake_ == Lake::Going && since_ >= 0) ? P::kFlooded : -400.0f;
    v.fill = fill_;
    v.murk = murk_;
    v.pass = pass_;
    v.wet = p.high() ? 1.0f : fill_ < 900 ? ss(0.4f, -0.4f, fill_ - v.eye.y) : 0.0f;
    v.key = p.high() ? vec3(0.21f, 0.82f, 0.58f) : vec3(0.28f, 0.34f, 0.43f);
    // Nothing down here is as dark as the valley was, or as bright as his flashlight makes it.
    if (p.high()) v.exposure = glm::mix(v.exposure, 1.9f, 0.45f);
    v.steady = vec3(p.high() ? 2.3f + 0.10f * std::sin(t * 0.9f) + 0.06f * std::sin(t * 2.3f + 1) : 1.0f);

    // The flashlight lands on Howard before it lands on the wall.
    const vec3 head(p.seat * vec4(p.eyes - vec3(0, 0.05f, 0.06f), 1)), to = head - v.torchPos;
    const float along = glm::dot(to, v.torchDir);
    const float aside = glm::length(to - v.torchDir * along);
    if (along > 0.2f && along < v.torchHit.distance && aside < 0.17f)
        v.torchHit = {along - 0.12f, v.torchPos + v.torchDir * (along - 0.12f), -v.torchDir, vec3(0.40f, 0.29f, 0.22f)};
    // A face is the palest thing in the room. The eye closes for it, and Walt is not a man to shine a light at tears.
    onHim_ = ease(onHim_, along > 0.2f ? std::min(v.torch, 1.0f) * ss(0.20f + 0.40f * along, 0.10f + 0.12f * along, aside) * ss(4.0f, 1.5f, along) * (1 - std::min(murk_, 1.0f)) : 0.0f, 3.5f, dt);
    lowered_ = ease(lowered_, breaking_ ? 1.0f : 0.0f, 1.6f, dt);
    v.exposure *= 1 - 0.55f * onHim_ * (1 - lowered_);
    if (lowered_ > 0.001f) {
        const float down = ss(0, 1, lowered_);
        v.torchPos = glm::mix(v.torchPos, kPropped, down);
        v.torchDir = glm::normalize(glm::mix(v.torchDir, glm::normalize(head - vec3(0, 0.10f, 0) - kPropped), down));
        v.torch *= 1 - 0.72f * down;
    }

    v.props.clear();
    const auto put = [&](size_t which, const mat4& at) { v.props.push_back({which, at}); };
    const auto turned = [](const mat4& m, float by, vec3 axis) { return glm::rotate(m, by, axis); };
    put(P::Door, turned(p.hinge, p.high() ? 0.0f : 1.85f * door_, {0, 1, 0}));
    if (!talking_) put(P::Receiver, hanging_ ? turned(ruin_.dangling, 0.05f * std::sin(t * 0.9f), {0, 1, 0}) : p.cradle);
    put(P::WatchLid, turned(p.watchHinge, 1.95f * watch_, {0, 0, 1}));
    if (p.high()) {
        for (int k = 0; k < 6; ++k)
            put(k == P::Hale ? P::HaleLid : P::Lid, turned(::place(p.desks[static_cast<size_t>(k)] + vec3(0, P::kLidY, P::kLidZ)), -1.45f * lids_[k] + 0.02f * lids_[k] * std::sin(t * 0.7f + static_cast<float>(k)), {1, 0, 0}));
        for (size_t k = 0; k < 2; ++k) {
            const float a = t * 0.11f + static_cast<float>(k) * 2.1f;
            put(P::Dust + k, glm::translate(mat4(1), vec3(0.16f * std::sin(a), 0.09f * std::sin(a * 1.7f + 1), 0.18f * std::cos(a * 0.8f))));
        }
        for (int k = 0; k < 5; ++k) {  // a fire with all the time in the world
            const float f = static_cast<float>(k), lean = std::sin(t * 0.55f + f * 0.8f);
            mat4 shear(1);
            shear[1][0] = -0.45f + 0.10f * lean;
            shear[1][2] = 0.16f * std::sin(t * 0.41f + f);
            put(P::Flame, ::place({2.722f + 0.006f * static_cast<float>(k % 2), 0.507f, -0.48f + 0.03f * f}) * shear * glm::scale(mat4(1), {0.55f, 0.75f + 0.12f * static_cast<float>(k * 7 % 5) + 0.06f * lean, 0.75f}) * turned(mat4(1), 1.1f * f, {0, 1, 0}));
        }
        if (hatFor_ >= 0) {
            const vec3 rest(glm::clamp(hatFrom_.x + 0.35f, -3.2f, 3.2f), P::kHigh - 0.17f + 0.012f * std::sin(t * 0.6f), glm::clamp(hatFrom_.z - 0.4f, -4.4f, 3.7f));
            const float up = ss(0.0f, 9.0f, hatFor_), roll = 0.5f * std::sin(up * kPi);
            put(P::Hat, ::place(vec3(glm::mix(hatFrom_.x, rest.x, up), glm::mix(hatFrom_.y, rest.y, up), glm::mix(hatFrom_.z, rest.z, up)) + vec3(0.03f * std::sin(t * 0.31f), 0, 0.03f * std::cos(t * 0.27f)), g.clock() * 0.07f, vec3(1), roll, 0.7f * roll));
        }
        if (name_ >= 0) {
            const auto& letters = p.names[static_cast<size_t>(name_)];
            for (size_t k = 0; k < letters_; ++k)
                if (named_ || wiped_ < 3.0f + 0.2f * static_cast<float>(k)) put(letters[k], mat4(1));
            if (chalking_) {
                const auto& ends = p.ends[static_cast<size_t>(name_)];
                const size_t next = std::min(letters_, ends.size() - 1);
                const vec3 a = ends[next > 0 ? next - 1 : 0], b = ends[next];
                const float part = glm::clamp((written_ - 0.6f) / 0.30f - static_cast<float>(letters_) + 1.0f, 0.0f, 1.0f);
                put(P::Chalk, glm::translate(mat4(1), glm::mix(a, b, part) + vec3(0, 0.03f * std::sin(written_ * 37), 0)));
            }
        }
    }

    // Howard.
    const Figure& f = p.people[0];
    Figure::Pose pose = f.still();
    const vec3 aim = turned_ > 0.01f ? glm::mix(vec3(0, 1.40f, 8), gaze_, turned_) : gaze_;
    const vec3 d = glm::transpose(f.bones[static_cast<size_t>(f.bone("head"))].frame) * (gaze_ - p.eyes);
    const float left = glm::clamp(std::atan2(d.x, d.z), -0.85f, 0.85f) * turned_, up = glm::clamp(std::atan2(d.y, glm::length(vec2(d.x, d.z))), -0.25f, 0.35f) * turned_;
    pose.jaw = jaw_ * (0.8f + 0.3f * grief_);
    pose.blink = std::sin(kPi * std::min(blink_ / 0.19f, 1.0f)) + 0.04f * grief_;
    f.face(pose, left, up - 0.05f * grief_, (p.high() ? 0.03f * std::sin(t * 0.21f) : 0.0f) + 0.05f * grief_, aim);
    pose.grief = grief_;
    pose.afloat = p.high() ? 0.42f * ss(0.0f, 10.0f, since_ + (named_ ? 100.0f : 0.0f)) : 0.0f;
    pose.sway = t;
    const auto worn = static_cast<size_t>(f.bone("worn")), given = static_cast<size_t>(f.bone("given"));
    if (give_ >= 0) {
        // Off his neck, across the table, and back to where it was folded.
        const auto hand = static_cast<size_t>(f.bone("hand_r")), elbow = static_cast<size_t>(f.bone("lowerarm_r")), shoulder = static_cast<size_t>(f.bone("upperarm_r"));
        struct Hold { vec3 wrist, fingers, palm, pole; };
        const vec3 a = f.bones[shoulder].at, c = f.bones[hand].at, way = glm::normalize(c - a), out = f.bones[elbow].at - a;
        const Hold rest{c, f.bones[hand].frame[1], f.bones[hand].frame[0], glm::normalize(out - way * glm::dot(out, way))};
        const vec3 key = f.spots.at("key");
        const Hold chest{key + vec3(-0.095f, -0.035f, 0.055f), glm::normalize(vec3(0.88f, 0.35f, -0.30f)), glm::normalize(vec3(-0.25f, 0.0f, -0.95f)), glm::normalize(vec3(-0.8f, -0.5f, 0.25f))};
        const Hold walt{vec3(-0.36f, 1.20f, 0.36f), glm::normalize(vec3(-0.72f, 0.12f, 0.62f)), glm::normalize(vec3(0.62f, -0.12f, 0.75f)), glm::normalize(vec3(-0.6f, -0.75f, -0.1f))};
        const auto blend = [](const Hold& x, const Hold& y, float s) {
            return Hold{glm::mix(x.wrist, y.wrist, s), glm::normalize(glm::mix(x.fingers, y.fingers, s)), glm::normalize(glm::mix(x.palm, y.palm, s)), glm::normalize(glm::mix(x.pole, y.pole, s))};
        };
        Hold h = give_ < 1.05f ? blend(rest, chest, ss(0, 0.9f, give_)) : give_ < 2.6f ? blend(chest, walt, ss(1.1f, 2.2f, give_)) : blend(walt, rest, ss(2.7f, 4.1f, give_));
        h.wrist += vec3(0, 0.05f, 0.05f) * std::sin(kPi * ss(2.7f, 4.1f, give_));
        const float grip = give_ < 2.6f ? ss(0.45f, 0.95f, give_) : 1 - ss(2.5f, 3.6f, give_);
        f.arm(pose, 'r', h.wrist, h.fingers, h.palm, h.pole, grip);
    }
    const bool off = give_ > 0.95f || keyTaken_;
    if (off) pose.bones[worn] = glm::scale(glm::translate(mat4(1), f.bones[worn].at), vec3(0)) * glm::translate(mat4(1), -f.bones[worn].at);
    const mat4 carried = pose.bones[static_cast<size_t>(f.bone("hand_r"))];
    pose.bones[given] = off && !keyTaken_ ? carried : carried * glm::scale(mat4(1), vec3(0));
    v.people.assign(1, {0, p.seat, pose});
}

// ---------------------------------------------------------------- what he reads

void School::card(Ui& ui, const std::string& name, float t) {
    const float cx = ui.width() / 2, lift = (1 - t) * 60;
    ui.panel(Panel::Flat, 0, 0, ui.width(), 1080, {0, 0, 0, 0.55f * t});
    const vec4 blue(0.10f, 0.13f, 0.30f, t);
    const auto written = [&](float size, float step, float x, float y, const std::string& words, float wide, vec4 color) {
        for (const auto& row : ui.wrap(Face::Hand, size, words, wide)) ui.text(Face::Hand, size, x, y, row, color, Ink::Paper), y += step;
        return y;
    };
    if (name == "watch") {
        const float w = 1240, h = w * 900 / 1470, x = cx - w / 2, y = 60 + lift;
        ui.print("assets/people/watch.jpg", x, y, w, h, {1, 1, 1, t}, Print::Thing);
    } else if (name == "daybook") {
        const float w = 940, h = 790, x = cx - w / 2, y = 80 + lift;
        ui.panel(Panel::Flat, x - 14, y - 10, w + 28, h + 22, {0.10f, 0.035f, 0.03f, t});
        ui.panel(Panel::Paper, x, y, w, h, {0.76f, 0.72f, 0.60f, t});
        for (int k = 0; k < 11; ++k) ui.panel(Panel::Flat, x + 40, y + 148 + 58.0f * static_cast<float>(k), w - 80, 1.4f, {0.25f, 0.33f, 0.42f, 0.24f * t});
        ui.text(Face::Hand, 50, x + 54, y + 78, "Seats, fall term", blue, Ink::Paper);
        float ly = y + 140;
        for (const char* row : {"Tom at the front by the stove, where I can reach him. Peter straight behind Tom, and they may kick each other.",
                                "Annie and Joan make up the front row. Annie in the window seat, for her chest.", "William in the middle, at the back.", "The Hale boy wherever is left. He'll only look out."})
            ly = written(50, 58, x + 54, ly, row, w - 110, blue) + 58;
    } else if (name == "card") {
        const float w = 820, h = 540, x = cx - w / 2, y = 190 + lift;
        ui.panel(Panel::Paper, x, y, w, h, {0.80f, 0.75f, 0.60f, t});
        float ly = y + 130;
        for (const char* row : {"One to bring it up.", "Two to send it down.", "Never three.", "Ma says never three."}) ui.text(Face::Hand, 82, x + 70, ly, row, blue, Ink::Paper), ly += 104;
    }
}

void School::ending(Ui& ui, float age) {
    const float in = ss(0.5f, 2.5f, age), cx = ui.width() / 2;
    ui.centered(Face::Type, 24, cx, 230, "What the water was told", alpha(kDim, in));
    float y = 305;
    const auto say = [&](const std::string& s) {
        for (const auto& row : ui.wrap(Face::Hand, 54, s, 1000)) ui.centered(Face::Hand, 54, cx, y, row, alpha(kPale, in)), y += 60;
        y += 28;
    };
    const auto told = [&](const FindingDef& f) {
        std::string s = f.text[0];
        for (size_t k = 0; k < f.gaps.size(); ++k) s += f.gaps[k].options[static_cast<size_t>(f.gaps[k].correct)] + f.text[k + 1];
        say(s);
    };
    if (well_) told(wellhouseScript().finding);
    if (post_) told(postScript().finding);
    say("Helen Pask is dead.");
    ui.centered(Face::Type, 24, cx, 745, "Next: the meetinghouse", alpha(kDim, ss(2, 3.5f, age)));
}
