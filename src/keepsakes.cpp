#include "keepsakes.h"

#include <string>

#include "util.h"

using glm::vec4;

namespace keepsakes {
namespace {
// The same words, giving up being a blur.
void surfacing(Ui& ui, Face f, float size, float x, float y, const std::string& s, vec4 color, float clear) {
    if (clear < 0.99f) ui.smeared(f, size, x, y, s, alpha(color, 1 - ss(0.35f, 1.0f, clear)));
    if (clear > 0.01f) ui.text(f, size, x, y, s, alpha(color, ss(0.0f, 0.8f, clear)), Ink::Paper);
}
}  // namespace

void tape(Ui& ui, float down, float t, float clear) {
    const float cx = ui.width() / 2, x = cx - 380, y = 270 + down;
    ui.panel(Panel::Cloth, x, y, 760, 430, {0.20f, 0.30f, 0.42f, t});
    ui.panel(Panel::Cloth, x + 190, y + 60, 380, 150, {0.72f, 0.70f, 0.64f, t});
    ui.centered(Face::Type, 54, cx, y + 124, "Orlon", {0.10f, 0.13f, 0.30f, t}, Ink::Paper);
    ui.centered(Face::Type, 24, cx, y + 170, "Machine wash warm", {0.10f, 0.13f, 0.30f, t}, Ink::Paper);
    ui.panel(Panel::Cloth, x + 90, y + 262, 580, 104, {0.80f, 0.78f, 0.71f, t});
    const vec4 red(0.42f, 0.08f, 0.08f, t);
    const float nx = x + 126, w = ui.text(Face::Type, 60, nx, y + 336, "N. D", red, Ink::Paper);
    surfacing(ui, Face::Type, 60, nx + w, y + 336, clear > 0.01f ? "UNNING" : "unning", red, clear);
}

void letter(Ui& ui, float down, float t, float clear) {
    constexpr float kSize = 58;
    const float w = 800, h = 700, x = ui.width() / 2 - w / 2, y = 130 + down;
    ui.panel(Panel::Paper, x, y, w, h, {0.70f, 0.67f, 0.60f, t});
    const vec4 blue(0.10f, 0.13f, 0.30f, t);
    float ly = y + 104;
    for (const char* row : {"Walt.", "She'd be nine on Thursday. I'm taking", "flowers out to the water. You don't have", "to come. I know you'll say you don't know", "who I mean. I just can't be the only one", "who"})
        ui.text(Face::Lorraine, kSize, x + 76, ly, row, blue, Ink::Paper), ly += 66;
    surfacing(ui, Face::Lorraine, kSize, x + 76 + ui.measure(Face::Lorraine, kSize, "who "), ly - 66, "remembers Nancy. You used to carry", blue, clear);
    surfacing(ui, Face::Lorraine, kSize, x + 76, ly, "her up the stairs asleep in her coat", blue, clear);
    surfacing(ui, Face::Lorraine, kSize, x + 76, ly + 66, "and now you ask me whose it is.", blue, clear);
    surfacing(ui, Face::Lorraine, kSize, x + 420, ly + 150, "Lorraine", blue, clear);
}

void drawing(Ui& ui, float down, float t, float clear) {
    const float w = 940, h = 690;
    ui.panel(Panel::Crayon, ui.width() / 2 - w / 2, 140 + down, w, h, {1, 1, 1, t}, ss(0, 1, clear));
}

void photo(Ui& ui, float x, float y, float high, float t, float clear) {
    const float w = high * 470 / 640;
    ui.print("assets/people/girl.jpg", x, y, w, high, {1, 1, 1, t}, Print::Wallet);
    if (clear > 0) ui.print("assets/people/nancy.jpg", x, y, w, high, {1, 1, 1, t * ss(0, 1, clear)}, Print::Wallet, ss(0, 1, clear));
}
}  // namespace keepsakes
