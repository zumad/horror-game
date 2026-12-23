#include "autoplay.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <stdexcept>
#include <vector>

using glm::vec2;
using glm::vec3;

namespace {
constexpr float kDt = 1.0f / 30.0f;

struct Player {
    Game& game;
    World& world;
    Audio& audio;
    const AutoplayOptions& options;
    const std::function<void(const std::string&)>& picture;
    std::vector<float> heard;
    std::string lastLine;
    float clock = 0;
    int count = 0;

    void tick(Input in = {}) {
        game.update(kDt, in);
        clock += kDt;
        std::vector<float> block(2 * static_cast<size_t>(Audio::kRate / 30));
        if (!options.sound.empty()) {
            audio.render(block.data(), Audio::kRate / 30);
            heard.insert(heard.end(), block.begin(), block.end());
        }
        if (game.subtitle() != lastLine) {
            lastLine = game.subtitle();
            if (!lastLine.empty()) std::printf("%6.1fs  %s\n", clock, lastLine.c_str());
        }
    }
    void wait(float seconds) {
        for (float t = 0; t < seconds; t += kDt) tick();
    }
    void shot(const std::string& name) {
        char number[16];
        std::snprintf(number, sizeof number, "%02d-", ++count);
        if (!options.shots.empty()) picture(options.shots + "/" + number + name + ".jpg");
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
    void go(vec2 to, float near = 0.15f) {
        for (int k = 0; k < 1800; ++k) {
            const vec2 d = to - game.position();
            if (glm::length(d) < near) return;
            Input in;
            turn(vec3(to.x, game.eye().y - 0.12f * std::min(glm::length(d), 4.0f), to.y), in, 3.5f);
            const float yaw = game.heading().x;
            const vec2 dir = glm::normalize(d);
            in.move = {glm::dot(dir, vec2(std::cos(yaw), -std::sin(yaw))), glm::dot(dir, vec2(-std::sin(yaw), -std::cos(yaw)))};
            tick(in);
        }
        stuck("cannot walk there");
    }
    void hush() {
        for (int k = 0; k < 1500 && (game.speaking() || game.looking()); ++k) {
            Input in;
            in.use = !game.speaking() && !game.card().empty() && k % 15 == 0;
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
    void examine(const std::string& id, bool take = false) {
        const Thing* t = world.thing(id);
        look(id == "figure" ? vec3(game.figure().x, game.eye().y - 0.45f, game.figure().y) : t->at);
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

void playScene(Player& p) {
    Game& g = p.game;
    p.wait(6);
    p.shot("title");
    p.press(&Input::use);  // Begin
    p.wait(3);
    p.shot("arrival");
    p.wait(3);
    p.go({0.3f, 38.6f});
    p.examine("prints", true);
    p.go({-2.6f, 34.0f});
    p.examine("transit", true);
    p.go({-1.5f, 27.0f});
    p.look(vec3(g.figure().x, 1.3f, g.figure().y));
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
    p.go({0.55f, 1.5f});
    p.examine("well", true);

    // Round the room, looking at whatever is near.
    std::vector<std::string> left = {"canvas", "lantern", "sandal", "sweater", "lead", "box", "overflow", "floor"};
    for (float a = 0.35f; a < 6.0f && !left.empty(); a += 0.32f) {
        const vec2 spot(1.75f * std::sin(a), 1.75f * std::cos(a));
        p.go(spot, 0.3f);
        for (size_t k = 0; k < left.size();) {
            const Thing* t = p.world.thing(left[k]);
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
    p.look(p.world.phone);
    p.wait(0.5f);
    p.shot("ringing");
    p.press(&Input::use);
    if (g.story().stage() != Stage::OnCall) p.stuck("could not answer the telephone");
    for (int k = 0; k < 1500 && !g.choosing(); ++k) p.tick();
    if (!g.choosing()) p.stuck("Helen never got an answer");
    p.wait(0.3f);
    p.shot("call");
    if (p.options.holdBack) p.press(&Input::down);
    p.press(&Input::use);
    if (g.story().stage() != Stage::Called) p.stuck("the call did not end");
    p.hush();
    if (glm::distance(vec2(g.figure()), g.position()) > 3.0f) p.stuck("nobody is standing behind Walt");
    p.look({g.figure().x, 1.35f, g.figure().y});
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
    for (int k = 0; k < 900 && g.screen() != Game::Screen::Ended; ++k) p.tick();
    if (g.screen() != Game::Screen::Ended) p.stuck("the scene never ended");
    p.wait(5);
    p.shot("end");
    std::printf("Finished in %.0f s of play\n", p.clock);
}
}  // namespace

int autoplay(Game& game, World& world, Audio& audio, const AutoplayOptions& options,
             const std::function<void(const std::string&)>& picture) {
    Player p{game, world, audio, options, picture, {}, {}, 0, 0};
    int result = 0;
    try {
        playScene(p);
    } catch (const std::exception& e) {
        std::fprintf(stderr, "%s\n", e.what());
        p.shot("stuck");
        result = 1;
    }
    if (!options.sound.empty()) writeWav(options.sound, p.heard);
    return result;
}
