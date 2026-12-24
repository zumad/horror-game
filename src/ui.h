// Text and panels. All coordinates are layout pixels: the screen is always 1080 high.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include <glm/glm.hpp>

#include "face.h"
#include "gl_util.h"

enum class Ink { Screen, Paper };                       // how letters sit on what is behind them
enum class Panel { Flat = 0, Paper = 4, Cloth = 5, Lead = 6, Crayon = 8, Pencil = 9, Map = 10 };
enum class Print { Wallet = 7, Wall = 12, Thing = 13 };  // a picture in assets: carried about for years, on a wall, or the thing itself

class Ui {
public:
    void init();
    void begin(int pixelWidth, int pixelHeight, float time);
    float width() const { return width_; }
    static constexpr float height() { return 1080.0f; }
    float scale() const { return scale_; }
    // Printed letters where somebody wrote by hand, for whoever cannot read that.
    void plain(bool on) { plain_ = on; }
    bool byHand() const { return byHand_; }  // there was handwriting on the screen a frame ago, or would have been

    // clear: 1 for somebody who has worked out who is in it. Only the wallet and the drawing care.
    void panel(Panel kind, float x, float y, float w, float h, glm::vec4 color, float clear = 0);
    void print(const std::string& file, float x, float y, float w, float h, glm::vec4 color, Print kind = Print::Wall, float clear = 0);
    // y is the baseline. Returns the width drawn. Somebody's hand is as tall as Walt's would be at that size.
    float text(Face f, float size, float x, float y, const std::string& s, glm::vec4 color, Ink ink = Ink::Screen, float faded = 0);
    void centered(Face f, float size, float cx, float y, const std::string& s, glm::vec4 color, Ink ink = Ink::Screen);
    // The same letters, seen by someone who gave them away.
    void smeared(Face f, float size, float x, float y, const std::string& s, glm::vec4 color);
    float measure(Face f, float size, const std::string& s);
    std::vector<std::string> wrap(Face f, float size, const std::string& s, float maxWidth);
    std::vector<std::string> even(Face f, float size, const std::string& s, float maxWidth);  // as few rows, and no last word left on its own

    // For writing in the world: an atlas, and two triangles a letter in units of the text height.
    GLuint decal(Face f, const std::string& s, std::vector<glm::vec4>& vertices);

private:
    struct Glyph { float x0, y0, x1, y1, u0, v0, u1, v1, advance; };
    struct Atlas { GLuint tex = 0; std::map<int, Glyph> glyphs; };
    struct Vert { glm::vec4 posUv, color; };

    Atlas& atlas(Face f, int px);
    Atlas& atlas(Face f, float size) { return atlas(f, std::max(6, static_cast<int>(std::lround(size * scale_ * cuts_[static_cast<size_t>(f)].taller)))); }
    void letters(Face& f, float& size);  // which ones it is to be in
    void quads(const std::vector<Vert>& v, GLuint tex, int mode, float faded, glm::vec4 rect);
    std::vector<Vert> layout(Face f, float size, float x, float y, const std::string& s, glm::vec4 color, float& advance);

    struct Cut {
        std::string file;
        float pen = 0;     // how much wider than it comes, for its height
        float gap = 1;     // the same for its spaces
        float taller = 1;  // than the size says
        float plain = 1;   // the size of printed letters that take up as much room
    };
    std::array<Cut, static_cast<size_t>(Face::Count)> cuts_;
    std::map<std::pair<int, int>, Atlas> atlases_;
    std::map<std::string, GLuint> prints_;
    Shader shader_;
    GLuint vao_ = 0, vbo_ = 0, output_ = 0;
    Target scratch_;
    int pxW_ = 1, pxH_ = 1;
    float width_ = 1920, scale_ = 1, time_ = 0;
    bool plain_ = false, byHand_ = false, hand_ = false;
};
