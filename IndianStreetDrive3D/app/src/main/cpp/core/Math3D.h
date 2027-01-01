#pragma once

#include "Types.h"
#include <cmath>
#include <algorithm>

namespace isd {

constexpr float kPi = 3.14159265358979323846f;
constexpr float kTwoPi = 6.28318530717958647692f;
constexpr float kDegToRad = kPi / 180.0f;
constexpr float kRadToDeg = 180.0f / kPi;

inline float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }
inline float smoothstepf(float e0, float e1, float x) {
    float t = clampf((x - e0) / (e1 - e0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}
inline float wrapAngle(float a) {
    while (a > kPi) a -= kTwoPi;
    while (a < -kPi) a += kTwoPi;
    return a;
}
inline float expLerp(float a, float b, float rate, float dt) {
    return lerpf(a, b, 1.0f - std::exp(-rate * dt));
}

inline Vec3 operator+(const Vec3& a, const Vec3& b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec3 operator-(const Vec3& a, const Vec3& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec3 operator*(const Vec3& a, float s) { return {a.x * s, a.y * s, a.z * s}; }
inline Vec3 operator/(const Vec3& a, float s) { return {a.x / s, a.y / s, a.z / s}; }
inline Vec4 operator*(const Vec4& a, float s) { return {a.x * s, a.y * s, a.z * s, a.w}; }
inline Vec3& operator+=(Vec3& a, const Vec3& b) { a.x += b.x; a.y += b.y; a.z += b.z; return a; }
inline Vec3& operator-=(Vec3& a, const Vec3& b) { a.x -= b.x; a.y -= b.y; a.z -= b.z; return a; }

inline float dot3(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3 cross3(const Vec3& a, const Vec3& b) {
    return {
        a.y * b.z - a.z * b.y,
        a.z * b.x - a.x * b.z,
        a.x * b.y - a.y * b.x
    };
}
inline float lenSq3(const Vec3& a) { return dot3(a, a); }
inline float len3(const Vec3& a) { return std::sqrt(lenSq3(a)); }
inline float distXZ(const Vec3& a, const Vec3& b) {
    float dx = a.x - b.x, dz = a.z - b.z;
    return std::sqrt(dx * dx + dz * dz);
}
inline Vec3 norm3(const Vec3& a) {
    float l = len3(a);
    return (l > 1e-6f) ? (a / l) : Vec3{0, 1, 0};
}
inline Vec3 lerp3(const Vec3& a, const Vec3& b, float t) {
    return {lerpf(a.x, b.x, t), lerpf(a.y, b.y, t), lerpf(a.z, b.z, t)};
}
// Consistent right-handed Y-up basis: yaw=0 -> forward=+Z, right=-X (since forward x up = -X)
inline Vec3 forwardFromYaw(float yaw) { return {std::sin(yaw), 0.0f, std::cos(yaw)}; }
inline Vec3 rightFromYaw(float yaw) { return {-std::cos(yaw), 0.0f, std::sin(yaw)}; }

inline Mat4 Mat4::identity() { return Mat4{}; }

inline Mat4 Mat4::translate(const Vec3& t) {
    Mat4 r;
    r.m[12] = t.x; r.m[13] = t.y; r.m[14] = t.z;
    return r;
}

inline Mat4 Mat4::scale(const Vec3& s) {
    Mat4 r;
    r.m[0] = s.x; r.m[5] = s.y; r.m[10] = s.z;
    return r;
}

inline Mat4 Mat4::rotateY(float rad) {
    Mat4 r;
    float c = std::cos(rad), s = std::sin(rad);
    r.m[0] = c;  r.m[2] = -s;
    r.m[8] = s;  r.m[10] = c;
    return r;
}

inline Mat4 Mat4::rotateX(float rad) {
    Mat4 r;
    float c = std::cos(rad), s = std::sin(rad);
    r.m[5] = c;  r.m[6] = s;
    r.m[9] = -s; r.m[10] = c;
    return r;
}

inline Mat4 Mat4::rotateZ(float rad) {
    Mat4 r;
    float c = std::cos(rad), s = std::sin(rad);
    r.m[0] = c;  r.m[1] = s;
    r.m[4] = -s; r.m[5] = c;
    return r;
}

inline Mat4 Mat4::operator*(const Mat4& o) const {
    Mat4 r;
    for (int col = 0; col < 4; ++col) {
        for (int row = 0; row < 4; ++row) {
            r.m[col * 4 + row] =
                m[0 * 4 + row] * o.m[col * 4 + 0] +
                m[1 * 4 + row] * o.m[col * 4 + 1] +
                m[2 * 4 + row] * o.m[col * 4 + 2] +
                m[3 * 4 + row] * o.m[col * 4 + 3];
        }
    }
    return r;
}

inline Vec3 Mat4::transformPoint(const Vec3& p) const {
    float x = m[0] * p.x + m[4] * p.y + m[8] * p.z + m[12];
    float y = m[1] * p.x + m[5] * p.y + m[9] * p.z + m[13];
    float z = m[2] * p.x + m[6] * p.y + m[10] * p.z + m[14];
    float w = m[3] * p.x + m[7] * p.y + m[11] * p.z + m[15];
    if (std::fabs(w) > 1e-6f) { x /= w; y /= w; z /= w; }
    return {x, y, z};
}

inline Vec3 Mat4::transformDir(const Vec3& d) const {
    return {
        m[0] * d.x + m[4] * d.y + m[8] * d.z,
        m[1] * d.x + m[5] * d.y + m[9] * d.z,
        m[2] * d.x + m[6] * d.y + m[10] * d.z
    };
}

inline Mat4 Mat4::trs(const Vec3& t, float yaw, float pitch, float roll, const Vec3& s) {
    return translate(t) * rotateY(yaw) * rotateX(pitch) * rotateZ(roll) * scale(s);
}

inline Mat4 Mat4::perspective(float fovYRad, float aspect, float zNear, float zFar, bool vulkanClip) {
    Mat4 r{};
    float f = 1.0f / std::tan(fovYRad * 0.5f);
    for (int i = 0; i < 16; ++i) r.m[i] = 0.0f;
    r.m[0] = f / std::max(0.05f, aspect);
    r.m[5] = vulkanClip ? -f : f;
    if (vulkanClip) {
        r.m[10] = zFar / (zNear - zFar);
        r.m[11] = -1.0f;
        r.m[14] = (zFar * zNear) / (zNear - zFar);
    } else {
        r.m[10] = (zFar + zNear) / (zNear - zFar);
        r.m[11] = -1.0f;
        r.m[14] = (2.0f * zFar * zNear) / (zNear - zFar);
    }
    return r;
}

inline Mat4 Mat4::ortho(float l, float r_, float b, float t, float zNear, float zFar, bool vulkanClip) {
    Mat4 r{};
    for (int i = 0; i < 16; ++i) r.m[i] = 0.0f;
    r.m[0] = 2.0f / (r_ - l);
    r.m[5] = vulkanClip ? (-2.0f / (t - b)) : (2.0f / (t - b));
    r.m[12] = -(r_ + l) / (r_ - l);
    r.m[13] = -(t + b) / (t - b) * (vulkanClip ? -1.0f : 1.0f);
    if (vulkanClip) {
        r.m[10] = -1.0f / (zFar - zNear);
        r.m[14] = -zNear / (zFar - zNear);
    } else {
        r.m[10] = -2.0f / (zFar - zNear);
        r.m[14] = -(zFar + zNear) / (zFar - zNear);
    }
    r.m[15] = 1.0f;
    return r;
}

inline Mat4 Mat4::lookAt(const Vec3& eye, const Vec3& target, const Vec3& up) {
    Vec3 f = norm3(target - eye);
    Vec3 s = norm3(cross3(f, up));
    Vec3 u = cross3(s, f);
    Mat4 r;
    r.m[0] = s.x;  r.m[4] = s.y;  r.m[8] = s.z;   r.m[12] = -dot3(s, eye);
    r.m[1] = u.x;  r.m[5] = u.y;  r.m[9] = u.z;   r.m[13] = -dot3(u, eye);
    r.m[2] = -f.x; r.m[6] = -f.y; r.m[10] = -f.z; r.m[14] = dot3(f, eye);
    r.m[3] = 0.0f; r.m[7] = 0.0f; r.m[11] = 0.0f; r.m[15] = 1.0f;
    return r;
}

inline void Frustum::setFromVP(const Mat4& vp) {
    auto makeP = [](float a, float b, float c, float d) {
        float inv = 1.0f / std::max(1e-6f, std::sqrt(a * a + b * b + c * c));
        return Plane{{a * inv, b * inv, c * inv}, d * inv};
    };
    const float* m = vp.m;
    planes[0] = makeP(m[3] + m[0], m[7] + m[4], m[11] + m[8], m[15] + m[12]); // left
    planes[1] = makeP(m[3] - m[0], m[7] - m[4], m[11] - m[8], m[15] - m[12]); // right
    planes[2] = makeP(m[3] + m[1], m[7] + m[5], m[11] + m[9], m[15] + m[13]); // bottom
    planes[3] = makeP(m[3] - m[1], m[7] - m[5], m[11] - m[9], m[15] - m[13]); // top
    planes[4] = makeP(m[3] + m[2], m[7] + m[6], m[11] + m[10], m[15] + m[14]); // near
    planes[5] = makeP(m[3] - m[2], m[7] - m[6], m[11] - m[10], m[15] - m[14]); // far
}

inline bool Frustum::sphereVisible(const Vec3& c, float r) const {
    for (int i = 0; i < 6; ++i) {
        if (dot3(planes[i].n, c) + planes[i].d < -r) return false;
    }
    return true;
}

inline bool Frustum::aabbVisible(const AABB& b) const {
    for (int i = 0; i < 6; ++i) {
        const Vec3& n = planes[i].n;
        Vec3 p{
            n.x >= 0 ? b.max.x : b.min.x,
            n.y >= 0 ? b.max.y : b.min.y,
            n.z >= 0 ? b.max.z : b.min.z
        };
        if (dot3(n, p) + planes[i].d < 0.0f) return false;
    }
    return true;
}

inline uint32_t hashU32(uint32_t x) {
    x ^= x >> 16;
    x *= 0x7feb352dU;
    x ^= x >> 15;
    x *= 0x846ca68bU;
    x ^= x >> 16;
    return x;
}

inline float hash01(uint32_t x) {
    return (hashU32(x) & 0x00FFFFFFU) / float(0x01000000U);
}

inline float hashRange(uint32_t seed, float lo, float hi) {
    return lerpf(lo, hi, hash01(seed));
}

} // namespace isd
