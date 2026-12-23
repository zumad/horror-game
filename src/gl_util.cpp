#include "gl_util.h"

#include <sstream>
#include <stdexcept>

#include "assets.h"
#include "stb_image.h"

static std::string source(const std::string& name) {
    std::istringstream in(asset("assets/shaders/" + name + ".glsl"));
    std::string out, line;
    while (std::getline(in, line)) {
        if (line.rfind("#include \"", 0) == 0) {
            const std::string file = line.substr(10, line.find('"', 10) - 10);
            out += source(file.substr(0, file.rfind(".glsl")));
        } else {
            out += line + "\n";
        }
    }
    return out;
}

static GLuint compile(GLenum type, const std::string& name) {
    const std::string text = "#version 330 core\n" + source(name);
    const char* c = text.c_str();
    const GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &c, nullptr);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[4096];
        glGetShaderInfoLog(s, sizeof log, nullptr, log);
        throw std::runtime_error("shader " + name + ":\n" + log);
    }
    return s;
}

Shader::Shader(const std::string& vert, const std::string& frag) {
    const GLuint v = compile(GL_VERTEX_SHADER, vert), f = compile(GL_FRAGMENT_SHADER, frag);
    id_ = glCreateProgram();
    glAttachShader(id_, v);
    glAttachShader(id_, f);
    glLinkProgram(id_);
    GLint ok = 0;
    glGetProgramiv(id_, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[4096];
        glGetProgramInfoLog(id_, sizeof log, nullptr, log);
        throw std::runtime_error("linking " + vert + " + " + frag + ":\n" + log);
    }
    glDeleteShader(v);
    glDeleteShader(f);
}

GLint Shader::at(const char* name) {
    auto [it, fresh] = where_.try_emplace(name, -1);
    if (fresh) it->second = glGetUniformLocation(id_, name);
    return it->second;
}

void Shader::bind(const char* name, int unit, GLuint tex, GLenum target) {
    glActiveTexture(GL_TEXTURE0 + unit);
    glBindTexture(target, tex);
    set(name, unit);
}

GLuint texture2D(int w, int h, GLenum internal, GLenum format, GLenum type, const void* data, GLint filter, GLint wrap) {
    GLuint t;
    glGenTextures(1, &t);
    glBindTexture(GL_TEXTURE_2D, t);
    glTexImage2D(GL_TEXTURE_2D, 0, static_cast<GLint>(internal), w, h, 0, format, type, data);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter == GL_NEAREST ? GL_NEAREST : GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrap);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrap);
    return t;
}

void Target::make(int width, int height, std::vector<GLenum> formats, bool withDepth) {
    free();
    w = width;
    h = height;
    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    std::vector<GLenum> bufs;
    for (size_t k = 0; k < formats.size(); ++k) {
        color[k] = texture2D(w, h, formats[k], GL_RGBA, GL_FLOAT, nullptr, GL_LINEAR, GL_CLAMP_TO_EDGE);
        const GLenum slot = GL_COLOR_ATTACHMENT0 + static_cast<GLenum>(k);
        glFramebufferTexture2D(GL_FRAMEBUFFER, slot, GL_TEXTURE_2D, color[k], 0);
        bufs.push_back(slot);
    }
    if (withDepth) {
        depth = texture2D(w, h, GL_DEPTH_COMPONENT32F, GL_DEPTH_COMPONENT, GL_FLOAT, nullptr, GL_NEAREST, GL_CLAMP_TO_EDGE);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depth, 0);
    }
    if (bufs.empty()) {
        glDrawBuffer(GL_NONE);
        glReadBuffer(GL_NONE);
    } else {
        glDrawBuffers(static_cast<GLsizei>(bufs.size()), bufs.data());
    }
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) throw std::runtime_error("framebuffer not supported");
}

void Target::use() const {
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, w, h);
}

void Target::free() {
    if (!fbo) return;
    glDeleteFramebuffers(1, &fbo);
    glDeleteTextures(2, color);
    if (depth) glDeleteTextures(1, &depth);
    *this = {};
}

void drawFullscreen() {
    static GLuint vao = 0;
    if (!vao) glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);
    glDrawArrays(GL_TRIANGLES, 0, 3);
}

GLuint picture(const std::string& path) {
    const std::string file = asset(path);
    int w = 0, h = 0, n = 0;
    unsigned char* data = stbi_load_from_memory(reinterpret_cast<const unsigned char*>(file.data()), static_cast<int>(file.size()), &w, &h, &n, 3);
    if (!data) throw std::runtime_error("cannot read " + path);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    const GLuint t = texture2D(w, h, GL_RGB8, GL_RGB, GL_UNSIGNED_BYTE, data, GL_LINEAR_MIPMAP_LINEAR, GL_CLAMP_TO_EDGE);
    glGenerateMipmap(GL_TEXTURE_2D);
    stbi_image_free(data);
    return t;
}
