#include "renderer.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <future>
#include <map>
#include <stdexcept>
#include <utility>

#include <glm/gtc/matrix_transform.hpp>

#include "assets.h"
#include "stb_image.h"
#include "ui.h"

using glm::mat4;
using glm::vec2;
using glm::vec3;
using glm::vec4;

static constexpr float kNear = 0.04f;
static constexpr int kShadowSize = 2048;

static void shadowTarget(Target& t, int size) {
    t.make(size, size, {}, true);
    glBindTexture(GL_TEXTURE_2D, t.depth);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
}

Renderer::Model Renderer::upload(const Mesh& m, float cell) {
    // Sort triangles into squares of ground, so what is out of sight can be skipped.
    std::map<std::pair<int, int>, std::vector<uint32_t>> cells;
    for (size_t k = 0; k + 2 < m.i.size(); k += 3) {
        const vec3 c = (m.v[m.i[k]].p + m.v[m.i[k + 1]].p + m.v[m.i[k + 2]].p) / 3.0f;
        auto& list = cells[{static_cast<int>(std::floor(c.x / cell)), static_cast<int>(std::floor(c.z / cell))}];
        list.insert(list.end(), {m.i[k], m.i[k + 1], m.i[k + 2]});
    }
    Model out;
    std::vector<uint32_t> index;
    for (const auto& [key, list] : cells) {
        Chunk c{vec3(1e9f), vec3(-1e9f), static_cast<GLuint>(index.size()), static_cast<GLsizei>(list.size())};
        for (uint32_t i : list) {
            c.lo = glm::min(c.lo, m.v[i].p);
            c.hi = glm::max(c.hi, m.v[i].p);
        }
        index.insert(index.end(), list.begin(), list.end());
        out.chunks.push_back(c);
    }
    glGenVertexArrays(1, &out.vao);
    glGenBuffers(2, out.buffers);
    glBindVertexArray(out.vao);
    glBindBuffer(GL_ARRAY_BUFFER, out.buffers[0]);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(m.v.size() * sizeof(Vertex)), m.v.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, out.buffers[1]);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, static_cast<GLsizeiptr>(index.size() * 4), index.data(), GL_STATIC_DRAW);
    const int sizes[5] = {3, 3, 4, 1, 1};
    const size_t at[5] = {offsetof(Vertex, p), offsetof(Vertex, n), offsetof(Vertex, tint), offsetof(Vertex, material), offsetof(Vertex, bend)};
    for (GLuint a = 0; a < 5; ++a) {
        glEnableVertexAttribArray(a);
        glVertexAttribPointer(a, sizes[a], GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(at[a]));
    }
    return out;
}

Renderer::Loaded::Someone Renderer::upload(const Figure& f) {
    Loaded::Someone out;
    Model& m = out.body;
    glGenVertexArrays(1, &m.vao);
    glGenBuffers(2, m.buffers);
    glBindVertexArray(m.vao);
    glBindBuffer(GL_ARRAY_BUFFER, m.buffers[0]);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(f.v.size() * sizeof(Figure::Point)), f.v.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m.buffers[1]);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, static_cast<GLsizeiptr>(f.i.size() * 4), f.i.data(), GL_STATIC_DRAW);
    struct Part { GLuint slot; GLint size; GLenum type; GLboolean unit; size_t at; };
    using P = Figure::Point;
    for (const Part& a : {Part{0, 3, GL_FLOAT, GL_FALSE, offsetof(P, p)}, Part{1, 3, GL_SHORT, GL_TRUE, offsetof(P, n)}, Part{2, 4, GL_UNSIGNED_BYTE, GL_TRUE, offsetof(P, tint)},
                          Part{3, 1, GL_UNSIGNED_SHORT, GL_FALSE, offsetof(P, material)}, Part{5, 4, GL_UNSIGNED_BYTE, GL_FALSE, offsetof(P, bones)},
                          Part{6, 4, GL_UNSIGNED_BYTE, GL_TRUE, offsetof(P, weights)}, Part{7, 2, GL_UNSIGNED_SHORT, GL_TRUE, offsetof(P, uv)},
                          Part{8, 3, GL_SHORT, GL_TRUE, offsetof(P, blink)}, Part{9, 3, GL_SHORT, GL_TRUE, offsetof(P, jaw)}, Part{10, 3, GL_SHORT, GL_TRUE, offsetof(P, mood)}}) {
        glEnableVertexAttribArray(a.slot);
        glVertexAttribPointer(a.slot, a.size, a.type, a.unit, sizeof(P), reinterpret_cast<void*>(a.at));
    }
    m.chunks.push_back({vec3(-1), vec3(1), 0, static_cast<GLsizei>(f.i.size())});
    if (std::any_of(f.v.begin(), f.v.end(), [](const P& p) { return p.material == M_FACE; })) {
        out.skin = picture("assets/people/" + f.name + "-skin.jpg");
        out.relief = picture("assets/people/" + f.name + "-relief.jpg");
    }
    return out;
}

void Renderer::drawPeople(Shader& s, const View& v, const Loaded& l, const mat4& viewProj) {
    if (v.people.empty()) return;
    s.set("uFigure", 1);
    for (const View::Person& p : v.people) {
        s.set("uModel", p.at);
        s.set("uBones[0]", p.pose.bones);
        s.set("uFace", vec4(p.pose.blink, p.pose.jaw, p.pose.grief, p.pose.afloat) * Figure::kReach);
        s.set("uSway", p.pose.sway);
        if (&s == &gbuffer_ && l.people[p.which].skin) {
            s.bind("uSkin", 3, l.people[p.which].skin);
            s.bind("uRelief", 4, l.people[p.which].relief);
        }
        drawModel(l.people[p.which].body, viewProj * p.at, false);
    }
    s.set("uFigure", 0);
}

void Renderer::drawModel(const Model& m, const mat4& viewProj, bool cull) {
    glBindVertexArray(m.vao);
    std::array<vec4, 5> planes;
    const mat4 t = glm::transpose(viewProj);
    planes = {t[3] + t[0], t[3] - t[0], t[3] + t[1], t[3] - t[1], t[3] + t[2]};
    GLuint first = 0;
    GLsizei count = 0;
    auto flush = [&] {
        if (count) glDrawElements(GL_TRIANGLES, count, GL_UNSIGNED_INT, reinterpret_cast<void*>(static_cast<size_t>(first) * 4));
        triangles_ += count / 3;
        count = 0;
    };
    for (const Chunk& c : m.chunks) {
        bool seen = true;
        if (cull)
            for (const vec4& p : planes) {
                const vec3 far(p.x > 0 ? c.hi.x : c.lo.x, p.y > 0 ? c.hi.y : c.lo.y, p.z > 0 ? c.hi.z : c.lo.z);
                if (glm::dot(vec3(p), far) + p.w < 0) {
                    seen = false;
                    break;
                }
            }
        if (seen && count && first + static_cast<GLuint>(count) == c.first) {
            count += c.count;
        } else {
            flush();
            if (seen) first = c.first, count = c.count;
        }
    }
    flush();
}

namespace {
// A layer that is made of photographs (tools/surfaces): sqrt color and roughness, and which way it leans.
struct Surface {
    std::vector<unsigned char> color, lean;

    static std::vector<unsigned char> read(const std::string& path, int size) {
        const std::string file = asset(path);
        int w = 0, h = 0, n = 0;
        unsigned char* data = stbi_load_from_memory(reinterpret_cast<const unsigned char*>(file.data()), static_cast<int>(file.size()), &w, &h, &n, 3);
        if (!data || w != h || w % size) throw std::runtime_error("cannot read " + path);
        const int by = w / size;
        std::vector<unsigned char> out(static_cast<size_t>(size) * size * 4, 255);
        for (int y = 0; y < size; ++y)
            for (int x = 0; x < size; ++x)
                for (int c = 0; c < 3; ++c) {
                    int sum = 0;
                    for (int j = 0; j < by; ++j)
                        for (int i = 0; i < by; ++i) sum += data[((y * by + j) * w + x * by + i) * 3 + c];
                    out[(static_cast<size_t>(y) * size + x) * 4 + c] = static_cast<unsigned char>(sum / (by * by));
                }
        stbi_image_free(data);
        return out;
    }
    static Surface load(const std::string& name, int size) {
        Surface s{read("assets/surfaces/" + name + "-color.jpg", size), read("assets/surfaces/" + name + "-shape.jpg", size)};
        for (size_t k = 0; k < s.color.size(); k += 4) s.color[k + 3] = s.lean[k + 2];
        return s;
    }
};

// The layers of the material array: photographs where there is one, painted by matgen.frag where there is a strength.
struct Layer {
    const char* photograph;
    float strength;  // how deep its height is
};
constexpr Layer kLayer[kLayers] = {
    {"stone", 0}, {"mud", 0}, {"iron", 0}, {"wood", 0}, {"canvas", 0}, {nullptr, 5}, {"knit", 0}, {"concrete", 0},
    {"silt", 0}, {nullptr, 4}, {nullptr, 3}, {nullptr, 3}, {"lead", 0}, {"paint", 0}, {nullptr, 0.1f}, {nullptr, 0.1f},
    {"plaster", 0}, {"varnish", 0}, {nullptr, 1}, {nullptr, 0.3f}, {nullptr, 1.6f}, {nullptr, 2.5f}, {"cloth", 0}, {nullptr, 0.4f},
    {"check", 0}, {nullptr, 4}, {"vinyl", 0}, {"laminate", 0}, {"steel", 0}, {"bark", 0}, {"litter", 0}, {"gravel", 0}};
}  // namespace

void Renderer::makeMaterials(int size) {
    std::vector<std::future<Surface>> photographs(kLayers);
    for (int k = 0; k < kLayers; ++k)
        if (kLayer[k].photograph) photographs[k] = std::async(std::launch::async, Surface::load, kLayer[k].photograph, size);

    Shader paint("fullscreen.vert", "matgen.frag"), bend("fullscreen.vert", "matnormal.frag");
    const int levels = static_cast<int>(std::log2(size)) + 1;
    for (GLuint* tex : {&colors_, &normals_}) {
        glGenTextures(1, tex);
        glBindTexture(GL_TEXTURE_2D_ARRAY, *tex);
        for (int l = 0; l < levels; ++l)
            glTexImage3D(GL_TEXTURE_2D_ARRAY, l, GL_RGBA8, std::max(1, size >> l), std::max(1, size >> l), kLayers, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        float most = 1;
        glGetFloatv(0x84FF /* GL_MAX_TEXTURE_MAX_ANISOTROPY */, &most);
        if (glGetError() == GL_NO_ERROR) glTexParameterf(GL_TEXTURE_2D_ARRAY, 0x84FE, std::min(most, 8.0f));
    }
    const GLuint height = texture2D(size, size, GL_R16F, GL_RED, GL_FLOAT, nullptr, GL_NEAREST, GL_REPEAT);
    GLuint fbo;
    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, size, size);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    for (int k = 0; k < kLayers; ++k) {
        if (kLayer[k].photograph) continue;
        glFramebufferTextureLayer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, colors_, 0, k);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_TEXTURE_2D, height, 0);
        const GLenum both[2] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1};
        glDrawBuffers(2, both);
        paint.use();
        paint.set("uLayer", k);
        drawFullscreen();
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_TEXTURE_2D, 0, 0);
        glFramebufferTextureLayer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, normals_, 0, k);
        glDrawBuffers(1, both);
        bend.use();
        bend.bind("uHeight", 0, height);
        bend.set("uStrength", kLayer[k].strength * static_cast<float>(size) / 1024.0f);
        drawFullscreen();
    }
    glDeleteFramebuffers(1, &fbo);
    glDeleteTextures(1, &height);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    for (int k = 0; k < kLayers; ++k) {
        if (!kLayer[k].photograph) continue;
        const Surface s = photographs[k].get();
        glBindTexture(GL_TEXTURE_2D_ARRAY, colors_);
        glTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, 0, k, size, size, 1, GL_RGBA, GL_UNSIGNED_BYTE, s.color.data());
        glBindTexture(GL_TEXTURE_2D_ARRAY, normals_);
        glTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, 0, k, size, size, 1, GL_RGBA, GL_UNSIGNED_BYTE, s.lean.data());
    }
    for (GLuint tex : {colors_, normals_}) {
        glBindTexture(GL_TEXTURE_2D_ARRAY, tex);
        glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
    }
}

static GLuint heightTexture(const Heightmap& h, vec4& rect) {
    rect = {h.lo.x, h.lo.y, 1.0f / (h.hi.x - h.lo.x), 1.0f / (h.hi.y - h.lo.y)};
    const GLuint t = texture2D(h.w, h.h, GL_RG16F, GL_RG, GL_FLOAT, h.data.data(), GL_LINEAR_MIPMAP_LINEAR, GL_CLAMP_TO_EDGE);
    glGenerateMipmap(GL_TEXTURE_2D);
    return t;
}

static GLuint texture3D(glm::ivec3 size, const float* data) {
    GLuint t;
    glGenTextures(1, &t);
    glBindTexture(GL_TEXTURE_3D, t);
    glTexImage3D(GL_TEXTURE_3D, 0, GL_RGBA16F, size.x, size.y, size.z, 0, GL_RGBA, GL_FLOAT, data);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    for (GLenum way : {GL_TEXTURE_WRAP_S, GL_TEXTURE_WRAP_T, GL_TEXTURE_WRAP_R}) glTexParameteri(GL_TEXTURE_3D, way, GL_CLAMP_TO_EDGE);
    return t;
}

void Renderer::init(int materialSize) {
    gbuffer_ = Shader("gbuffer.vert", "gbuffer.frag");
    depth_ = Shader("depth.vert", "depth.frag");
    stain_ = Shader("stain.vert", "stain.frag");
    print_ = Shader("print.vert", "print.frag");
    decal_ = Shader("decal.vert", "decal.frag");
    ssao_ = Shader("fullscreen.vert", "ssao.frag");
    volumetric_ = Shader("fullscreen.vert", "volumetric.frag");
    lighting_ = Shader("fullscreen.vert", "lighting.frag");
    blur_ = Shader("fullscreen.vert", "blur.frag");
    water_ = Shader("water.vert", "water.frag");
    fogApply_ = Shader("fullscreen.vert", "fogapply.frag");
    bloom_ = Shader("fullscreen.vert", "bloom.frag");
    composite_ = Shader("fullscreen.vert", "composite.frag");
    fxaa_ = Shader("fullscreen.vert", "fxaa.frag");
    gbuffer_.use();  // two kinds of sampler may never share a unit, even one that is not looked at
    gbuffer_.set("uSkin", 3);
    gbuffer_.set("uRelief", 4);
    const float nothing[4] = {0, 0, 0, 0};
    noAir_ = texture3D({1, 1, 1}, nothing);
    makeMaterials(materialSize);

    const float plane[] = {-1, -1, 0, 0, 1, -1, 1, 0, 1, 1, 1, 1, -1, -1, 0, 0, 1, 1, 1, 1, -1, 1, 0, 1};
    GLuint vbo;
    glGenVertexArrays(1, &planeVao_);
    glGenBuffers(1, &vbo);
    glBindVertexArray(planeVao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof plane, plane, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, 0, nullptr);

    shadowTarget(shadow_, kShadowSize);
}

void Renderer::load(const Place& w, Ui& ui) {
    Loaded& l = places_[&w];
    l.solid = upload(w.solid, 4.0f);
    if (w.light.any()) {
        GLuint laid;
        glGenBuffers(1, &laid);
        glBindVertexArray(l.solid.vao);
        glBindBuffer(GL_ARRAY_BUFFER, laid);
        glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(w.light.laid.size()), w.light.laid.data(), GL_STATIC_DRAW);
        for (GLuint a : {0u, 1u}) {
            glEnableVertexAttribArray(11 + a);
            glVertexAttribPointer(11 + a, 4, GL_UNSIGNED_BYTE, GL_TRUE, 8, reinterpret_cast<void*>(static_cast<size_t>(a) * 4));
        }
        for (size_t k = 0; k < 2; ++k) l.air[k] = texture3D(w.light.cells * glm::ivec3(1, 1, 3), &w.light.air[k][0].x);
    }
    l.terrain = upload(w.terrain, 8.0f);
    l.horizon = upload(w.horizon, 40.0f);
    l.floor = upload(w.floor, 100.0f);
    l.figure = upload(w.figure, 100.0f);
    for (const Mesh& m : w.props) l.props.push_back(upload(m, 100.0f));
    for (const Figure& f : w.people) l.people.push_back(upload(f));
    if (w.ground.w) l.groundMap = heightTexture(w.ground, l.groundRect);
    if (w.silt.w) l.siltMap = heightTexture(w.silt, l.siltRect);

    for (const Printed& p : w.prints)
        if (GLuint& tex = prints_[p.name]; !tex) {
            tex = picture("assets/prints/" + p.name + ".jpg");
            glTexParameterf(GL_TEXTURE_2D, 0x84FE /* GL_TEXTURE_MAX_ANISOTROPY */, 8.0f);
        }

    for (const Decal& d : w.decals) {
        std::vector<vec4> v;
        DecalMesh m{};
        if (d.shape.empty()) {
            m.tex = ui.decal(d.face, d.text, v);
            for (vec4& p : v) p.x *= d.height, p.y *= d.height;
        } else {
            static const unsigned char full = 255;
            static const GLuint plain = texture2D(1, 1, GL_R8, GL_RED, GL_UNSIGNED_BYTE, &full, GL_NEAREST, GL_CLAMP_TO_EDGE);
            m.tex = plain;
            for (const vec2 p : d.shape) v.push_back({p, 0.5f, 0.5f});
        }
        GLuint vbo;
        glGenVertexArrays(1, &m.vao);
        glGenBuffers(1, &vbo);
        glBindVertexArray(m.vao);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(v.size() * sizeof(vec4)), v.data(), GL_STATIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, 0, nullptr);
        m.count = static_cast<GLsizei>(v.size());
        m.transform = d.transform;
        m.color = d.color;
        l.decals.push_back(m);
    }

}

// A place's great shadows are drawn when somebody first gets there, and only the last few places keep theirs:
// all of them at once would fill most of a gigabyte.
void Renderer::shadeRoom(const Place& w) {
    Loaded& l = places_.at(&w);
    l.seen = ++drawn_;
    if (l.keyShadow.fbo) return;
    Loaded* oldest = nullptr;
    int kept = 0;
    for (auto& [place, other] : places_)
        if (other.keyShadow.fbo && ++kept && (!oldest || other.seen < oldest->seen)) oldest = &other;
    if (kept >= 4) oldest->keyShadow.free(), oldest->keyLive.free(), oldest->spillShadow.free();
    shadeKey(l, l.keyShadow, w.keyView, w.keySize);
    if (w.movers) shadowTarget(l.keyLive, w.keySize);
    if (w.spill.w > 0) shadeKey(l, l.spillShadow, w.spillView, w.keySize);
}

// Little that the great light throws a shadow of ever moves, so this is drawn once.
void Renderer::shadeKey(const Loaded& l, Target& shadow, const mat4& view, int size) {
    shadowTarget(shadow, size);
    shadow.use();
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glClear(GL_DEPTH_BUFFER_BIT);
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(2.0f, 3.0f);
    depth_.use();
    depth_.set("uViewProj", view);
    depth_.set("uModel", mat4(1));
    drawModel(l.solid, view, true);
    drawModel(l.terrain, view, true);
    glDisable(GL_POLYGON_OFFSET_FILL);
}

void Renderer::resize(int width, int height, float renderScale) {
    renderScale_ = renderScale;
    outW_ = std::max(width, 16);
    outH_ = std::max(height, 16);
    const int w = std::max(16, static_cast<int>(outW_ * renderScale * kPace[pace_])), h = std::max(16, static_cast<int>(outH_ * renderScale * kPace[pace_]));
    g_.make(w, h, {GL_RGBA8, GL_RGBA16F, GL_R11F_G11F_B10F}, true);
    scene_.make(w, h, {GL_RGBA16F}, false);
    fogged_.make(w, h, {GL_RGBA16F}, false);
    film_.make(outW_, outH_, {GL_RGBA8}, false);
    const int hw = (w + 1) / 2, hh = (h + 1) / 2;
    ao_.make(hw, hh, {GL_R8}, false);
    aoBlur_.make(hw, hh, {GL_R8}, false);
    fog_.make(hw, hh, {GL_RGBA16F}, false);
    fogBlur_.make(hw, hh, {GL_RGBA16F}, false);
    for (int k = 0; k < 5; ++k) mips_[k].make(std::max(4, w >> (k + 1)), std::max(4, h >> (k + 1)), {GL_RGBA16F}, false);
}

void Renderer::groundChanged(const Place& w, bool indoors, glm::ivec4 b) {
    if (b.z <= b.x || b.w <= b.y) return;
    const Heightmap& m = indoors ? w.silt : w.ground;
    const Loaded& l = places_.at(&w);
    glBindTexture(GL_TEXTURE_2D, indoors ? l.siltMap : l.groundMap);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, m.w);
    glTexSubImage2D(GL_TEXTURE_2D, 0, b.x, b.y, b.z - b.x, b.w - b.y, GL_RG, GL_FLOAT, &m.data[static_cast<size_t>(b.y) * m.w + b.x]);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
}

void Renderer::roomUniforms(Shader& s, const View& v) {
    const Place& w = *v.place;
    const Loaded& l = places_.at(&w);
    s.set("uRoomLit", w.light.any() ? 1 : 0);
    s.set("uAirLo", w.light.lo);
    s.set("uAirHi", w.light.hi);
    s.set("uAirCells", vec3(w.light.cells));
    s.set("uSteady", v.steady);
    s.set("uGreat", v.key);
    for (size_t k = 0; k < 8; ++k) {
        Bulb b{vec3(0), 0, vec3(0)};
        if (k < 7 && k < w.light.bulbs.size()) b = w.light.bulbs[k], b.color *= v.steady;
        if (k == 7 && w.key.w > 1.5f) b = {vec3(w.key), 0.11f, v.key};
        s.set(("uBulbAt[" + std::to_string(k) + "]").c_str(), w.light.any() ? vec4(b.at, b.r) : vec4(0));
        s.set(("uBulbColor[" + std::to_string(k) + "]").c_str(), b.color);
    }
    s.bind("uAir0", 9, w.light.any() ? l.air[0] : noAir_, GL_TEXTURE_3D);
    s.bind("uAir1", 10, w.light.any() ? l.air[1] : noAir_, GL_TEXTURE_3D);
}

void Renderer::frameUniforms(Shader& s, const View& v) {
    roomUniforms(s, v);
    const Place& w = *v.place;
    const vec3 torch = v.torchTint * 9.5f * v.torch;
    s.set("uViewProj", viewProj_);
    s.set("uInvViewProj", glm::inverse(viewProj_));
    s.set("uShadowMat", shadowMat_);
    s.set("uEye", v.eye);
    s.set("uTorchPos", v.torchPos);
    s.set("uTorchDir", v.torchDir);
    s.set("uTorchColor", torch);
    s.set("uBouncePos", v.torchHit.point + v.torchHit.normal * 0.12f);
    s.set("uBounceNormal", v.torchHit.normal);
    s.set("uBounceColor", torch * v.torchHit.albedo * 0.25f);
    s.set("uTorchWide", v.torchWide);
    s.set("uLamp", w.lamp);
    s.set("uRoom", w.air == Place::Air::Room ? 1 : w.air == Place::Air::Water ? 2 : 0);
    s.set("uFill", v.fill);
    s.set("uMurk", v.murk);
    s.set("uPass", v.pass);
    s.set("uKeyAt", w.key);
    s.set("uKey", v.key);
    s.set("uMoonAt", w.key.w > 0 ? w.moon : vec3(w.key));
    s.set("uMoon", w.key.w > 0 ? w.moonlight : v.key);
    s.set("uFogThick", w.fogThick);
    s.set("uDawn", v.dawn);
    s.set("uFogLevel", w.fogLevel);
    s.set("uHouseOpen", w.houseOpen);
    s.set("uHouseAt", w.houseAt);
    s.set("uHouseHalf", w.houseHalf);
    s.set("uWindow", w.window);
    s.set("uWindowZ", w.windowZ);
    for (size_t k = 0; k < 10; ++k) {
        const Glow g = k < w.glows.size() ? w.glows[k] : Glow{vec3(0), vec3(0)};
        s.set(("uGlowAt[" + std::to_string(k) + "]").c_str(), g.at);
        s.set(("uGlowColor[" + std::to_string(k) + "]").c_str(), g.keyed ? g.color * v.key : g.color);
        s.set(("uGlowSide[" + std::to_string(k) + "]").c_str(), static_cast<float>(g.side));
    }
    s.set("uTime", v.time);
    s.set("uFrame", frame_);
    s.bind("uShadow", 7, shadow_.depth);
    s.set("uKeyMat", w.keyView);
    const Loaded& l = places_.at(&w);
    s.bind("uKeyShadow", 6, w.movers ? l.keyLive.depth : l.keyShadow.depth);
    s.set("uKeySoft", w.keySoft);
    s.set("uSpill", w.spill.w > 0 ? 1 : 0);
    s.set("uSpillAt", w.spill);
    s.set("uSpillKey", v.spill);
    s.set("uSpillMat", w.spillView);
    s.bind("uSpillShadow", 8, w.spill.w > 0 ? l.spillShadow.depth : l.keyShadow.depth);
}

void Renderer::keepUp(float dt) {
    if (asked_ < 4) return;
    GLint there = 0;
    glGetQueryObjectiv(clocks_[asked_ % 4], GL_QUERY_RESULT_AVAILABLE, &there);  // the oldest: four pictures back
    if (!there) return;
    GLuint64 spent = 0;
    glGetQueryObjectui64v(clocks_[asked_ % 4], GL_QUERY_RESULT, &spent);
    cost_ += (static_cast<float>(spent) * 1e-6f - cost_) * std::min(1.0f, 8.0f * dt);
    wait_ = std::max(0.0f, wait_ - dt);
    constexpr float kEnough = 15.2f;  // sixty pictures a second, and a little to spare
    const float next = pace_ > 0 ? kPace[pace_ - 1] / kPace[pace_] : 1;
    behind_ = cost_ > kEnough ? behind_ + dt : 0;
    spare_ = pace_ > 0 && wait_ <= 0 && cost_ * next * next < kEnough * 0.85f ? spare_ + dt : 0;
    const int before = pace_;
    if (behind_ > 0.6f && pace_ < 4) ++pace_, wait_ = 20;  // it has only just been too much
    else if (spare_ > 4) --pace_;
    if (pace_ == before) return;
    cost_ *= kPace[pace_] * kPace[pace_] / (kPace[before] * kPace[before]);
    behind_ = spare_ = 0;
    resize(outW_, outH_, renderScale_);
}

void Renderer::draw(const View& v, GLuint output) {
    shadeRoom(*v.place);
    if (!clocks_[0]) glGenQueries(4, clocks_);
    glBeginQuery(GL_TIME_ELAPSED, clocks_[asked_ % 4]);
    ++asked_;
    const Loaded& l = places_.at(v.place);
    frame_ = std::fmod(frame_ + 1.0f, 64.0f);
    triangles_ = 0;
    const float aspect = static_cast<float>(outW_) / static_cast<float>(outH_);
    const vec3 side = glm::normalize(glm::cross(v.forward, vec3(0, 1, 0)));
    const vec3 up = glm::cross(side, v.forward) * std::cos(v.roll) + side * std::sin(v.roll);
    viewProj_ = glm::infinitePerspective(v.fov, aspect, kNear) * glm::lookAt(v.eye, v.eye + v.forward, up);
    const mat4 figure = place({v.figure.x, v.figureY, v.figure.y}, v.figure.z);

    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_TRUE);

    // What the flashlight sees.
    if (v.torch > 0) {
        const vec3 su = std::abs(v.torchDir.y) > 0.95f ? vec3(0, 0, 1) : vec3(0, 1, 0);
        shadowMat_ = glm::perspective(std::min(1.14f * v.torchWide, 2.5f), 1.0f, v.torchWide > 1.9f ? 0.035f : 0.10f, 45.0f) * glm::lookAt(v.torchPos, v.torchPos + v.torchDir, su);
        shadow_.use();
        glClear(GL_DEPTH_BUFFER_BIT);
        glEnable(GL_POLYGON_OFFSET_FILL);
        glPolygonOffset(1.6f, 2.0f);
        depth_.use();
        depth_.set("uViewProj", shadowMat_);
        depth_.set("uModel", mat4(1));
        drawModel(l.solid, shadowMat_, true);
        drawModel(l.terrain, shadowMat_, true);
        depth_.set("uModel", figure);
        drawModel(l.figure, shadowMat_, false);
        for (const View::Prop& p : v.props) {
            depth_.set("uModel", p.at);
            drawModel(l.props[p.which], shadowMat_ * p.at, true);
        }
        drawPeople(depth_, v, l, shadowMat_);
        glDisable(GL_POLYGON_OFFSET_FILL);
    }

    if (v.place->movers) {  // the great light's own picture, with everyone where they are now
        glBindFramebuffer(GL_READ_FRAMEBUFFER, l.keyShadow.fbo);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, l.keyLive.fbo);
        glBlitFramebuffer(0, 0, l.keyShadow.w, l.keyShadow.h, 0, 0, l.keyLive.w, l.keyLive.h, GL_DEPTH_BUFFER_BIT, GL_NEAREST);
        l.keyLive.use();
        glEnable(GL_POLYGON_OFFSET_FILL);
        glPolygonOffset(2.0f, 3.0f);
        depth_.use();
        depth_.set("uViewProj", v.place->keyView);
        for (const View::Prop& p : v.props) {
            depth_.set("uModel", p.at);
            drawModel(l.props[p.which], v.place->keyView * p.at, true);
        }
        drawPeople(depth_, v, l, v.place->keyView);
        glDisable(GL_POLYGON_OFFSET_FILL);
    }

    // What the eye sees.
    g_.use();
    glClearColor(0, 0, 0, 0);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    gbuffer_.use();
    gbuffer_.set("uViewProj", viewProj_);
    gbuffer_.set("uModel", mat4(1));
    gbuffer_.set("uEye", v.eye);
    gbuffer_.set("uTime", v.time);
    gbuffer_.set("uJaw", vec4(0));
    gbuffer_.set("uGround", 0);
    gbuffer_.bind("uColors", 0, colors_, GL_TEXTURE_2D_ARRAY);
    gbuffer_.bind("uNormals", 1, normals_, GL_TEXTURE_2D_ARRAY);
    gbuffer_.bind("uHeightmap", 2, l.groundMap);
    const bool lit = v.place->light.any();
    roomUniforms(gbuffer_, v);
    gbuffer_.set("uMost", vec2(v.place->light.most[0], v.place->light.most[1]));
    gbuffer_.set("uGrime", v.place->grime);
    gbuffer_.set("uLaid", lit ? 1 : 0);
    drawModel(l.solid, viewProj_, true);
    gbuffer_.set("uLaid", lit ? 2 : 0);
    gbuffer_.set("uModel", figure);
    drawModel(l.figure, viewProj_, false);
    for (const View::Prop& p : v.props) {
        gbuffer_.set("uModel", p.at);
        gbuffer_.set("uJaw", p.jaw);
        drawModel(l.props[p.which], viewProj_ * p.at, true);
    }
    gbuffer_.set("uJaw", vec4(0));
    gbuffer_.set("uGrime", 0.0f);
    drawPeople(gbuffer_, v, l, viewProj_);
    gbuffer_.set("uModel", mat4(1));
    gbuffer_.set("uGround", 1);
    gbuffer_.set("uHeightmapRect", l.groundRect);
    drawModel(l.terrain, viewProj_, true);
    drawModel(l.horizon, viewProj_, true);
    gbuffer_.set("uGround", 2);
    gbuffer_.bind("uHeightmap", 2, l.siltMap);
    gbuffer_.set("uHeightmapRect", l.siltRect);
    drawModel(l.floor, viewProj_, true);
    glColorMaski(2, GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);  // what is on a thing gets the light the thing gets
    if (!v.place->stains.empty()) {
        stain_.use();
        stain_.set("uViewProj", viewProj_);
        stain_.bind("uColors", 0, colors_, GL_TEXTURE_2D_ARRAY);
        stain_.bind("uNormals", 1, normals_, GL_TEXTURE_2D_ARRAY);
        glDepthMask(GL_FALSE);
        glEnable(GL_POLYGON_OFFSET_FILL);
        glPolygonOffset(-1, -2);
        glBindVertexArray(planeVao_);
        const auto lay = [&](const Stain& s, int kind) {
            const bool covers = kind == Stain::Peeling;
            for (GLuint k : {0u, 1u}) glColorMaski(k, covers || k == 0, covers || k == 0, covers || k == 0, covers);
            if (covers) glDisable(GL_BLEND);
            else glEnable(GL_BLEND), glBlendFunc(GL_ZERO, GL_SRC_COLOR);
            stain_.set("uModel", s.at);
            stain_.set("uSize", s.size);
            stain_.set("uTint", s.color);
            stain_.set("uSeed", s.seed * 17.31f);
            stain_.set("uKind", kind);
            glDrawArrays(GL_TRIANGLES, 0, 6);
        };
        for (const Stain& s : v.place->stains) {
            lay(s, s.kind);
            if (s.kind == Stain::Peeling) lay(s, Stain::Rim);
        }
        for (GLuint k : {0u, 1u}) glColorMaski(k, GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        glDisable(GL_POLYGON_OFFSET_FILL);
        glDisable(GL_BLEND);
        glDepthMask(GL_TRUE);
    }
    if (!v.place->prints.empty()) {
        print_.use();
        print_.set("uViewProj", viewProj_);
        glEnable(GL_POLYGON_OFFSET_FILL);
        glPolygonOffset(-1, -3);
        static GLuint nothing = 0;  // the corners are counted off in the shader
        if (!nothing) glGenVertexArrays(1, &nothing);
        glBindVertexArray(nothing);
        glBlendFunc(GL_ZERO, GL_SRC_COLOR);
        float seed = 0;
        for (const Printed& p : v.place->prints) {
            seed += 1;
            // From behind, or smaller than three dots of the picture: not at a fixed distance, or a card on a board comes and
            // goes as he crosses the room.
            const vec3 to = vec3(p.at[3]) - v.eye;
            const float tall = 2 * std::tan(v.fov / 2) * glm::length(to);  // what the picture takes in at that distance, meters
            if (glm::dot(to, vec3(p.at[2])) > 0 || std::max(p.size.x, p.size.y) * static_cast<float>(outH_) < 3 * tall) continue;
            print_.bind("uPicture", 0, prints_.at(p.name));
            print_.set("uModel", p.at);
            print_.set("uSize", p.size);
            print_.set("uCurl", p.curl);
            print_.set("uShine", p.shine);
            print_.set("uDim", p.dim);
            print_.set("uSeed", seed);
            for (int under : {1, 0}) {  // the shadow round it first
                print_.set("uUnder", under);
                glDepthMask(under ? GL_FALSE : GL_TRUE);
                glColorMaski(1, !under, !under, !under, !under);
                if (under) glEnable(GL_BLEND);
                else glDisable(GL_BLEND);
                glDrawArrays(GL_TRIANGLES, 0, under ? 6 : 6 * 12 * 12);
            }
        }
        glDisable(GL_POLYGON_OFFSET_FILL);
    }
    decal_.use();
    decal_.set("uViewProj", viewProj_);
    for (const DecalMesh& d : l.decals) {
        decal_.set("uModel", d.transform);
        decal_.set("uColor", d.color);
        decal_.bind("uAtlas", 0, d.tex);
        glBindVertexArray(d.vao);
        glDrawArrays(GL_TRIANGLES, 0, d.count);
    }
    glColorMaski(2, GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDisable(GL_DEPTH_TEST);

    const auto smooth = [&](Target& a, Target& b) {
        blur_.use();
        blur_.set("uNear", kNear);
        blur_.bind("uDepth", 1, g_.depth);
        b.use();
        blur_.bind("uSource", 0, a.color[0]);
        blur_.set("uStep", vec2(1.0f / a.w, 0));
        drawFullscreen();
        a.use();
        blur_.bind("uSource", 0, b.color[0]);
        blur_.set("uStep", vec2(0, 1.0f / a.h));
        drawFullscreen();
    };
    ao_.use();
    ssao_.use();
    frameUniforms(ssao_, v);
    ssao_.bind("uDepth", 0, g_.depth);
    ssao_.bind("uNormal", 1, g_.color[1]);
    drawFullscreen();
    smooth(ao_, aoBlur_);

    fog_.use();
    volumetric_.use();
    frameUniforms(volumetric_, v);
    volumetric_.bind("uDepth", 0, g_.depth);
    drawFullscreen();
    smooth(fog_, fogBlur_);

    scene_.use();
    lighting_.use();
    frameUniforms(lighting_, v);
    lighting_.bind("uDepth", 0, g_.depth);
    lighting_.bind("uAlbedo", 1, g_.color[0]);
    lighting_.bind("uNormal", 2, g_.color[1]);
    lighting_.bind("uAo", 3, ao_.color[0]);
    lighting_.bind("uLaid", 4, g_.color[2]);
    drawFullscreen();
    if (v.water > -5) {
        // Drawn over the finished ground; the shader itself keeps it behind what is nearer.
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        water_.use();
        frameUniforms(water_, v);
        water_.set("uLevel", v.water);
        water_.bind("uDepth", 0, g_.depth);
        glBindVertexArray(planeVao_);
        glDrawArrays(GL_TRIANGLES, 0, 6);
        glDisable(GL_BLEND);
    }

    fogged_.use();
    fogApply_.use();
    frameUniforms(fogApply_, v);
    fogApply_.set("uLevel", v.water);
    fogApply_.set("uRain", v.rain);
    fogApply_.bind("uScene", 0, scene_.color[0]);
    fogApply_.bind("uFog", 1, fog_.color[0]);
    fogApply_.bind("uDepth", 2, g_.depth);
    fogApply_.bind("uAlbedo", 3, g_.color[0]);
    fogApply_.bind("uNormal", 4, g_.color[1]);
    for (size_t k = 0; k < v.place->lights.size() && k < 16; ++k) fogApply_.set(("uLights[" + std::to_string(k) + "]").c_str(), v.place->lights[k]);
    fogApply_.set("uLightCount", static_cast<int>(std::min<size_t>(v.place->lights.size(), 16)));
    fogApply_.set("uSize", vec2(scene_.w, scene_.h));
    fogApply_.set("uRoomTop", v.place->shine.top);
    fogApply_.set("uRoomSide", v.place->shine.side);
    fogApply_.set("uRoomFloor", v.place->shine.floor);
    fogApply_.set("uRoomLamps", v.place->shine.lamps);
    drawFullscreen();

    bloom_.use();
    GLuint from = fogged_.color[0];
    vec2 texel(1.0f / fogged_.w, 1.0f / fogged_.h);
    for (int k = 0; k < 5; ++k) {
        mips_[k].use();
        bloom_.bind("uSource", 0, from);
        bloom_.set("uTexel", texel);
        bloom_.set("uFirst", k == 0 ? 1.0f : 0.0f);
        drawFullscreen();
        from = mips_[k].color[0];
        texel = vec2(1.0f / mips_[k].w, 1.0f / mips_[k].h);
    }
    glEnable(GL_BLEND);
    glBlendFunc(GL_CONSTANT_ALPHA, GL_ONE_MINUS_CONSTANT_ALPHA);
    glBlendColor(0, 0, 0, 0.6f);
    bloom_.set("uFirst", 0.0f);
    for (int k = 3; k >= 0; --k) {
        mips_[k].use();
        bloom_.bind("uSource", 0, mips_[k + 1].color[0]);
        bloom_.set("uTexel", vec2(1.0f / mips_[k + 1].w, 1.0f / mips_[k + 1].h));
        drawFullscreen();
    }
    glDisable(GL_BLEND);

    film_.use();
    composite_.use();
    composite_.bind("uScene", 0, fogged_.color[0]);
    composite_.bind("uBloom", 1, mips_[0].color[0]);
    composite_.set("uTime", v.time);
    composite_.set("uWet", v.wet);
    composite_.set("uExposure", v.exposure);
    composite_.set("uFade", v.fade);
    composite_.set("uGrain", v.grain);
    composite_.set("uDread", v.dread);
    composite_.set("uGamma", v.gamma);
    composite_.set("uSize", vec2(outW_, outH_));
    drawFullscreen();

    glBindFramebuffer(GL_FRAMEBUFFER, output);
    glViewport(0, 0, outW_, outH_);
    fxaa_.use();
    fxaa_.bind("uSource", 0, film_.color[0]);
    fxaa_.set("uTexel", vec2(1.0f / outW_, 1.0f / outH_));
    drawFullscreen();
    glEndQuery(GL_TIME_ELAPSED);
}
