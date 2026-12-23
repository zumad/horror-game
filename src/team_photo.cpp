#include "team_photo.h"

#include <utility>

#include <glm/gtc/matrix_transform.hpp>

#include "util.h"

using glm::mat4;
using glm::vec2;
using glm::vec3;
using glm::vec4;

void TeamPhoto::build() {
    Team team = bowlingTeam();
    Place& s = studio_;
    s.solid = std::move(team.rest);
    s.houseAt = {0, 1.5f, 1};
    s.houseHalf = {6, 3, 6};
    s.lamp = {0, -1e4f, 0};
    s.moon = {0, 1, 0};
    const vec3 lens(0.05f, 1.46f, 3.15f), flash = lens + vec3(-0.30f, 0.34f, 0.05f);
    s.key = vec4(flash, 2);
    s.keyView = glm::perspective(0.95f, 1.0f, 0.5f, 6.0f) * glm::lookAt(flash, vec3(0, 1.45f, 0), vec3(0, 1, 0));
    s.keySize = 2048;
    s.keySoft = 0.03f;
    s.movers = true;
    for (size_t k = 0; k < 5; ++k) {
        const Team::Man& m = team.men[k];
        const Head& h = m.head;
        const mat4 at = glm::translate(mat4(1), m.at + h.turn) * glm::rotate(mat4(1), m.turn.x, vec3(0, 1, 0)) * glm::rotate(mat4(1), m.turn.z, vec3(0, 0, 1)) * glm::rotate(mat4(1), -m.turn.y, vec3(1, 0, 0)) * glm::translate(mat4(1), -h.turn);
        men_.push_back({s.props.size(), at, vec4(h.hinge, Head::kShut + 0.20f * m.jaw)});
        const vec3 to = vec3(glm::inverse(at) * vec4(lens, 1));
        for (int e = 0; e < 2; ++e) {
            const vec3 d = to - h.eyeAt[e];
            const mat4 eye = at * glm::translate(mat4(1), h.eyeAt[e]);
            men_.push_back({s.props.size() + 1, eye * glm::rotate(mat4(1), std::atan2(d.x, d.z), vec3(0, 1, 0))});
            men_.push_back({s.props.size() + 2, eye * glm::scale(mat4(1), vec3(e ? 1 : -1, 1, 1)) * glm::rotate(mat4(1), 0.10f, vec3(1, 0, 0))});
        }
        chest_[k] = {m.at.x + (k == 2 ? 0.098f : 0.122f), m.at.y - 0.232f, m.at.z + 0.10f};
        s.props.push_back(std::move(team.men[k].head.skin));
        s.props.push_back(std::move(team.men[k].head.eye));
        s.props.push_back(std::move(team.men[k].head.lid));
    }
}

GLuint TeamPhoto::develop(Renderer& r, Ui& ui) {
    r.load(studio_, ui);
    View v;
    v.place = &studio_;
    v.eye = {0.05f, 1.46f, 3.15f};
    v.forward = glm::normalize(vec3(0, 1.345f, 0) - vec3(0, v.eye.y, v.eye.z));
    v.fov = 0.372f;
    v.torch = 0;
    v.torchPos = v.eye;
    v.torchHit = studio_.cast(v.eye, v.forward);
    v.key = vec3(17);
    v.figureY = -100;
    v.exposure = 1.25f;
    v.grain = 0;
    v.props = men_;
    print_ = r.photograph(v, 1470, 900);
    const mat4 see = glm::perspective(v.fov, 1470.0f / 900, 0.1f, 20.0f) * glm::lookAt(v.eye, v.eye + v.forward, vec3(0, 1, 0));
    for (int k = 0; k < 5; ++k) {
        const vec4 p = see * vec4(chest_[k], 1);
        names_[k] = {p.x / p.w * 0.5f + 0.5f, 0.5f - p.y / p.w * 0.5f};
    }
    r.forget(studio_);
    studio_ = Studio{};
    men_.clear();
    return print_;
}

void TeamPhoto::draw(Ui& ui, float x, float y, float w, float h, float t) const {
    ui.panel(Panel::Flat, x - 26, y - 26, w + 52, h + 52, {0.045f, 0.028f, 0.018f, t});
    ui.panel(Panel::Paper, x, y, w, h, {0.74f, 0.71f, 0.62f, t});
    const float pw = w - 80, ph = pw * 900 / 1470;
    ui.print(print_, x + 40, y + 40, pw, ph, {1, 1, 1, t});
    const char* names[5] = {"Carl", "Earl", "Frank", "Lou", "Sonny"};
    for (int k = 0; k < 5; ++k)  // stitched over the pocket
        ui.centered(Face::Hand, 42, x + 40 + names_[k].x * pw, y + 40 + names_[k].y * ph, names[k], {0.93f, 0.90f, 0.83f, 0.9f * t}, Ink::Paper);
    ui.centered(Face::Italic, 40, x + w / 2, y + h - 48, "New Harken Lanes, 1955", {0.10f, 0.09f, 0.08f, t}, Ink::Paper);
}
