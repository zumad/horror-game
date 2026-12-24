#include "ui.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <utility>

#include <stb_truetype.h>

#include "assets.h"

using glm::vec2;
using glm::vec4;

static int nextCodepoint(const std::string& s, size_t& i) {
    const unsigned char c = static_cast<unsigned char>(s[i++]);
    int extra = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
    int cp = extra == 3 ? c & 7 : extra == 2 ? c & 15 : extra == 1 ? c & 31 : c;
    for (; extra > 0 && i < s.size(); --extra) cp = (cp << 6) | (static_cast<unsigned char>(s[i++]) & 63);
    return cp;
}

// How tall the small letters of a face are when its size is 1.
static float lowercase(const std::string& ttf) {
    stbtt_fontinfo info;
    stbtt_InitFont(&info, reinterpret_cast<const unsigned char*>(ttf.data()), 0);
    std::vector<int> tops;
    for (char c : std::string("acemnorsuvwxz")) {
        int x0, y0, x1, y1;
        if (stbtt_GetCodepointBox(&info, c, &x0, &y0, &x1, &y1)) tops.push_back(y1);
    }
    std::nth_element(tops.begin(), tops.begin() + static_cast<std::ptrdiff_t>(tops.size() / 2), tops.end());
    return stbtt_ScaleForPixelHeight(&info, 1) * static_cast<float>(tops[tops.size() / 2]);
}

// How much room some words take up in it when its size is 1.
static float wide(const std::string& ttf) {
    stbtt_fontinfo info;
    stbtt_InitFont(&info, reinterpret_cast<const unsigned char*>(ttf.data()), 0);
    int all = 0;
    for (char c : std::string("There was nobody at home, and the kettle was still warm.")) {
        int advance, bearing;
        stbtt_GetCodepointHMetrics(&info, c, &advance, &bearing);
        all += advance;
    }
    return stbtt_ScaleForPixelHeight(&info, 1) * static_cast<float>(all);
}

void Ui::init() {
    const auto cut = [&](Face f, const std::string& file, float pen = 0, float gap = 1) {
        Cut& c = cuts_[static_cast<size_t>(f)];
        c.file = asset("assets/fonts/" + file + ".ttf");
        c.pen = pen, c.gap = gap;
    };
    cut(Face::Type, "SpecialElite");
    cut(Face::Serif, "CrimsonText");
    cut(Face::Italic, "CrimsonTextItalic");
    cut(Face::Hand, "LaBelleAurore", 0.013f);
    cut(Face::Pask, "ArchitectsDaughter");
    cut(Face::Lorraine, "CedarvilleCursive", 0.005f);
    cut(Face::Jim, "ReenieBeanie", 0.009f);
    cut(Face::Dot, "Zeyada", 0.008f);
    cut(Face::Clerk, "PinyonScript", 0.004f);
    cut(Face::Edith, "HomemadeApple", 0.008f, 1.35f);
    cut(Face::Keeper, "Meddon", 0, 1.5f);
    cut(Face::Peg, "BethEllen");
    cut(Face::Sister, "OoohBaby", 0.011f);
    cut(Face::Teacher, "PlaywriteUSTrad", 0, 1.9f);
    cut(Face::Child, "SwankyAndMooMoo", 0.004f);
    cut(Face::Joss, "NothingYouCouldDo", 0.008f);
    cut(Face::Smith, "JustMeAgainDownHere");
    cut(Face::Driver, "Kristi", 0.008f);
    const std::string& his = cuts_[static_cast<size_t>(Face::Hand)].file;
    for (size_t k = static_cast<size_t>(Face::Hand); k < cuts_.size(); ++k) {
        Cut& c = cuts_[k];
        c.taller = lowercase(his) / lowercase(c.file);
        c.plain = 0.76f * c.taller * wide(c.file) / wide(his);
    }
    shader_ = Shader("ui.vert", "ui.frag");
    glGenVertexArrays(1, &vao_);
    glGenBuffers(1, &vbo_);
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, sizeof(Vert), nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(Vert), reinterpret_cast<void*>(sizeof(vec4)));
}

// A pen that has been written with. As it comes the hand is a hair's breadth, and nobody can read that across a room.
static void thicken(std::vector<unsigned char>& pixels, int size, float by) {
    const std::vector<unsigned char> thin = pixels;
    const int reach = static_cast<int>(std::ceil(by));
    std::vector<std::pair<int, float>> around;  // whose ink it takes, and how much of it
    for (int y = -reach; y <= reach; ++y)
        for (int x = -reach; x <= reach; ++x)
            if (const float part = by + 1 - std::sqrt(static_cast<float>(x * x + y * y)); part > 0.02f) around.push_back({y * size + x, std::min(part, 1.0f)});
    for (int y = reach; y < size - reach; ++y)
        for (int x = reach; x < size - reach; ++x) {
            const size_t at = static_cast<size_t>(y) * size + x;
            float ink = 0;
            for (const auto& [to, part] : around) ink = std::max(ink, part * thin[at + to]);
            pixels[at] = static_cast<unsigned char>(ink);
        }
}

Ui::Atlas& Ui::atlas(Face f, int px) {
    Atlas& a = atlases_[{static_cast<int>(f), px}];
    if (a.tex) return a;
    std::vector<int> cps;
    for (int c = 32; c < 127; ++c) cps.push_back(c);
    for (int c : {0xE9, 0x2013, 0x2014, 0x2018, 0x2019, 0x201C, 0x201D, 0x2026}) cps.push_back(c);
    std::vector<stbtt_packedchar> packed(cps.size());
    const Cut& cut = cuts_[static_cast<size_t>(f)];
    const auto* ttf = reinterpret_cast<const unsigned char*>(cut.file.data());
    int size = 256;
    std::vector<unsigned char> pixels;
    for (;; size *= 2) {
        pixels.assign(static_cast<size_t>(size) * size, 0);
        stbtt_pack_context ctx;
        stbtt_PackBegin(&ctx, pixels.data(), size, size, 0, 4, nullptr);  // room for two letters both thickened: two pixels of ink from one, two of box from the next
        stbtt_PackSetSkipMissingCodepoints(&ctx, 1);
        stbtt_pack_range range{};
        range.font_size = static_cast<float>(px);
        range.array_of_unicode_codepoints = cps.data();
        range.num_chars = static_cast<int>(cps.size());
        range.chardata_for_range = packed.data();
        const int ok = stbtt_PackFontRanges(&ctx, ttf, 0, &range, 1);
        stbtt_PackEnd(&ctx);
        if (ok || size >= 4096) break;
        // A face may lack a letter for good: a big enough sheet is one where every letter it has did fit.
        stbtt_fontinfo info;
        stbtt_InitFont(&info, ttf, 0);
        bool full = false;
        for (size_t k = 1; k < cps.size(); ++k)
            if (packed[k].x1 == packed[k].x0 && stbtt_FindGlyphIndex(&info, cps[k])) full = true;
        if (!full) break;
    }
    const float bold = std::min(cut.pen * static_cast<float>(px), 1.4f), edge = std::ceil(bold);  // never over 2: there are four empty pixels between letters
    if (bold > 0) thicken(pixels, size, bold);
    for (size_t k = 0; k < cps.size(); ++k) {
        const stbtt_packedchar& c = packed[k];
        if (c.xadvance <= 0) continue;
        const float gap = cps[k] == ' ' ? cut.gap : 1.0f;
        const float s = 1.0f / static_cast<float>(size);
        a.glyphs[cps[k]] = {c.xoff - edge, c.yoff - edge, c.xoff2 + edge, c.yoff2 + edge, (c.x0 - edge) * s, (c.y0 - edge) * s, (c.x1 + edge) * s, (c.y1 + edge) * s, c.xadvance * gap};
    }
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    a.tex = texture2D(size, size, GL_R8, GL_RED, GL_UNSIGNED_BYTE, pixels.data(), GL_LINEAR, GL_CLAMP_TO_EDGE);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    return a;
}

void Ui::begin(int pixelWidth, int pixelHeight, float time) {
    pxW_ = pixelWidth;
    pxH_ = pixelHeight;
    byHand_ = std::exchange(hand_, false);
    scale_ = static_cast<float>(pixelHeight) / height();
    width_ = static_cast<float>(pixelWidth) / scale_;
    time_ = time;
    GLint fbo = 0;
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &fbo);
    output_ = static_cast<GLuint>(fbo);
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}

void Ui::quads(const std::vector<Vert>& v, GLuint tex, int mode, float faded, vec4 rect) {
    if (v.empty()) return;
    shader_.use();
    shader_.set("uSize", vec2(width_, height()));
    shader_.set("uMode", mode);
    shader_.set("uFadeInk", faded);
    shader_.set("uTime", time_);
    shader_.set("uScale", scale_);
    shader_.set("uRect", rect);
    shader_.bind("uAtlas", 0, tex);
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(v.size() * sizeof(Vert)), v.data(), GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(v.size()));
}

template <class V>
static void quad(std::vector<V>& out, vec2 a, vec2 b, vec2 ua, vec2 ub, vec4 c) {
    const V v[4] = {{{a.x, a.y, ua.x, ua.y}, c}, {{b.x, a.y, ub.x, ua.y}, c}, {{b.x, b.y, ub.x, ub.y}, c}, {{a.x, b.y, ua.x, ub.y}, c}};
    for (int k : {0, 1, 2, 0, 2, 3}) out.push_back(v[k]);
}

void Ui::print(const std::string& file, float x, float y, float w, float h, vec4 color, Print kind, float clear) {
    GLuint& photograph = prints_[file];
    if (!photograph) photograph = picture(file);
    std::vector<Vert> v;
    quad(v, {x, y}, {x + w, y + h}, {0, 0}, {1, 1}, color);
    quads(v, photograph, static_cast<int>(kind), clear, {x, y, w, h});
}

void Ui::panel(Panel kind, float x, float y, float w, float h, vec4 color, float clear) {
    std::vector<Vert> v;
    quad(v, {x, y}, {x + w, y + h}, {0, 0}, {1, 1}, color);
    quads(v, 0, static_cast<int>(kind), clear, {x, y, w, h});
}

void Ui::letters(Face& f, float& size) {
    if (f < Face::Hand) return;
    hand_ = true;
    if (plain_) size *= cuts_[static_cast<size_t>(f)].plain, f = Face::Serif;
}

std::vector<Ui::Vert> Ui::layout(Face f, float size, float x, float y, const std::string& s, vec4 color, float& advance) {
    Atlas& a = atlas(f, size);
    const float k = 1.0f / scale_;
    std::vector<Vert> v;
    float pen = std::round(x * scale_);
    const float base = std::round(y * scale_), from = pen;
    for (size_t i = 0; i < s.size();) {
        int cp = nextCodepoint(s, i);
        auto it = a.glyphs.find(cp);
        if (it == a.glyphs.end()) {
            cp = cp == 0x2019 || cp == 0x2018 ? '\'' : cp == 0x201C || cp == 0x201D ? '"' : cp == 0x2014 || cp == 0x2013 ? '-' : '?';
            it = a.glyphs.find(cp);
            if (it == a.glyphs.end()) continue;
        }
        const Glyph& g = it->second;
        const float q = std::round(pen);
        quad(v, vec2(q + g.x0, base + g.y0) * k, vec2(q + g.x1, base + g.y1) * k, {g.u0, g.v0}, {g.u1, g.v1}, color);
        pen += g.advance;
    }
    advance = (pen - from) * k;
    return v;
}

float Ui::text(Face f, float size, float x, float y, const std::string& s, vec4 color, Ink ink, float faded) {
    letters(f, size);
    float adv = 0;
    const auto v = layout(f, size, x, y, s, color, adv);
    quads(v, atlas(f, size).tex, ink == Ink::Paper ? 2 : 1, faded, vec4(0));
    return adv;
}

void Ui::centered(Face f, float size, float cx, float y, const std::string& s, vec4 color, Ink ink) {
    text(f, size, cx - measure(f, size, s) / 2, y, s, color, ink);
}

void Ui::smeared(Face f, float size, float x, float y, const std::string& s, vec4 color) {
    letters(f, size);
    const float pad = size * 0.9f, w = measure(f, size, s) + 2 * pad, h = size + 2 * pad;
    const int tw = static_cast<int>(w * scale_) + 1, th = static_cast<int>(h * scale_) + 1;
    if (scratch_.w != tw || scratch_.h != th) scratch_.make(tw, th, {GL_RGBA8}, false);
    // Letters first onto a sheet of their own, so the blur has nothing else to pick up.
    const int ow = pxW_, oh = pxH_;
    const float width = width_;
    float adv = 0;
    auto v = layout(f, size, pad, pad + size * 0.8f, s, vec4(1), adv);
    scratch_.use();
    glClearColor(0, 0, 0, 0);
    glClear(GL_COLOR_BUFFER_BIT);
    for (Vert& q : v) {  // the sheet is measured in its own pixels
        q.posUv.x *= scale_ / tw * width;
        q.posUv.y = (th - q.posUv.y * scale_) / th * height();
    }
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    quads(v, atlas(f, size).tex, 1, 0, vec4(0));
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glBindFramebuffer(GL_FRAMEBUFFER, output_);
    glViewport(0, 0, ow, oh);
    std::vector<Vert> card;
    quad(card, {x - pad, y - pad - size * 0.8f}, {x - pad + w, y - pad - size * 0.8f + h}, {0, 0}, {1, 1}, color);
    quads(card, scratch_.color[0], 3, 0, vec4(0));
}

float Ui::measure(Face f, float size, const std::string& s) {
    letters(f, size);
    float adv = 0;
    layout(f, size, 0, 0, s, vec4(1), adv);
    return adv;
}

std::vector<std::string> Ui::wrap(Face f, float size, const std::string& s, float maxWidth) {
    std::vector<std::string> lines;
    std::string line, word;
    auto flush = [&] {
        if (word.empty()) return;
        const std::string tried = line.empty() ? word : line + " " + word;
        if (!line.empty() && measure(f, size, tried) > maxWidth) {
            lines.push_back(line);
            line = word;
        } else {
            line = tried;
        }
        word.clear();
    };
    for (char c : s) {
        if (c == ' ') flush();
        else word += c;
    }
    flush();
    if (!line.empty()) lines.push_back(line);
    return lines;
}

std::vector<std::string> Ui::even(Face f, float size, const std::string& s, float maxWidth) {
    std::vector<std::string> best = wrap(f, size, s, maxWidth);
    for (float w = maxWidth; best.size() > 1 && w > 0.4f * maxWidth;) {
        std::vector<std::string> tighter = wrap(f, size, s, w *= 0.97f);
        if (tighter.size() > best.size()) break;
        best = std::move(tighter);
    }
    return best;
}

GLuint Ui::decal(Face f, const std::string& s, std::vector<vec4>& out) {
    Atlas& a = atlas(f, static_cast<int>(std::lround(96 * cuts_[static_cast<size_t>(f)].taller)));
    const float cap = 1.0f / (96 * 0.66f);
    float pen = 0;
    for (size_t i = 0; i < s.size();) {
        const auto it = a.glyphs.find(nextCodepoint(s, i));
        if (it == a.glyphs.end()) continue;
        const Glyph& g = it->second;
        const vec4 v[4] = {{(pen + g.x0) * cap, -g.y0 * cap, g.u0, g.v0}, {(pen + g.x1) * cap, -g.y0 * cap, g.u1, g.v0},
                           {(pen + g.x1) * cap, -g.y1 * cap, g.u1, g.v1}, {(pen + g.x0) * cap, -g.y1 * cap, g.u0, g.v1}};
        for (int k : {0, 1, 2, 0, 2, 3}) out.push_back(v[k]);
        pen += g.advance;
    }
    return a.tex;
}
