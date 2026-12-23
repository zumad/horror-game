#include "wellhouse.h"

#include <algorithm>
#include <cmath>

#include "game.h"
#include "util.h"

using glm::vec2;
using glm::vec3;
using glm::vec4;

WellHouse::WellHouse(World& world) : world_(world), cleanGround_(world.ground), cleanSilt_(world.silt), pillar_(world.pillars.size()) {
    world_.pillars.push_back(vec3(0));
}

void WellHouse::enter(Game& g) {
    world_.ground = cleanGround_;
    world_.silt = cleanSilt_;
    if (g.renderer()) {
        g.renderer()->groundChanged(world_, false, {0, 0, world_.ground.w, world_.ground.h});
        g.renderer()->groundChanged(world_, true, {0, 0, world_.silt.w, world_.silt.h});
    }
    figureWants_ = 0;
    behindYou_ = floodSeen_ = reported_ = laughed_ = onCall_ = left_ = false;
    water_ = -9;
    sinceStage_ = ringIn_ = notYetIn_ = 0;
    lastStage_ = Stage::Searching;
    moveFigure(0);
    g.hush(2.2f);
}

void WellHouse::titleView(View& v, float clock) const {
    const float drift = 0.10f * std::sin(clock * 0.09f);
    v.place = &world_;
    v.eye = {2.6f + drift, 1.45f + world_.groundAt({2.6f, 11.6f}), 11.6f};
    v.forward = aimDir(0.30f + 0.02f * std::sin(clock * 0.07f), 0.045f);
    v.torch = 0;
    v.torchHit = {};
    v.figure = vec3(-6.4f, -9.5f, 0.6f);
    v.figureY = world_.groundAt({-6.4f, -9.5f});
    v.exposure = 2.9f;
}

void WellHouse::step(Game& g, vec2 foot, bool left) {
    const bool indoors = World::indoors(vec3(g.position().x, 0, g.position().y));
    Heightmap& map = indoors ? world_.silt : world_.ground;
    float wet = 0;
    if (map.contains(foot)) {
        const vec2 cell = (foot - map.lo) / map.cell();
        const int x = glm::clamp(static_cast<int>(cell.x), 0, map.w - 1), y = glm::clamp(static_cast<int>(cell.y), 0, map.h - 1);
        wet = map.data[static_cast<size_t>(y) * map.w + x].y;
        const glm::ivec4 box = map.boot(foot, g.heading().x, left, indoors ? 0.016f : 0.026f);
        if (g.renderer()) g.renderer()->groundChanged(world_, indoors, box);
    }
    const bool pool = !indoors && (wet > 0.9f || world_.groundAt(foot) < water_);
    const float loud = 0.26f + 0.06f * g.speed();
    g.audio().play(pool ? Sound::StepSplash : indoors ? Sound::StepSilt : Sound::StepMud, loud * chance(0.8f, 1.05f), chance(0.92f, 1.08f));
}

bool WellHouse::use(Game& g, const std::string& id) {
    if (id == "lead" || id == "box" || id == "lantern") g.audio().play(Sound::Metal, 0.35f, id == "lead" ? 0.55f : 1.0f);
    if (id != "phone" || g.story().stage() != Stage::Ringing) return false;
    g.audio().stop(Sound::Ring);
    g.audio().play(Sound::PickUp, 0.8f);
    g.say(g.story().pickUp());
    g.hush(1.6f);
    g.letGo();
    onCall_ = true;
    return true;
}

void WellHouse::chose(Game& g, int choice) {
    const CallChoice& c = g.story().choose(choice);
    reported_ = c.reports;
    g.say(c.lines);
    water_ = World::kFlood;
}

std::string WellHouse::prompt(const Game& g, const std::string& id) const {
    return id == "phone" && g.story().stage() == Stage::Ringing ? "Answer the telephone" : Chapter::prompt(g, id);
}

void WellHouse::targets(const Game&, std::vector<Thing>& out) const {
    out.push_back({"figure", {figure_.x, world_.groundAt({figure_.x, figure_.y}) + 1.17f, figure_.y}, 0.65f, 2.3f, {}, false, false});
}

bool WellHouse::seen(const Game& g, vec3 p) const {
    const vec3 to = p - g.eye();
    if (World::indoors(g.eye()) && p.z > World::kHouse && std::abs(to.x / std::max(to.z, 0.1f)) > 0.45f) return false;
    return glm::dot(glm::normalize(to), g.forward()) > 0.42f;  // wider than the widest screen
}

void WellHouse::moveFigure(size_t spot) {
    figureSpot_ = spot;
    figure_ = world_.figureSpots[spot];
    world_.pillars[pillar_] = {figure_.x, figure_.y, 0.34f};
}

void WellHouse::update(Game& g, float dt) {
    const Stage stage = g.story().stage();
    const vec2 at = g.position();
    if (stage != lastStage_) {
        lastStage_ = stage;
        sinceStage_ = 0;
        if (stage == Stage::Solved) figureWants_ = 1;
        if (stage == Stage::OnCall) figureWants_ = 2;
    }
    sinceStage_ += dt;
    ringIn_ -= dt;
    notYetIn_ -= dt;

    // It only ever moves when nobody is watching either place.
    if (figureWants_ > static_cast<int>(figureSpot_)) {
        const vec3 to = world_.figureSpots[static_cast<size_t>(figureWants_)];
        if (!seen(g, {figure_.x, 1.2f, figure_.y}) && !seen(g, {to.x, 1.2f, to.y}) && glm::distance(g.position(), vec2(to)) > 1.2f)
            moveFigure(static_cast<size_t>(figureWants_));
    }
    if (figureSpot_ == 2 && !behindYou_ && glm::dot(glm::normalize(vec3(figure_.x, 1.3f, figure_.y) - g.eye()), g.forward()) > 0.86f) {
        behindYou_ = true;
        g.audio().play(Sound::Swell, 0.75f);
    }

    if (stage == Stage::Solved) {
        if (sinceStage_ > 1.6f) g.openBook(false);
        // The laugh comes when Walt has finished talking, then nothing at all, then the bell.
        if (g.speaking()) sinceStage_ = std::min(sinceStage_, 2.0f);
        else if (sinceStage_ < 100) {
            sinceStage_ = 100;  // the place goes quiet first
            laughed_ = false;
        } else if (!laughed_ && sinceStage_ > 101.8f) {
            // It has to be heard wherever Walt was standing when he worked it out.
            laughed_ = true;
            const vec3 to = vec3(0, 0.1f, 0) - g.eye();
            const float far = glm::length(to);
            g.audio().playAt(Sound::Laugh, g.eye() + to / far * std::min(far, 2.2f), 1.9f);
            g.caption("(A child laughs, down in the well.)", 4.0f);
            g.flicker(2.4f);
        } else if (sinceStage_ > 109.0f) {
            g.story().ring();
            ringIn_ = 0;
        }
    }
    if (stage == Stage::Ringing && ringIn_ <= 0) {
        g.audio().playAt(Sound::Ring, world_.phone, 1.5f);
        if (sinceStage_ < 1) g.caption(World::indoors(g.eye()) ? "(A telephone is ringing outside.)" : "(A telephone is ringing.)", 4.0f);
        ringIn_ = 4.4f;
    }
    onCall_ = stage == Stage::OnCall;
    left_ = stage == Stage::Left;
    if (onCall_ && !g.choosing() && !g.speaking()) {
        std::vector<Choice> asked;
        for (const CallChoice& c : g.story().script().call.choices) asked.push_back({c.label, c.reports ? "Tell her how the child got in." : "Keep it to yourself."});
        g.ask(std::move(asked));
    }
    if (stage == Stage::Called && sinceStage_ > 0 && !g.speaking() && sinceStage_ < 900) {
        g.audio().play(Sound::HangUp, 0.7f);
        sinceStage_ = 1000;
    }
    if (stage == Stage::Called) {
        if (!floodSeen_ && at.y > 33.5f) {
            floodSeen_ = true;
            g.say(g.story().script().stairFlooded);
        }
        if (at.y < World::kNorth + 1.0f && g.story().leave()) g.say(g.story().script().leaving);
    } else if (stage != Stage::Left && at.y < World::kNorth + 1.6f && notYetIn_ <= 0) {
        g.say(g.story().script().notYet);
        notYetIn_ = 12;
    }
    if (stage == Stage::Left && sinceStage_ > 9.0f && !g.speaking()) {
        g.end();
        return;
    }
    // What was told goes out of the notebook while Walt looks at it.
    if (g.story().findingState() == FindingState::Told && g.bookOpen()) g.fadeInk(dt / 7.0f);

    // Sound of the place.
    const vec3 ear = g.eye();
    const bool in = World::indoors(ear);
    const float toWell = glm::length(ear - vec3(0, 0.4f, 0));
    const float hush = stage == Stage::Solved && sinceStage_ > 100 ? 0.06f : 1.0f;
    Ambience a;
    a.wind = (in ? 0.10f : 0.40f) * hush;
    a.drone = (in ? 0.30f : 0.13f) * hush + 0.16f * g.dread();
    a.well = (in ? 0.55f / (0.5f + toWell) : 0.02f) * hush;
    a.room = in ? 1.0f : 0.0f;
    a.line = stage == Stage::OnCall || (stage == Stage::Called && sinceStage_ < 900) ? 0.13f : 0.0f;
    a.water = water_ > -5 && !in ? 0.22f * ss(-6, 34, at.y) : 0.0f;
    if (stage == Stage::Left) {
        const float fade = std::exp(-0.9f * std::max(0.0f, sinceStage_ - 3.5f));
        g.fade(fade);
        a.wind *= fade, a.drone *= fade;
    }
    g.audio().ambience(a);
    dripIn_ -= dt;
    groanIn_ -= dt;
    if (dripIn_ <= 0) {
        dripIn_ = in ? chance(0.7f, 4.5f) : chance(3, 9);
        const float ang = chance(0, 2 * 3.14159265f);
        if (hush == 1.0f) g.audio().playAt(Sound::Drip, in ? vec3(2.4f * std::cos(ang), 0, 2.4f * std::sin(ang)) : vec3(at.x + 4 * std::cos(ang), 0, at.y + 4 * std::sin(ang)), in ? 0.7f : 0.4f, chance(0.8f, 1.25f));
    }
    if (groanIn_ <= 0) {
        groanIn_ = chance(28, 70);
        if (hush == 1.0f) g.audio().playAt(Sound::Groan, {chance(-20, 20), 8, 44}, 2.6f, chance(0.85f, 1.1f));
    }

    const float want = stage == Stage::Solved ? 0.75f : stage == Stage::Ringing ? 0.45f : stage == Stage::OnCall ? 0.55f : stage == Stage::Called ? 0.35f
                     : in ? 0.28f * ss(2.4f, 0.9f, toWell) : 0.0f;
    g.dread(want, dt);
}

void WellHouse::light(Game&, View& v, float) {
    v.figure = figure_;
    v.figureY = world_.groundAt({figure_.x, figure_.y}) - 0.03f;
    v.water = water_;
    {   // The one thing out here that is not part of the ground.
        const vec3 to = vec3(figure_.x, v.figureY + 1.1f, figure_.y) - v.torchPos;
        const float along = glm::dot(vec2(to.x, to.z), glm::normalize(vec2(v.torchDir.x, v.torchDir.z)));
        const float off = std::sqrt(std::max(0.0f, to.x * to.x + to.z * to.z - along * along));
        if (along > 0.3f && off < 0.40f && along < v.torchHit.distance)
            v.torchHit = {along - 0.2f, v.torchPos + v.torchDir * (along - 0.2f), -v.torchDir, vec3(0.09f, 0.08f, 0.06f)};
    }

}

void WellHouse::card(Ui& ui, const std::string& name, float t) {
    const float cx = ui.width() / 2, lift = (1 - t) * 60;
    ui.panel(Panel::Flat, 0, 0, ui.width(), 1080, {0, 0, 0, 0.55f * t});
    if (name == "lead") {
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

void WellHouse::ending(Ui& ui, float age) {
    const float in = ss(0.5f, 2.5f, age), cx = ui.width() / 2;
    ui.centered(Face::Type, 24, cx, 330, "What the water was told", alpha(kDim, in));
    const FindingDef& f = script().finding;
    std::string told = f.text[0];
    for (size_t k = 0; k < f.gaps.size(); ++k) told += f.gaps[k].options[static_cast<size_t>(f.gaps[k].correct)] + f.text[k + 1];
    float ty = 400;
    for (const auto& row : ui.wrap(reported_ ? Face::Hand : Face::Italic, reported_ ? 60 : 40, reported_ ? told : "Nothing. Not yet.", 900)) {
        ui.centered(reported_ ? Face::Hand : Face::Italic, reported_ ? 60 : 40, cx, ty, row, alpha(kPale, in));
        ty += 70;
    }
    ui.centered(Face::Type, 24, cx, 650, "Next: Main Street", alpha(kDim, ss(2, 3.5f, age)));
}
