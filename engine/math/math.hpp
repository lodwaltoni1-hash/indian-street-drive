#pragma once

#include <cmath>
#include <algorithm>
#include <array>
#include <cstdint>

namespace isd {

constexpr float PI = 3.14159265358979323846f;
constexpr float TAU = 6.28318530717958647692f;
constexpr float DEG2RAD = PI / 180.0f;
constexpr float RAD2DEG = 180.0f / PI;

inline float clampf(float v, float lo, float hi) {
    return std::max(lo, std::min(hi, v));
}

inline float lerpf(float a, float b, float t) {
    return a + (b - a) * t;
}

inline float smoothstep(float e0, float e1, float x) {
    float t = clampf((x - e0) / (e1 - e0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

inline float wrapAngle(float a) {
    while (a > PI) a -= TAU;
    while (a < -PI) a += TAU;
    return a;
}

struct Vec2 {
    float x = 0, y = 0;
    Vec2() = default;
    Vec2(float x_, float y_) : x(x_), y(y_) {}
    Vec2 operator+(const Vec2& o) const { return {x + o.x, y + o.y}; }
    Vec2 operator-(const Vec2& o) const { return {x - o.x, y - o.y}; }
    Vec2 operator*(float s) const { return {x * s, y * s}; }
    float dot(const Vec2& o) const { return x * o.x + y * o.y; }
    float lengthSq() const { return x * x + y * y; }
    float length() const { return std::sqrt(lengthSq()); }
    Vec2 normalized() const {
        float l = length();
        return l > 1e-6f ? Vec2{x / l, y / l} : Vec2{0, 0};
    }
};

struct Vec3 {
    float x = 0, y = 0, z = 0;
    Vec3() = default;
    Vec3(float x_, float y_, float z_) : x(x_), y(y_), z(z_) {}
    Vec3 operator+(const Vec3& o) const { return {x + o.x, y + o.y, z + o.z}; }
    Vec3 operator-(const Vec3& o) const { return {x - o.x, y - o.y, z - o.z}; }
    Vec3 operator-() const { return {-x, -y, -z}; }
    Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
    Vec3 operator*(const Vec3& o) const { return {x * o.x, y * o.y, z * o.z}; }
    Vec3 operator/(float s) const { return {x / s, y / s, z / s}; }
    Vec3& operator+=(const Vec3& o) { x += o.x; y += o.y; z += o.z; return *this; }
    Vec3& operator-=(const Vec3& o) { x -= o.x; y -= o.y; z -= o.z; return *this; }
    Vec3& operator*=(float s) { x *= s; y *= s; z *= s; return *this; }
    float dot(const Vec3& o) const { return x * o.x + y * o.y + z * o.z; }
    Vec3 cross(const Vec3& o) const {
        return {y * o.z - z * o.y, z * o.x - x * o.z, x * o.y - y * o.x};
    }
    float lengthSq() const { return x * x + y * y + z * z; }
    float length() const { return std::sqrt(lengthSq()); }
    Vec3 normalized() const {
        float l = length();
        return l > 1e-6f ? Vec3{x / l, y / l, z / l} : Vec3{0, 1, 0};
    }
    static Vec3 lerp(const Vec3& a, const Vec3& b, float t) {
        return {lerpf(a.x, b.x, t), lerpf(a.y, b.y, t), lerpf(a.z, b.z, t)};
    }
};

struct Vec4 {
    float x = 0, y = 0, z = 0, w = 1;
    Vec4() = default;
    Vec4(float x_, float y_, float z_, float w_) : x(x_), y(y_), z(z_), w(w_) {}
};

// Column-major 4x4 matrix matching OpenGL ES 3.0 conventions
struct Mat4 {
    float m[16];

    static Mat4 identity() {
        Mat4 r{};
        r.m[0] = r.m[5] = r.m[10] = r.m[15] = 1.0f;
        return r;
    }

    static Mat4 translation(const Vec3& t) {
        Mat4 r = identity();
        r.m[12] = t.x; r.m[13] = t.y; r.m[14] = t.z;
        return r;
    }

    static Mat4 scale(const Vec3& s) {
        Mat4 r{};
        r.m[0] = s.x; r.m[5] = s.y; r.m[10] = s.z; r.m[15] = 1.0f;
        return r;
    }

    static Mat4 rotationX(float rad) {
        Mat4 r = identity();
        float c = std::cos(rad), s = std::sin(rad);
        r.m[5] = c; r.m[6] = s;
        r.m[9] = -s; r.m[10] = c;
        return r;
    }

    static Mat4 rotationY(float rad) {
        Mat4 r = identity();
        float c = std::cos(rad), s = std::sin(rad);
        r.m[0] = c; r.m[2] = -s;
        r.m[8] = s; r.m[10] = c;
        return r;
    }

    static Mat4 rotationZ(float rad) {
        Mat4 r = identity();
        float c = std::cos(rad), s = std::sin(rad);
        r.m[0] = c; r.m[1] = s;
        r.m[4] = -s; r.m[5] = c;
        return r;
    }

    static Mat4 perspective(float fovYRad, float aspect, float zNear, float zFar) {
        Mat4 r{};
        float f = 1.0f / std::tan(fovYRad * 0.5f);
        r.m[0] = f / aspect;
        r.m[5] = f;
        r.m[10] = (zFar + zNear) / (zNear - zFar);
        r.m[11] = -1.0f;
        r.m[14] = (2.0f * zFar * zNear) / (zNear - zFar);
        return r;
    }

    static Mat4 ortho(float left, float right, float bottom, float top, float zNear, float zFar) {
        Mat4 r = identity();
        r.m[0] = 2.0f / (right - left);
        r.m[5] = 2.0f / (top - bottom);
        r.m[10] = -2.0f / (zFar - zNear);
        r.m[12] = -(right + left) / (right - left);
        r.m[13] = -(top + bottom) / (top - bottom);
        r.m[14] = -(zFar + zNear) / (zFar - zNear);
        return r;
    }

    static Mat4 lookAt(const Vec3& eye, const Vec3& center, const Vec3& up) {
        Vec3 f = (center - eye).normalized();
        Vec3 s = f.cross(up).normalized();
        Vec3 u = s.cross(f);
        Mat4 r = identity();
        r.m[0] = s.x;  r.m[4] = s.y;  r.m[8]  = s.z;
        r.m[1] = u.x;  r.m[5] = u.y;  r.m[9]  = u.z;
        r.m[2] = -f.x; r.m[6] = -f.y; r.m[10] = -f.z;
        r.m[12] = -s.dot(eye);
        r.m[13] = -u.dot(eye);
        r.m[14] = f.dot(eye);
        return r;
    }

    static Mat4 trs(const Vec3& pos, float yaw, float pitch, float roll, const Vec3& sc = {1, 1, 1}) {
        return translation(pos) * rotationY(yaw) * rotationX(pitch) * rotationZ(roll) * scale(sc);
    }

    Mat4 operator*(const Mat4& b) const {
        Mat4 r{};
        for (int c = 0; c < 4; ++c) {
            for (int row = 0; row < 4; ++row) {
                r.m[c * 4 + row] =
                    m[0 * 4 + row] * b.m[c * 4 + 0] +
                    m[1 * 4 + row] * b.m[c * 4 + 1] +
                    m[2 * 4 + row] * b.m[c * 4 + 2] +
                    m[3 * 4 + row] * b.m[c * 4 + 3];
            }
        }
        return r;
    }

    Vec3 transformPoint(const Vec3& p) const {
        float x = m[0]*p.x + m[4]*p.y + m[8]*p.z + m[12];
        float y = m[1]*p.x + m[5]*p.y + m[9]*p.z + m[13];
        float z = m[2]*p.x + m[6]*p.y + m[10]*p.z + m[14];
        float w = m[3]*p.x + m[7]*p.y + m[11]*p.z + m[15];
        if (std::fabs(w) > 1e-6f && std::fabs(w - 1.0f) > 1e-6f) {
            return {x / w, y / w, z / w};
        }
        return {x, y, z};
    }

    Vec3 transformDir(const Vec3& d) const {
        return {
            m[0]*d.x + m[4]*d.y + m[8]*d.z,
            m[1]*d.x + m[5]*d.y + m[9]*d.z,
            m[2]*d.x + m[6]*d.y + m[10]*d.z
        };
    }
};

struct AABB {
    Vec3 min{0, 0, 0};
    Vec3 max{0, 0, 0};
    bool intersectsSphere(const Vec3& c, float r) const {
        float dx = std::max(0.0f, std::max(min.x - c.x, c.x - max.x));
        float dy = std::max(0.0f, std::max(min.y - c.y, c.y - max.y));
        float dz = std::max(0.0f, std::max(min.z - c.z, c.z - max.z));
        return (dx*dx + dy*dy + dz*dz) <= r*r;
    }
    bool intersectsPointXZ(float x, float z, float pad = 0.0f) const {
        return x >= min.x - pad && x <= max.x + pad && z >= min.z - pad && z <= max.z + pad;
    }
};

// Extract 6 view-frustum planes from VP matrix for fast sphere culling
struct Frustum {
    Vec4 planes[6];

    void setFromVP(const Mat4& vp) {
        auto m = vp.m;
        auto make = [](float a, float b, float c, float d) -> Vec4 {
            float l = std::sqrt(a*a + b*b + c*c);
            if (l > 1e-6f) return {a/l, b/l, c/l, d/l};
            return {0, 1, 0, 0};
        };
        planes[0] = make(m[3]+m[0], m[7]+m[4], m[11]+m[8],  m[15]+m[12]); // left
        planes[1] = make(m[3]-m[0], m[7]-m[4], m[11]-m[8],  m[15]-m[12]); // right
        planes[2] = make(m[3]+m[1], m[7]+m[5], m[11]+m[9],  m[15]+m[13]); // bottom
        planes[3] = make(m[3]-m[1], m[7]-m[5], m[11]-m[9],  m[15]-m[13]); // top
        planes[4] = make(m[3]+m[2], m[7]+m[6], m[11]+m[10], m[15]+m[14]); // near
        planes[5] = make(m[3]-m[2], m[7]-m[6], m[11]-m[10], m[15]-m[14]); // far
    }

    bool sphereVisible(const Vec3& c, float radius) const {
        for (int i = 0; i < 6; ++i) {
            float dist = planes[i].x*c.x + planes[i].y*c.y + planes[i].z*c.z + planes[i].w;
            if (dist < -radius) return false;
        }
        return true;
    }
};

struct Color3 {
    float r = 1, g = 1, b = 1;
    Color3() = default;
    Color3(float r_, float g_, float b_) : r(r_), g(g_), b(b_) {}
    static Color3 hex(uint32_t h) {
        return {((h >> 16) & 0xFF) / 255.0f, ((h >> 8) & 0xFF) / 255.0f, (h & 0xFF) / 255.0f};
    }
    static Color3 lerp(const Color3& a, const Color3& b, float t) {
        return {lerpf(a.r, b.r, t), lerpf(a.g, b.g, t), lerpf(a.b, b.b, t)};
    }
    Vec3 toVec3() const { return {r, g, b}; }
};

inline uint32_t hashU32(uint32_t x) {
    x ^= x >> 16; x *= 0x7feb352du;
    x ^= x >> 15; x *= 0x846ca68bu;
    x ^= x >> 16;
    return x;
}

inline float randFloat(uint32_t& seed) {
    seed = hashU32(seed + 0x9e3779b9u);
    return (seed & 0xFFFFFFu) / float(0x1000000u);
}

} // namespace isd
