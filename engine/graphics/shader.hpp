#pragma once

#include <GLES3/gl3.h>
#include <string>
#include <unordered_map>
#include "../math/math.hpp"

namespace isd {

class Shader {
public:
    Shader() = default;
    ~Shader();
    Shader(const Shader&) = delete;
    Shader& operator=(const Shader&) = delete;

    bool compile(const std::string& vertSrc, const std::string& fragSrc, const std::string& name = "");
    void destroy();

    void use() const { glUseProgram(program_); }
    bool valid() const { return program_ != 0; }
    GLuint id() const { return program_; }

    GLint loc(const char* name) const;
    void setInt(const char* name, int v) const;
    void setFloat(const char* name, float v) const;
    void setVec2(const char* name, float x, float y) const;
    void setVec3(const char* name, const Vec3& v) const;
    void setVec3(const char* name, float x, float y, float z) const;
    void setVec4(const char* name, const Vec4& v) const;
    void setMat4(const char* name, const Mat4& m) const;

private:
    GLuint program_ = 0;
    mutable std::unordered_map<std::string, GLint> locCache_;
};

} // namespace isd
