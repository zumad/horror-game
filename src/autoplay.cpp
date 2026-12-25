#include "autoplay.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <limits>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

#include "assets.h"
#include "valley.h"

using glm::vec2;
using glm::vec3;

namespace {
constexpr float kDt = 1.0f / 30.0f;

struct Interrupted {};  // he has had enough of this scene

struct Player {
    Game& game;
    Audio& audio;
    const AutoplayOptions& options;
    const std::function<void(const std::string&)>& picture;
    std::vector<float> heard;
    std::string lastLine;
    std::vector<std::string> said;  // every line so far, in order
    size_t listened = 0;            // how far into them he has been asked about
    float clock = 0;
    int count = 0;
    float stopAt = std::numeric_limits<float>::infinity();
    bool handled = false;  // his hands were on something a frame ago
    bool looking = false;

    void tick(Input in = {}) {
        if (clock >= stopAt) throw Interrupted{};
        // Somebody who has read enough subtitles: on to the next the moment the game allows it. Only standing
        // still with nothing under the crosshair, so that E is sure to mean "go on" and not "use that".
        const bool handling = game.chapter().handling(), still = in.move == vec2(0) && in.look == vec2(0);
        if (options.impatient && game.screen() == Game::Screen::Playing && game.line() && game.lineAge() > 0.36f && still && game.aimedAt().empty() && !game.bookOpen() && !game.choosing() && !handling && !handled) in.use = true;
        handled = handling;
        game.update(kDt, in);
        clock += kDt;
        std::vector<float> block(2 * static_cast<size_t>(Audio::kRate / 30));
        audio.render(block.data(), Audio::kRate / 30);
        if (!std::isfinite(block[0] + block.back())) stuck("the sound broke");
        if (!options.sound.empty()) heard.insert(heard.end(), block.begin(), block.end());
        if (game.subtitle() != lastLine) {
            lastLine = game.subtitle();
            if (!lastLine.empty()) std::printf("%6.1fs  %s\n", clock, lastLine.c_str()), said.push_back(lastLine);
        }
    }
    // Waits for a line that starts with these words. One that came and went since the last line he waited for
    // counts too, so that a player who skips lines is not told he missed one while he was looking at something.
    bool hear(const std::string& words, float seconds) {
        for (float s = 0;; s += kDt) {
            for (; listened < said.size(); ++listened)
                if (said[listened].rfind(words, 0) == 0) return ++listened, true;
            if (s >= seconds) return false;
            tick();
        }
    }
    // The same, and then until it is being said, if it still is.
    void listen(const std::string& words, float seconds) {
        if (!hear(words, seconds)) stuck("never heard: " + words);
        for (int k = 0; k < 300 && !game.line() && game.subtitle().rfind(words, 0) == 0; ++k) tick();
    }
    void wait(float seconds) {
        for (float t = 0; t < seconds; t += kDt) tick();
    }
    void lookAround() {
        looking = true;
        for (const auto& [eye, at] : options.from) {
            game.watch(eye, at);
            wait(1.5f);
            shot("from");
        }
    }
    void shot(const std::string& name) {
        if (!options.from.empty() && !looking && name == options.at) {
            lookAround();
            throw Interrupted{};
        }
        char number[16];
        std::snprintf(number, sizeof number, "%02d-", ++count);
        const bool wanted = options.only.empty() || ("," + options.only + ",").find("," + name + ",") != std::string::npos;
        if (!options.shots.empty() && wanted) picture(options.shots + "/" + number + name + ".jpg");
    }
    [[noreturn]] void stuck(const std::string& what) {
        char where[96];
        std::snprintf(where, sizeof where, " (at %.2f, %.2f after %.0f s)", game.position().x, game.position().y, clock);
        throw std::runtime_error("autoplay: " + what + where);
    }
    // Turns the head toward a point at a human speed. True once it is there.
    bool turn(vec3 at, Input& in, float speed = 2.4f) {
        const vec3 d = glm::normalize(at - game.eye());
        const vec2 want(std::atan2(-d.x, -d.z), std::asin(d.y)), now = game.heading();
        const float yaw = std::remainder(want.x - now.x, 2 * 3.14159265f), pitch = want.y - now.y;
        const float most = speed * kDt;
        in.look = {-glm::clamp(yaw * 0.25f, -most, most), glm::clamp(pitch * 0.25f, -most, most)};
        return std::abs(yaw) < 0.012f && std::abs(pitch) < 0.012f;
    }
    void look(vec3 at) {
        for (int k = 0; k < 300; ++k) {
            Input in;
            if (turn(at, in)) return;
            tick(in);
        }
        stuck("cannot look there");
    }
    // One step toward a point. True once he is there.
    bool step(vec2 to, float near) {
        const vec2 d = to - game.position();
        if (glm::length(d) < near) return true;
        Input in;
        turn(vec3(to.x, game.eye().y - 0.12f * std::min(glm::length(d), 4.0f), to.y), in, 3.5f);
        const float yaw = game.heading().x;
        const vec2 dir = glm::normalize(d);
        in.move = {glm::dot(dir, vec2(std::cos(yaw), -std::sin(yaw))), glm::dot(dir, vec2(-std::sin(yaw), -std::cos(yaw)))};
        tick(in);
        return false;
    }
    void go(vec2 to, float near = 0.15f) {
        for (int k = 0; k < 1800; ++k)
            if (step(to, near)) return;
        stuck("cannot walk there");
    }
    // Walks at a point for a while, whether or not anything lets him get there.
    void push(vec2 to, float seconds) {
        for (float s = 0; s < seconds && !step(to, 0.15f); s += kDt) {}
    }
    void hush() {
        for (int k = 0; k < 1500 && (game.speaking() || game.looking()); ++k) {
            Input in;
            in.use = !game.speaking() && (!game.card().empty() || game.studying()) && k % 15 == 0;
            tick(in);
        }
        if (game.speaking() || game.looking()) stuck("Walt will not stop talking");
        wait(1);
    }
    void press(bool Input::*key) {
        Input in;
        in.*key = true;
        tick(in);
        wait(0.35f);
    }
    // What he would say now to somebody who is getting nowhere.
    void hint(const std::string& id) {
        const std::string now = game.chapter().missing(game);
        if (now != id) stuck("the hint is '" + now + "' and not '" + id + "'");
    }
    // On the telephone: tell her, or keep it. Somebody who is only pressing her words away has not answered.
    void answer(int which) {  // which: its bit in holdBackAt
        press(&Input::use);
        wait(0.6f);
        shot("call");
        press(&Input::use);
        if (!game.choosing()) stuck("she was answered by accident");
        press(&Input::down);
        if (options.holdBack || (options.holdBackAt & which)) press(&Input::down);
        press(&Input::use);
        if (game.choosing()) stuck("she was not answered");
    }
    Thing find(const std::string& id) {
        std::vector<Thing> all = game.chapter().place().things;
        game.chapter().targets(game, all);
        for (const Thing& t : all)
            if (t.id == id) return t;
        stuck("there is no " + id);
    }
    void examine(const std::string& id, bool take = false) {
        look(find(id).at);
        tick();
        if (game.aimedAt() != id) stuck("looked at " + id + " but the prompt is '" + game.aimedAt() + "'");
        Input in;
        in.use = true;
        tick(in);
        if (!game.story().examined(id)) stuck("nothing happened at " + id);
        wait(2.2f);
        if (take) shot(id);
        hush();
    }
};

void writeWav(const std::string& path, const std::vector<float>& x) {
    std::ofstream f(path, std::ios::binary);
    auto put = [&](auto v) { f.write(reinterpret_cast<const char*>(&v), sizeof v); };
    const uint32_t bytes = static_cast<uint32_t>(x.size() * 2);
    f << "RIFF";
    put(static_cast<uint32_t>(36 + bytes));
    f << "WAVEfmt ";
    put(uint32_t{16}), put(uint16_t{1}), put(uint16_t{2}), put(uint32_t{Audio::kRate}), put(uint32_t{Audio::kRate * 4}), put(uint16_t{4}), put(uint16_t{16});
    f << "data";
    put(bytes);
    for (float s : x) put(static_cast<int16_t>(glm::clamp(s, -1.0f, 1.0f) * 32767));
}

void playOffice(Player& p) {
    Game& g = p.game;
    Office& o = g.office();
    using State = Office::State;
    p.wait(6);
    p.shot("title");
    if (g.progress().under()) p.press(&Input::down);  // "Continue" stands first
    p.press(&Input::down);
    p.press(&Input::use);  // Choose a scene
    if (g.screen() != Game::Screen::Scenes) p.stuck("the title has no scenes to choose from");
    p.wait(0.3f);
    p.shot("scenes");
    p.press(&Input::back);
    p.press(&Input::down);
    p.press(&Input::use);
    if (g.screen() != Game::Screen::Options) p.stuck("the title has no options");
    p.wait(0.3f);
    p.shot("options");
    p.press(&Input::back);
    p.press(&Input::up), p.press(&Input::up);
    p.press(&Input::use);  // Begin
    p.wait(6);
    p.shot("rain");
    for (int k = 0; k < 600 && o.state() == State::Dark; ++k) p.tick();
    p.wait(3);
    p.shot("office");
    p.wait(3);
    p.look(o.place().thing("hat")->at);
    p.go({1.2f, 1.7f});
    p.examine("hat", true);
    p.go({-0.9f, 1.7f});
    p.examine("door", true);
    if (o.state() != State::Ringing) p.stuck("Walt left with the telephone ringing");

    // Round the room, looking at whatever is near.
    std::vector<std::string> left = {"drawing", "notebooks", "bottle", "letter", "citation"};
    if (!p.options.holdBack) left.push_back("photo");
    const std::vector<vec2> round = {{1.3f, 1.0f}, {1.5f, 0.1f}, {1.6f, -0.9f}, {1.5f, -1.9f}, {1.6f, -0.9f}, {1.3f, -0.2f}, {0.0f, -0.2f}, {-1.3f, -0.6f}, {-1.4f, -1.9f}, {-1.3f, -0.6f}, {0.2f, -0.2f}};
    for (const vec2& to : round) {
        p.go(to, 0.3f);
        for (size_t k = 0; k < left.size();) {
            const Thing* t = o.place().thing(left[k]);
            const float d = glm::distance(vec2(t->at.x, t->at.z), g.position());
            if (d < t->reach * 0.85f && d > 0.35f) {
                p.examine(left[k], true);
                left.erase(left.begin() + static_cast<long>(k));
            } else {
                ++k;
            }
        }
    }
    if (!left.empty()) p.stuck("never got near " + left[0]);
    p.look(o.place().thing("phone")->at);
    p.wait(0.5f);
    p.shot("ringing");
    if (g.aimedAt() != "phone") p.stuck("cannot reach the telephone");
    p.press(&Input::use);
    if (o.state() != State::Call) p.stuck("could not answer the telephone");
    p.look(o.place().thing("phone")->at);
    p.shot("off-the-hook");
    p.look({0.2f, 1.55f, -3});
    p.shot("on-the-line");
    for (int asked = 0; asked < 2; ++asked) {
        for (int k = 0; k < 2400 && !g.choosing(); ++k) p.tick();
        if (!g.choosing()) p.stuck("Walt was not asked anything");
        p.wait(0.6f);
        p.shot(asked ? "second-question" : "question");
        if (p.options.holdBack) p.press(&Input::down);  // one question, and that is enough
        p.press(&Input::use);
    }
    for (int k = 0; k < 1200 && !g.writing(); ++k) p.tick();
    if (!g.writing()) p.stuck("the case was never written down");
    p.wait(4);
    p.shot("writing");
    for (int k = 0; k < 900 && o.state() == State::Writing; ++k) p.tick();
    if (o.state() != State::Ready || g.bookOpen() || g.story().notes().size() != (p.options.holdBack ? 2 : 3)) p.stuck("the notebook did not close");
    p.hush();
    for (const vec2 to : {vec2(-1.5f, 0.1f), vec2(0.0f, 0.4f), vec2(1.2f, 1.7f)}) p.go(to, 0.4f);
    p.look(o.place().thing("hat")->at);
    p.wait(0.4f);
    p.shot("hat");
    p.press(&Input::use);
    if (p.options.holdBack) {  // somebody who has not looked in his wallet
        p.wait(3);
        if (g.card() != "photo") p.stuck("he left without his wallet");
        p.shot("wallet");
        for (int k = 0; k < 600 && o.state() == State::Ready; ++k) {
            Input in;
            in.use = !g.speaking() && k % 15 == 0;
            p.tick(in);
        }
    }
    if (o.state() != State::Leaving) p.stuck("could not take the hat");
    p.wait(1.4f);
    p.shot("lamp-out");
    p.wait(1.9f);
    p.shot("sign-out");
    for (int k = 0; k < 600 && &g.chapter() == static_cast<Chapter*>(&o); ++k) p.tick();
    if (&g.chapter() != static_cast<Chapter*>(&g.diner())) p.stuck("the office never ended");
    std::printf("The office took %.0f s\n", p.clock);
}

void playDiner(Player& p) {
    Game& g = p.game;
    Diner& d = g.diner();
    using State = Diner::State;
    const float began = p.clock;
    for (int k = 0; k < 300 && d.state() == State::Arriving; ++k) p.tick();
    p.wait(3.5f);
    p.shot("neon");
    p.hint("no-diner");
    p.hush();
    p.go({3.6f, 11.0f}, 0.3f);
    p.examine("dark", true);
    p.go({-2.2f, 9.6f}, 0.3f);
    p.examine("sign", true);
    p.look({1.0f, 1.2f, 0});
    p.shot("windows");
    p.go({3.95f, 4.6f}, 0.2f);
    p.go({3.95f, 3.5f}, 0.2f);
    p.look({3.95f, 1.05f, 2.27f});
    p.tick();
    p.shot("diner-door");
    if (g.aimedAt() != "enter") p.stuck("cannot reach the door");
    p.press(&Input::use);
    p.wait(1.0f);
    p.go({3.9f, 1.3f}, 0.2f);
    p.look({-0.6f, 1.2f, -0.6f});
    p.wait(1.0f);
    p.shot("everyone-looks");
    if (d.state() != State::Inside) p.stuck("nobody noticed him come in");
    p.go({3.2f, 0.76f}, 0.2f);
    p.go({0.9f, 0.76f}, 0.2f);
    p.look({0.6f, 0.60f, 0.14f});
    p.tick();
    if (g.aimedAt() != "stool") p.stuck("cannot sit down");
    p.press(&Input::use);
    if (d.state() != State::Talking) p.stuck("nobody talked to him");
    const auto toward = [&](int who) { return vec3(d.place().stand[who] * glm::vec4(d.place().eyes[who] - vec3(0, 0.03f, 0.05f), 1)); };
    struct Moment { const char* words; int who; const char* name; float wait; };
    const Moment moments[] = {{"Sit down before", 0, "dot", 1.5f}, {"Howard? Sure.", 0, "pouring", 1.7f}, {"He asked me how", 1, "earl", 1.2f}, {"Here? Nobody", 1, "nobody-leaves", 1.0f}, {"We're very happy", 2, "very-happy", 0.6f}, {"You look tired", 0, "tell-the-lake", 1.4f}};
    for (const Moment& m : moments) {
        p.listen(m.words, 80);
        p.look(toward(m.who));
        p.wait(m.wait);
        p.shot(m.name);
    }
    p.hush();
    if (d.state() != State::Free) p.stuck("the talk never ended");

    // Too early to go.
    p.go({3.3f, 0.76f}, 0.2f);
    p.go({3.9f, 1.2f}, 0.2f);
    p.look({3.95f, 1.10f, 2.27f});
    p.press(&Input::use);
    if (d.state() != State::Free || !g.speaking()) p.stuck("he left without asking about anyone");
    if (g.subtitle() != dinerScript().asides.at("no-mugs")[0].text) p.stuck("he did not say what is missing");
    p.hush();
    const auto talk = [&](int who, const std::string& id) {
        p.look(toward(who));
        p.tick();
        if (g.aimedAt() != id) p.stuck("cannot talk to " + id);
        p.press(&Input::use);
        if (!g.speaking()) p.stuck(id + " says nothing");
        p.wait(0.8f);
        p.shot("talk-" + id);
        p.hush();
        p.wait(1.0f);
    };
    if (p.options.holdBack) {  // somebody who only ever talks to people
        p.go({1.3f, 0.76f}, 0.2f);
        talk(0, "dot");
        p.go({0.3f, 0.76f}, 0.2f);
        talk(1, "earl");
        talk(1, "earl");
        if (g.story().stage() != Stage::Reasoning) p.stuck("everybody has said everything and there is no sentence");
        p.go({3.3f, 0.76f}, 0.2f);
        p.go({3.9f, 1.2f}, 0.2f);
        p.look({3.95f, 1.10f, 2.27f});
        p.press(&Input::use);
        if (!g.bookOpen()) p.stuck("the notebook did not open at the door");
        p.shot("at-the-door");
        p.hush();
        p.press(&Input::book);
        p.wait(0.5f);
    }
    p.examine("photo", true);
    p.examine("calendar", true);
    p.examine("board", true);
    p.go({3.9f, 0.1f}, 0.2f);
    p.examine("jukebox", true);
    p.go({3.2f, 0.76f}, 0.2f);
    p.go({1.3f, 0.76f}, 0.2f);
    p.examine("mugs", true);
    p.go({0.5f, 0.74f}, 0.1f);
    p.examine("booths", true);
    p.go({-0.1f, 0.76f}, 0.2f);
    p.examine("cup", true);
    talk(1, "earl");
    p.go({-4.2f, 0.76f}, 0.2f);
    talk(2, "harry");
    p.go({0.3f, 0.76f}, 0.2f);
    if (g.story().stage() != Stage::Reasoning) p.stuck("ten mugs and no sentence");

    p.press(&Input::book);
    p.wait(0.6f);
    p.press(&Input::down);  // two: wrong
    p.press(&Input::right), p.press(&Input::down), p.press(&Input::down);
    p.press(&Input::right), p.press(&Input::use);
    if (g.story().stage() != Stage::Reasoning || !g.speaking()) p.stuck("a wrong number was not refused");
    p.shot("missing");
    p.hush();
    p.press(&Input::right), p.press(&Input::down);
    p.press(&Input::left), p.press(&Input::use);
    if (g.story().stage() != Stage::Solved) p.stuck("four people was refused");
    p.wait(1);
    p.shot("missing-four");
    p.hush();
    p.press(&Input::book);
    p.wait(0.5f);
    p.hint("no-way");
    talk(0, "dot");
    if (d.state() != State::Told) p.stuck("she did not tell him the way");
    p.hint(Chapter::kNothing);
    p.go({3.2f, 0.76f}, 0.2f);
    p.go({3.85f, 1.2f}, 0.2f);
    p.look({3.95f, 1.10f, 2.27f});
    p.press(&Input::use);
    if (d.state() != State::Glance) p.stuck("cannot leave the diner");
    for (const char* name : {"look-back", "clearing", "fresh-cup", "second-cup"}) {
        p.wait(1.75f);
        p.shot(name);
    }
    for (int k = 0; k < 600 && &g.chapter() == static_cast<Chapter*>(&d); ++k) p.tick();
    if (&g.chapter() != static_cast<Chapter*>(&g.gatehouse())) p.stuck("the diner never ended");
    std::printf("The diner took %.0f s\n", p.clock - began);
}

void playGatehouse(Player& p) {
    Game& g = p.game;
    Gatehouse& h = g.gatehouse();
    using State = Gatehouse::State;
    const float began = p.clock;
    p.wait(4);
    p.shot("headlights");
    p.wait(5.5f);
    p.shot("engine-off");
    for (int k = 0; k < 900 && h.state() != State::Looking; ++k) p.tick();
    p.look({-1.1f, 1.8f, 2.5f});
    p.wait(2.5f);
    p.shot("yard");

    // Round the front of the car to the passenger side, and across to the door.
    for (const vec2 to : {vec2(1.6f, 6.3f), vec2(2.1f, 3.9f), vec2(4.3f, 4.1f), vec2(5.1f, 4.9f)}) p.go(to, 0.3f);
    p.examine("sandal", true);
    p.go({6.2f, 4.2f}, 0.3f);
    p.look({40, 1.6f, 5});
    p.shot("dam-road");
    for (const vec2 to : {vec2(4.3f, 4.0f), vec2(1.2f, 4.4f), vec2(-0.2f, 4.0f)}) p.go(to, 0.3f);
    p.examine("milk", true);
    p.go({-1.1f, 3.8f}, 0.2f);
    p.look({-1.1f, 1.05f, 2.42f});
    p.tick();
    if (g.aimedAt() != "frontdoor") p.stuck("cannot reach the front door");
    p.press(&Input::use);
    p.wait(1.6f);
    p.shot("front-door");
    p.go({-1.1f, 1.5f}, 0.2f);
    p.examine("depths", true);
    p.look({0.8f, 1.2f, -2.2f});
    p.wait(1);
    p.shot("inside");

    p.go({-0.3f, 0.9f});
    p.go({-1.2f, 0.4f});
    p.examine("chart", true);
    p.examine("wallphone", true);
    p.go({-1.2f, -0.9f});
    p.examine("card", true);
    p.look({-1.45f, 1.05f, -2.24f});
    p.press(&Input::use);
    if (!g.speaking()) p.stuck("the iron door said nothing");
    p.hush();
    p.go({-0.1f, -0.95f}, 0.2f);
    p.examine("newspaper", true);
    const bool hasty = p.options.holdBack;  // goes by the desk without reading what is on it, or in it
    if (!hasty) p.examine("log", true);
    p.go({0.0f, -0.2f}, 0.2f);
    p.go({1.15f, -0.6f}, 0.2f);
    p.look(h.place().thing("phone")->at);
    p.examine("phone", true);
    const auto searchDesk = [&] {
        p.look(p.find("drawer").at);
        p.tick();
        if (g.aimedAt() != "drawer") p.stuck("cannot reach the drawer");
        p.press(&Input::use);
        p.wait(1);
        p.shot("drawer");
        p.examine("money", true);
        p.examine("list", true);
    };
    if (!hasty) searchDesk();
    p.go({1.3f, -0.3f}, 0.2f);
    p.examine("map", true);
    p.go({1.2f, 0.6f}, 0.2f);
    p.examine("photo", true);
    p.examine("coffee", true);

    // The key the card asks for, and then the one the log asks for.
    p.go({-0.2f, 0.5f}, 0.3f);
    for (const int hook : {4, stairHook()}) {
        p.go({-1.3f, -1.05f}, 0.2f);
        p.look(p.find("hook" + std::to_string(hook)).at);
        p.wait(0.3f);
        p.shot("hook");
        if (g.aimedAt() != "hook" + std::to_string(hook)) p.stuck("cannot reach the key");
        p.press(&Input::use);
        if (h.carrying() != hook) p.stuck("the key stayed where it was");
        p.look({-1.45f, 1.05f, -2.24f});
        p.press(&Input::use);
        if (h.state() == State::Open || !g.speaking()) p.stuck("the iron door should have stayed shut");
        p.shot("wrong-key");
        p.hush();
    }
    if (h.state() != State::Ringing) p.stuck("the green telephone never rang");
    p.go({-0.2f, -0.2f}, 0.2f);
    p.go({1.15f, -0.6f}, 0.2f);
    p.look(h.place().thing("phone")->at);
    p.wait(0.5f);
    p.shot("green-phone");
    p.press(&Input::use);
    if (h.state() != State::Call) p.stuck("could not answer the green telephone");
    p.look({0.7f, 1.6f, -2.3f});
    for (int k = 0; k < 1500 && h.state() != State::Pause; ++k) p.tick();
    p.wait(1.8f);
    p.shot("water");
    for (int k = 0; k < 1500 && h.state() != State::Open; ++k) p.tick();
    if (h.state() != State::Open) p.stuck("Helen never hung up");
    if (hasty) {
        p.wait(2.5f);
        if (g.card() != "log") p.stuck("he never read the log beside the telephone");
        p.shot("log-by-the-phone");
        p.hush();
    }
    const auto toTheStair = [&] {
        p.go({-0.2f, -0.2f}, 0.2f);
        p.go({-1.3f, -1.05f}, 0.2f);
        p.look({-1.45f, 1.05f, -2.24f});
        p.tick();
        p.press(&Input::use);
    };
    toTheStair();
    if (hasty) {
        if (!g.speaking()) p.stuck("he left without a word about the desk");
        p.hush();
        p.go({-0.2f, -0.2f}, 0.2f);
        p.go({1.15f, -0.6f}, 0.2f);
        searchDesk();
        toTheStair();
    }
    p.wait(3.6f);
    p.look({-1.45f, 0.9f, -4});
    p.shot("foot-stair");
    p.go({-1.45f, -2.4f}, 0.2f);
    p.look({-1.45f, -6, -16});
    p.shot("steps");
    for (int k = 0; k < 900 && &g.chapter() == static_cast<Chapter*>(&h); ++k) {
        Input in;
        p.turn({-1.45f, -8, -18}, in);
        in.move.y = 1;
        p.tick(in);
    }
    if (&g.chapter() != static_cast<Chapter*>(&g.wellhouse())) p.stuck("the foot stair goes nowhere");
    std::printf("The gatehouse took %.0f s\n", p.clock - began);
}

void playWellHouse(Player& p) {
    Game& g = p.game;
    p.wait(3);
    p.shot("arrival");
    p.wait(3);
    p.go({0.3f, 38.6f});
    p.examine("prints", true);
    p.go({-2.6f, 34.0f});
    p.examine("transit", true);
    p.go({-1.5f, 27.0f});
    p.look(vec3(g.wellhouse().figure().x, 1.3f, g.wellhouse().figure().y));
    p.shot("figure-far");
    p.go({-5.0f, 20.8f});
    p.examine("figure", true);
    p.go({3.3f, 22.6f});
    p.examine("truck", true);
    p.go({4.6f, 12.4f});
    p.examine("swing", true);
    p.go({0.4f, 12.5f});
    p.look({0.6f, 1.3f, 4});
    p.shot("house");
    p.go({-6.4f, 8.0f});
    p.go({-6.0f, -6.0f});
    p.go({-4.4f, -9.4f});
    p.examine("stove", true);
    p.look({0, 4.0f, -60});
    p.shot("town");
    p.hint("no-wellhouse");
    p.go({-6.0f, -6.0f});
    p.go({-6.4f, 8.0f});
    p.go({1.7f, 7.6f});
    p.examine("phone", true);
    p.go({-0.1f, 6.4f});
    p.examine("door", true);
    p.go({0, 5.0f});
    p.go({0, 2.2f});
    p.wait(1.5f);
    p.look({0, 0.5f, -0.5f});
    p.shot("room");
    p.hint("");
    p.go({0.55f, 1.5f});
    p.examine("well", true);

    // Round the room, looking at whatever is near.
    std::vector<std::string> left = {"canvas", "lantern", "sandal", "sweater", "lead", "box", "overflow", "floor"};
    for (float a = 0.35f; a < 6.0f && !left.empty(); a += 0.32f) {
        const vec2 spot(1.75f * std::sin(a), 1.75f * std::cos(a));
        p.go(spot, 0.3f);
        for (size_t k = 0; k < left.size();) {
            const Thing* t = g.chapter().place().thing(left[k]);
            const float d = glm::distance(vec2(t->at.x, t->at.z), g.position());
            if (d < t->reach * 0.8f && d > 0.4f) {
                p.examine(left[k], true);
                left.erase(left.begin() + static_cast<long>(k));
            } else {
                ++k;
            }
        }
    }
    if (!left.empty()) p.stuck("never got near " + left[0]);
    if (g.story().stage() != Stage::Reasoning) p.stuck("every fact is found but the notebook has no sentence");

    p.press(&Input::book);
    p.wait(0.6f);
    p.shot("notebook");
    p.press(&Input::down);   // the door: wrong
    p.press(&Input::right), p.press(&Input::down), p.press(&Input::down);
    p.press(&Input::right), p.press(&Input::down), p.press(&Input::down);
    p.press(&Input::right), p.press(&Input::use);
    if (g.story().stage() != Stage::Reasoning || !g.speaking()) p.stuck("a wrong sentence was not refused");
    p.shot("wrong");
    p.hush();
    p.press(&Input::right), p.press(&Input::down), p.press(&Input::down);
    p.press(&Input::left), p.press(&Input::use);
    if (g.story().stage() != Stage::Solved) p.stuck("the right sentence was refused");
    p.wait(1);
    p.shot("solved");
    for (int k = 0; k < 900 && g.story().stage() == Stage::Solved; ++k) p.tick();
    if (g.story().stage() != Stage::Ringing) p.stuck("the telephone never rang");

    // Back round the well to the door, and out.
    for (float a = std::atan2(g.position().x, g.position().y); std::abs(a) > 0.35f; a -= a > 0 ? 0.3f : -0.3f) p.go({1.75f * std::sin(a), 1.75f * std::cos(a)}, 0.3f);
    p.go({0, 2.3f});
    p.shot("way-out");
    p.go({0, 5.2f});
    p.go({1.5f, 7.4f});
    p.look(g.wellhouse().phone());
    p.wait(0.5f);
    p.shot("ringing");
    p.press(&Input::use);
    if (g.story().stage() != Stage::OnCall) p.stuck("could not answer the telephone");
    for (int k = 0; k < 1500 && !g.choosing(); ++k) p.tick();
    if (!g.choosing()) p.stuck("Helen never got an answer");
    p.answer(1);
    if (g.story().stage() != Stage::Called) p.stuck("the call did not end");
    p.hush();
    p.hint("no-street");
    if (glm::distance(vec2(g.wellhouse().figure()), g.position()) > 3.0f) p.stuck("nobody is standing behind Walt");
    p.look({g.wellhouse().figure().x, 1.35f, g.wellhouse().figure().y});
    p.shot("behind-you");
    p.wait(1);
    p.press(&Input::book);
    p.wait(2.6f);
    p.shot("ink");
    p.wait(6);
    p.shot("ink-gone");
    p.press(&Input::book);

    p.go({3.2f, 9.6f}, 0.4f);
    p.go({1.5f, 34.0f}, 0.4f);
    p.go({1.0f, 36.5f}, 0.4f);
    p.shot("flood");
    p.hush();
    p.go({6.5f, 9.0f}, 0.4f);
    p.go({6.5f, -7.0f}, 0.4f);
    p.go({0.5f, -18.0f}, 0.4f);
    p.shot("main-street");
    for (int k = 0; k < 900 && g.story().stage() != Stage::Left; ++k) {
        Input in;
        p.turn({0.3f, 1.4f, -40}, in);
        in.move.y = 1;
        p.tick(in);
    }
    if (g.story().stage() != Stage::Left) p.stuck("cannot get to Main Street");
    for (int k = 0; k < 900 && &g.chapter() == static_cast<Chapter*>(&g.wellhouse()); ++k) p.tick();
    if (&g.chapter() != static_cast<Chapter*>(&g.postoffice())) p.stuck("the well house never ended");
}

void playPostOffice(Player& p) {
    Game& g = p.game;
    PostOffice& h = g.postoffice();
    p.wait(3);
    p.shot("street");
    p.wait(3);

    // Up the hill, stopping at everything on the way that is not in the post office.
    std::vector<Thing> all = h.place().things, there;
    h.targets(g, all);
    for (const Thing& t : all)
        if (!t.inside) there.push_back(t);
    std::sort(there.begin(), there.end(), [](const Thing& a, const Thing& b) { return a.at.z - (a.id == "wife" ? 0.6f : 0) > b.at.z - (b.id == "wife" ? 0.6f : 0); });  // she stands in a doorway
    const auto visit = [&](const std::string& id) {
        const Thing t = p.find(id);
        const float back = t.reach * 0.62f;
        p.go({(t.at.x < 0 ? -1 : 1) * 1.6f, t.at.z}, 0.5f);
        p.go({glm::clamp(t.at.x < 0 ? t.at.x + back : t.at.x - back, -4.6f, 4.6f), t.at.z}, 0.25f);
        p.examine(id, true);
        p.go({(t.at.x < 0 ? -1 : 1) * 1.6f, g.position().y}, 0.5f);
    };
    std::vector<std::string> above;
    for (const Thing& t : there) {
        if (t.at.z < -15) above.push_back(t.id);
        else visit(t.id);
        if (t.id == "wife") {  // have they moved?
            p.go({0, 3.5f}, 0.4f);
            p.wait(2);
            p.look({4.9f, 0, 9.6f});
            p.wait(0.6f);
            p.shot("looking-back");
            p.hush();
            // She comes off her step once his back is turned, and then there is nothing in front of the door behind it
            // but its lock: he can lean on it as long as he likes.
            const auto onStep = [&] {
                std::vector<Thing> now;
                h.targets(g, now);
                return std::any_of(now.begin(), now.end(), [](const Thing& w) { return w.id == "wife" && w.at.x < -5.2f; });
            };
            p.look({0, 1.5f, -8});
            for (int k = 0; k < 600 && onStep(); ++k) p.tick();
            if (onStep()) {
                std::printf("She stayed on her step: the door behind her was not tried\n");
            } else {
                const Thing door = p.find("nohouse");
                p.go({-3.2f, door.at.z - 1.8f}, 0.3f);
                p.go({door.at.x + 0.65f, door.at.z - 0.8f}, 0.2f);
                p.go({door.at.x + 0.65f, door.at.z}, 0.15f);
                p.push({door.at.x - 2.3f, door.at.z}, 3);
                if (g.position().x < door.at.x) p.stuck("walked through a locked door");
                p.go({-1.6f, door.at.z - 2.0f}, 0.5f);
            }
        }
    }
    p.go({-0.5f, -14}, 0.3f);
    p.look({-6, 1.4f, -14});
    p.shot("post-office");
    p.hint("no-post");
    p.go({-3.3f, -14}, 0.2f);
    p.go({-5.6f, -14}, 0.2f);
    p.wait(2);
    p.shot("inside");
    const auto stand = [&](const std::string& id, vec2 at) { p.go(at, 0.2f), p.examine(id, true); };
    for (const Thing& t : h.place().things)
        if (t.inside) std::printf("  %s at %.2f %.2f %.2f, eye %.2f %.2f\n", t.id.c_str(), t.at.x, t.at.y, t.at.z, t.eye.x, t.eye.z);
    stand("phone", {-6.45f, -12.4f});
    stand("clock", {-6.4f, -13.6f});
    stand("counter", {-6.4f, -15.2f});
    p.hint("no-register");
    stand("tally", {p.find("tally").eye.x, p.find("tally").at.z});
    stand("vacate", {p.find("tally").eye.x, p.find("tally").at.z});
    p.go({-6.4f, -11.2f}, 0.2f);
    p.go({-8.4f, -11.2f}, 0.2f);
    for (const char* id : {"note", "route", "letter", "hale", "shelves"}) {
        const Thing t = p.find(id);
        const vec2 to = vec2(t.lean ? t.eye.x : t.at.x + 0.8f, t.lean ? t.eye.z : t.at.z + 0.6f);
        stand(id, {glm::clamp(to.x, -9.6f, -8.15f), glm::clamp(to.y, -16.9f, -11.0f)});
    }

    // The drawer: first the way the Commission would have it.
    p.go({-8.6f, -14.2f}, 0.2f);
    p.look(p.find("cashdrawer").at);
    p.tick();
    p.press(&Input::use);
    p.wait(1.5f);
    p.shot("lock");
    const auto number = [&](std::vector<int> n) {
        for (int k = 0; k < 6; ++k) p.press(&Input::left);
        while (h.chosen() != 0) p.press(&Input::left);
        for (int d : n) {
            Input in;
            in.number = d;
            p.tick(in);
            p.wait(0.3f);
        }
    };
    p.press(&Input::up), p.press(&Input::up), p.press(&Input::down);
    if (h.wheel(0) != 1) p.stuck("the wheels do not turn");
    number({7, 8, 9, 8, 9});
    p.press(&Input::use);
    if (h.open() || !g.speaking()) p.stuck("the wrong number was not refused");
    p.shot("wrong-number");
    p.wait(3);
    p.press(&Input::back);
    p.wait(1);
    if (h.handling()) p.stuck("cannot let go of the lock");
    p.hint("no-luck");
    p.look(p.find("cashdrawer").at);
    p.tick();
    p.press(&Input::use);
    p.wait(1.5f);
    number(drawerNumber());
    p.shot("right-number");
    p.press(&Input::use);
    if (!h.open()) p.stuck("the drawer did not open");
    p.wait(2.3f);
    p.shot("drawer");
    p.examine("register", true);
    p.examine("schoolkey");
    if (g.story().stage() != Stage::Reasoning) p.stuck("every fact is found but the notebook has no sentence");

    p.press(&Input::book);
    p.wait(0.6f);
    p.shot("notebook");
    p.press(&Input::down);  // forty-one: wrong
    p.press(&Input::right), p.press(&Input::down), p.press(&Input::down);
    p.press(&Input::right), p.press(&Input::down), p.press(&Input::down);
    p.press(&Input::right), p.press(&Input::use);
    if (g.story().stage() != Stage::Reasoning || !g.speaking()) p.stuck("a wrong sentence was not refused");
    p.hush();
    p.press(&Input::right), p.press(&Input::down);
    p.press(&Input::left), p.press(&Input::use);
    if (g.story().stage() != Stage::Solved) p.stuck("the right sentence was refused");
    p.wait(1);
    p.shot("solved");
    for (int k = 0; k < 1200 && g.story().stage() == Stage::Solved; ++k) p.tick();
    if (g.story().stage() != Stage::Ringing) p.stuck("the telephone never rang");
    p.go({-8.4f, -11.2f}, 0.2f);
    p.go({-6.4f, -11.2f}, 0.2f);
    p.go({-6.45f, -12.4f}, 0.2f);
    p.look(p.find("phone").at);
    p.wait(0.4f);
    p.press(&Input::use);
    if (g.story().stage() != Stage::OnCall) p.stuck("could not answer the telephone");
    for (int k = 0; k < 1500 && !g.choosing(); ++k) p.tick();
    if (!g.choosing()) p.stuck("Helen never got an answer");
    p.answer(2);
    if (g.story().stage() != Stage::Called) p.stuck("the call did not end");
    while (g.speaking()) p.tick();
    p.wait(5.5f);
    if (g.told(g.wellhouse())) {
        if (g.card() != "page") p.stuck("he did not look back at the page");
        p.shot("page");
    }
    p.hush();
    p.press(&Input::book);
    p.wait(2.6f);
    p.shot("ink");
    p.press(&Input::book);

    p.go({-5.6f, -14}, 0.2f);
    p.look({3, 0.8f, -12});
    p.shot("through-the-door");
    p.go({-3.2f, -14}, 0.2f);
    p.look({0.3f, 0.6f, 2});
    p.wait(1);
    p.shot("in-the-road");
    p.hush();
    p.go({-0.5f, -16.2f}, 0.3f);
    p.examine("small", true);
    p.hint("no-school");
    p.go({-3.0f, -11}, 0.4f);
    p.go({-3.3f, 8}, 0.6f);
    p.go({-3.3f, 14}, 0.6f);
    p.look({0, -4, 24});
    p.wait(1);
    p.shot("flood");
    p.hush();
    p.go({-3.3f, 8}, 0.6f);
    p.go({-3.2f, -14}, 0.5f);
    p.go({-1.0f, -18.5f}, 0.5f);
    for (const std::string& id : above) visit(id);
    p.go({0, -29}, 0.4f);
    p.look({h.small().x, g.eye().y - 0.8f, h.small().y});
    p.shot("behind-you");
    p.go({0, -31}, 0.3f);
    for (int k = 0; k < 900 && g.story().stage() != Stage::Left; ++k) {
        Input in;
        p.turn({0.3f, 3.4f, -60}, in);
        in.move.y = 1;
        p.tick(in);
    }
    if (g.story().stage() != Stage::Left) p.stuck("cannot get to the school");
    p.shot("to-the-school");
    for (int k = 0; k < 900 && &g.chapter() == &h; ++k) p.tick();
    if (&g.chapter() != &g.school()) p.stuck("the schoolroom never came");
}

void playSchool(Player& p) {
    Game& g = p.game;
    School& h = g.school();
    using Lake = School::Lake;
    const auto until = [&](const char* what, float seconds, auto&& done) {
        for (float t = 0; t < seconds; t += kDt) {
            if (done()) return;
            p.tick();
        }
        p.stuck(what);
    };
    const auto stand = [&](const std::string& id, vec2 at) { p.go(at, 0.12f), p.examine(id, true); };
    // Between the desks there are two ways, and the front of the room joins them.
    const auto aisle = [&](float x, float z) {
        const float now = g.position().x < 0 ? -0.85f : 0.85f, to = x < 0 ? -0.85f : 0.85f;
        if (now != to) p.go({now, -2.25f}, 0.15f);
        p.go({to, z}, 0.12f);
    };
    p.wait(8);
    p.shot("street");
    p.hush();
    stand("swing", {p.find("swing").at.x * 0.7f, p.find("swing").at.z + 1.6f});
    p.go({0.4f, 8}, 0.3f);
    p.examine("belfry", true);
    p.examine("name", true);
    p.go({5.2f, 6.0f}, 0.2f);
    p.examine("meetinghouse", true);
    p.go({0, 6.0f}, 0.15f);
    p.hint("no-school");
    p.examine("schooldoor");
    p.wait(2);
    p.shot("door-open");
    p.go({0, 2.2f}, 0.2f);
    p.look({0, 1.2f, -3.8f});
    p.wait(0.6f);
    p.shot("inside");
    p.go({0.85f, 1.2f}, 0.1f);
    p.look({0, 1.25f, -3.8f});
    until("the telephone never rang", 12, [&] { return h.ringing(); });
    p.shot("howard");
    p.hint("no-answer");
    // He can look about while it rings.
    stand("frames", {0.85f, -0.35f});
    aisle(1, -2.25f);
    stand("stove", {2.2f, -2.05f});
    stand("howard", {0.4f, -2.25f});
    stand("watch", {0.0f, -2.25f});
    p.go({-1.15f, -2.5f}, 0.15f);
    stand("board", {-1.2f, -3.75f});
    p.go({-1.15f, -2.5f}, 0.15f);
    aisle(1, -2.25f);
    p.go({2.1f, -3.65f}, 0.15f);
    p.look(p.find("phone").at);
    p.tick();
    p.shot("phone");
    p.press(&Input::use);
    if (h.ringing()) p.stuck("could not answer the telephone");
    p.look({0.3f, 1.2f, -3.8f});
    for (int asked = 0; asked < 5; ++asked) {
        until("she was never asked", 25, [&] { return g.choosing(); });
        p.wait(0.6f);
        if (asked == 0) p.shot("questions");
        if (asked % 2 && asked < 4) p.press(&Input::down);  // not in the order they are written
        p.press(&Input::use);
        if (g.choosing()) p.stuck("a question was not asked");
        p.wait(2.6f);
        if (asked < 2) p.shot("answer");
    }
    p.hush();
    if (g.story().stage() != Stage::Searching) p.stuck("the sentence came before the watch");
    p.hint("no-watch");
    p.go({0.0f, -2.25f}, 0.12f);
    p.examine("watch-open", true);
    p.wait(0.5f);
    p.shot("watch-on-the-table");
    if (g.story().stage() != Stage::Reasoning) p.stuck("every fact is found but the notebook has no sentence");
    p.press(&Input::book);
    p.wait(0.6f);
    p.shot("notebook");
    p.press(&Input::down), p.press(&Input::down);  // Wednesday: wrong
    p.press(&Input::right), p.press(&Input::down), p.press(&Input::down);
    p.press(&Input::right), p.press(&Input::up);
    p.press(&Input::right), p.press(&Input::use);
    if (g.story().stage() != Stage::Reasoning || !g.speaking()) p.stuck("a wrong sentence was not refused");
    p.hush();
    p.press(&Input::right), p.press(&Input::up);
    p.press(&Input::left), p.press(&Input::use);
    if (g.story().stage() != Stage::Solved) p.stuck("the right sentence was refused");
    p.wait(1);
    p.shot("solved");
    p.wait(4);
    if (g.bookOpen()) p.press(&Input::book);
    p.hush();

    // She is still on the line.
    p.hint("no-word");
    p.go({2.1f, -3.65f}, 0.15f);
    p.look(p.find("phone").at);
    p.tick();
    p.shot("off-the-hook");
    p.press(&Input::use);
    if (g.story().stage() != Stage::OnCall) p.stuck("could not pick it up again");
    p.look({0, 1.2f, -3.0f});
    p.wait(1);
    p.shot("four-years");
    until("the call did not end", 25, [&] { return g.story().stage() == Stage::Called; });
    p.wait(0.5f);
    if (static_cast<SchoolPlace&>(g.chapter().place()).open) p.stuck("the door opened again after the call, and he could walk out on the lesson");
    p.press(&Input::book);
    p.wait(1.5f);
    p.shot("ink");
    if (g.bookOpen()) p.press(&Input::book);
    until("the lake never came", 12, [&] { return h.lake() == Lake::Coming; });
    aisle(1, -0.6f);
    p.look({-0.2f, 1.3f, 3.9f});
    p.shot("coming-1");
    p.look({-1.2f, 2.4f, -4.5f});
    p.wait(0.8f);
    p.shot("coming-2");
    p.look({0, 1.2f, -3.8f});
    p.wait(1.0f);
    p.shot("coming-3");
    until("the lake never closed over him", 12, [&] { return h.lake() == Lake::Here; });
    p.shot("over-his-head");
    p.wait(1.6f);
    p.shot("breath");
    p.wait(2);
    p.look({g.eye().x, 3.2f, g.eye().z - 1.4f});
    p.shot("hat");
    p.wait(4);
    p.look({-0.6f, 1.2f, -3.8f});
    p.shot("lesson");
    p.hush();
    aisle(1, 2.6f);
    p.go({0.2f, 3.2f}, 0.2f);
    p.look({0, 1.3f, -4.0f});
    p.wait(0.5f);
    p.shot("lesson-from-the-door");
    const auto door = [&] {
        aisle(g.position().x, 2.4f);
        p.go({0.1f, 2.9f}, 0.2f);
        p.look(p.find("door").at);
        p.tick();
        if (g.aimedAt() != "door") p.stuck("cannot reach the door");
        p.press(&Input::use);
    };
    door();
    if (h.lake() != Lake::Here || !g.speaking()) p.stuck("the door opened too early");
    p.hush();
    for (const char* id : {"coats", "window", "fire", "teacher"}) {
        const Thing t = p.find(id);
        std::printf("  %s at %.2f %.2f %.2f, reach %.2f\n", id, t.at.x, t.at.y, t.at.z, t.reach);
    }
    aisle(1, -2.25f);
    stand("fire", {2.2f, -2.05f});
    stand("coats", {2.0f, -2.4f});
    aisle(-1, -2.25f);
    p.go({-2.7f, -2.1f}, 0.15f);
    stand("window", {-2.6f, -1.0f});
    p.go({-2.7f, -2.1f}, 0.15f);
    stand("schoolmap", {-2.65f, -2.75f});
    p.wait(0.6f);
    p.go({-2.7f, -2.1f}, 0.15f);
    aisle(-1, -2.25f);
    stand("teacher", {0.0f, -2.25f});
    stand("daybook", {-0.1f, -2.25f});
    p.wait(0.4f);
    // Every lid, from the aisle beside it.
    for (const char* id : {"desk-joan", "desk-tom", "desk-annie", "desk-hale", "desk-william", "desk-peter"}) {
        const vec3 at = p.find(id).at;
        aisle(at.x < -0.2f ? -1.0f : 1.0f, at.z + 0.50f);
        p.examine(id, true);
    }
    door();
    if (h.lake() != Lake::Here) p.stuck("the door opened without the key");
    p.hush();

    // His sentence, first with the wrong end on it.
    aisle(-1, -2.25f);
    p.go({-1.15f, -2.5f}, 0.15f);
    p.go({-1.2f, -3.75f}, 0.12f);
    const auto write = [&](int name) {
        p.look(p.find("chalkboard").at);
        p.tick();
        if (g.aimedAt() != "chalkboard") p.stuck("cannot reach the blackboard");
        p.press(&Input::use);
        until("he was never asked what to write", 20, [&] { return g.choosing(); });
        p.wait(0.6f);
        if (name == 1) p.shot("chalk");
        for (int k = 0; k < name; ++k) p.press(&Input::down);
        p.press(&Input::use);
    };
    write(3);
    p.wait(0.5f);
    if (h.handling()) p.stuck("cannot put the chalk down");
    write(1);
    p.wait(2.0f);
    p.shot("writing");
    // The chalk is not his to put down, so Esc is the menu here, as it is anywhere else.
    p.press(&Input::back);
    if (g.screen() != Game::Screen::Paused) p.stuck("no menu while he is writing");
    p.press(&Input::back);
    if (g.screen() != Game::Screen::Playing || !h.handling()) p.stuck("the menu took the chalk out of his hand");
    until("he never stopped writing", 12, [&] { return !h.handling(); });
    p.wait(1);
    p.shot("wrong-name");
    p.hush();
    p.wait(7);
    write(0);
    until("he never stopped writing", 12, [&] { return !h.handling(); });
    p.shot("his-name");
    until("Howard never looked up", 8, [&] { return g.subtitle().rfind("She wanted", 0) == 0; });
    p.wait(2);
    p.shot("face-1");
    until("he never came to the box", 40, [&] { return g.subtitle().rfind("My box.", 0) == 0; });
    p.wait(1.0f);
    p.shot("key-1");
    p.wait(0.8f);
    p.shot("key-2");
    until("he never gave him the key", 6, [&] { return h.keyTaken(); });
    p.shot("key-3");
    until("he never got to the end", 40, [&] { return g.subtitle().rfind("It doesn't take it", 0) == 0; });
    p.wait(1.5f);
    p.shot("face-2");
    until("the smile never came back", 40, [&] { return g.subtitle().rfind("Hello.", 0) == 0; });
    p.wait(1.6f);
    p.shot("smile");
    p.hush();
    p.press(&Input::book);
    p.wait(0.6f);
    p.shot("notebook-key");
    p.press(&Input::book);
    p.go({-1.15f, -2.5f}, 0.15f);
    door();
    until("the lake never went", 6, [&] { return h.lake() == Lake::Going && h.place().inside({0, 0, 0}); });
    p.wait(1.5f);
    p.shot("door-closing-over");
    p.wait(3.0f);
    p.shot("going-1");
    p.wait(2.5f);
    p.shot("going-2");
    until("the lake never went", 12, [&] { return h.lake() == Lake::Gone; });
    p.go({0, 5.6f}, 0.3f);
    p.look({0.4f, -1.2f, 18});
    p.wait(1);
    p.shot("flooded");
    p.hush();
    for (int k = 0; k < 60; ++k) {  // and it means it
        Input in;
        p.turn({0.4f, 0, 30}, in);
        in.move.y = 1;
        p.tick(in);
    }
    p.shot("water-line");
    if (g.position().y > 15) p.stuck("he can walk into the water");
    p.go({2.6f, 6.0f}, 0.4f);
    p.go({5.2f, 4.0f}, 0.4f);
    p.go({5.2f, -6.5f}, 0.5f);
    p.look({0, 8, -40});
    p.shot("up-the-hill");
    p.go({6.9f, -9.5f}, 0.5f);
    for (int k = 0; k < 900 && g.story().stage() != Stage::Left; ++k) {
        Input in;
        p.turn({6.8f, 6, -60}, in);
        in.move.y = 1;
        p.tick(in);
    }
    if (g.story().stage() != Stage::Left) p.stuck("cannot get up the hill");
    p.shot("leaving");
    for (int k = 0; k < 900 && &g.chapter() == &h; ++k) p.tick();
    if (&g.chapter() != &g.meetinghouse()) p.stuck("the meetinghouse never came");
}

void playMeetinghouse(Player& p) {
    Game& g = p.game;
    Meetinghouse& m = g.meetinghouse();
    using Lake = Meetinghouse::Lake;
    const auto until = [&](const char* what, float seconds, auto&& done) {
        for (float t = 0; t < seconds; t += kDt) {
            if (done()) return;
            p.tick();
        }
        p.stuck(what);
    };
    const auto stand = [&](const std::string& id, vec2 at) { p.go(at, 0.12f), p.examine(id, true); };
    const auto toRope = [&] { p.go({0.0f, 4.2f}, 0.2f); };
    const auto pull = [&](int times, const char* shot = nullptr) {
        toRope();
        p.look(p.find("rope").at);
        p.tick();
        if (g.aimedAt() != "rope") p.stuck("cannot reach the bell rope");
        p.press(&Input::use);
        if (!m.handling()) p.stuck("he would not take hold of the rope");
        p.wait(1.2f);
        for (int k = 0; k < times; ++k) {
            p.press(&Input::use);
            if (shot && k == 0) p.wait(0.2f), p.shot(shot);
            p.wait(1.0f);
        }
        until("he never let go of the rope", 8, [&] { return !m.handling(); });
    };
    p.wait(7);
    p.shot("hill");
    p.hush();
    stand("downhill", {1.6f, 19.6f});
    p.go({2.2f, 14.5f}, 0.3f);
    p.examine("steeple", true);
    p.go({0.6f, 9.6f}, 0.3f);
    p.shot("porch");
    p.go({-3.4f, 9.2f}, 0.4f);
    p.go({-6.2f, 6.6f}, 0.5f);
    p.go({-5.6f, 1.6f}, 0.5f);
    p.examine("graves", true);
    p.go({-6.2f, 6.6f}, 0.5f);
    p.go({0.0f, 9.4f}, 0.3f);
    stand("stone", {0.0f, 7.2f});
    stand("set", {0.55f, 6.9f});

    // In.
    p.go({0.0f, 5.2f}, 0.2f);
    p.look({0, 1.0f, -3.0f});
    p.shot("inside");
    p.go({0.0f, 3.45f}, 0.15f);
    p.go({-3.0f, 3.70f}, 0.15f);
    p.examine("marble", true);
    p.wait(0.6f);
    p.go({0.0f, 3.45f}, 0.15f);
    stand("sit", {-0.1f, 2.9f});
    p.go({0.0f, 1.2f}, 0.15f);
    p.examine("figures", true);
    p.go({0.0f, -2.8f}, 0.15f);
    stand("pool", {0.9f, -3.05f});
    p.go({-2.6f, -3.0f}, 0.2f);
    p.go({-2.9f, -5.3f}, 0.15f);
    p.examine("keepers", true);
    stand("ring", {-1.75f, -5.45f});
    stand("bible", {-0.35f, -5.42f});
    p.go({-1.75f, -5.45f}, 0.15f);
    p.go({-2.6f, -3.0f}, 0.2f);
    const auto down = [&] { p.go({2.9f, -3.0f}, 0.2f), p.go({2.9f, -4.35f}, 0.12f), p.go({0.0f, -4.15f}, 0.12f); };
    const auto up = [&] { p.go({2.9f, -4.35f}, 0.12f), p.go({2.9f, -3.0f}, 0.2f), p.go({0.0f, -2.8f}, 0.15f); };
    const auto aisle = [&] { p.go({0.0f, -2.8f}, 0.15f), p.go({0.0f, 3.6f}, 0.2f); };
    p.go({0.0f, -2.8f}, 0.15f);
    stand("coil", {0.35f, -1.10f});
    p.go({0.0f, -2.8f}, 0.15f);
    p.go({2.9f, -3.0f}, 0.2f);
    p.go({2.9f, -5.3f}, 0.15f);
    p.examine("hymns", true);

    // The chest, first the way somebody does it who does not think of the rope.
    down();
    p.examine("chest", true);
    p.examine("bar", true);
    p.wait(1);
    p.shot("bar-out");
    if (!g.story().examined("bar")) p.stuck("the bar is still in");
    p.examine("hook-chest", true);
    p.examine("pulp", true);
    up();
    aisle();
    pull(1, "pulled");
    until("the water never came", 3, [&] { return m.lake() == Lake::Coming; });
    p.go({0.0f, 2.6f}, 0.15f);
    p.look({0, 3.5f, -4});
    p.wait(1.5f);
    p.shot("coming-1");
    p.wait(2.5f);
    p.shot("coming-2");
    until("the water never closed over him", 10, [&] { return m.lake() == Lake::Here; });
    p.wait(3);
    p.shot("here");
    p.go({0.0f, -2.4f}, 0.15f);
    p.look({-0.7f, 0.6f, -4.5f});
    p.shot("rising-1");
    p.wait(1.2f);
    p.look({-0.6f, 3.6f, -2.6f});
    p.shot("rising-2");
    p.wait(4);
    p.go({0.0f, 1.0f}, 0.15f);
    p.look(p.find("loose").at);
    p.shot("loose");
    p.hush();
    p.examine("loose");
    p.examine("pews", true);
    p.go({0.0f, -2.8f}, 0.15f);
    stand("silt", {0.4f, -3.05f});
    p.go({0.0f, -3.0f}, 0.15f);
    p.go({2.9f, -3.0f}, 0.2f);
    p.go({2.9f, -5.3f}, 0.15f);
    p.examine("hymns", true);
    p.go({2.9f, -3.0f}, 0.2f);
    p.go({0.0f, -2.8f}, 0.15f);
    aisle();
    p.look({0, 1.6f, -6});
    p.shot("from-the-door");
    pull(1);  // it is up already, and it says so
    if (m.lake() != Lake::Here || !g.speaking()) p.stuck("one pull did something with the water up");
    p.wait(0.5f);
    p.hush();
    pull(2);
    until("the water never went", 6, [&] { return m.lake() == Lake::Going; });
    p.look({0, 2.6f, -5});
    p.wait(1.5f);
    p.shot("going-1");
    p.wait(3);
    p.shot("going-2");
    until("the water never went", 10, [&] { return m.lake() == Lake::Away; });
    p.hush();

    // Never three.
    pull(3);
    p.shot("looked-round");
    if (!m.turnedRound()) p.stuck("nobody looked round");
    p.wait(2);
    p.go({0.0f, 1.0f}, 0.15f);
    p.shot("among-them");
    p.examine("figures", true);
    p.go({0.0f, -2.6f}, 0.15f);
    p.look({0.5f, 1.0f, 3});
    p.shot("among-them-2");
    p.look(p.find("taken").at);
    p.go({-0.2f, 1.9f}, 0.15f);
    p.examine("taken", true);
    if (m.lake() != Lake::Away) p.stuck("three pulls moved the water");
    p.go({0.0f, -2.8f}, 0.15f);

    // The other end of the rope.
    p.go({-2.6f, -3.0f}, 0.2f);
    p.go({-1.75f, -5.45f}, 0.15f);
    p.look(p.find("ring").at);
    p.tick();
    if (g.aimedAt() != "ring") p.stuck("cannot reach the ring");
    p.shot("ring-prompt");
    p.press(&Input::use);
    if (!g.story().examined("hook-ring")) p.stuck("the rope is not on the ring");
    p.wait(1);
    p.shot("moored");
    p.hush();
    p.go({-2.6f, -3.0f}, 0.2f);
    aisle();
    p.wait(12);
    pull(1);
    until("the water never came", 3, [&] { return m.lake() == Lake::Coming; });
    p.go({0.0f, -2.4f}, 0.15f);
    p.go({-0.6f, -3.0f}, 0.12f);
    until("the water never closed over him", 12, [&] { return m.lake() == Lake::Here; });
    p.look({-0.7f, 0.9f, -4.3f});
    p.wait(4.5f);
    p.shot("up-it-comes");
    p.wait(4);
    p.hush();
    p.look(p.find("book").at);
    p.tick();
    if (g.aimedAt() != "book") p.stuck("cannot reach the chest");
    p.shot("chest-prompt");
    p.press(&Input::use);
    p.wait(1.4f);
    p.shot("chest-open");
    until("he never read it", 20, [&] { return !g.speaking() && g.card() == "keeper"; });
    p.wait(0.5f);
    for (const char* page : {"page-1", "page-2", "page-3"}) p.shot(page), p.press(&Input::use), p.wait(0.4f);
    if (!g.card().empty()) p.stuck("the book has more pages than three");
    p.wait(2);
    p.hush();
    if (g.story().stage() < Stage::Solved) p.stuck("the book did not count");
    p.press(&Input::book);
    p.wait(0.6f);
    p.shot("notebook");
    p.press(&Input::book);

    // The porch.
    until("the telephone never rang", 20, [&] { return m.ringing(); });
    p.go({0.0f, -2.8f}, 0.15f);
    aisle();
    p.go({0.0f, 6.9f}, 0.15f);
    p.go({0.55f, 7.0f}, 0.15f);
    p.look(p.find("phone").at);
    p.tick();
    if (g.aimedAt() != "phone") p.stuck("cannot reach the telephone");
    p.shot("phone");
    p.press(&Input::use);
    until("she never asked", 40, [&] { return g.choosing(); });
    p.answer(4);
    until("the call did not end", 60, [&] { return g.story().stage() == Stage::Called && !m.held(); });
    p.hush();
    p.press(&Input::book);
    p.wait(3);
    p.shot("ink");
    if (g.bookOpen()) p.press(&Input::book);

    // Up the road, to the lamp.
    p.go({0.0f, 9.0f}, 0.3f);
    p.go({4.6f, 9.0f}, 0.4f);
    p.go({6.2f, 4.0f}, 0.5f);
    p.go({6.0f, -8.0f}, 0.5f);
    p.go({4.8f, -12.0f}, 0.5f);
    p.look(p.find("lamp").at);
    p.shot("lamp");
    p.examine("lamp");
    p.go({3.4f, -22.0f}, 0.5f);
    for (int k = 0; k < 1200 && g.story().stage() != Stage::Left; ++k) {
        Input in;
        p.turn(p.find("lamp").at, in);
        in.move.y = 1;
        p.tick(in);
    }
    if (g.story().stage() != Stage::Left) p.stuck("cannot get to the Hale place");
    p.shot("leaving");
    for (int k = 0; k < 900 && &g.chapter() == &m; ++k) p.tick();
    if (&g.chapter() != &g.hale()) p.stuck("the Hale place never came");
}

void playHale(Player& p) {
    Game& g = p.game;
    Hale& h = g.hale();
    const auto until = [&](const char* what, float seconds, auto&& done) {
        for (float t = 0; t < seconds; t += kDt) {
            if (done()) return;
            p.tick();
        }
        p.stuck(what);
    };
    const auto stand = [&](const std::string& id, vec2 at) { p.go(at, 0.10f), p.examine(id, true); };
    const auto peg = [&](int number) {
        for (int k = 0; k < 10 && h.chosen() != number - 1; ++k) p.press(&Input::right);
        p.press(&Input::use);
    };
    p.wait(6);
    p.shot("warm");
    p.hush();
    stand("door", {0.0f, 1.55f});
    stand("plates", {0.45f, 0.70f});
    p.examine("bread");
    stand("sampler", {-1.75f, 0.45f});
    p.wait(0.4f);
    stand("calendar", {-1.75f, 0.62f});
    p.wait(0.6f);
    stand("window", {-1.55f, 1.10f});
    stand("marks", {-0.10f, 1.30f});
    stand("collar", {0.70f, 1.40f});
    p.go({0.10f, 0.90f}, 0.15f);
    stand("chair", {-0.10f, 0.05f});
    stand("fire", {0.15f, -0.85f});
    p.shot("hearth");
    p.press(&Input::book);
    p.wait(0.6f);
    p.shot("notebook-before");
    p.press(&Input::book);

    // The box, by the door first, the way anybody would.
    p.go({0.10f, 0.40f}, 0.15f);
    p.go({-1.70f, 0.40f}, 0.15f);
    stand("bed", {-1.75f, -0.45f});
    p.wait(0.6f);
    p.look(p.find("box").at);
    p.tick();
    if (g.aimedAt() != "box") p.stuck("cannot reach the box, only " + g.aimedAt());
    p.shot("under-the-pillow");
    p.press(&Input::use);
    if (!h.handling()) p.stuck("he would not take up the box");
    p.wait(1.4f);
    p.shot("pegs");
    // The numbers are in the notebook, and the hint says Tab.
    p.press(&Input::book);
    if (!g.bookOpen()) p.stuck("the notebook would not open over the box");
    p.wait(0.4f);
    p.press(&Input::book);
    if (g.bookOpen() || !h.handling()) p.stuck("he lost the box putting the notebook away");
    peg(5), peg(6);
    p.wait(0.3f);
    p.shot("two-pegs");
    peg(7);
    p.wait(0.5f);
    if (h.open() || !g.speaking()) p.stuck("the wrong order was not refused");
    p.wait(1.5f);
    peg(2);  // and it is up again when he comes back to it
    p.press(&Input::back);
    p.wait(1);
    if (h.handling()) p.stuck("cannot let go of the box");
    p.hush();
    p.look(p.find("box").at);
    p.tick();
    p.press(&Input::use);
    p.wait(1.4f);
    peg(6), peg(4), peg(4), peg(5), peg(7);  // a slip, and taken back
    until("the box did not open", 4, [&] { return h.open() && !h.handling(); });
    p.shot("open");
    p.wait(1.2f);
    p.look(p.find("letter").at);
    p.tick();
    if (g.aimedAt() != "letter") p.stuck("cannot reach the letter");
    p.press(&Input::use);
    p.wait(1.2f);
    if (g.card() != "letter") p.stuck("he never read it");
    for (const char* page : {"letter-1", "letter-2"}) p.shot(page), p.press(&Input::use), p.wait(0.6f);
    if (!g.card().empty()) p.stuck("the letter has more pages than two");
    if (g.story().stage() != Stage::Reasoning) p.stuck("the letter did not count");

    p.press(&Input::book);
    p.wait(0.6f);
    p.press(&Input::down);  // Warren: wrong
    p.press(&Input::right), p.press(&Input::down), p.press(&Input::down), p.press(&Input::down);
    p.press(&Input::right), p.press(&Input::use);
    if (g.story().stage() != Stage::Reasoning || !g.speaking()) p.stuck("a wrong sentence was not refused");
    p.wait(1);
    p.press(&Input::right), p.press(&Input::down);
    p.wait(0.3f);
    p.shot("sentence");
    p.press(&Input::left), p.press(&Input::use);
    if (g.story().stage() != Stage::Solved) p.stuck("the right sentence was refused");
    p.wait(1);
    if (g.bookOpen()) p.press(&Input::book);
    until("the register never cleared", 40, [&] { return g.card() == "register"; });
    p.wait(1.0f);
    p.shot("register-1");
    p.wait(3.5f);
    p.shot("register-2");
    p.hush();
    if (!g.card().empty()) p.stuck("he would not put the register away");
    until("the children never came", 12, [&] { return g.speaking(); });
    p.wait(1);
    p.shot("children");
    until("the lamp never went out", 30, [&] { return h.held(); });
    p.wait(1.2f);
    p.shot("lamp-out");
    until("the house never went", 10, [&] { return h.outside(); });
    p.wait(3.5f);
    p.shot("doorstep");
    p.look({3, 1.0f, -20});
    p.wait(2);
    p.shot("down-the-road");
    until("the scene never ended", 30, [&] { return &g.chapter() == &g.telling(); });
    std::printf("Finished in %.0f s of play\n", p.clock);
}

void playTelling(Player& p) {
    Game& g = p.game;
    for (int k = 0; k < 900 && &g.chapter() != &g.telling(); ++k) p.tick();
    if (&g.chapter() != &g.telling()) p.stuck("the way back down never came");
    Telling& t = g.telling();
    using Act = Telling::Act;
    using Where = Telling::Where;
    const float began = p.clock;
    if (p.options.answer == "false" && g.told(g.meetinghouse())) p.stuck("--answer false needs the meetinghouse call held back: the well cannot be lied to about what it was told");
    const auto until = [&](const std::string& words, float at_most) { p.listen(words, at_most); };
    p.wait(6.5f);
    p.shot("school-door");
    p.look({1.0f, 1.0f, 14.5f});
    p.shot("down");
    for (int k = 0; k < 600 && t.where() == Where::School; ++k) {
        Input in;
        p.turn({0.3f, 0.8f, 16.0f}, in);
        in.move = {0, 1};
        p.tick(in);
    }
    if (t.where() != Where::Street) p.stuck("the road does not go on");
    // Whoever stood in this road an hour ago is at the kerb now, with the rest.
    for (const vec3& c : g.chapter().place().pillars)
        if (std::abs(c.x) < 2.5f && std::abs(c.y) < 30.0f && c.z > 0.2f) p.stuck("somebody nobody can see is standing in the road");
    p.look({0.2f, 2.5f, -24});
    p.wait(1.0f);
    p.shot("they-look");
    for (float z = -26; z < 28; z += 6) {
        const vec2 before = t.small();
        p.go({0.3f * std::sin(z), z}, 0.4f);
        if (z < -10 && z > -20) {
            p.look({t.small().x, g.eye().y - 0.5f, t.small().y});
            p.shot("the-small-one");
            p.look({3.0f, g.eye().y - 0.35f, z + 1.6f});
            p.wait(0.4f);
            p.shot("beside-him");
        }
        if (z > 0 && z < 6) p.look({0, g.eye().y - 0.8f, z + 9}), p.shot("both-sides");
        if (z > -20 && t.small().y < before.y) p.stuck("the small one went back up the hill");
    }
    for (int k = 0; k < 400 && t.where() == Where::Street; ++k) {
        Input in;
        p.turn({0, g.eye().y - 0.2f, 34.0f}, in);
        in.move = {0, 1};
        p.tick(in);
    }
    if (t.where() != Where::Valley) p.stuck("the street never ended");
    p.wait(1);
    p.go({0.6f, -18.0f}, 0.4f);
    p.look({3.0f, 1.0f, -8});
    p.shot("the-well-house");
    for (vec2 to : {vec2(3.5f, -12), vec2(6.5f, -7), vec2(6.5f, 6.5f), vec2(3.6f, 8.6f), vec2(0.2f, 7.4f)}) p.go(to, 0.4f);
    p.look({0, 1.0f, 3});
    p.shot("the-door");
    p.go({0.05f, 4.2f}, 0.2f), p.go({0.05f, 2.4f}, 0.2f), p.go({1.4f, 1.25f}, 0.3f), p.go({1.55f, 0.4f}, 0.25f);
    p.look(p.find("box").at);
    p.tick();
    if (g.aimedAt() != "box") p.stuck("cannot reach the box");
    p.press(&Input::use);
    p.wait(2.4f);
    p.shot("clipping");
    p.press(&Input::use), p.wait(0.6f), p.shot("incident");
    p.press(&Input::use), p.wait(0.6f), p.shot("tuesday");
    p.press(&Input::use);
    for (int k = 0; k < 900 && !g.bookOpen(); ++k) p.tick();
    if (!g.bookOpen()) p.stuck("the notebook did not open by itself");
    p.wait(1);
    p.press(&Input::down), p.press(&Input::right), p.wait(0.3f);
    p.shot("her-name");
    p.press(&Input::use);  // Norma, or whoever comes first
    if (g.story().stage() == Stage::Solved) p.stuck("any name will do");
    p.shot("no");
    p.hush();
    p.press(&Input::left), p.press(&Input::down), p.press(&Input::right), p.press(&Input::use);
    if (g.story().stage() != Stage::Solved || t.act() != Act::Named) p.stuck("her name was refused");
    for (const auto& [at, name] : {std::pair<float, const char*>{6.3f, "tape"}, {12.4f, "letter"}, {17.6f, "drawing"}, {24.8f, "photograph"}, {29.6f, "beside"}}) {
        static float from;
        if (std::string(name) == "tape") from = p.clock;
        while (p.clock < from + at) p.tick();
        p.shot(name);
    }
    for (int k = 0; k < 1500 && !g.choosing(); ++k) p.tick();
    if (!g.choosing()) p.stuck("the well has nothing to ask");
    p.wait(1.5f);
    p.shot("helen");
    const bool lies = p.options.answer == "false";
    if (p.options.answer != "kept") {
        p.press(&Input::down);
        if (lies) p.press(&Input::down);
        p.press(&Input::use);
        if (t.nameTold() == lies) p.stuck("it did not take his answer");
        p.wait(3.5f);
        if (!lies) p.shot("swallowed");
    }
    until("Put it down", 60);
    for (int k = 0; k < 900 && !g.choosing(); ++k) p.tick();
    p.wait(1);
    p.shot("edith");
    for (int k = 0; k < 900 && g.choosing(); ++k) p.tick();
    if (g.choosing()) p.stuck("it would wait for ever");
    until("Daddy?", 90);
    p.wait(1);
    p.shot("nancy");
    until("It was raining", 60);
    for (int k = 0; k < 300 && !g.choosing(); ++k) p.tick();
    p.wait(1);
    p.shot("it-begins");
    p.press(&Input::use);  // nothing is picked yet: he is told how, and it goes on waiting
    if (!g.choosing()) p.stuck("it took an answer nobody gave");
    p.shot("how-to-answer");
    if (p.options.answer == "kept") {
        until("Yan.", 90);
        p.shot("counting");
        for (int k = 0; k < 90 && t.act() != Act::Kept; ++k) p.tick();
        if (t.act() != Act::Kept || g.speaking()) p.stuck("it went on");
        for (int k = 0; k < 900 && t.held(); ++k) p.tick();
        p.go({0.6f, 1.6f}, 0.25f), p.go({-1.1f, 1.5f}, 0.25f), p.go({-1.75f, 0.45f}, 0.25f);
        p.look(p.find("her").at);
        p.tick();
        if (g.aimedAt() != "her") p.stuck("cannot reach her");
        p.shot("rain");
        p.press(&Input::use);
        for (int k = 0; k < 600 && !t.carrying(); ++k) p.tick();
        p.wait(2.6f);
        p.shot("carrying");
        p.go({0.05f, 2.0f}, 0.25f), p.go({0.05f, 4.6f}, 0.25f);
        p.look({0, 1.6f, 20});
        p.shot("out");
        for (float z : {8.0f, 12.0f, 17.0f, 22.0f, 27.0f, 32.0f}) {
            p.go({pathX(z), z}, 0.4f);
            if (z == 17.0f) {
                p.look({-1.5f, 1.3f, 21});
                p.shot("turning-back");
                p.look({0, 1.5f, 0});
                p.shot("behind-him");
            }
            if (z == 27.0f) p.look({0.3f, 4, 44}), p.shot("the-dam");
        }
        for (int k = 0; k < 900 && &g.chapter() == &t; ++k) {
            Input in;
            p.turn({0.6f, 3, 44}, in);
            in.move = {0, 1};
            p.tick(in);
        }
    } else {
        p.press(&Input::down);
        if (lies) p.press(&Input::down);
        p.press(&Input::use);
        if (t.act() != (lies ? Act::False : Act::Told)) p.stuck("it did not take his answer");
        if (lies) {
            p.wait(1.5f), p.shot("over-the-well");
            until("I carried you", 60), p.wait(1), p.shot("the-brim");
            for (int k = 0; k < 1500 && g.speaking(); ++k) p.tick();
            p.wait(4), p.shot("trembling");
            until("All right.", 30), p.wait(1.5f), p.shot("light-back");
            for (int k = 0; k < 300 && g.speaking(); ++k) p.tick();
            p.wait(5), p.shot("flat");
        } else {
            until("There was a girl", 20), p.wait(1.5f), p.shot("his-face");
            until("I told it all", 30), p.wait(1.3f), p.shot("telling-it");
            until("There was a well house", 30), p.wait(1), p.shot("page");
            p.wait(2.8f), p.shot("page-going");
            until("There wasn't", 30), p.wait(1.6f), p.shot("nobody-there");
            for (int k = 0; k < 600 && t.where() != Where::Street; ++k) p.tick();
            p.wait(2), p.shot("siren"), p.wait(5.5f), p.shot("under");
            for (int k = 0; k < 600 && t.where() != Where::Valley; ++k) p.tick();
            p.wait(4), p.shot("no-hat");
        }
    }
    for (int k = 0; k < 1500 && &g.chapter() == &t; ++k) p.tick();
    if (&g.chapter() != &g.endings()) p.stuck("it never ended");
    std::printf("The telling took %.0f s\n", p.clock - began);
}

void playEnding(Player& p) {
    Game& g = p.game;
    Endings& e = g.endings();
    using Act = Endings::Act;
    const float began = p.clock;
    const auto until = [&](const std::string& words) { p.listen(words, 60); };
    if (e.act() == Act::Wallet) {
        // An impatient hand: E as the photograph comes up. It has to be seen first.
        for (int k = 0; k < 600 && g.card().empty(); ++k) p.tick();
        p.press(&Input::use);
        if (g.card().empty()) p.stuck("the photograph was put away before it was up");
        until("Off some old case");
        p.wait(1.5f), p.shot("old-case");
        p.hush();
        p.look(p.find("phone").at);
        for (int k = 0; k < 900 && g.chapter().prompt(g, "phone").empty(); ++k) p.tick();
        p.wait(0.5f), p.shot("four-rings");
        if (g.aimedAt() != "phone") p.stuck("cannot reach the telephone");
        p.press(&Input::use);
        until("My dad"), p.wait(0.6f), p.shot("my-dad");
    } else if (e.act() == Act::Booth) {
        p.wait(6), p.shot("booth");
        p.wait(4.6f), p.shot("ambulance");
        for (int k = 0; k < 900 && e.act() != Act::Her; ++k) p.tick();
        until("I've got her"), p.wait(1), p.shot("got-her");
        until("She was"), p.wait(0.4f), p.shot("she-was");
        for (int k = 0; k < 900 && e.act() != Act::Credits; ++k) p.tick();
        p.wait(6), p.shot("credits");
        for (int k = 0; k < 900 && e.act() != Act::Later; ++k) p.tick();
        p.wait(6), p.shot("later");
    } else {
        p.wait(2.5f), p.shot("car");
        p.wait(5.2f), p.shot("wet-seat");
        for (int k = 0; k < 900 && e.act() != Act::Kitchen; ++k) p.tick();
        p.wait(3), p.shot("kitchen");
        until("Toast."), p.wait(1), p.shot("toast");
        until("I like toast"), p.wait(1), p.shot("i-like-toast");
    }
    for (int k = 0; k < 1800 && g.screen() != Game::Screen::Ended; ++k) p.tick();
    if (g.screen() != Game::Screen::Ended) p.stuck("the ending never ended");
    p.wait(10), p.shot("the-end");
    p.press(&Input::use);
    if (g.screen() == Game::Screen::Ended) p.wait(8), p.shot("the-credits"), p.press(&Input::use);
    if (g.screen() != Game::Screen::Title) p.stuck("there is no way back to the title");
    if (!g.progress().endings || (!p.options.scene && (!g.progress().over || g.progress().under()))) p.stuck("nobody took note of how it ended");
    std::printf("The ending took %.0f s\n", p.clock - began);
}

// Somebody goes to bed in the middle of a scene, and comes back to the beginning of it.
void comeBack(Player& p, Chapter& here, const Chapter& last) {
    Game& g = p.game;
    p.wait(8);
    const Page before = g.page(last);
    p.press(&Input::back);
    p.shot("paused");
    p.press(&Input::up), p.press(&Input::use);
    if (g.screen() != Game::Screen::Title || !g.progress().under()) p.stuck("his place was not kept");
    p.wait(4);
    p.shot("title-again");
    p.press(&Input::use);
    if (&g.chapter() != &here || g.screen() != Game::Screen::Playing) p.stuck("he did not come back to where he was");
    if (before.notes.empty() || g.page(last).notes != before.notes || g.page(last).told != before.told) p.stuck("he forgot more than he should have");
    for (int k = 0; k < 600 && g.since() < 1; ++k) p.tick();
    // And he can turn back to what he wrote there, and forward again.
    p.press(&Input::book);
    p.press(&Input::older);
    p.shot("page-before");
    p.press(&Input::letters);
    p.shot("page-in-print");
    p.press(&Input::letters);
    if (g.pagesBack() != 1) p.stuck("the notebook has only one page");
    p.press(&Input::right);
    if (g.pagesBack() != 0) p.stuck("the notebook does not turn forward");
    p.press(&Input::book);
    if (g.bookOpen()) p.stuck("the notebook will not shut");
}

// From the title, the way a player would get to a scene: Begin for the first, "Choose a scene" for the rest.
// The office finds its own way, and photographs the title as it goes.
void choose(Player& p, int scene) {
    if (scene <= 1) return;
    p.wait(1);
    if (p.game.progress().under()) p.press(&Input::down);  // "Continue" comes first
    p.press(&Input::down), p.press(&Input::use);
    for (int k = 1; k < scene; ++k) p.press(&Input::down);
    p.press(&Input::use);
    if (p.game.screen() != Game::Screen::Playing) p.stuck("the title would not start scene " + std::to_string(scene));
}

// One scene, or with 0 all of them, to the end. The last one runs on into whatever comes of it.
void play(Player& p, int scene) {
    const auto plays = [&](int k) { return !scene || scene == k || (p.options.onward && scene < k); };
    if (plays(1)) playOffice(p);
    if (plays(2)) playDiner(p);
    if (plays(3)) playGatehouse(p);
    if (plays(4)) playWellHouse(p);
    if (!scene) comeBack(p, p.game.postoffice(), p.game.wellhouse());
    if (plays(5)) playPostOffice(p);
    if (plays(6)) playSchool(p);
    if (plays(7)) playMeetinghouse(p);
    if (!scene) comeBack(p, p.game.hale(), p.game.meetinghouse());
    if (plays(8)) playHale(p);
    if (plays(9)) playTelling(p);
    if (plays(9) || scene >= 9) playEnding(p);
}

// Esc, and "Leave". Esc first lets go of whatever he is holding and shuts the notebook, so it can take a few.
void leave(Player& p) {
    Game& g = p.game;
    for (int k = 0; k < 2 && g.screen() == Game::Screen::Ended; ++k) p.wait(3), p.press(&Input::use);  // what he told, and the credits
    // The first Esc may only put down what he has in his hands, and the bell rope wants a second to settle.
    for (int k = 0; k < 6 && g.screen() == Game::Screen::Playing; ++k) p.press(&Input::back), p.wait(0.4f);
    if (g.screen() == Game::Screen::Title) return;
    if (g.screen() != Game::Screen::Paused) p.stuck("Esc would not bring up the menu");
    p.press(&Input::up), p.press(&Input::use);  // the last one on the list
    if (g.screen() != Game::Screen::Title) p.stuck("the menu would not let him leave");
}

// Somebody's cat on the keyboard. Nothing it does may break the game, and nothing may leave the player
// with nothing to do: held where he is, nobody speaking, nothing to answer and nothing in his hands.
void monkey(Player& p, unsigned seed, float seconds) {
    Game& g = p.game;
    std::mt19937 dice(seed);
    const auto chance = [&](float odds) { return std::uniform_real_distribution<float>(0, 1)(dice) < odds; };
    const auto between = [&](float a, float b) { return std::uniform_real_distribution<float>(a, b)(dice); };
    const float until = p.clock + seconds;
    vec2 move(0), turn(0), lo(1e9f), hi(-1e9f);
    bool run = false;
    float change = 0, idle = 0, worst = 0;
    const Chapter* in_ = &g.chapter();
    const auto report = [&] {
        std::printf("  monkey: walked %.1f..%.1f by %.1f..%.1f, longest with nothing to do %.0f s\n", lo.x, hi.x, lo.y, hi.y, worst);
        lo = vec2(1e9f), hi = vec2(-1e9f), worst = idle = 0;
    };
    while (p.clock < until) {
        if (g.screen() == Game::Screen::Ended) p.wait(3), p.press(&Input::use);
        if (g.screen() == Game::Screen::Title) break;  // it got to the end of the story
        Input in;
        if (g.screen() != Game::Screen::Playing) {
            in.back = true;  // out of the menu again; leaving is tried on purpose, afterwards
            p.tick(in);
            continue;
        }
        if ((change -= kDt) <= 0) {
            change = between(0.2f, 2.5f);
            move = chance(0.25f) ? vec2(0) : vec2(chance(0.3f) ? between(-1, 1) : 0.0f, chance(0.85f) ? 1.0f : -1.0f);
            turn = chance(0.4f) ? vec2(0) : vec2(between(-2.2f, 2.2f), between(-0.6f, 0.6f));
            if (chance(0.15f)) turn.y = -g.heading().y * 2;  // level again
            run = chance(0.3f);
        }
        in.move = move, in.look = turn * kDt, in.run = run;
        in.use = chance(g.aimedAt().empty() ? 0.04f : 0.3f);
        in.click = chance(0.01f);
        in.cursor = {between(0, 1920), between(0, 1080)};
        in.cursorMoved = chance(0.05f);
        in.book = chance(0.004f);
        in.back = chance(0.003f);
        in.torch = chance(0.01f);
        in.older = chance(0.01f), in.letters = chance(0.004f);
        in.up = chance(0.03f), in.down = chance(0.03f), in.left = chance(0.03f), in.right = chance(0.03f);
        if (chance(0.01f)) in.number = 1 + static_cast<int>(between(0, 8.99f));
        p.tick(in);

        const vec2 at = g.position();
        if (!std::isfinite(at.x + at.y + g.eye().y)) p.stuck("he is nowhere");
        if (&g.chapter() != in_) report(), in_ = &g.chapter();
        lo = glm::min(lo, at), hi = glm::max(hi, at);
        const bool free = !g.chapter().held() && !g.looking() && g.since() >= 0;
        const bool busy = g.speaking() || g.choosing() || g.bookOpen() || !g.card().empty() || g.chapter().handling() || g.screen() != Game::Screen::Playing;
        idle = free || busy ? 0.0f : idle + kDt;
        worst = std::max(worst, idle);
        if (idle > 120) p.stuck("he has had nothing to do for two minutes");
    }
    report();
}
}  // namespace

int autoplay(Game& game, Audio& audio, const AutoplayOptions& options,
             const std::function<void(const std::string&)>& picture) {
    Player p{game, audio, options, picture, {}, {}, {}};
    int result = 0, silent = 0;
    for (const SceneScript* s : allScripts())
        for (const Line& l : spokenLines(*s))
            if (assetOr("assets/voices/" + voiceName(l) + ".mp3", "").empty() && ++silent <= 20) std::printf("not recorded: %s  %s\n", voiceName(l).c_str(), l.text.c_str());
    if (silent) std::printf("%d lines have no voice\n", silent);
    const auto start = [&](int scene) {
        if (scene == 10) {  // only what comes of it
            const Telling::Act how = options.answer == "kept" ? Telling::Act::Kept : options.answer == "false" ? Telling::Act::False : Telling::Act::Told;
            game.telling().suppose(how, how != Telling::Act::False);
            game.endings().choose(how);
            game.begin(game.endings());
        } else if (scene) {
            choose(p, scene);
        }
    };
    try {
        if (!options.from.empty()) {
            start(options.scene);
            try {
                if (options.at.empty()) {
                    if (options.scene <= 1) {  // nobody chooses the first scene: Begin, or these are pictures of the title
                        p.wait(1);
                        if (game.progress().under()) p.press(&Input::down);  // "Continue" stands first
                        p.press(&Input::use);
                        if (game.screen() != Game::Screen::Playing) p.stuck("the title would not begin");
                    }
                    p.wait(options.after), p.lookAround();
                } else {
                    play(p, options.scene);
                }
            } catch (const Interrupted&) {
            }
            return 0;
        }
        const bool wanders = options.interrupt > 0 || options.monkey;
        if (wanders) {  // some of a scene, then out of it and into another: nothing may be left behind
            try {
                p.stopAt = options.interrupt > 0 ? options.interrupt : 0.0f;
                start(options.scene);
                play(p, options.scene);
            } catch (const Interrupted&) {
            }
            p.stopAt = std::numeric_limits<float>::infinity();
            std::printf("Walked out after %.0f s\n", p.clock);
            if (options.monkey) monkey(p, options.monkey, options.monkeyFor);
            leave(p);
            p.listened = p.said.size();  // whatever was said while nobody was listening for it is not what comes next
            const int then = options.then ? options.then : std::min(options.scene, 9);
            choose(p, then);
            play(p, then);
        } else {
            start(options.scene);
            play(p, options.scene);
            if (options.twice) start(options.scene), play(p, options.scene);
        }
    } catch (const std::exception& e) {
        std::fprintf(stderr, "%s\n", e.what());
        p.shot("stuck");
        result = 1;
    }
    if (!options.sound.empty()) writeWav(options.sound, p.heard);
    return result;
}
