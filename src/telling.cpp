#include "telling.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include <glm/gtc/matrix_transform.hpp>

#include "game.h"
#include "keepsakes.h"
#include "util.h"

using glm::mat4;
using glm::vec2;
using glm::vec3;
using glm::vec4;

namespace {
constexpr float kPi = 3.14159265f;
constexpr float kThreshold = -0.015f;             // the water, once it has come as far as the door
constexpr float kShown[5] = {2.2f, 7.4f, 13.6f, 18.8f, 27.0f};  // when each of the four things comes up, and the last goes
const vec3 kKneels(0.0f, 0, -1.20f);              // Walt, across the well from the door
const vec2 kGone(0, -500);

float toward(vec2 from, vec2 to) { return std::atan2(to.x - from.x, to.y - from.y); }  // the turn that makes a figure face it
float slowly(float yaw, float to, float t) { return yaw + std::remainder(to - yaw, 2 * kPi) * t; }

}  // namespace

Telling::Telling(World& valley, StreetPlace& street, SchoolPlace& ruin)
    : valley_(valley), street_(street), ruin_(ruin), cleanStreet_(street.ground), streetPillars_(street.pillars.size()), valleyPillars_(valley.pillars.size()) {
    // The gutters run.
    for (int y = 0; y < cleanStreet_.h; ++y)
        for (int x = 0; x < cleanStreet_.w; ++x) {
            const vec2 p = cleanStreet_.lo + (vec2(x, y) + 0.5f) * cleanStreet_.cell();
            const float off = std::abs(std::abs(p.x) - 4.15f - 0.25f * noise3(vec3(p.y * 0.4f, p.x < 0 ? 0 : 5, 1)));
            vec2& at = cleanStreet_.data[static_cast<size_t>(y) * cleanStreet_.w + x];
            at.y = std::max(at.y, ss(0.62f, 0.34f, off));
        }
}

Place& Telling::place() { return where_ == Where::School ? static_cast<Place&>(ruin_) : where_ == Where::Street ? static_cast<Place&>(street_) : valley_; }

void Telling::enter(Game& g) {
    street_.ground = cleanStreet_;
    if (g.renderer()) g.renderer()->groundChanged(street_, false, {0, 0, street_.ground.w, street_.ground.h});
    street_.south = StreetPlace::kSouth;
    ruin_.south = SchoolPlace::kSouth;
    ruin_.open = false;  // it stands open. He isn't going in
    where_ = Where::School;
    act_ = Act::Road;
    since_ = dark_ = lid_ = smear_ = lift_ = brim_ = jaw_ = stillFor_ = out_ = 0;
    step_ = page_ = wrong_ = phase_ = 0;
    unlocked_ = read_ = spoke_ = hinted_ = no_ = beside_ = brink_ = asking_ = nameTold_ = swallowed_ = carrying_ = gone_ = flat_ = siren_ = false;
    for (float& c : clear_) c = 0;
    level_ = World::kFlood;
    canLie_ = !g.meetinghouse().reported();  // that it only knows what it is told
    says_.clear();
    turns_ = {"helen", "edith"};
    if (g.wellhouse().reported()) turns_.push_back("echo-wellhouse");
    if (g.postoffice().reported()) turns_.push_back("echo-post");
    turns_.push_back("echo-school");
    if (g.meetinghouse().reported()) turns_.push_back("echo-meeting");
    turns_.push_back("nancy");
    crowd();
    g.postoffice().emptied();  // the ones who stood in the road have gone to the kerb with the rest
    const vec3 him(ruin_.seat * vec4(ruin_.eyes, 1));
    ruin_.glows = {{him + vec3(0.7f, 0.9f, 1.3f), vec3(0.85f, 1.10f, 1.20f)}};  // what comes in where the roof is off
    g.stand({0.12f, 6.7f});
    g.face(0, -0.05f);
    g.since(-0.8f);
    g.hush(2);
}

std::string Telling::called(Voice who, const std::string& name) const { return who == Voice::Nancy && nameTold_ ? "A girl: " : name; }

bool Telling::held() const {
    switch (act_) {
        case Act::Road: return false;
        case Act::Box: return spoke_;
        case Act::Kept: return step_ == 0 || step_ == 2 || step_ == 4;
        default: return true;
    }
}

// ---------------------------------------------------------------- all of them

void Telling::crowd() {
    crowd_.clear();
    street_.pillars.resize(streetPillars_);
    valley_.pillars.resize(valleyPillars_);
    valley_.pillars.back() = {kGone.x, kGone.y, 0.1f};  // the one that used to stand about down here has gone up to join the rest
    Rng rng(903);
    size_t last = 9, before = 9;
    const auto someone = [&](vec2 at, bool taken) {
        if (taken) return;
        size_t who = last;
        while (who == last || who == before) who = rng.next() % 5;  // no two alike side by side
        before = last, last = who;
        crowd_.push_back({who, at + vec2(rng.range(-0.22f, 0.22f), rng.range(-0.35f, 0.35f))});
        crowd_.back().yaw = toward(crowd_.back().at, {0, where_ == Where::Street ? -40.0f : -30.0f});
        (where_ == Where::Street ? street_.pillars : valley_.pillars).push_back({at.x, at.y, 0.30f});
    };
    if (where_ == Where::School) return;
    if (where_ == Where::Street) {
        for (float z = -32.6f; z < 30; z += 2.45f)
            for (float s : {-1.0f, 1.0f}) someone({s * 2.95f, z}, false);
        return;
    }
    const auto blocked = [&](vec2 p) { return glm::length(p - vec2(2.35f, 6.0f)) < 0.9f; };
    for (float z = -24.6f; z < -8; z += 2.7f)
        for (float s : {-1.0f, 1.0f}) someone({pathX(z) + s * 2.05f, z}, s > 0 && z > -13);
    for (vec2 p : {vec2(8.4f, -7.5f), vec2(8.6f, -3.6f), vec2(8.3f, 0.6f), vec2(8.5f, 4.8f), vec2(-4.9f, 6.8f), vec2(-5.6f, 2.2f)}) someone(p, false);
    for (float z = 7.4f; z < 41; z += 2.6f)
        for (float s : {-1.0f, 1.0f}) {
            const vec2 p(pathX(z) + s * (z < 10 ? 2.6f : 1.85f), z);
            someone(p, blocked(p) || (s > 0 && z < 12));  // he comes round the corner here
        }
}

std::vector<vec2> Telling::spots() const {
    switch (where_) {
        case Where::School: return {{0.5f, 14.2f}};
        case Where::Street: return {{0.7f, -27.0f}, {-0.6f, -18.5f}, {0.5f, -10.0f}, {-0.4f, -1.5f}, {0.8f, 7.0f}, {-0.7f, 15.5f}, {0.2f, 23.5f}, {0.3f, 30.5f}};
        default: return {{0.5f, -18.0f}, {5.9f, -9.0f}, {6.2f, 1.0f}, {4.2f, 8.4f}, {0.0f, 5.6f}};
    }
}

bool Telling::seen(const Game& g, vec2 p, float high) const {
    const Place& here = where_ == Where::Street ? static_cast<const Place&>(street_) : where_ == Where::Valley ? static_cast<const Place&>(valley_) : ruin_;
    const vec3 to = vec3(p.x, here.groundAt(p) + high, p.y) - g.eye();
    if (where_ == Where::Valley && World::indoors(g.eye()) && (to.z < 0 || std::abs(to.x / std::max(to.z, 0.1f)) > 0.45f)) return false;
    return glm::dot(glm::normalize(to), g.forward()) > 0.42f;  // wider than the widest screen
}

// Each time the light loses it, it is farther down the hill.
void Telling::lead(Game& g) {
    if (!smallHere_ || act_ != Act::Road) return;
    const std::vector<vec2> all = spots();
    const float far = glm::distance(g.position(), small_.at);
    const bool looked = seen(g, small_.at, 0.7f);
    if (!looked) small_.yaw = toward(small_.at, g.position());
    if (dark_ > 0 || (looked && far > 5.2f) || far > 11.0f) return;
    if (looked) {  // he has come too near: the flashlight gives out for a moment
        dark_ = darkFor_ = 0.42f;
        g.audio().play(Sound::Tick, 0.5f, 0.7f);
    }
    if (++spot_ >= all.size()) {
        smallHere_ = false;
        return;
    }
    small_.at = all[spot_];
    small_.yaw = toward(small_.at, g.position());
}

void Telling::cross(Game& g, Where to, vec2 at) {
    where_ = to;
    crowd();
    spot_ = 0;
    smallHere_ = true;
    small_.at = spots().front();
    small_.yaw = toward(small_.at, at);
    dark_ = darkFor_ = 0.75f;
    g.stand(at);
    g.audio().play(Sound::Tick, 0.6f, 0.6f);
}

void Telling::people(Game& g, float dt) {
    if (where_ == Where::School) return;
    const vec2 at = g.position();
    for (Someone& s : crowd_) {
        if (carrying_ && s.at.y > 5 && (s.back > 0 || at.y > s.at.y - 0.3f)) {  // he has gone by. This one time, they let him see it
            s.back = std::min(1.0f, s.back + dt / 2.6f);
            if (!s.heard) {
                s.heard = true;
                g.audio().playAt(Sound::Drag, {s.at.x, 0, s.at.y}, 0.5f, chance(0.7f, 0.9f));
            }
        } else if (!seen(g, s.at)) {
            s.yaw = toward(s.at, at);
        }
    }
}

// ---------------------------------------------------------------- on foot

void Telling::step(Game& g, vec2 foot, bool left) {
    const float loud = (0.26f + 0.06f * g.speed()) * (carrying_ ? 1.25f : 1.0f);
    const auto play = [&](Sound s, float gain) { g.audio().play(s, gain * loud * chance(0.8f, 1.05f), chance(0.92f, 1.08f) * (carrying_ ? 0.9f : 1.0f)); };
    if (where_ == Where::School) return play(Sound::StepMud, 1);
    Place& here = place();
    const bool indoors = here.inside(vec3(foot.x, 0, foot.y));
    Heightmap& map = indoors ? here.silt : here.ground;
    float wet = 0;
    if (map.contains(foot)) {
        const vec2 cell = (foot - map.lo) / map.cell();
        const int x = glm::clamp(static_cast<int>(cell.x), 0, map.w - 1), y = glm::clamp(static_cast<int>(cell.y), 0, map.h - 1);
        wet = map.data[static_cast<size_t>(y) * map.w + x].y;
        const glm::ivec4 box = map.boot(foot, g.heading().x, left, indoors ? 0.014f : 0.025f);
        if (g.renderer()) g.renderer()->groundChanged(here, indoors, box);
    }
    const bool pool = !indoors && (wet > 0.9f || (where_ == Where::Valley && here.groundAt(foot) < level_));
    play(pool ? Sound::StepSplash : indoors ? Sound::StepSilt : Sound::StepMud, 1);
}

bool Telling::use(Game& g, const std::string& id) {
    if (id == "box" && where_ == Where::Valley) {
        if (!unlocked_) {
            unlocked_ = true;
            act_ = Act::Box;
            since_ = 0;
            g.audio().playAt(Sound::KeyTurn, valley_.papers, 1.1f);
        } else {
            g.audio().play(Sound::Page, 0.5f, 0.9f);
        }
        page_ = 0;
    }
    if (id == "her" && act_ == Act::Kept) {
        step_ = 2, since_ = 0;
        g.audio().play(Sound::Cloth, 0.7f, 0.8f);
        return true;
    }
    return false;
}

std::string Telling::prompt(const Game& g, const std::string& id) const {
    if (id == "box") return act_ == Act::Road && where_ == Where::Valley ? "Try the key" : act_ == Act::Box ? "Read them again" : "";
    return Chapter::prompt(g, id);
}

void Telling::targets(const Game&, std::vector<Thing>& out) const {
    if (act_ == Act::Kept && step_ == 1) out.push_back({"her", valley_.coat, 0.55f, 2.3f, {}, false, true});
}

std::string Telling::missing(const Game&) const {
    if (act_ == Act::Kept) return step_ == 1 ? "no-coat" : step_ == 3 ? "no-stair" : "";
    if (act_ == Act::Box) return spoke_ ? "no-name" : "";
    return where_ == Where::Valley ? "no-box" : "no-down";
}

void Telling::turnPage(Game& g) {
    ++page_;
    g.audio().play(Sound::Page, 0.6f, chance(0.9f, 1.05f));
}

// ---------------------------------------------------------------- what happens

void Telling::update(Game& g, float dt) {
    since_ += dt;
    dark_ = std::max(0.0f, dark_ - dt);
    lid_ = ease(lid_, unlocked_ ? 1.0f : 0.0f, 2.6f, dt);
    const vec2 at = g.position();

    float open = 0;  // his mouth, once we see that he has one
    if (act_ == Act::Told) open = g.mouth();
    jaw_ = ease(jaw_, std::max(open, 0.0f), 20, dt);

    if (act_ == Act::Road) {
        if (where_ == Where::School && at.y > 14.6f) cross(g, Where::Street, {glm::clamp(at.x, -1.5f, 1.5f), -34.6f});
        else if (where_ == Where::Street && at.y > 28.6f) cross(g, Where::Valley, {glm::clamp(at.x, -0.9f, 0.9f), -25.8f});
        if (where_ == Where::School && small_.at == vec2(0)) small_.at = spots().front();
        lead(g);
    } else if (act_ == Act::Box) {
        if (!read_ && !g.card().empty()) read_ = true;
        if (read_ && !spoke_ && g.card().empty() && !g.looking()) {
            spoke_ = true;
            since_ = 0;
            g.aside("hired");
        } else if (spoke_ && step_ == 0 && !g.speaking() && since_ > 1.5f) {
            step_ = 1;
            stillFor_ = 0;
            g.openBook(true);
        }
        if (step_ == 1 && g.story().stage() == Stage::Reasoning) {
            const bool no = g.speaking() && g.subtitle() == "No.";
            if (no && !no_) ++wrong_;
            no_ = no;
            stillFor_ += dt;
            if (!hinted_ && !g.speaking() && (stillFor_ > 55 || wrong_ >= 2)) hinted_ = true, g.aside("no-name");
        }
        if (g.story().stage() == Stage::Solved) {
            go(Act::Named);
            g.say({});
        }
    }
    people(g, dt);
    const Act now = act_;
    if (now == Act::Named) named(g, dt);
    else if (now == Act::Voices) voices(g, dt);
    else if (now == Act::Last) last(g, dt);
    else if (now == Act::Told) told(g, dt);
    else if (now == Act::Kept) kept(g, dt);
    else if (now == Act::False) lied(g, dt);
    if (&g.chapter() != this) return;

    // The lake is not waiting for him.
    const float want = act_ == Act::Kept && gone_ ? glm::mix(0.02f, 0.24f, ss(6, 38, at.y)) : act_ == Act::Road || act_ == Act::Box ? World::kFlood : kThreshold;
    level_ += glm::clamp(want - level_, -0.02f * dt, 0.02f * dt);
    const float fear = act_ == Act::Named ? 0.0f : act_ == Act::Voices ? 0.55f : act_ == Act::Last ? 0.85f : act_ == Act::Told ? 0.25f : act_ == Act::False ? 0.75f : act_ == Act::Kept ? 0.0f : 0.40f;
    g.dread(fear, dt);
    sounds(g, dt);
}

// One after the other, everything that has not been holding still for him.
void Telling::named(Game& g, float dt) {
    const float before = since_ - dt;
    const auto at = [&](float t) { return before < t && since_ >= t; };
    if (at(0.9f)) g.openBook(false);
    for (int k = 0; k < 4; ++k) {
        if (at(kShown[k])) g.audio().play(k == 0 ? Sound::Cloth : Sound::Page, 0.45f, 0.85f);
        clear_[k] = ss(kShown[k] + 1.4f, kShown[k] + 3.6f, since_);
    }
    if (at(23.2f)) g.aside("remember");
    if (at(kShown[4] - 0.4f)) {
        beside_ = true;
        const vec2 to = -g.position();
        g.face(std::atan2(-to.x, -to.y), -0.62f);  // and when he straightens up, it is the well he is looking at
        const Thing* t = valley_.thing("sweater");
        g.leanOn({"sweater", valley_.sweater + vec3(-0.02f, 0, 0.02f), 0.2f, 2, t->eye, true, true});
        g.audio().play(Sound::Cloth, 0.5f, 0.9f);
    }
    if (at(kShown[4] + 1.6f)) g.aside("worked-out");
    if (since_ > kShown[4] + 3.5f && beside_ && !g.speaking()) {
        beside_ = false;
        g.letGo();
        go(Act::Voices);
        phase_ = 0;
    }
}

void Telling::ask(Game& g, const Choice& tell, const Choice& lie, int first) {
    std::vector<Choice> choices = {tell};
    if (canLie_) choices.push_back(lie);
    g.ask(std::move(choices), first);
    asking_ = true;
}

// It tries them on, one by one. It has only ever had what it was given.
void Telling::voices(Game& g, float dt) {
    const std::string& who = turns_[static_cast<size_t>(step_)];
    const bool asks = who == "helen" || who == "edith";
    const auto next = [&](int phase) { phase_ = phase, since_ = 0; };
    if (smear_ > 0) smear_ = std::max(0.0f, smear_ - dt);
    switch (phase_) {
        case 0:  // a silence, and before the last one a long one
            if (since_ < (who == "nancy" ? 6.0f : step_ == 0 ? 3.0f : 1.6f)) break;
            if (step_ == 0) g.audio().playAt(Sound::Swell, {0, 0.4f, 0}, 0.5f, 0.8f);
            g.aside(who);
            next(1);
            break;
        case 1:
            if (g.speaking()) break;
            if (who == "nancy") return go(Act::Last);
            if (!asks) next(4);
            else {
                if (who == "helen") ask(g, {"Tell it", "Give her the name."}, {"Lie", "There's nobody here."}, -1);
                else ask(g, {"Tell it", "Say what you did."}, {"Lie", "Say that she came with you."}, -1);
                says_ = {who + "-tell", who + "-lie"};
                next(2);
            }
            break;
        case 2:  // there is no button for saying nothing
            if (since_ < 15.0f) break;
            g.withdraw();
            asking_ = false;
            next(4);
            break;
        case 3:
            if (g.speaking()) break;
            if (nameTold_ && who == "helen" && !swallowed_) swallowed_ = true, smear_ = 4.6f, g.audio().playAt(Sound::Gasp, {0, 0.3f, 0}, 0.5f, 0.7f);
            if (smear_ <= 0) next(4);
            break;
        default:
            if (since_ > 1.2f) ++step_, next(0);
    }
}

void Telling::chose(Game& g, int choice) {
    asking_ = false;
    if (act_ == Act::Voices) {
        const std::string& s = says_[static_cast<size_t>(choice)];
        if (s == "helen-tell") nameTold_ = true;
        g.aside(s);
        phase_ = 3, since_ = 0;
        return;
    }
    g.say({});
    go(choice == 0 ? Act::Told : Act::False);
    if (act_ == Act::Told) g.say(script().asides.at("told")), shot_ = Shot::Face, dark_ = darkFor_ = 0.7f;
    else {
        g.aside("got-out");
        brink_ = true;
        side_ = glm::length(g.position()) > 0.2f ? glm::normalize(g.position()) : vec2(0, 1);
        g.leanOn({"well", {0.05f * side_.x, 0.52f, 0.05f * side_.y}, 0.4f, 2, {1.02f * side_.x, 1.42f, 1.02f * side_.y}, true, true});
    }
}

void Telling::last(Game& g, float dt) {
    (void)dt;
    if (step_ == 0 && since_ > 2.4f) {
        g.aside("voice");
        step_ = 1, since_ = 0;
    } else if (step_ == 1) {
        if (!asking_ && since_ > 4.2f) ask(g, {"Tell it everything", ""}, {"Lie", ""}, -1);
        if (asking_ && !g.speaking()) step_ = 2, since_ = 0;  // in the middle of its sentence, and that is the last of it
    } else if (step_ == 2 && since_ > 1.0f) {
        g.aside("pleading");
        step_ = 3, since_ = 0;
    } else if (step_ == 3) {
        g.swell(1 + 1.2f * ss(0, 40, since_));
        const Line* l = g.line();
        if ((l && l->cue == "off" && g.lineAge() > (g.lineLasts() > 0 ? g.lineLasts() : 1.25f)) || !g.speaking()) {
            g.say({});
            g.withdraw();
            asking_ = false;
            g.audio().play(Sound::Click, 0.5f, 0.55f);
            go(Act::Kept);
        }
    }
}

void Telling::leave(Game& g) {
    g.endings().choose(act_);
    g.begin(g.endings());
}

void Telling::told(Game& g, float dt) {
    const float before = since_ - dt;
    const auto at = [&](float t) { return before < t && since_ >= t; };
    const Line* l = g.line();
    const auto cut = [&](Shot to) { shot_ = to, since_ = 0, dark_ = darkFor_ = 0.35f; };
    if (shot_ == Shot::Face && l && l->cue == "page") cut(Shot::Page);
    else if (shot_ == Shot::Page && l && l->cue == "room") cut(Shot::Room);
    else if (shot_ == Shot::Room && !g.speaking() && since_ > 3) {
        cut(Shot::Under);
        where_ = Where::Street;
        crowd();
        g.stand({0.2f, -5.0f});
        for (Someone& s : crowd_) s.yaw = street_.toWell(s.at);
    } else if (shot_ == Shot::Under) {
        if (at(0.6f)) g.audio().play(Sound::Siren, 0.9f);
        if (since_ > 10.5f) {
            cut(Shot::Stands);
            where_ = Where::Valley;
            crowd();
            g.stand({0, 2});
            std::erase_if(crowd_, [](const Someone& s) { return glm::distance(s.at, vec2(-2.7f, 5.3f)) < 3.3f || glm::distance(s.at, vec2(-5.6f, 8.0f)) < 2.6f; });  // he has no neighbors yet
            for (Someone& s : crowd_) s.yaw = toward(s.at, {0, 0});
        }
    } else if (shot_ == Shot::Stands) {
        out_ = ss(6.5f, 9.0f, since_);
        if (since_ > 10.0f) leave(g);
    }
}

void Telling::lied(Game& g, float dt) {
    const float before = since_ - dt;
    const auto at = [&](float t) { return before < t && since_ >= t; };
    if (step_ == 0) {
        brim_ = ss(5.0f, 15.0f, since_);
        if (!g.speaking() && since_ > 15.0f) step_ = 1, since_ = 0, g.audio().playAt(Sound::Groan, {0, 0.3f, 0}, 1.2f, 1.5f);
    } else if (step_ == 1) {
        if (at(5.2f)) g.aside("oh"), step_ = 2, since_ = 0;
    } else if (step_ == 2) {
        if (g.speaking() || since_ < 1) return;
        flat_ = true;
        brink_ = false;
        g.letGo();
        step_ = 3, since_ = 0;
    } else {
        // He turns round.
        const vec3 to = glm::normalize(valley_.coat - vec3(0, 0.1f, 0) - g.eye());
        const vec2 want(std::atan2(-to.x, -to.z), std::asin(to.y)), now = g.heading();
        const float rate = 1 - std::exp(-2.2f * ss(0.3f, 1.4f, since_) * dt);
        g.face(now.x + std::remainder(want.x - now.x, 2 * kPi) * rate, now.y + (want.y - now.y) * rate);
        if (at(3.6f)) g.audio().play(Sound::Siren, 0.75f);
        out_ = ss(8.0f, 10.5f, since_);
        if (since_ > 11.5f) leave(g);
    }
}

void Telling::kept(Game& g, float dt) {
    const float before = since_ - dt;
    const auto at = [&](float t) { return before < t && since_ >= t; };
    if (step_ == 0) {
        if (at(5.6f)) g.caption("(Rain, on the roof.)", 4.0f);
        if (since_ > 8.0f) step_ = 1, since_ = 0;
    } else if (step_ == 2) {
        lift_ = ss(0.2f, 1.2f, since_);
        if (at(1.5f)) g.audio().play(Sound::Cloth, 1.0f, 0.62f);
        if (at(2.7f)) g.audio().play(Sound::Cloth, 0.8f, 0.75f);
        if (at(3.6f)) {
            gone_ = carrying_ = true;
            const vec2 up = glm::normalize(vec2(valley_.coat.x, valley_.coat.z));
            g.stand(up * 1.72f);
            g.face(std::atan2(0.1f + up.x * 1.72f, -(3.2f - up.y * 1.72f)), -0.10f);
            g.audio().play(Sound::StepSilt, 0.5f, 0.85f);
            step_ = 3, since_ = 0;
        }
    } else if (step_ == 3) {
        lift_ = 1 - ss(0.4f, 2.4f, since_);
        const vec2 p = g.position();
        if (!siren_ && p.y > 11.0f) siren_ = true, g.audio().playAt(Sound::Siren, {4, 20, 46}, 5.0f);
        if (p.y > 39.6f) step_ = 4, since_ = 0;
    } else if (step_ == 4) {
        out_ = ss(0.0f, 2.6f, since_);
        if (since_ > 3.6f) leave(g);
    }
}

void Telling::sounds(Game& g, float dt) {
    const vec2 at = g.position();
    const bool valley = where_ == Where::Valley, in = valley && World::indoors(g.eye());
    Ambience a;
    a.rain = in ? 0.16f : 0.40f;
    a.wind = in ? 0.12f : 0.30f;
    a.drone = in ? 0.20f : 0.13f;
    a.water = valley ? (in ? 0.05f : 0.10f + 0.25f * ss(4, 34, at.y)) : 0.16f;
    a.room = in ? 0.8f : 0.0f;
    a.well = valley && in ? 0.35f : valley ? 0.05f : 0.0f;
    if (act_ == Act::Named) a.rain = 0.05f, a.wind = 0.03f, a.drone = 0.02f, a.water = 0, a.well = 0;
    if (act_ == Act::Voices || act_ == Act::Last) a.rain = 0.03f, a.wind = 0.03f, a.drone = 0.26f, a.water = 0.03f, a.well = 0.6f;
    if (act_ == Act::Last && step_ >= 2) a.drone = 0.10f, a.well = 0.40f;
    if (act_ == Act::Told) a.rain = shot_ == Shot::Under || shot_ == Shot::Stands ? 0.25f : 0.02f, a.drone = 0.05f, a.well = shot_ < Shot::Under ? 0.12f : 0.0f, a.water = shot_ == Shot::Under ? 0.6f : 0.05f, a.wind = 0.10f;
    if (act_ == Act::False) a.rain = 0.03f, a.wind = 0, a.drone = 0.18f * (1 - ss(0, 2, step_ >= 3 ? since_ : 0)), a.well = 0.5f * (1 - brim_), a.water = 0.10f * brim_;
    if (act_ == Act::Kept) {
        const float rain = step_ == 0 ? ss(4.4f, 7.5f, since_) : 1.0f;
        a = Ambience{};
        a.rain = (in ? 0.34f : 0.42f) * rain;
        a.wind = (in ? 0.0f : 0.14f) * rain;
        a.water = in ? 0.0f : 0.10f + 0.20f * ss(8, 36, at.y);
        a.room = in ? 0.5f : 0.0f;
    }
    if (out_ > 0) a.rain *= 1 - out_, a.wind *= 1 - out_, a.water *= 1 - out_, a.drone *= 1 - out_, a.well *= 1 - out_;
    g.audio().ambience(a);

    if (act_ != Act::Road && act_ != Act::Box) return;
    if ((dripIn_ -= dt) <= 0) {
        dripIn_ = in ? chance(0.8f, 4.0f) : chance(3, 8);
        const float ang = chance(0, 2 * kPi);
        g.audio().playAt(Sound::Drip, vec3(at.x + 3 * std::cos(ang), 0, at.y + 3 * std::sin(ang)), in ? 0.6f : 0.35f, chance(0.8f, 1.25f));
    }
    if ((groanIn_ -= dt) <= 0) {
        groanIn_ = chance(28, 60);
        g.audio().playAt(Sound::Groan, {chance(-20, 20), 8, valley ? 44 : 96}, 3.0f, chance(0.75f, 1.0f));
    }
}

// ---------------------------------------------------------------- how it looks

void Telling::lit(View& v, vec2 at, float ground, float tall) const {
    const vec2 way = glm::normalize(vec2(v.torchDir.x, v.torchDir.z) + vec2(1e-5f)), to = at - vec2(v.torchPos.x, v.torchPos.z);
    const float along = glm::dot(to, way), off = glm::length(to - way * along), y = v.torchPos.y + v.torchDir.y * along;
    if (along > 0.3f && off < 0.36f && along < v.torchHit.distance && y > ground && y < ground + tall)
        v.torchHit = {along - 0.2f, v.torchPos + v.torchDir * (along - 0.2f), -v.torchDir, vec3(0.09f, 0.08f, 0.06f)};
}

void Telling::standing(View& v, float past) const {
    const bool street = where_ == Where::Street;
    const Place& here = street ? static_cast<const Place&>(street_) : valley_;
    const size_t first = street ? static_cast<size_t>(StreetPlace::OldMan) : static_cast<size_t>(World::OldMan), lighter = street ? StreetPlace::kFarOff : World::kFarOff;
    const auto put = [&](const Someone& s, size_t who, float tall) {
        const float far = glm::distance(s.at, vec2(v.eye.x, v.eye.z));
        if (far > past) return;
        const float ground = here.groundAt(s.at) - 0.03f, yaw = slowly(s.yaw, toward(s.at, {0, street ? StreetPlace::kWellHouse : 0.0f}), ss(0, 1, s.back));
        v.props.push_back({first + who + (far > 7.0f ? lighter : 0), ::place({s.at.x, ground, s.at.y}, yaw)});
        lit(v, s.at, ground, tall);
    };
    for (const Someone& s : crowd_) put(s, s.who, 1.75f);
    if (smallHere_ && act_ == Act::Road && !(dark_ > 0 && dark_ < darkFor_ * 0.4f)) put(small_, 5, 1.15f);
}

// He was the only one who ever minded not knowing where she was, and he has put that down too.
void Telling::howard(View& v, float t) const {
    using P = SchoolPlace;
    const Figure& f = ruin_.people[0];
    Figure::Pose pose = f.still();
    const float beat = std::fmod(t, 7.3f);
    pose.blink = std::sin(kPi * std::min(beat / 0.19f, 1.0f));
    f.face(pose, 0.02f * std::sin(t * 0.23f), 0.02f, 0.02f * std::sin(t * 0.17f), {0.05f * std::sin(t * 0.21f), 1.40f, 8.0f});
    for (const char* key : {"worn", "given"}) {
        const auto b = static_cast<size_t>(f.bone(key));
        pose.bones[b] = glm::translate(mat4(1), f.bones[b].at) * glm::scale(mat4(1), vec3(0)) * glm::translate(mat4(1), -f.bones[b].at);
    }
    v.people.push_back({0, ruin_.seat, pose});
    v.props.push_back({P::Door, glm::rotate(ruin_.hinge, 1.85f, vec3(0, 1, 0))});
    v.props.push_back({P::Receiver, ruin_.dangling});
    v.props.push_back({P::WatchLid, glm::rotate(ruin_.watchHinge, 1.95f, vec3(0, 0, 1))});
    v.props.push_back({P::Pool, mat4(1)});
    const vec3 head(ruin_.seat * vec4(ruin_.eyes, 1));
    lit(v, {head.x, head.z}, 0, 1.4f);
}

// At the curb, telling it.
void Telling::talking(View& v, float t) const {
    const Figure& f = valley_.people[0];
    const vec3 at(kKneels.x, valley_.groundAt({kKneels.x, kKneels.z}) - 0.01f, kKneels.z);
    Figure::Pose pose = f.still();
    const float beat = std::fmod(t, 4.7f);
    pose.blink = std::sin(kPi * std::min(beat / 0.2f, 1.0f));
    pose.jaw = 0.55f * jaw_;
    f.face(pose, 0.10f * std::sin(t * 0.7f), 0.06f + 0.05f * std::sin(t * 0.9f + 1) + 0.10f * jaw_, 0.05f * std::sin(t * 0.5f), {0.25f * std::sin(t * 0.4f), 0.55f, 1.3f});
    v.people.push_back({0, ::place(at), pose});
    const vec3 head = at + f.bones[static_cast<size_t>(f.bone("head"))].at + vec3(0, 0.07f, 0.06f);
    // The flashlight is lying on the far side of the curb, and has been for a while.
    v.torch = 0.21f;
    v.torchPos = {-0.52f, 0.71f, 0.60f};
    v.torchDir = glm::normalize(head - vec3(0.05f, 0.20f, 0) - v.torchPos);
    v.torchHit = {1.9f, head - vec3(0, 0.3f, 0), {0, 0.2f, 1}, vec3(0.16f, 0.13f, 0.11f)};
    v.roll = 0;
    if (shot_ == Shot::Room) {  // from the other side of the coat
        v.eye = glm::mix(vec3(-2.72f, 0.62f, -0.22f), vec3(-2.76f, 0.58f, -0.34f), ss(0, 8, since_));
        v.forward = glm::normalize(head - vec3(0, 0.42f, 0) - v.eye);
        v.fov = 0.95f;
        v.exposure = 2.6f;
    } else {
        v.eye = glm::mix(vec3(0.92f, 1.34f, 0.98f), vec3(0.60f, 1.22f, 0.42f), ss(0, 26, since_));
        v.forward = glm::normalize(head - vec3(0, 0.05f, 0) - v.eye);
        v.fov = 0.62f;
        v.exposure = 1.7f;
    }
}

void Telling::light(Game& g, View& v, float dt) {
    const float t = g.clock();
    v.figure = {0, -500, 0};
    v.figureY = -100;
    v.props.clear();
    v.people.clear();
    v.water = where_ == Where::Valley ? level_ : where_ == Where::Street ? street_.groundAt({0, 24}) - 0.05f : -400.0f;
    v.rain = 0.85f;
    if (out_ > 0) v.fade *= 1 - out_;
    if (lift_ > 0) v.fade *= 1 - lift_;

    if (act_ == Act::Told && (shot_ == Shot::Under || shot_ == Shot::Stands)) {
        v.torch = 0;
        v.torchHit = {};
        v.roll = 0;
        v.exposure = 2.3f;
        v.dawn = 0.30f;
        if (shot_ == Shot::Under) {  // Main Street goes under
            v.eye = {0.35f, street_.groundAt({0.35f, -5.0f}) + 2.20f, -5.0f};
            v.forward = glm::normalize(vec3(-0.02f, -0.20f, 1));
            v.water = glm::mix(street_.groundAt({0, 15}) - 0.1f, v.eye.y - 0.52f, ss(0, 10.5f, since_));
            standing(v, 60);
        } else {
            const vec2 at(-2.7f, 5.3f);
            v.eye = glm::mix(vec3(-5.7f, 1.42f, 8.3f), vec3(-5.3f, 1.40f, 7.7f), ss(0, 9, since_));
            v.forward = glm::normalize(vec3(at.x + 0.55f, 1.20f, at.y) - v.eye);
            v.fov = 0.80f;
            v.water = 0.34f;
            valley_.asFound(v);
            standing(v, 60);
            v.props.push_back({World::Walter, ::place({at.x, valley_.groundAt(at) - 0.03f, at.y}, toward(at, {0, 0}))});
        }
    } else if (where_ == Where::School) {
        v.key = vec3(0.28f, 0.34f, 0.43f);
        howard(v, t);
    } else if (where_ == Where::Street) {
        v.props.push_back({StreetPlace::Receiver, street_.cradle});
        v.props.push_back({StreetPlace::Drawer, glm::translate(street_.drawer, {0, 0, 0.18f})});
        standing(v, 34);
    } else {
        if (gone_ || flat_) {
            v.props.push_back({World::Bare, mat4(1)});
            if (flat_) v.props.push_back({World::Laid, mat4(1)});
        } else {
            v.props.push_back({World::Covered, mat4(1)});
            v.props.push_back({World::Sweater, mat4(1)});
        }
        v.props.push_back({World::BoxLid, glm::rotate(valley_.lidHinge, -1.85f * lid_, vec3(1, 0, 0))});
        if (!unlocked_) v.props.push_back({World::Padlock, valley_.boxAt});
        if (lid_ > 0.03f) v.props.push_back({World::Papers, valley_.boxAt});
        standing(v, 34);
        if (act_ == Act::Told) talking(v, t);
    }

    if (brim_ > 0) {  // it comes up to hear
        const float shake = step_ == 0 ? 0.0f : step_ == 1 ? ss(0.4f, 3.5f, since_) : step_ == 2 ? ss(2.5f, 0.0f, since_) : 0.0f;
        const float tremble = shake * std::abs(std::sin(t * 27) * std::sin(t * 11.3f + 1));
        v.props.push_back({World::Brim, ::place({0, glm::mix(0.38f, 0.605f, brim_) + 0.003f * tremble, 0}, 0.3f * std::sin(t * 0.2f) + 0.05f * shake * std::sin(t * 31), vec3(1, 0.35f + 3.4f * tremble, 1))});
        if (brink_) {
            // For the first time it throws the light back.
            v.torch = 1.0f;
            const vec3 onto(0.12f * side_.x, 0.61f, 0.12f * side_.y);
            v.torchDir = glm::normalize(onto - v.torchPos);
            const float back = (step_ == 1 ? 0.35f + 0.9f * ss(0, 2, since_) : step_ == 2 ? 1.25f : 0.35f) + 1.1f * shake * (0.55f + 0.45f * std::sin(t * 23) * std::sin(t * 7));
            v.torchHit = {1.0f, {0.25f * std::sin(t * 9) * shake, 2.12f, 0.25f * std::cos(t * 7) * shake}, {0, -1, 0}, vec3(0.8f, 0.9f, 1.0f) * back * brim_};
            const float shown = step_ == 1 ? ss(0.6f, 2.6f, since_) : step_ == 2 ? 1.0f : 0.0f, toHim = std::atan2(side_.x, side_.y);
            for (int k = 0; shown > 0 && k < 9; ++k) {  // the lamp in it, broken up by what is going through the water
                const float at = static_cast<float>(k) / 4 - 1, whole = std::sqrt(std::max(0.05f, 1 - at * at)), run = std::sin(t * (5 + 14 * shake) + k * 2.1f);
                const vec3 piece = onto + glm::mat3(::place({}, toHim)) * vec3((0.006f + 0.030f * shake) * run, 0.004f, 0.062f * at + 0.004f * shake * std::sin(t * 17 + k));
                v.props.push_back({World::Shine, ::place(piece, toHim, vec3(0.135f * whole * (0.75f + 0.25f * std::sin(t * 3.1f + k * 1.7f)), 0.3f, 0.0125f * (0.7f + 0.3f * run)) * shown)});
            }
        }
    }
    if (act_ == Act::Kept) {
        v.dawn = glm::mix(0.06f, 0.42f, ss(3, 39, g.position().y));
        if (carrying_) {
            // Both arms are full. The flashlight is in one of his fists, pointing more or less ahead.
            const vec3 ahead = glm::normalize(vec3(v.forward.x, 0, v.forward.z)), side = glm::normalize(glm::cross(ahead, vec3(0, 1, 0)));
            const float sway = std::sin(t * 1.15f);
            v.torchPos = v.eye + ahead * 0.62f - vec3(0, 0.52f, 0) + side * 0.20f;
            v.torchDir = glm::normalize(ahead + vec3(0, -0.13f + 0.012f * sway, 0) - side * 0.06f);
            v.torch *= 0.75f;
            v.torchHit = valley_.cast(v.torchPos, v.torchDir);
            const float yaw = std::atan2(-ahead.x, -ahead.z);
            v.props.push_back({World::Bundle, ::place(v.eye + ahead * 0.50f - vec3(0, 0.40f - 0.006f * sway - 0.012f * std::abs(std::sin(kPi * g.speed() * t * 0.6f)) * std::min(g.speed(), 1.0f), 0), yaw, vec3(1), 0.10f, 0.03f + 0.01f * sway)});
        }
    }
    if (dark_ > 0) {
        const float in = darkFor_ - dark_;
        v.torch *= ss(darkFor_ * 0.62f, darkFor_, in);
        if (darkFor_ > 0.5f) v.fade *= ss(darkFor_ * 0.45f, darkFor_ * 0.95f, in);
    }
    if (act_ == Act::Named && !beside_) v.exposure *= 0.6f;
    if (act_ == Act::Road) v.exposure *= where_ == Where::School ? 1.4f : 1.25f;
    eye_ = v.exposure;
    (void)dt;
}

// ---------------------------------------------------------------- what he reads, and what comes clear

void Telling::overlay(const Game& g, Ui& ui) {
    if (act_ == Act::Named) {
        for (int k = 0; k < 4; ++k) {
            const float t = ss(kShown[k], kShown[k] + 0.6f, since_) * ss(kShown[k + 1], kShown[k + 1] - 0.6f, since_);
            if (t <= 0) continue;
            ui.panel(Panel::Flat, 0, 0, ui.width(), 1080, {0, 0, 0, 0.72f * (k == 3 || k == 0 ? t : 1.0f)});
            const float lift = (1 - t) * 24;
            if (k == 0) keepsakes::tape(ui, lift, t, clear_[0]);
            if (k == 1) keepsakes::letter(ui, lift, t, clear_[1]);
            if (k == 2) keepsakes::drawing(ui, lift, t, clear_[2]);
            if (k == 3) keepsakes::photo(ui, ui.width() / 2 - 286, 96 + lift, 780, t, clear_[3]);
        }
        if (beside_) keepsakes::photo(ui, ui.width() / 2 - 640, 300, 520, ss(kShown[4] + 0.3f, kShown[4] + 1.3f, since_), 1);
    }
    if (smear_ > 0) {  // it has it now
        const float t = ss(4.6f, 4.1f, smear_) * ss(0, 0.5f, smear_);
        ui.panel(Panel::Flat, 0, 0, ui.width(), 1080, {0, 0, 0, 0.72f * t});
        keepsakes::tape(ui, 0, t, ss(1.8f, 3.4f, smear_));
    }
    if (act_ == Act::Told && shot_ == Shot::Page) {
        const float in = ss(0.15f, 0.8f, since_), cx = ui.width() / 2, x = cx - 720, y = 90, w = 860, h = 860;
        ui.panel(Panel::Flat, 0, 0, ui.width(), 1080, {0, 0, 0, 1});
        ui.panel(Panel::Paper, x, y, w, h, {0.52f, 0.485f, 0.40f, in});
        for (int k = 0; k < 14; ++k) ui.panel(Panel::Flat, x + 60, y + 148 + 50.0f * static_cast<float>(k), w - 110, 1.4f, {0.25f, 0.33f, 0.42f, 0.22f * in});
        const char* const rows[] = {"November 1957", "Pask, H. Harken dam.", "A child. Pask put his own coat over her.", "Blue child's sweater, Orlon. A new one.", "One sandal, left foot.", "She came in by the overflow, alone.", "Her name is Nancy."};
        for (int k = 0; k < 7; ++k) {  // from the bottom up
            const float gone = ss(0, 1.8f, since_ - 1.6f - 1.05f * static_cast<float>(6 - k));
            const float size = k == 0 ? 62.0f : k == 6 ? 60.0f : 47.0f, ry = k == 0 ? y + 86 : k == 6 ? y + 700 : y + 90 + 100.0f * static_cast<float>(k);
            if (gone < 1) ui.text(Face::Hand, size, x + 76, ry, rows[k], alpha(kInk, in), Ink::Paper, gone);
        }
        keepsakes::photo(ui, cx + 250, 250, 560, in, 1 - ss(2.5f, 9.0f, since_));
    }
    (void)g;
}

void Telling::card(Ui& ui, const std::string& name, float t) {
    if (name != "papers") return;
    const float cx = ui.width() / 2, lift = (1 - t) * 60;
    ui.panel(Panel::Flat, 0, 0, ui.width(), 1080, {0, 0, 0, 0.60f * t});
    const vec4 ink(0.09f, 0.08f, 0.07f, t), blue(0.10f, 0.13f, 0.30f, t);
    const auto rows = [&](Face f, float size, float step, float x, float y, const std::string& words, float wide, vec4 color) {
        for (const auto& row : ui.wrap(f, size, words, wide)) ui.text(f, size, x, y, row, color, Ink::Paper), y += step;
        return y;
    };
    if (page_ == 0) {  // cut out with nail scissors
        const float w = 720, h = 640, x = cx - w / 2, y = 150 + lift;
        ui.panel(Panel::Paper, x, y, w, h, {0.64f, 0.58f, 0.43f, t});
        ui.text(Face::Serif, 23, x + 48, y + 56, "MONDAY, AUGUST 27, 1956", ink, Ink::Paper);
        ui.panel(Panel::Flat, x + 48, y + 70, w - 96, 2, alpha(ink, 0.7f * t));
        ui.text(Face::Serif, 66, x + 46, y + 144, "GIRL, 7, MISSING", ink, Ink::Paper);
        ui.text(Face::Serif, 66, x + 46, y + 214, "AT DROWNED TOWN", ink, Ink::Paper);
        ui.panel(Panel::Flat, x + 48, y + 240, w - 96, 1.4f, alpha(ink, 0.6f * t));
        float ly = rows(Face::Serif, 35, 46, x + 50, y + 296, "Police yesterday searched the exposed ruins at Harken Reservoir for a seven-year-old last seen Saturday afternoon. Her father, a Boston police detective, was found at first light beside the old well house.", w - 100, ink);
        // The caption under a picture somebody else has cut away.
        ui.panel(Panel::Flat, x + 50, ly - 4, w - 100, 1.4f, alpha(ink, 0.5f * t));
        ui.text(Face::Serif, 32, x + 50, ly + 50, "The missing girl,", ink, Ink::Paper);
        const float nx = x + 50 + ui.measure(Face::Serif, 32, "The missing girl, ") + 6;
        ui.smeared(Face::Serif, 32, nx, ly + 50, "Nancy", ink);
        ui.text(Face::Serif, 32, nx + ui.measure(Face::Serif, 32, "Nancy ") + 14, ly + 50, "Dunning", ink, Ink::Paper);
    } else if (page_ == 1) {
        const float w = 1000, h = 900, x = cx - w / 2, y = 50 + lift;
        ui.panel(Panel::Paper, x, y, w, h, {0.72f, 0.70f, 0.60f, t});
        ui.text(Face::Type, 27, x + 60, y + 70, "HARKEN DAM   INCIDENTS", ink, Ink::Paper);
        ui.text(Face::Type, 27, x + w - 60 - ui.measure(Face::Type, 27, "Sunday, August 26, 1956"), y + 70, "Sunday, August 26, 1956", ink, Ink::Paper);
        ui.panel(Panel::Flat, x + 60, y + 88, w - 120, 2, alpha(ink, 0.7f * t));
        for (int k = 0; k < 11; ++k) ui.panel(Panel::Flat, x + 60, y + 162 + 66.0f * static_cast<float>(k), w - 120, 1.2f, {0.25f, 0.33f, 0.42f, 0.22f * t});
        float ly = y + 153;
        for (const char* row : {"5.10am. Father located, sitting on the ground against the well house wall. Dry eyes, polite. Asked him for a description of the child. He said, What child? Asked was he not Detective Dunning. He said yes. Asked again. He said he was sorry, there must be some mistake, he had no children.",
                                "Door sealed, lead intact, not opened. Small overflow opening, part silted, too tight for a man. To be looked at when the light's better.", "9pm. Rain at last. Water rising. Search called off the town."})
            ly = rows(Face::Hand, 55, 66, x + 66, ly, row, w - 136, ink);
    } else {
        const float w = 900, h = 900, x = cx - w / 2, y = 50 + lift;
        ui.panel(Panel::Paper, x, y, w, h, {0.76f, 0.73f, 0.64f, t});
        ui.text(Face::Hand, 50, x + w - 230, y + 80, "Tuesday", blue, Ink::Paper);
        float ly = y + 156;
        for (const char* row : {"It's the Dunning girl. I was on the search. I looked up her father in the directory and had the telephone in my hand, and I thought, what do I say to him? He's the same as Earl. He's the same as all of them. People have been telling him for a year, and he can't hear it. It's a shame about him.",
                                "Eighteen months I've looked, and she's the first one I ever found. I'll leave it for the police in the morning. Go and sit with the little one a while first."})
            ly = rows(Face::Hand, 57, 67, x + 66, ly, row, w - 130, blue) + 26;
    }
}
