#include "shader.hpp"
#include <cstdio>
#include <vector>

#ifdef __ANDROID__
#include <android/log.h>
#define ISD_LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "IndianStreetDrive", __VA_ARGS__)
#else
#define ISD_LOGE(...) std::fprintf(stderr, "[ISD ERROR] " __VA_ARGS__); std::fprintf(stderr, "\n")
#endif

namespace isd {

static GLuint compileStage(GLenum type, const std::string& src, const std::string& name) {
    GLuint s = glCreateShader(type);
    const char* p = src.c_str();
    glShaderSource(s, 1, &p, nullptr);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        GLint len = 0;
        glGetShaderiv(s, GL_INFO_LOG_LENGTH, &len);
        std::vector<char> log(std::max(len, 1));
        glGetShaderInfoLog(s, len, nullptr, log.data());
        ISD_LOGE("Shader %s (%s) compile failed: %s",
                 name.c_str(),
                 type == GL_VERTEX_SHADER ? "VS" : "FS",
                 log.data());
        glDeleteShader(s);
        return 0;
    }
    return s;
}

Shader::~Shader() {
    destroy();
}

void Shader::destroy() {
    if (program_) {
        glDeleteProgram(program_);
        program_ = 0;
    }
    locCache_.clear();
}

bool Shader::compile(const std::string& vertSrc, const std::string& fragSrc, const std::string& name) {
    destroy();
    GLuint vs = compileStage(GL_VERTEX_SHADER, vertSrc, name);
    if (!vs) return false;
    GLuint fs = compileStage(GL_FRAGMENT_SHADER, fragSrc, name);
    if (!fs) {
        glDeleteShader(vs);
        return false;
    }
    GLuint prog = glCreateProgram();
    glAttachShader(prog, vs);
    glAttachShader(prog, fs);
    glLinkProgram(prog);
    GLint ok = 0;
    glGetProgramiv(prog, GL_LINK_STATUS, &ok);
    glDeleteShader(vs);
    glDeleteShader(fs);
    if (!ok) {
        GLint len = 0;
        glGetProgramiv(prog, GL_INFO_LOG_LENGTH, &len);
        std::vector<char> log(std::max(len, 1));
        glGetProgramInfoLog(prog, len, nullptr, log.data());
        ISD_LOGE("Shader %s link failed: %s", name.c_str(), log.data());
        glDeleteProgram(prog);
        return false;
    }
    program_ = prog;
    return true;
}

GLint Shader::loc(const char* name) const {
    auto it = locCache_.find(name);
    if (it != locCache_.end()) return it->second;
    GLint l = glGetUniformLocation(program_, name);
    locCache_[name] = l;
    return l;
}

void Shader::setInt(const char* name, int v) const {
    GLint l = loc(name);
    if (l >= 0) glUniform1i(l, v);
}

void Shader::setFloat(const char* name, float v) const {
    GLint l = loc(name);
    if (l >= 0) glUniform1f(l, v);
}

void Shader::setVec2(const char* name, float x, float y) const {
    GLint l = loc(name);
    if (l >= 0) glUniform2f(l, x, y);
}

void Shader::setVec3(const char* name, const Vec3& v) const {
    GLint l = loc(name);
    if (l >= 0) glUniform3f(l, v.x, v.y, v.z);
}

void Shader::setVec3(const char* name, float x, float y, float z) const {
    GLint l = loc(name);
    if (l >= 0) glUniform3f(l, x, y, z);
}

void Shader::setVec4(const char* name, const Vec4& v) const {
    GLint l = loc(name);
    if (l >= 0) glUniform4f(l, v.x, v.y, v.z, v.w);
}

void Shader::setMat4(const char* name, const Mat4& m) const {
    GLint l = loc(name);
    if (l >= 0) glUniformMatrix4fv(l, 1, GL_FALSE, m.m);
}

} // namespace isd
