#include "meetinghouse.h"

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
using P = MeetingPlace;

namespace {
constexpr float kPi = 3.14159265f, kTop = 11.0f, kBottom = -3.2f;                 // where the lake starts and stops, coming down
constexpr float kComing = 8.5f, kThins = 5.5f, kGoing = 3.2f, kLifts = 6.0f;      // seconds
constexpr float kWaits = 3.0f;                                                    // from the last pull until it is counted
const vec3 kAtRope(0.92f, 1.60f, 4.92f), kUpRope(0.86f, 2.45f, 4.25f);
const vec3 kTied(-0.75f, 1.02f, -4.06f), kUnderBeam(-0.60f, 4.42f, -1.50f);       // the chest, afloat
// Both hands, as they are written. Three pages.
const char* const kKeepers[3][4] = {
    {"It is not in the well. The well is only where it is nearest.", "The valley is not where it lives. The valley is what it hears with.", "", ""},
    {"It takes what it is told. A man that tells it his grief goes home without it. So they came, and I don't blame them. After the war they came every week.",
     "But it calls. If there's one you miss, it will get their voice off somebody, and it will call you down in it. It has never once called a person that missed nobody.", "", ""},
    {"So this is what we've settled with the Commission. Boston will have its lake, and it will lie on that ear like a hand. They'll put the rest up on the ridge. I said it was too near and they said it was paid for.",
     "So we'll go down the last night and tell it the town. Every house, every name. Then there's none of us left that would ever come back to look.",
     "Somebody has to stay to see the door leaded. It'll be me.", "E.H."}};
}  // namespace

Meetinghouse::Meetinghouse(MeetingPlace& hollow, MeetingPlace& meeting) : hollow_(hollow), meeting_(meeting), cleanGround_(hollow.ground), cleanSilt_(hollow.silt) {}

void Meetinghouse::enter(Game& g) {
    hollow_.ground = cleanGround_;
    hollow_.silt = cleanSilt_;
    if (g.renderer()) {
        g.renderer()->groundChanged(hollow_, false, {0, 0, hollow_.ground.w, hollow_.ground.h});
        if (hollow_.silt.w) g.renderer()->groundChanged(hollow_, true, {0, 0, hollow_.silt.w, hollow_.silt.h});
    }
    lake_ = Lake::Away;
    since_ = 100, fill_ = 1000, murk_ = 0, pass_ = 100, passIn_ = 30;
    holding_ = rung_ = slack_ = turned_ = false;
    pulls_ = times_ = 0;
    sincePull_ = 100, swing_ = quiet_ = slackFor_ = used_ = 0;
    rope_ = {};
    bar_ = true;
    pulp_ = book_ = up_ = knocked_ = taut_ = reading_ = false;
    barOut_ = lid_ = 0;
    page_ = 0;
    looks_.clear();
    for (const P::Seat& s : hollow_.seats) looks_.push_back({0, 0, s.tilt});
    sat_ = taken_ = false;
    ringing_ = onCall_ = reported_ = left_ = false;
    sinceStage_ = ringIn_ = notYetIn_ = 0;
    lastStage_ = Stage::Searching;
    well_ = g.wellhouse().reported();
    post_ = g.postoffice().reported();
    g.hush(2.2f);
}

bool Meetinghouse::seen(const Game& g, const char* id) const { return g.story().examined(id); }

void Meetinghouse::step(Game& g, vec2 foot, bool left) {
    const float loud = 0.26f + 0.06f * g.speed();
    const auto play = [&](Sound s, float gain, float pitch = 1) { g.audio().play(s, gain * loud * chance(0.8f, 1.05f), pitch * chance(0.92f, 1.08f)); };
    const bool in = hollow_.inside(vec3(foot.x, 0, foot.y)), pool = in && hollow_.groundAt(foot) < -0.1f;
    const bool porch = std::abs(foot.x) < P::kPorchHalf && foot.y > P::kFront && foot.y < P::kPorch;
    if (here().high()) return play(in || porch ? Sound::StepWood : Sound::StepStone, in || porch ? 1.1f : 1.25f, 0.72f);
    if (pool) return play(Sound::StepStone, 1.1f, 0.9f);
    if (in && hollow_.silt.w && hollow_.silt.contains(foot) && hollow_.silt.height(foot) > 0.004f) {
        const glm::ivec4 box = hollow_.silt.boot(foot, g.heading().x, left, 0.012f);
        if (g.renderer()) g.renderer()->groundChanged(hollow_, true, box);
        return play(Sound::StepSilt, 1);
    }
    if (in || porch) return play(Sound::StepWood, 1);
    Heightmap& map = hollow_.ground;
    float wet = 0;
    if (map.contains(foot)) {
        const vec2 cell = (foot - map.lo) / map.cell();
        const int x = glm::clamp(static_cast<int>(cell.x), 0, map.w - 1), y = glm::clamp(static_cast<int>(cell.y), 0, map.h - 1);
        wet = map.data[static_cast<size_t>(y) * map.w + x].y;
        const glm::ivec4 box = map.boot(foot, g.heading().x, left, 0.024f);
        if (g.renderer()) g.renderer()->groundChanged(hollow_, false, box);
    }
    play(wet > 0.9f ? Sound::StepSplash : Sound::StepMud, 1);
}

// ---------------------------------------------------------------- what he can lay his hands on

void Meetinghouse::targets(const Game& g, std::vector<Thing>& out) const {
    const bool high = here().high(), still = settled();
    if (still || slack_) out.push_back({slack_ ? "slack" : "rope", {P::kRope.x, 1.45f, P::kRope.z}, 0.42f, 1.7f, {}, false, true});
    if (ringing_ || g.story().stage() < Stage::Solved) out.push_back({ringing_ ? "phone" : "set", hollow_.phone, 0.34f, 1.9f, {}, false, false});
    if (high) {
        out.push_back({"lamp", meeting_.hale + vec3(-1.8f, 0.3f, 0), 3.0f, 60, {}, false, false});
        if (!up_ || bar_) return;
        const vec3 at = vec3(afloat(since_) * vec4(0, P::kChestH, 0, 1));
        if (rope_.tied()) out.push_back({"book", at, 0.42f, 2.1f, at + vec3(0.10f, 0.60f, 0.62f), true, true});
        else out.push_back({"loose", at, 0.70f, 8, {}, false, true});
        return;
    }
    if (taken_) out.push_back({"taken", hollow_.small.at + vec3(0, 0.80f, 0), 0.42f, 2.2f, {}, false, true});
    if (!rope_.his && !rope_.chest && !rope_.ring) out.push_back({"coil", {1.20f, 0.50f, -1.12f}, 0.30f, 1.9f, {}, false, true});
    const vec3 lid = P::kChest + vec3(0, P::kChestH, 0), over = lid + vec3(0.16f, 0.86f, 0.78f);
    if (bar_) out.push_back({seen(g, "chest") ? "bar" : "chest", lid, 0.40f, 1.9f, over, !seen(g, "chest"), true});
    else if (!pulp_ && !(rope_.his && !rope_.chest)) out.push_back({"pulp", lid, 0.40f, 1.9f, over, true, true});
    else if (!rope_.chest && (rope_.his || rope_.ring)) out.push_back({"hook-chest", lid, 0.40f, 1.9f, {}, false, true});
    else if (!pulp_) out.push_back({"pulp", lid, 0.40f, 1.9f, over, true, true});
}

std::string Meetinghouse::prompt(const Game& g, const std::string& id) const {
    if (id == "phone") return "Answer the telephone";
    if (id == "ring" && !here().high() && !rope_.ring && (rope_.his || rope_.chest)) return rope_.chest ? "Hook the other end to the ring" : "Hook the rope to the ring";
    if (id == "sit" && (taken_ || here().high())) return "";
    if (id == "book" && book_) return "Read it again";
    if (id == "figures" && turned_) return g.story().find("turned")->prompt;
    return Chapter::prompt(g, id);
}

bool Meetinghouse::use(Game& g, const std::string& id) {
    if (id == "rope") {
        take(g);
        return true;
    }
    if (id == "phone") {
        ringing_ = false;
        onCall_ = true;
        g.audio().stop(Sound::Ring);
        g.audio().play(Sound::PickUp, 0.8f);
        g.say(g.story().pickUp());
        g.hush(1.8f);
        return true;
    }
    if (id == "sit") {
        if (taken_ || here().high()) return true;
        g.audio().playAt(Sound::Creak, {-1.12f, 0.5f, P::kLastRow}, 0.7f);
        g.say(g.story().examine(id));
        g.leanOn({id, {0.1f, 1.25f, -6.0f}, 0.4f, 2, {-1.12f, 1.17f, P::kLastRow + 0.02f}, true, true});
        sat_ = true;
        return true;
    }
    if (id == "figures" && turned_) {
        g.show("turned");
        return true;
    }
    if (id == "coil") {
        rope_.his = true;
        g.audio().play(Sound::Cloth, 0.9f, 0.8f);
    }
    if (id == "ring" && !here().high() && !rope_.ring && (rope_.his || rope_.chest)) {
        rope_.ring = true;
        if (rope_.chest) rope_.his = false;
        g.audio().playAt(Sound::Metal, P::kRing, 0.5f, 1.5f);
        g.show("hook-ring");
        return true;
    }
    if (id == "hook-chest") {
        rope_.chest = true;
        if (rope_.ring) rope_.his = false;
        g.audio().playAt(Sound::Metal, P::kChest, 0.5f, 1.35f);
    }
    if (id == "bar") {
        bar_ = false;
        g.audio().playAt(Sound::Metal, P::kChest, 0.9f, 0.6f);
        g.audio().playAt(Sound::Drag, P::kChest, 0.8f, 1.5f);
    }
    if (id == "pulp" && !pulp_) {
        pulp_ = true;
        g.audio().playAt(Sound::Lid, P::kChest, 0.8f, 0.7f);
    }
    if (id == "book") {
        page_ = 0;
        reading_ = true;
        g.audio().play(Sound::Lid, 0.6f, 0.75f);
        g.audio().play(Sound::Page, 1.1f, 0.7f);
        if (!book_) g.jot("A key, out of the same chest: the Hale place. Top of the road.");
        book_ = true;
    }
    return false;
}

std::string Meetinghouse::missing(const Game& g) const {
    const Stage stage = g.story().stage();
    if (stage == Stage::Ringing) return "no-answer";
    if (stage == Stage::Called) return here().high() ? "no-hale" : "no-lamp";
    if (stage != Stage::Searching) return "";
    if (here().high()) return bar_ ? "no-down-bar" : rope_.tied() ? "no-book" : "no-down";
    if (!seen(g, "chest")) return "no-chest";
    if (bar_) return "no-bar";
    if (rope_.tied()) return "no-up";
    if (rope_.his || rope_.chest || rope_.ring) return "no-ring";
    return times_ == 0 ? "no-water" : "no-coil";
}

void Meetinghouse::chose(Game& g, int choice) {
    const CallChoice& c = g.story().choose(choice);
    reported_ = c.reports;
    g.say(c.lines);
}

void Meetinghouse::turnPage(Game& g) {
    ++page_;
    g.audio().play(Sound::Page, 0.8f, chance(0.85f, 1.0f));
}

// ---------------------------------------------------------------- the bell

void Meetinghouse::take(Game& g) {
    holding_ = true;
    pulls_ = 0;
    sincePull_ = 0;
    g.face(0, -0.05f);  // so that the pews are what he sees when he looks down again
    g.leanOn({"rope", kUpRope, 0.4f, 2, kAtRope, true, true});
    g.audio().play(Sound::Rope, 0.7f, chance(0.95f, 1.05f));
    if (!seen(g, "rope")) g.say(g.story().examine("rope"));
    else g.say({});
}

void Meetinghouse::letGo(Game& g) {
    holding_ = false;
    g.letGo();
}

std::string Meetinghouse::hint() const { return slack_ || pulls_ >= 3 ? "" : "E   Pull     S   Let go"; }

void Meetinghouse::hands(Game& g, const Input& in) {
    if (slack_) return;
    if ((in.use || in.click) && (canPull() || pulls_ == 0)) pull(g);
    else if (in.back || in.down || in.move.y < -0.3f) {
        if (pulls_ == 0 || sincePull_ > 1.0f) letGo(g);
    }
}

void Meetinghouse::pull(Game& g) {
    ++pulls_;
    sincePull_ = 0;
    rung_ = false;
    g.say({});
    if (pulls_ < 3) {
        g.audio().play(Sound::Rope, 0.8f, chance(0.85f, 0.95f));
        return;
    }
    // Never three.
    slack_ = true;
    slackFor_ = 0;
    quiet_ = 1;
}

void Meetinghouse::bell(Game& g, float dt) {
    sincePull_ += dt;
    swing_ = pulls_ > 0 && !slack_ ? 0.62f * std::exp(-0.28f * sincePull_) * std::sin(2.6f * std::max(0.0f, sincePull_ - 0.25f)) : ease(swing_, 0, 3, dt);
    if (pulls_ > 0 && pulls_ < 3 && !rung_ && sincePull_ > 0.55f) {
        rung_ = true;
        g.audio().playAt(Sound::Church, P::kBell, here().high() ? 8.0f : 7.0f, here().high() ? 0.86f : 1.0f);
        g.caption(pulls_ == 1 ? "(The bell rings. It takes a long time to stop.)" : "(The bell rings again.)", 3.0f);
        g.flicker(0.5f);
    }
    if (slack_) {
        slackFor_ += dt;
        if (holding_ && slackFor_ > 3.4f) {
            // They all look round while he has his eyes on the rope.
            if (!here().high()) {
                for (size_t k = 0; k < looks_.size(); ++k) meetEye(g, k);
            }
            turned_ = true;
            pulls_ = 0;
            letGo(g);
            g.audio().playAt(Sound::Creak, {0, 0.6f, 0}, 1.1f, 0.8f);
        }
        // It takes itself up again when nobody is looking.
        const bool away = glm::dot(glm::normalize(vec3(P::kRope.x, 1.5f, P::kRope.z) - g.eye()), g.forward()) < 0.2f;
        if (!holding_ && (slackFor_ > 40 || (slackFor_ > 13 && away))) {
            slack_ = false;
            g.audio().playAt(Sound::Rope, {P::kRope.x, 4, P::kRope.z}, 1.0f, 0.8f);
        }
    }
    if (pulls_ > 0 && !slack_ && sincePull_ > kWaits) {
        const int count = std::exchange(pulls_, 0);
        if (holding_) letGo(g);
        if (count == 1 && lake_ == Lake::Away) lake_ = Lake::Coming, since_ = 0, ++times_, g.say(times_ == 1 ? script().asides.at("rising") : std::vector<Line>{});
        else if (count == 2 && lake_ == Lake::Here) lake_ = Lake::Going, since_ = -kGoing, ++times_, g.audio().play(Sound::Swell, 0.6f, 0.8f);
        else g.say(script().asides.at(count == 1 ? "up-already" : "down-already"));
    }
    quiet_ = ease(quiet_, slack_ && slackFor_ < 5.0f ? 1.0f : 0.0f, slack_ && slackFor_ < 5.0f ? 9.0f : 0.5f, dt);
}

// ---------------------------------------------------------------- the water

void Meetinghouse::water(Game& g, float dt) {
    since_ += dt;
    const vec2 at = g.position();
    if (lake_ == Lake::Coming) {
        if (since_ > 0.5f && since_ - dt <= 0.5f) g.audio().play(Sound::Swell, 0.7f, 0.7f);
        fill_ = glm::mix(kTop, kBottom, std::pow(glm::clamp(since_ / (kComing - 0.8f), 0.0f, 1.0f), 0.85f));
        murk_ = 1.7f * ss(kComing - 2.8f, kComing, since_);
        if (since_ > kComing) {
            lake_ = Lake::Here;
            since_ = 0;
            fill_ = 1000;
            passIn_ = 35;
            up_ = knocked_ = taut_ = false;
            lid_ = 0;
            pulp_ = false;
            // Anybody still down in the pool is carried out of it.
            if (hollow_.inside({at.x, 0, at.y}) && hollow_.groundAt(at) < -0.05f) g.stand({0.4f, P::kPoolFront + 0.75f});
        }
    } else if (lake_ == Lake::Here) {
        murk_ = 1.7f * (1 - ss(0.0f, kThins, since_));
        if (since_ > 1.2f && since_ - dt <= 1.2f && times_ < 2) g.audio().play(Sound::Gasp, 0.6f), g.caption("(He breathes in.)", 3.0f);
        passIn_ -= dt;
        if (passIn_ <= 0 && pass_ > 90) pass_ = -17, g.audio().play(Sound::Groan, 0.8f, 0.55f);
        if (pass_ < 90) {
            pass_ += 1.9f * dt;
            if (pass_ > 17) pass_ = 100, passIn_ = chance(50, 90);
        }
    } else if (lake_ == Lake::Going) {
        if (since_ < 0) murk_ = 1.7f * ss(-1.8f, -0.1f, since_);
        else {
            pass_ = 100;
            murk_ = 1.7f * (1 - ss(0.0f, 3.0f, since_));
            fill_ = glm::mix(kBottom, kTop + 2, ss(0.4f, kLifts, since_));
            if (since_ - dt < 0) lid_ = 0;
            if (since_ > kLifts) lake_ = Lake::Away, since_ = 0, fill_ = 1000, murk_ = 0;
        }
    }
}

// What it does, afloat. Tied, it stops where the rope stops it.
mat4 Meetinghouse::afloat(float t) const {
    const vec3 from = P::kChest * vec3(1, 0, 1) + vec3(0, -0.60f, 0);
    const float bob = 0.035f * std::sin(t * 0.9f) + 0.015f * std::sin(t * 1.7f + 1);
    if (rope_.tied()) {
        const float s = ss(2.5f, 6.5f, t);
        return ::place(glm::mix(from, kTied, vec3(s * s, s, s * s)) + vec3(0.02f * std::sin(t * 0.6f), bob * s, 0.02f * std::cos(t * 0.5f)), 0.15f * s + 0.03f * std::sin(t * 0.4f), vec3(1), 0.04f * s + 0.02f * std::sin(t * 0.8f), -0.03f * s + 0.02f * std::sin(t * 0.7f + 2));
    }
    const float s = ss(2.5f, 7.5f, t), over = ss(0.35f, 1.0f, s), bump = std::max(0.0f, std::sin((t - 7.3f) * 0.62f));
    const vec3 at(glm::mix(from.x, kUnderBeam.x, over), glm::mix(from.y, kUnderBeam.y, s) - (t > 7.3f ? 0.05f * (1 - bump) : 0.0f), glm::mix(from.z, kUnderBeam.z, over));
    return ::place(at, 0.4f * over + 0.10f * std::sin(t * 0.21f), vec3(1), 0.05f + 0.10f * (1 - over) * s + 0.02f * std::sin(t * 0.8f), 0.08f + 0.02f * std::sin(t * 0.6f));
}

void Meetinghouse::chest(Game& g, float dt) {
    barOut_ = ease(barOut_, bar_ ? 0.0f : 1.0f, 2.2f, dt);
    const bool high = here().high();
    lid_ = ease(lid_, high ? (book_ && lake_ == Lake::Here && up_ ? 1.0f : 0.0f) : pulp_ ? 1.0f : 0.0f, 3.0f, dt);
    if (lake_ != Lake::Here || bar_) return;
    if (!up_ && since_ > 2.6f) {
        up_ = true;
        g.audio().playAt(Sound::Knock, {P::kChest.x, 0, P::kChest.z}, 1.4f, 0.7f);
        g.audio().playAt(Sound::Groan, {P::kChest.x, 0, P::kChest.z}, 0.9f, 1.3f);
    }
    if (rope_.tied()) {
        if (!taut_ && since_ > 6.2f) {
            taut_ = true;
            g.audio().playAt(Sound::Rope, kTied, 1.8f, 0.7f);
            g.aside("up-it-comes");
        }
        return;
    }
    if (!knocked_ && since_ > 7.4f) {
        knocked_ = true;
        g.audio().playAt(Sound::Knock, kUnderBeam, 3.0f);
        g.caption("(Something knocks against the rafters.)", 3.5f);
        g.aside("off-it-goes");
    }
    // And again, every time it comes up under the beam.
    if (knocked_ && std::sin((since_ - 7.3f) * 0.62f) >= 0.96f && std::sin((since_ - dt - 7.3f) * 0.62f) < 0.96f) g.audio().playAt(Sound::Knock, kUnderBeam, 1.3f, chance(0.9f, 1.1f));
}

// ---------------------------------------------------------------- who comes

vec3 Meetinghouse::headOf(const P::Seat& s) const { return s.at + vec3(0, (s.kind == 6 ? 0.92f : 1.16f) * s.size, 0); }

void Meetinghouse::meetEye(const Game& g, size_t who) {
    const P::Seat& s = hollow_.seats[who];
    const vec3 l = vec3(glm::inverse(::place(s.at, kPi + s.turn, vec3(s.size))) * vec4(g.eye(), 1));
    const float high = headOf(s).y;
    looks_[who] = {glm::clamp(std::atan2(l.x, l.z), -2.6f, 2.6f), glm::clamp(std::atan2(l.y - high, glm::length(vec2(l.x, l.z))), -0.5f, 0.6f), 0.10f * s.tilt};
}

void Meetinghouse::pews(Game& g, float) {
    if (here().high()) return;
    const auto watched = [&](vec3 p) {
        const vec3 to = p - g.eye();
        return glm::dot(glm::normalize(to), g.forward()) > 0.52f;
    };
    // They never move while he is looking.
    if (turned_ && !holding_)
        for (size_t k = 0; k < looks_.size(); ++k)
            if (!watched(headOf(hollow_.seats[k]))) meetEye(g, k);
    if (sat_ && !taken_ && times_ > 1 && !g.looking() && !watched(headOf(hollow_.small)) && glm::distance(g.eye(), headOf(hollow_.small)) > 1.6f) taken_ = true;
}

// ---------------------------------------------------------------- what happens

void Meetinghouse::update(Game& g, float dt) {
    const Stage stage = g.story().stage();
    if (stage != lastStage_) lastStage_ = stage, sinceStage_ = 0;
    sinceStage_ += dt;
    ringIn_ -= dt;
    notYetIn_ -= dt;
    bell(g, dt);
    water(g, dt);
    chest(g, dt);
    pews(g, dt);
    // He shuts the book, and then he says it.
    if (reading_ && !g.looking()) {
        reading_ = false;
        if (stage == Stage::Solved) g.aside("deaf");
    }
    telephone(g, dt);

    // Up the hill, to the one lamp. It is only there while the water is.
    const vec2 at = g.position();
    if (at.y < -26.0f && stage != Stage::Left && notYetIn_ <= 0 && !g.speaking()) {
        if (stage == Stage::Called && here().high()) {
            if (at.y < P::kNorth + 3.0f && g.story().leave()) g.say(script().leaving);
        } else {
            g.notYet();
            notYetIn_ = 14;
        }
    }
    left_ = stage == Stage::Left;
    if (left_ && sinceStage_ > 7.0f && !g.speaking()) {
        g.end();
        return;
    }
    if (g.story().findingState() == FindingState::Told && g.bookOpen()) g.fadeInk(dt / 6.0f);
    const float want = quiet_ > 0.5f ? 0.8f : turned_ && !here().high() ? 0.55f : onCall_ ? 0.4f : pass_ < 90 ? 0.6f : ringing_ ? 0.3f : 0.22f;
    g.dread(want, dt);
    sounds(g, dt);
}

void Meetinghouse::telephone(Game& g, float) {
    const Stage stage = g.story().stage();
    if (stage == Stage::Solved && !reading_ && !g.speaking() && !g.looking() && sinceStage_ > 5) {
        g.story().ring();
        ringing_ = true;
        ringIn_ = 0;
    }
    if (ringing_ && ringIn_ <= 0) {
        g.audio().playAt(Sound::Ring, hollow_.phone, 1.1f, here().high() ? 0.86f : 0.93f);
        if (!g.speaking()) g.caption("(A telephone is ringing in the porch.)", 4.0f);
        ringIn_ = 4.4f;
    }
    if (!onCall_) return;
    // The wait, and what comes after it.
    if (const Line* l = g.line(); l && l->cue == "wire" && g.lineAge() < 0.1f) g.flicker(1.2f);
    if (g.speaking() || g.choosing()) return;
    if (stage == Stage::OnCall) {
        std::vector<Choice> asked;
        const FindingDef& f = script().finding;
        for (const CallChoice& c : script().call.choices) asked.push_back({c.label, c.reports ? "\"" + f.text[0] + "\"" : ""});
        g.ask(std::move(asked));
        return;
    }
    onCall_ = false;
    g.audio().play(Sound::HangUp, 0.7f);
    if (reported_) g.jot(script().call.note);
}

void Meetinghouse::sounds(Game& g, float dt) {
    const vec2 at = g.position();
    const bool in = hollow_.inside(g.eye()), high = here().high();
    const float eye = g.eye().y;
    const float wet = high ? 1.0f : lake_ == Lake::Coming ? ss(eye + 1.2f, eye - 0.4f, fill_) : lake_ == Lake::Going ? 1 - ss(eye - 0.4f, eye + 1.2f, fill_) : 0.0f;
    Ambience a;
    a.wind = (in ? 0.24f : 0.36f) * (1 - wet);
    a.drone = (in ? 0.16f : 0.12f) + 0.16f * g.dread() + 0.10f * wet;
    a.room = in ? 0.45f : 0.0f;
    a.under = wet;
    a.line = onCall_ ? 0.13f : 0.0f;
    if (lake_ == Lake::Coming) a.water = 0.60f * ss(0, 3, since_) * (1 - 0.6f * wet);
    if (lake_ == Lake::Going) a.water = since_ < 0 ? 0.4f : 0.7f * (1 - ss(3.0f, kLifts, since_));
    const float loud = 1 - quiet_;
    a.wind *= loud, a.drone *= loud, a.water *= loud;
    if (left_) {
        const float fade = std::exp(-0.9f * std::max(0.0f, sinceStage_ - 3.0f));
        g.fade(fade);
        a.wind *= fade, a.drone *= fade, a.water *= fade;
    }
    g.audio().ambience(a);

    dripIn_ -= dt;
    groanIn_ -= dt;
    if (quiet_ > 0.1f) return;
    if (dripIn_ <= 0) {
        dripIn_ = in ? chance(1.5f, 6) : chance(3, 9);
        const float ang = chance(0, 2 * kPi);
        if (wet < 0.1f) g.audio().playAt(Sound::Drip, vec3(at.x + 3 * std::cos(ang), 0, at.y + 3 * std::sin(ang)), in ? 0.5f : 0.35f, chance(0.8f, 1.25f));
    }
    if (groanIn_ <= 0) {
        groanIn_ = chance(25, 60);
        if (in && !high) g.audio().playAt(Sound::Creak, {chance(-3, 3), 0.6f, chance(-2, 3)}, 0.6f, chance(0.7f, 1.0f));
        else g.audio().playAt(Sound::Groan, {chance(-20, 20), 8, 60}, high ? 5.0f : 2.6f, high ? chance(0.55f, 0.7f) : chance(0.8f, 1.0f));
    }
}

// ---------------------------------------------------------------- how it looks

void Meetinghouse::light(Game& g, View& v, float dt) {
    const P& p = here();
    const float t = g.clock();
    const bool high = p.high();
    v.figure = {0, -500, 0};
    v.figureY = -100;
    v.water = -400.0f;
    v.fill = fill_;
    v.murk = murk_;
    v.pass = pass_;
    v.wet = high ? 1.0f : fill_ < 900 ? ss(0.4f, -0.4f, fill_ - v.eye.y) : 0.0f;
    v.key = high ? vec3(0.21f, 0.82f, 0.58f) : vec3(0.28f, 0.34f, 0.43f);
    // Indoors in the ruin his eyes get used to the dark, as far as they go.
    used_ = ease(used_, !high && hollow_.inside(v.eye) ? 1.0f : 0.0f, 0.8f, dt);
    v.exposure *= 1 + 0.65f * used_;
    if (high) v.exposure = glm::mix(v.exposure, 1.9f, 0.45f);
    v.steady = vec3(high ? 2.3f + 0.10f * std::sin(t * 0.9f) + 0.06f * std::sin(t * 2.3f + 1) : 1.0f);
    if (holding_) {  // the weight of it
        const float down = pulls_ > 0 ? ss(0.0f, 0.45f, sincePull_) * ss(1.5f, 0.6f, sincePull_) : 0.0f;
        v.eye.y -= (slack_ ? 0.16f * ss(0, 0.3f, sincePull_) : 0.10f * down);
        v.torch *= 1 - 0.35f * quiet_;
    }

    v.props.clear();
    v.people.clear();
    const auto put = [&](size_t which, const mat4& at) {
        if (!p.props[which].i.empty()) v.props.push_back({which, at});
    };
    put(P::Bell, ::place(P::kBell, 0, vec3(1), swing_));
    const float hauled = pulls_ > 0 && !slack_ ? 0.34f * ss(0.0f, 0.45f, sincePull_) * ss(1.6f, 0.6f, sincePull_) : 0.0f;
    put(slack_ ? P::SlackRope : P::BellRope, ::place({P::kRope.x + 0.01f * std::sin(t * 0.7f), -hauled, P::kRope.z}));
    if (!onCall_) put(P::Receiver, p.cradle);

    if (high) {
        for (size_t k = 0; k < 2; ++k) {
            const float a = t * 0.11f + static_cast<float>(k) * 2.1f;
            put(P::Dust + k, glm::translate(mat4(1), vec3(0.16f * std::sin(a), 0.09f * std::sin(a * 1.7f + 1), 0.18f * std::cos(a * 0.8f))));
        }
        if (rope_.ring && !rope_.chest) put(P::FromRing, mat4(1));
        if (bar_) return;
        // On its way down it goes the way it came.
        const float when = lake_ == Lake::Going ? glm::mix(8.5f, 2.5f, ss(-kGoing, -0.3f, since_)) : since_;
        if (when < 2.5f) return;
        const mat4 at = afloat(when);
        put(P::Chest, at);
        put(P::ChestLid, at * ::place({0, P::kChestH, -P::kChestD / 2}, 0, vec3(1), -1.9f * lid_));
        if (lid_ > 0.01f) put(P::Papers, at * ::place({0, 0.022f, 0}));
        const vec3 a(at * vec4(P::kHandle, 1));
        if (rope_.tied()) {
            const vec3 b = P::kRing + vec3(0, 0.05f, 0.10f);
            const float length = glm::distance(a, b);
            const vec3 d = (b - a) / length, x = glm::normalize(glm::cross(d, vec3(0, 0, 1))), z = glm::cross(x, d);
            put(P::Line, mat4(vec4(x, 0), vec4(d * length, 0), vec4(z, 0), vec4(a, 1)));
        } else if (rope_.chest) {
            put(P::Trail, ::place(a, 0.3f * std::sin(t * 0.2f)));
        }
        return;
    }

    // At the bottom of the pool.
    const mat4 at = ::place(P::kChest);
    put(P::Chest, at);
    put(P::ChestLid, at * ::place({0, P::kChestH, -P::kChestD / 2}, 0, vec3(1), -1.9f * lid_));
    if (lid_ > 0.01f) put(P::Pulp, at * ::place({0, 0.022f, 0}));
    const vec3 across = P::kChest + vec3(0, P::kChestH + 0.055f, 0), aside(P::kPool1 - 0.62f, P::kDeep + 0.035f, P::kPoolFront - 0.13f);
    const float o = ss(0.0f, 1.0f, barOut_), first = std::min(1.0f, 2 * o), then = std::max(0.0f, 2 * o - 1);
    put(P::Bar, ::place(glm::mix(across + vec3(1.05f * first, 0, 0), aside, then)));
    if (rope_.tied()) put(P::Moored, mat4(1));
    else if (rope_.chest) put(P::FromChest, mat4(1));
    else if (rope_.ring) put(P::FromRing, mat4(1));
    else if (!rope_.his) put(P::Coil, ::place({1.2f, 0.462f, -1.12f}));

    const auto sit = [&](const P::Seat& s, const Look& l) {
        const size_t k = s.kind + (glm::distance(vec2(s.at.x, s.at.z), vec2(v.eye.x, v.eye.z)) > 4.2f ? 1 : 0);
        Figure::Pose pose = p.people[k].still();
        p.people[k].round(pose, l.left, l.up, l.tilt);
        v.people.push_back({k, ::place(s.at, kPi + s.turn, vec3(s.size)), pose});
    };
    for (size_t k = 0; k < looks_.size(); ++k) sit(p.seats[k], looks_[k]);
    if (taken_) sit(p.small, {0, 0, p.small.tilt});
}

// ---------------------------------------------------------------- what he reads

void Meetinghouse::card(Ui& ui, const std::string&, float t) {
    const float cx = ui.width() / 2, lift = (1 - t) * 60;
    ui.panel(Panel::Flat, 0, 0, ui.width(), 1080, {0, 0, 0, 0.55f * t});
    const float w = 980, h = 830, x = cx - w / 2, y = 60 + lift;
    ui.panel(Panel::Flat, x - 14, y - 10, w + 28, h + 22, {0.06f, 0.035f, 0.025f, t});
    ui.panel(Panel::Paper, x, y, w, h, {0.72f, 0.64f, 0.48f, t});
    ui.panel(Panel::Flat, page_ % 2 ? x + w - 3 : x, y, 3, h, {0.10f, 0.05f, 0.03f, 0.5f * t});
    // Her grandmother wrote larger, and pressed harder.
    const bool old = page_ == 0;
    const float size = old ? 70.0f : 54.0f, step = old ? 84.0f : 61.0f;
    const vec4 ink = old ? vec4(0.24f, 0.13f, 0.06f, 0.92f * t) : vec4(0.08f, 0.09f, 0.16f, t);
    float ly = y + (old ? 190.0f : 98.0f);
    for (const char* row : kKeepers[page_]) {
        if (!*row) continue;
        const std::string s = row;
        if (s == "E.H.") ui.text(Face::Hand, size * 1.3f, x + w - 210, ly + 6, s, ink, Ink::Paper);
        else
            for (const auto& line : ui.wrap(Face::Hand, size, s, w - 150)) ui.text(Face::Hand, size, x + 76, ly, line, ink, Ink::Paper), ly += step;
        ly += step * 0.55f;
    }
}

void Meetinghouse::ending(Ui& ui, float age) {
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
    if (reported_) all.push_back(told(script().finding));
    ui.centered(Face::Type, 24, cx, 190, "What the water was told", alpha(kDim, in));
    float y = 262;
    for (const std::string& s : all) {
        for (const auto& row : ui.wrap(Face::Hand, 50, s, 1000)) ui.centered(Face::Hand, 50, cx, y, row, alpha(kPale, in)), y += 54;
        y += 26;
    }
    ui.centered(Face::Type, 24, cx, 745, "Next: the Hale place", alpha(kDim, ss(2, 3.5f, age)));
}
