#pragma once
#include <vector>

#include <glm/glm.hpp>

#include <map>
#include <string>

#include "figure.h"
#include "gl_util.h"
#include "place.h"

class Ui;

struct View {
    const Place* place = nullptr;
    glm::vec3 eye{0, 1.7f, 0};
    glm::vec3 forward{0, 0, -1};
    float roll = 0;
    float fov = 1.13f;  // radians, vertical
    glm::vec3 torchPos{0}, torchDir{0, 0, -1};
    float torch = 1;    // brightness, 0 when off
    float torchWide = 1;  // 1: a flashlight. A desk lamp opens wider
    glm::vec3 torchTint{1.0f, 0.84f, 0.63f};
    glm::vec3 key{0.185f, 0.228f, 0.285f};  // color of the place's great light
    glm::vec3 steady{1};                    // the lamps of a room that has its light worked out: 1 as they were then
    glm::vec3 spill{0};                     // and of the one that shines out of the windows
    Hit torchHit{};
    glm::vec3 figure{0};  // x, z, yaw
    float figureY = 0;    // the ground under it
    struct Prop { size_t which; glm::mat4 at; glm::vec4 jaw{0}; };  // jaw: its hinge, and how far it is open
    std::vector<Prop> props;  // a prop that is not listed is not there
    struct Person { size_t which; glm::mat4 at; Figure::Pose pose; };
    std::vector<Person> people;  // the place's figures, the same way
    float water = -9;     // level, or far below when there is none
    float fill = 1000;    // the lake coming back from the top down: above this height it is there
    float murk = 0;       // what it has stirred up
    float pass = 100;     // where something wide is on its way across the light, meters
    float wet = 0;        // 1: the eye is in it
    float rain = 0;       // falling out of doors, 1: as hard as it gets
    float dawn = 0;       // 1: first light, gray and from everywhere
    float time = 0;
    float exposure = 1.6f, fade = 1, dread = 0, gamma = 1, grain = 0.035f;
};

class Renderer {
public:
    void init(int materialSize);
    void load(const Place& place, Ui& ui);  // once for each place, before it is drawn
    void resize(int width, int height, float renderScale);
    void draw(const View& v, GLuint output);
    void groundChanged(const Place& place, bool indoors, glm::ivec4 box);
    int trianglesDrawn() const { return triangles_; }
    // Once a frame: when the graphics card falls behind, the picture is worked out a little smaller, and at full size again when there is time.
    void keepUp(float dt);
    float cost() const { return cost_; }  // milliseconds of the graphics card's time for one picture
    float pace() const { return kPace[pace_]; }

private:
    struct Chunk { glm::vec3 lo, hi; GLuint first; GLsizei count; };
    struct Model { GLuint vao = 0, buffers[2] = {0, 0}; std::vector<Chunk> chunks; };
    struct DecalMesh { GLuint vao, tex; GLsizei count; glm::mat4 transform; glm::vec3 color; };

    struct Loaded {
        Model solid, terrain, horizon, floor, figure;
        std::vector<Model> props;
        struct Someone { Model body; GLuint skin = 0, relief = 0; };
        std::vector<Someone> people;
        std::vector<DecalMesh> decals;
        GLuint groundMap = 0, siltMap = 0;
        glm::vec4 groundRect{0}, siltRect{0};
        Target keyShadow, keyLive, spillShadow;
        int seen = 0;  // when it was last drawn
        GLuint air[2] = {0, 0};
    };

    static Model upload(const Mesh& m, float cell);
    static Loaded::Someone upload(const Figure& f);
    void drawPeople(Shader& s, const View& v, const Loaded& l, const glm::mat4& viewProj);
    void drawModel(const Model& m, const glm::mat4& viewProj, bool cull);
    void makeMaterials(int size);
    void shadeRoom(const Place& w);
    void shadeKey(const Loaded& l, Target& shadow, const glm::mat4& view, int size);
    void frameUniforms(Shader& s, const View& v);
    void roomUniforms(Shader& s, const View& v);

    Shader gbuffer_, depth_, stain_, print_, decal_, ssao_, volumetric_, lighting_, blur_, water_, fogApply_, bloom_, composite_, fxaa_;
    std::map<const Place*, Loaded> places_;
    std::map<std::string, GLuint> prints_;  // every picture once, wherever it hangs
    GLuint colors_ = 0, normals_ = 0, planeVao_ = 0, noAir_ = 0;
    Target g_, ao_, aoBlur_, fog_, fogBlur_, scene_, fogged_, film_, shadow_, mips_[5];
    int outW_ = 0, outH_ = 0, triangles_ = 0, drawn_ = 0;
    float frame_ = 0, renderScale_ = 1;
    glm::mat4 viewProj_{1}, shadowMat_{1};
    static constexpr float kPace[5] = {1.0f, 0.87f, 0.76f, 0.66f, 0.57f};
    int pace_ = 0, asked_ = 0;
    GLuint clocks_[4] = {0, 0, 0, 0};
    float cost_ = 0, behind_ = 0, spare_ = 0, wait_ = 0;
};
