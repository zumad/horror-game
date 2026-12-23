#pragma once
#include <vector>

#include <glm/glm.hpp>

#include "gl_util.h"
#include "wellhouse_world.h"

class Ui;

struct View {
    glm::vec3 eye{0, 1.7f, 0};
    glm::vec3 forward{0, 0, -1};
    float roll = 0;
    float fov = 1.13f;  // radians, vertical
    glm::vec3 torchPos{0}, torchDir{0, 0, -1};
    float torch = 1;    // brightness, 0 when off
    Hit torchHit{};
    glm::vec3 figure{0};  // x, z, yaw
    float figureY = 0;    // the ground under it
    float water = -9;     // level, or far below when there is none
    float time = 0;
    float exposure = 1.6f, fade = 1, dread = 0, gamma = 1, grain = 0.035f;
};

class Renderer {
public:
    void init(const World& world, Ui& ui, int materialSize);
    void resize(int width, int height, float renderScale);
    void draw(const View& v, GLuint output);
    void groundChanged(const Heightmap& map, bool indoors, glm::ivec4 box);
    int trianglesDrawn() const { return triangles_; }

private:
    struct Chunk { glm::vec3 lo, hi; GLuint first; GLsizei count; };
    struct Model { GLuint vao = 0; std::vector<Chunk> chunks; };
    struct DecalMesh { GLuint vao, tex; GLsizei count; glm::mat4 transform; glm::vec3 color; };

    static Model upload(const Mesh& m, float cell);
    void drawModel(const Model& m, const glm::mat4& viewProj, bool cull);
    void makeMaterials(int size);
    void shadeMoon();
    void frameUniforms(Shader& s, const View& v);

    Shader gbuffer_, depth_, decal_, ssao_, volumetric_, lighting_, blur_, water_, fogApply_, bloom_, composite_, fxaa_;
    Model solid_, terrain_, horizon_, floor_, figure_;
    std::vector<DecalMesh> decals_;
    GLuint colors_ = 0, normals_ = 0, groundMap_ = 0, siltMap_ = 0, planeVao_ = 0;
    glm::vec4 groundRect_{0}, siltRect_{0};
    glm::vec3 lamp_{0};
    glm::mat4 moonMat_{1};
    std::vector<glm::vec4> lights_;
    Target g_, ao_, aoBlur_, fog_, fogBlur_, scene_, fogged_, film_, shadow_, moon_, mips_[5];
    int outW_ = 0, outH_ = 0, triangles_ = 0;
    float frame_ = 0;
    glm::mat4 viewProj_{1}, shadowMat_{1};
};
