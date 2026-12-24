#include "postoffice.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include <glm/gtc/matrix_transform.hpp>

#include "game.h"
#include "util.h"

using glm::mat4;
using glm::vec2;
using glm::vec3;
using glm::vec4;
using P = StreetPlace;

namespace {
constexpr float kTau = 6.28318531f;
constexpr float kPool = -4.27f, kHeldBack = -3.55f, kFlooded = -2.95f;  // how high the water lies
constexpr float kSlide = 0.33f;                                        // how far the drawer comes out
constexpr float kTipped = -0.16f;                                      // the wheels, toward somebody who looks down on them
const vec2 kAway(1000, 1000);
const vec2 kLast(1.35f, -17.0f);  // at the back
const vec3 kRegister(-0.14f, -0.068f, -0.20f), kKey(0.09f, -0.068f, -0.24f);
}  // namespace

PostOffice::PostOffice(StreetPlace& place)
    : place_(place), cleanGround_(place.ground), cleanSilt_(place.silt), things_(place.things.size()), pillars_(place.pillars.size()) {
    place_.pillars.resize(pillars_ + place_.stands.size() + place_.crowd.size() + 1, vec3(kAway, 0));
}

void PostOffice::emptied() {
    const size_t mine = place_.stands.size() + place_.crowd.size() + 1;
    for (size_t k = pillars_; k < pillars_ + mine && k < place_.pillars.size(); ++k) place_.pillars[k] = vec3(kAway, 0);
}

void PostOffice::enter(Game& g) {
    place_.pillars.resize(pillars_ + place_.stands.size() + place_.crowd.size() + 1, vec3(kAway, 0));  // whoever else stood here has gone
    place_.ground = cleanGround_;
    place_.silt = cleanSilt_;
    if (g.renderer()) {
        g.renderer()->groundChanged(place_, false, {0, 0, place_.ground.w, place_.ground.h});
        g.renderer()->groundChanged(place_, true, {0, 0, place_.silt.w, place_.silt.h});
    }
    place_.south = P::kSouth;
    place_.things.resize(things_);
    addThing("cashdrawer", inDrawer({0, 0.022f, 0}), 0.16f, 1.7f, inDrawer({0, 0.15f, 0.25f}), true);

    figures_.clear();
    for (const P::Stand& s : place_.stands) figures_.push_back({s.who, Step, {s.step.x, s.high, s.step.y}, place_.toWell(s.step) + s.turn});
    for (size_t k = 0; k < place_.crowd.size() + 1; ++k) {
        const size_t who[] = {P::Tall, P::OldMan, P::OldWoman};
        figures_.push_back({k == place_.crowd.size() ? static_cast<size_t>(P::Small) : who[k % 3], Step, vec3(kAway.x, 0, kAway.y), 0, false});
    }
    for (size_t k = 0; k < figures_.size(); ++k) place_.pillars[pillars_ + k] = figures_[k].here ? vec3(figures_[k].at.x, figures_[k].at.z, 0.34f) : vec3(kAway, 0);

    small_ = kAway;
    before_ = g.page(g.wellhouse());
    for (int k = 0; k < 5; ++k) turns_[k] = 0, shown_[k] = 0;
    at_ = tries_ = crept_ = 0;
    drawer_ = rattle_ = 0;
    level_ = kPool;
    dialing_ = open_ = keyTaken_ = onCall_ = left_ = entered_ = faced_ = noticed_ = roadSeen_ = floodSeen_ = page_ = dragged_ = false;
    sinceStage_ = ringIn_ = notYetIn_ = creepIn_ = 0;
    lastStage_ = Stage::Searching;
    g.hush(2.2f);
}

vec3 PostOffice::inDrawer(vec3 p) const { return vec3(place_.drawer * vec4(p, 1)); }

void PostOffice::addThing(const char* id, vec3 at, float size, float reach, vec3 eye, bool lean) {
    place_.things.push_back({id, at, size, reach, eye, lean, true});
}
void PostOffice::dropThing(const char* id) {
    std::erase_if(place_.things, [&](const Thing& t) { return t.id == id; });
}

// ---------------------------------------------------------------- on foot

void PostOffice::step(Game& g, vec2 foot, bool left) {
    const bool indoors = place_.inside(vec3(foot.x, 0, foot.y));
    const float loud = 0.26f + 0.06f * g.speed();
    const auto play = [&](Sound s, float gain) { g.audio().play(s, gain * loud * chance(0.8f, 1.05f), chance(0.92f, 1.08f)); };
    if (indoors) {
        if (place_.silt.height(foot) < 0.006f) return play(Sound::StepWood, 0.9f);
        const glm::ivec4 box = place_.silt.boot(foot, g.heading().x, left, 0.012f);
        if (g.renderer()) g.renderer()->groundChanged(place_, true, box);
        return play(Sound::StepSilt, 1);
    }
    if (foot.x < P::kX1 + P::kWall + 1.05f && std::abs(foot.y - P::kDoorZ) < 0.95f) return play(Sound::StepStone, 0.9f);
    float wet = 0;
    Heightmap& map = place_.ground;
    if (map.contains(foot)) {
        const vec2 cell = (foot - map.lo) / map.cell();
        const int x = glm::clamp(static_cast<int>(cell.x), 0, map.w - 1), y = glm::clamp(static_cast<int>(cell.y), 0, map.h - 1);
        wet = map.data[static_cast<size_t>(y) * map.w + x].y;
        const glm::ivec4 box = map.boot(foot, g.heading().x, left, 0.024f);
        if (g.renderer()) g.renderer()->groundChanged(place_, false, box);
    }
    play(wet > 0.9f || place_.groundAt(foot) < level_ ? Sound::StepSplash : Sound::StepMud, 1);
}

// ---------------------------------------------------------------- the drawer

bool PostOffice::use(Game& g, const std::string& id) {
    if (id == "cashdrawer") dialing_ = true;
    if (id == "letter" || id == "note" || id == "register" || id == "tally") g.audio().play(Sound::Page, 0.5f, 0.9f);
    if (id == "schoolkey") {
        keyTaken_ = true;
        g.audio().play(Sound::Keys, 0.5f, 0.8f);
        g.remark(g.story().examine(id));
        dropThing("schoolkey");
        return true;
    }
    if (id == "nohouse") g.audio().play(Sound::KeyStuck, 0.5f, 0.8f);
    if (id != "phone" || g.story().stage() != Stage::Ringing) return false;
    g.audio().stop(Sound::Ring);
    g.audio().play(Sound::PickUp, 0.8f);
    g.say(g.story().pickUp());
    g.hush(1.6f);
    g.letGo();
    onCall_ = true;
    return true;
}

std::string PostOffice::prompt(const Game& g, const std::string& id) const {
    const bool behind = g.eye().x < P::kCounter0;
    if ((id == "counter" && behind) || (id == "cashdrawer" && !behind)) return "";  // one is for customers, the other is under the counter
    return id == "phone" && g.story().stage() == Stage::Ringing ? "Answer the telephone" : Chapter::prompt(g, id);
}

std::string PostOffice::hint() const { return open_ ? "" : "A D  choose a wheel     W S  turn it     E  try the drawer     Tab  notebook     Esc  leave it"; }

void PostOffice::hands(Game& g, const Input& in) {
    if (open_) return;
    if (in.back) {
        dialing_ = false;
        g.letGo();
        return;
    }
    if (g.lean() < 0.6f) return;
    const auto click = [&] { g.audio().play(Sound::Dial, 0.5f, chance(0.94f, 1.06f)); };
    if (in.left) at_ = (at_ + 4) % 5;
    if (in.right) at_ = (at_ + 1) % 5;
    if (in.up) ++turns_[at_], click();
    if (in.down) --turns_[at_], click();
    if (in.number > 0) {
        int by = in.number - wheel(at_);
        by -= by > 5 ? 10 : by < -5 ? -10 : 0;  // the short way round
        turns_[at_] += by;
        if (by) click();
        at_ = std::min(at_ + 1, 4);
    }
    if (in.use || in.click) tryDrawer(g);
}

void PostOffice::tryDrawer(Game& g) {
    int set[5];
    for (int k = 0; k < 5; ++k) set[k] = wheel(k);
    if (std::equal(set, set + 5, drawerNumber().begin())) {
        open_ = true;
        dialing_ = false;
        g.letGo();  // he makes room for it, and looks at what is in it
        g.lookAt(inDrawer(vec3(0, 0, kSlide) + 0.5f * (kRegister + kKey)));
        g.say({});
        g.audio().play(Sound::Dial, 0.8f, 0.7f);
        g.audio().play(Sound::Drawer, 0.8f, 1.1f);
        g.audio().play(Sound::ShopBell, 0.35f, 1.7f);
        return;
    }
    rattle_ = 1;
    g.audio().play(Sound::KeyStuck, 0.6f, 1.2f);
    const int theirs[] = {7, 8, 9, 8, 9};
    const Story& s = g.story();
    if (std::equal(set, set + 5, theirs)) {
        g.say(script().asides.at("commission"));
    } else if (++tries_ % 3 == 2) {
        g.say(script().asides.at(toOpenIt(s)));
    }
}

// What he has not read yet of the three things it takes.
const char* PostOffice::toOpenIt(const Story& s) const { return !s.examined("note") ? "no-note" : !s.examined("route") ? "no-route" : !s.examined("tally") ? "no-tally" : "no-luck"; }

std::string PostOffice::missing(const Game& g) const {
    const Story& s = g.story();
    if (!entered_) return "no-post";
    if (s.stage() == Stage::Called) return keyTaken_ ? "no-school" : "key-first";
    if (s.stage() != Stage::Searching) return "";
    if (open_) return s.examined("register") ? "no-tally" : "no-book";
    return s.examined("cashdrawer") ? toOpenIt(s) : "no-register";
}

void PostOffice::overlay(const Game& g, Ui& ui) {
    if (!dialing_ || open_ || g.lean() < 0.9f) return;
    const vec3 c = place_.wheel[at_];
    const vec2 a = g.onScreen(inDrawer(c + vec3(-0.011f, 0.024f, 0.02f)), ui.width()), b = g.onScreen(inDrawer(c + vec3(0.011f, -0.024f, 0.02f)), ui.width());
    const float left = std::min(a.x, b.x), wide = std::abs(b.x - a.x), beat = 0.7f + 0.3f * std::sin(g.clock() * 4);
    for (float y : {a.y - 12, b.y + 9}) ui.panel(Panel::Flat, left, y, wide, 3, alpha(kPale, 0.85f * beat));
}

// ---------------------------------------------------------------- the ones in the street

bool PostOffice::seen(const Game& g, vec2 p) const {
    const vec3 to = vec3(p.x, place_.groundAt(p) + 1.1f, p.y) - g.eye();
    if (place_.inside(g.eye())) {  // only what the door and the window show
        const float t = (P::kX1 - g.eye().x) / std::max(to.x, 0.01f), z = g.eye().z + to.z * t;
        if (to.x < 0.1f || (std::abs(z - P::kDoorZ) > P::kDoorHalf + 0.4f && (z < -13.0f || z > -10.8f))) return false;
    }
    return glm::dot(glm::normalize(to), g.forward()) > 0.42f;  // wider than the widest screen
}

// One of them goes somewhere else, if nobody is looking. It leaves a mark, and now and then a sound.
bool PostOffice::move(Game& g, size_t k, vec2 to, float width, float loud, float pitch) {
    Figure& f = figures_[k];
    const vec2 from = f.here ? vec2(f.at.x, f.at.z) : to + vec2(to.x < 0 ? -1.6f : 1.6f, 0.5f);
    if (glm::distance(g.position(), to) < 1.6f || seen(g, to) || (f.here && seen(g, from))) return false;
    if (f.here) g.renderer() ? g.renderer()->groundChanged(place_, false, place_.drag(from, to, width)) : void(place_.drag(from, to, width));
    f.here = true;
    f.at = {to.x, place_.groundAt(to) - 0.03f, to.y};
    f.yaw = place_.toWell(to);
    f.seenSince = false;
    place_.pillars[pillars_ + k] = vec3(to, k + 1 == figures_.size() ? 0.26f : 0.34f);
    if (loud > 0) g.audio().playAt(Sound::Drag, f.at + vec3(0, 0.2f, 0), loud, pitch);
    return true;
}

void PostOffice::people(Game& g, float dt) {
    const vec2 at = g.position();
    const Stage stage = g.story().stage();
    const bool out = stage == Stage::OnCall || stage == Stage::Called || stage == Stage::Left;
    const size_t steps = place_.stands.size(), last = figures_.size() - 1;
    creepIn_ -= dt;

    for (size_t k = 0; k < steps; ++k) {
        const P::Stand& s = place_.stands[k];
        Figure& f = figures_[k];
        // He has gone by, and it has come a yard after him.
        if (f.spot == Step && at.y < s.step.y - 2.6f && creepIn_ <= 0 && move(g, k, s.out, 0.26f, 0.9f, chance(0.9f, 1.1f))) {
            f.spot = Out;
            f.yaw += s.turn;
            creepIn_ = 5;
        }
        // The one in the bowling shirt does not wait for the telephone.
        const bool early = s.who == P::Bowler && g.story().examined("register") && place_.inside(g.eye());
        if (f.spot != Road && (out || early) && !roadSeen_ && move(g, k, s.road, 0.26f, early ? 0.8f : 0.0f, 0.9f)) f.spot = Road, f.yaw += s.turn;
    }
    if (out && !roadSeen_) {
        for (size_t k = 0; k < place_.crowd.size(); ++k)
            if (!figures_[steps + k].here) {
                const vec3 c = place_.crowd[k];
                if (move(g, steps + k, {c.x, c.y}, 0.26f, 0, 1)) figures_[steps + k].yaw += c.z;
            }
        if (!figures_[last].here && move(g, last, kLast, 0.18f, 0, 1)) small_ = kLast;
    }

    for (size_t k = 0; k <= last; ++k) {
        Figure& f = figures_[k];
        if (!f.here || f.seenSince) continue;
        const vec3 to = f.at + vec3(0, 1.2f, 0) - g.eye();
        const float far = glm::length(to);
        const bool plain = far < 13 && glm::dot(to / far, g.forward()) > 0.87f && seen(g, {f.at.x, f.at.z}) && !g.bookOpen() && !g.looking();
        if (!plain) continue;
        f.seenSince = true;
        if (!noticed_ && !out && f.spot == Out) {
            noticed_ = true;
            g.aside("moved");
        }
    }
    // The first look outside, once they have come.
    if (stage == Stage::Called && !roadSeen_ && !place_.inside(vec3(at.x + 0.5f, 0, at.y)) && figures_[last].here && !page_) {
        int there = 0;
        for (size_t k = 0; k < last; ++k) there += figures_[k].here && figures_[k].seenSince && figures_[k].spot != Out;
        if (there > 0) {
            roadSeen_ = true;
            g.audio().play(Sound::Swell, 0.7f);
            g.aside("road");
        }
    }
    // The small one is not looking at the well house. And it keeps up.
    if (roadSeen_ && figures_[last].seenSince && !seen(g, small_)) {
        Figure& f = figures_[last];
        f.yaw = std::atan2(at.x - small_.x, at.y - small_.y);
        if (crept_ == 0 || at.y < small_.y - 7.5f) {
            const vec2 to(0.4f + 0.5f * std::sin(static_cast<float>(crept_) * 2.1f), at.y + 5.2f);
            if (at.y > small_.y - 7.5f) ++crept_;
            else if (move(g, last, to, 0.18f, 0.5f, 1.35f)) {
                ++crept_;
                small_ = to;
                f.yaw = std::atan2(at.x - to.x, at.y - to.y);
            }
        }
    }
}

void PostOffice::targets(const Game&, std::vector<Thing>& out) const {
    const size_t steps = place_.stands.size();
    for (size_t k = 0; k < figures_.size(); ++k) {
        const Figure& f = figures_[k];
        if (!f.here || (k >= steps && k + 1 < figures_.size())) continue;
        const bool small = k + 1 == figures_.size();
        const char* id = small ? "small" : place_.stands[k].id;
        if (f.who == P::Wife) {
            const mat4 at = ::place(f.at, f.yaw);
            const vec3 ring(at * vec4(place_.ring, 1));
            out.push_back({id, ring, 0.35f, 2.3f, ring + vec3(at * vec4(0.05f, 0.11f, 0.27f, 0)), true, false});
        } else {
            out.push_back({id, f.at + vec3(0, small ? 0.8f : 1.2f, 0), small ? 0.45f : 0.6f, 2.4f, {}, false, false});
        }
    }
}

// ---------------------------------------------------------------- what happens

void PostOffice::chose(Game& g, int choice) {
    const CallChoice& c = g.story().choose(choice);
    g.say(c.lines);
    note_ = c.note;
    level_ = c.reports ? kFlooded : kHeldBack;
    // Where it comes over his knees.
    place_.south = P::kNorth;
    while (place_.south < P::kSouth && place_.groundAt({0, place_.south}) > level_ - 0.42f) place_.south += 0.1f;
}

void PostOffice::update(Game& g, float dt) {
    const Stage stage = g.story().stage();
    const vec2 at = g.position();
    if (stage != lastStage_) lastStage_ = stage, sinceStage_ = 0;
    sinceStage_ += dt;
    ringIn_ -= dt;
    notYetIn_ -= dt;
    rattle_ = std::max(0.0f, rattle_ - dt * 3.5f);
    for (int k = 0; k < 5; ++k) shown_[k] = ease(shown_[k], static_cast<float>(turns_[k]), 16, dt);

    if (open_ && drawer_ < 1) {
        drawer_ = std::min(1.0f, drawer_ + dt / 0.9f);
        if (drawer_ >= 1) {
            dialing_ = false;
            g.letGo();
            dropThing("cashdrawer");
            const vec3 out(0, 0, kSlide);
            addThing("register", inDrawer(out + kRegister), 0.13f, 1.7f, inDrawer(out + kRegister + vec3(0.02f, 0.40f, 0.16f)), true);
            addThing("schoolkey", inDrawer(out + kKey), 0.10f, 1.7f, {}, false);
        }
    }
    if (!faced_ && at.y < 14.5f && !g.speaking()) faced_ = true, g.aside("facing");
    if (!entered_ && place_.inside(vec3(at.x + 0.7f, 0, at.y))) entered_ = true, g.aside("inside");
    people(g, dt);

    if (stage == Stage::Solved) {
        if (sinceStage_ > 1.6f) g.openBook(false);
        // Something out in the road, when Walt has finished talking. Then nothing at all, then the bell.
        if (g.speaking()) sinceStage_ = std::min(sinceStage_, 2.0f);
        else if (sinceStage_ < 100) {
            sinceStage_ = 100;
            dragged_ = false;
        } else if (!dragged_ && sinceStage_ > 101.6f) {
            dragged_ = true;
            const vec3 road(-0.5f, 0, -13.0f), to = road - g.eye();
            const float far = glm::length(to);
            g.audio().playAt(Sound::Drag, g.eye() + to / far * std::min(far, 3.0f), 1.5f, 0.85f);
            g.caption("(Something wet, dragging, out in the road.)", 4.0f);
            g.flicker(1.8f);
        } else if (sinceStage_ > 108.0f) {
            g.story().ring();
            ringIn_ = 0;
        }
    }
    if (stage == Stage::Ringing && ringIn_ <= 0) {
        g.audio().playAt(Sound::Ring, place_.phone, 1.3f);
        if (sinceStage_ < 1) g.caption(place_.inside(g.eye()) ? "(A telephone is ringing.)" : "(A telephone is ringing in the post office.)", 4.0f);
        ringIn_ = 4.4f;
    }
    onCall_ = stage == Stage::OnCall;
    left_ = stage == Stage::Left;
    if (onCall_ && !g.choosing() && !g.speaking()) g.askToTell("Tell her that somebody at the Hale place never left.");
    if (stage == Stage::Called && sinceStage_ < 900 && !g.speaking()) {
        g.audio().play(Sound::HangUp, 0.7f);
        sinceStage_ = 1000;
        page_ = before_.told;
        if (!note_.empty()) g.jot(note_);
    }
    // If he told her about the overflow, half a page is gone, and he can't think what was on it.
    if (page_ && sinceStage_ > 1002.2f && !g.bookOpen() && !g.looking() && !g.speaking()) {
        page_ = false;
        const vec3 counter(P::kCounter0 + 0.3f, P::kCounterTop, at.y);
        addThing("page", counter, 0.1f, 9, {counter.x - 0.35f, 1.62f, at.y}, true);
        g.show("page");
        dropThing("page");
    }

    if (stage == Stage::Called) {
        if (!floodSeen_ && at.y > 11.0f) floodSeen_ = true, g.aside("flooded");
        if (at.y < P::kNorth + 3.5f) {
            if (keyTaken_) {
                if (g.story().leave()) g.say(script().leaving);
            } else if (notYetIn_ <= 0) {
                g.aside("key-first");
                notYetIn_ = 12;
            }
        }
    } else if (stage != Stage::Left && at.y < P::kNorth + 6.0f && notYetIn_ <= 0) {
        if (entered_) g.notYet();
        else g.say(script().notYet);
        notYetIn_ = 12;
    }
    if (stage == Stage::Left && sinceStage_ > 8.0f && !g.speaking()) return g.moveOn(g.school());
    // What was told goes out of the notebook while Walt looks at it.
    if (g.story().findingState() == FindingState::Told && g.bookOpen()) g.fadeInk(dt / 7.0f);
    sounds(g, dt);
}

void PostOffice::sounds(Game& g, float dt) {
    const Stage stage = g.story().stage();
    const vec2 at = g.position();
    const bool in = place_.inside(g.eye());
    const float hush = stage == Stage::Solved && sinceStage_ > 100 ? 0.08f : 1.0f;
    Ambience a;
    a.wind = (in ? 0.20f : 0.36f) * hush;
    a.drone = (in ? 0.16f : 0.12f) * hush + 0.16f * g.dread();
    a.room = in ? 0.22f : 0.0f;
    a.line = stage == Stage::OnCall || (stage == Stage::Called && sinceStage_ < 900) ? 0.13f : 0.0f;
    a.water = in ? 0.0f : 0.20f * ss(level_ > kPool ? -8.0f : 8.0f, level_ > kPool ? 18.0f : 30.0f, at.y) * hush;
    if (stage == Stage::Left) {
        const float fade = std::exp(-0.9f * std::max(0.0f, sinceStage_ - 3.0f));
        g.fade(fade);
        a.wind *= fade, a.drone *= fade;
    }
    g.audio().ambience(a);

    dripIn_ -= dt;
    groanIn_ -= dt;
    if (dripIn_ <= 0) {
        dripIn_ = in ? chance(1.2f, 5) : chance(3, 9);
        const float ang = chance(0, kTau);
        if (hush == 1.0f) g.audio().playAt(Sound::Drip, vec3(at.x + 3 * std::cos(ang), place_.groundAt(at), at.y + 3 * std::sin(ang)), in ? 0.5f : 0.35f, chance(0.8f, 1.25f));
    }
    if (groanIn_ <= 0) {
        groanIn_ = chance(35, 80);
        if (hush == 1.0f) g.audio().playAt(Sound::Groan, {chance(-20, 20), 8, 96}, 3.4f, chance(0.8f, 1.0f));
    }

    float near = 99;
    for (const Figure& f : figures_)
        if (f.here) near = std::min(near, glm::distance(at, vec2(f.at.x, f.at.z)));
    const float want = stage == Stage::Solved ? 0.6f : stage == Stage::Ringing ? 0.4f : stage == Stage::OnCall ? 0.5f : stage == Stage::Called ? 0.45f : 0.30f * ss(4.0f, 1.4f, near);
    g.dread(want, dt);
}

// ---------------------------------------------------------------- how it looks

void PostOffice::light(Game&, View& v, float) {
    v.figure = {0, -500, 0};
    v.figureY = -100;
    v.water = level_;
    v.props.clear();
    const vec2 way = glm::normalize(vec2(v.torchDir.x, v.torchDir.z) + vec2(1e-5f));
    for (const Figure& f : figures_) {
        if (!f.here) continue;
        const bool far = glm::distance(vec2(f.at.x, f.at.z), vec2(v.eye.x, v.eye.z)) > 10.0f;
        v.props.push_back({far ? f.who + P::kFarOff : f.who, ::place(f.at, f.yaw)});
        // The flashlight lands on them.
        const vec2 to = vec2(f.at.x, f.at.z) - vec2(v.torchPos.x, v.torchPos.z);
        const float along = glm::dot(to, way), off = glm::length(to - way * along), y = v.torchPos.y + v.torchDir.y * along;
        const float tall = f.who == P::Small ? 1.15f : 1.75f;
        if (along > 0.3f && off < 0.36f && along < v.torchHit.distance && y > f.at.y && y < f.at.y + tall)
            v.torchHit = {along - 0.2f, v.torchPos + v.torchDir * (along - 0.2f), -v.torchDir, vec3(0.09f, 0.08f, 0.06f)};
    }

    const float give = 0.004f * rattle_ * std::abs(std::sin(rattle_ * 26));
    const mat4 drawer = glm::translate(place_.drawer, {0, 0, kSlide * ss(0, 1, drawer_) + give});
    v.props.push_back({P::Drawer, drawer});
    for (int k = 0; k < 5; ++k) v.props.push_back({P::Dial, glm::rotate(glm::translate(drawer, place_.wheel[k]), std::fmod(shown_[k], 10.0f) * kTau / 10 + kTipped, vec3(1, 0, 0))});
    if (open_) {
        v.props.push_back({P::Register, glm::translate(drawer, kRegister)});
        if (!keyTaken_) v.props.push_back({P::SchoolKey, glm::translate(drawer, kKey)});
    }
    if (!onCall_ && !(lastStage_ == Stage::Called && sinceStage_ < 900)) v.props.push_back({P::Receiver, place_.cradle});
}

// ---------------------------------------------------------------- what he reads

void PostOffice::card(Ui& ui, const std::string& name, float t) {
    const float cx = ui.width() / 2, lift = (1 - t) * 60;
    ui.panel(Panel::Flat, 0, 0, ui.width(), 1080, {0, 0, 0, 0.55f * t});
    const vec4 ink(0.10f, 0.09f, 0.08f, t), blue(0.10f, 0.13f, 0.30f, t), lead = kPencil * vec4(1, 1, 1, t);
    const auto written = [&](Face by, float size, float step, float x, float y, const std::string& words, float wide, vec4 color) {
        for (const auto& row : ui.wrap(by, size, words, wide)) ui.text(by, size, x, y, row, color, Ink::Paper), y += step;
        return y;
    };
    if (name == "note") {
        const float w = 700, h = 470, x = cx - w / 2, y = 230 + lift;
        ui.panel(Panel::Paper, x, y, w, h, {0.70f, 0.66f, 0.54f, t});
        const float ly = written(Face::Peg, 58, 62, x + 54, y + 92, "If you're minding the drawer for me: it's my route. Heads per house, in the order I walk it. Leave out Hale's, she comes down for hers.", w - 110, blue);
        ui.text(Face::Peg, 66, x + w - 190, ly + 24, "Peg", blue, Ink::Paper);
    } else if (name == "route") {
        const float w = 560, h = 720, x = cx - w / 2, y = 110 + lift;
        ui.panel(Panel::Paper, x, y, w, h, {0.72f, 0.64f, 0.46f, t});
        ui.panel(Panel::Flat, x + 22, y + 22, w - 44, 2, {0.30f, 0.16f, 0.08f, 0.6f * t});
        ui.centered(Face::Type, 26, cx, y + 64, "SCARLET RUNNER", {0.42f, 0.12f, 0.07f, 0.85f * t}, Ink::Paper);
        ui.centered(Face::Type, 17, cx, y + 94, "Sow after the last frost, two inches deep", {0.30f, 0.16f, 0.08f, 0.8f * t}, Ink::Paper);
        ui.panel(Panel::Flat, x + 22, y + 116, w - 44, 2, {0.30f, 0.16f, 0.08f, 0.6f * t});
        written(Face::Peg, 56, 62, x + 50, y + 190, "Parsonage first while the dog's still in. Then the two Metcalfs, Joss before Harry or there's words. Schoolhouse. Forge last, and sit down.", w - 96, lead);
    } else if (name == "tally") {
        const float w = 760, h = 800, x = cx - w / 2, y = 70 + lift;
        ui.panel(Panel::Paper, x, y, w, h, {0.74f, 0.70f, 0.58f, t});
        ui.centered(Face::Type, 26, cx, y + 78, "COMMONWEALTH OF MASSACHUSETTS", ink, Ink::Paper);
        ui.centered(Face::Type, 34, cx, y + 122, "WATER COMMISSION", ink, Ink::Paper);
        ui.centered(Face::Type, 24, cx, y + 178, "Harken, by house.   September 1928", ink, Ink::Paper);
        const struct { const char* house; int heads; } rows[] = {{"Forge", 9}, {"Hale place", 2}, {"Metcalf, H.", 8}, {"Metcalf, J.", 9}, {"Parsonage", 7}, {"Schoolhouse", 8}, {"Total", 43}};
        const float left = x + 130, right = x + w - 130;
        ui.text(Face::Type, 24, left, y + 246, "House", ink, Ink::Paper);
        ui.text(Face::Type, 24, right - ui.measure(Face::Type, 24, "Heads"), y + 246, "Heads", ink, Ink::Paper);
        ui.panel(Panel::Flat, left, y + 260, right - left, 2, alpha(ink, 0.7f * t));
        float ly = y + 316;
        for (const auto& r : rows) {
            const std::string n = std::to_string(r.heads);
            if (r.heads == 43) ui.panel(Panel::Flat, left, ly - 42, right - left, 2, alpha(ink, 0.7f * t)), ly += 10;
            ui.text(Face::Type, 34, left, ly, r.house, ink, Ink::Paper);
            ui.text(Face::Type, 34, right - ui.measure(Face::Type, 34, n), ly, n, ink, Ink::Paper);
            ly += 62;
        }
    } else if (name == "letter") {
        const float w = 820, h = 860, x = cx - w / 2, y = 40 + lift;
        ui.panel(Panel::Paper, x, y, w, h, {0.72f, 0.70f, 0.62f, t});
        ui.text(Face::Sister, 48, x + w - 330, y + 80, "Worcester, Sept. 30", blue, Ink::Paper);
        ui.text(Face::Sister, 58, x + 60, y + 156, "Dear Peg,", blue, Ink::Paper);
        float ly = written(Face::Sister, 58, 64, x + 60, y + 232, "You write that you're all to go down to the well the last night and hand the place over, and after that none of you will mind leaving. I don't like it, Peg.", w - 116, blue);
        ly = written(Face::Sister, 58, 64, x + 60, ly + 24, "I asked your Harry about his mother at the wedding and he said, who? He was smiling.", w - 116, blue);
        written(Face::Sister, 58, 64, x + 60, ly + 24, "That whole town is always smiling. You used to cry at anything.", w - 116, blue);
    } else if (name == "register") {
        const float w = 1400, h = 850, x = cx - w / 2, y = 30 + lift, half = w / 2;
        ui.panel(Panel::Flat, x - 14, y - 10, w + 28, h + 22, {0.05f, 0.035f, 0.03f, t});
        ui.panel(Panel::Paper, x, y, half - 1, h, {0.72f, 0.69f, 0.58f, t});
        ui.panel(Panel::Paper, x + half + 1, y, half - 1, h, {0.72f, 0.69f, 0.58f, t});
        ui.text(Face::Type, 27, x + 44, y + 62, "REGISTER OF DEPARTURES", ink, Ink::Paper);
        ui.text(Face::Type, 27, x + half + 44, y + 62, "OCTOBER 7, 1928", ink, Ink::Paper);
        // Everybody who could write signed for himself.
        struct House { const char* name; int heads; std::vector<std::pair<const char*, Face>> all; };
        const House houses[] = {
            {"Parsonage", 7, {{"Ezra Coombs", Face::Clerk}, {"Lydia Coombs", Face::Sister}, {"Ruth", Face::Lorraine}, {"Amos", Face::Jim}, {"Grace", Face::Child}, {"Silas", Face::Child}, {"Mother Coombs", Face::Keeper}}},
            {"Metcalf, J.", 9, {{"Joss Metcalf", Face::Joss}, {"Ada Metcalf", Face::Dot}, {"Will", Face::Smith}, {"Ned", Face::Jim}, {"Clara", Face::Teacher}, {"Tib", Face::Child}, {"Rose", Face::Lorraine}, {"Sam", Face::Child}, {"Old Joss, his mark  x", Face::Joss}}},
            {"Metcalf, H.", 8, {{"H. Metcalf", Face::Smith}, {"Peg Metcalf", Face::Peg}, {"Harry jr.", Face::Jim}, {"Dora", Face::Teacher}, {"Frances", Face::Lorraine}, {"Lew", Face::Child}, {"May", Face::Child}, {"Uncle Abel", Face::Clerk}}},
            {"Schoolhouse", 8, {{"Miss Orne", Face::Teacher}, {"the Lunt girls, 3", Face::Lorraine}, {"Jas. Lunt", Face::Joss}, {"Etta Lunt", Face::Lorraine}, {"Mrs. Orne", Face::Sister}, {"Cyrus Orne", Face::Clerk}}},
            {"Forge", 9, {{"Tho. Reese", Face::Smith}, {"Hannah Reese", Face::Dot}, {"Tom", Face::Child}, {"Bert", Face::Jim}, {"Alice", Face::Teacher}, {"Jack", Face::Child}, {"Nell", Face::Child}, {"Bess", Face::Dot}, {"Grampa Reese", Face::Keeper}}},
        };
        float ly = y + 116;
        float px = x + 44;
        const auto house = [&](const char* label, int heads) {
            const std::string n = std::to_string(heads);
            ui.text(Face::Type, 28, px, ly, label, ink, Ink::Paper);
            ui.text(Face::Type, 32, px + half - 90 - ui.measure(Face::Type, 32, n), ly, n, ink, Ink::Paper);
            ui.panel(Panel::Flat, px, ly + 11, half - 88, 1.6f, alpha(ink, 0.55f * t));
            ly += 52;
        };
        for (int k = 0; k < 5; ++k) {
            if (k == 3) px = x + half + 44, ly = y + 116;
            house(houses[k].name, houses[k].heads);
            float nx = px + 14;
            for (const auto& [name, by] : houses[k].all) {  // with room between them, for whoever counts heads
                const float size = by == Face::Jim || by == Face::Dot || by == Face::Smith ? 56.0f : by == Face::Keeper || by == Face::Child ? 42.0f : 48.0f;
                if (nx > px + 14 && nx + ui.measure(by, size, name) > px + half - 100) nx = px + 14, ly += 52;
                nx += ui.text(by, size, nx, ly, name, blue, Ink::Paper) + 34;
            }
            ly += 76;
        }
        ly += 16;
        house("Hale place", 1);
        // Nothing is wrong with the ink.
        ui.smeared(Face::Driver, 76, px + 14, ly + 14, "Walter", blue);
        ui.text(Face::Driver, 76, px + 34 + ui.measure(Face::Driver, 76, "Walter"), ly + 14, "Hale", blue, Ink::Paper);
        ui.text(Face::Type, 25, px + 14, ly + 70, "aged 7, signed for by the driver", ink, Ink::Paper);
    } else if (name == "page") {
        drawPage(ui, before_, cx - kPage.x / 2, 58 + lift, t);
    }
}
