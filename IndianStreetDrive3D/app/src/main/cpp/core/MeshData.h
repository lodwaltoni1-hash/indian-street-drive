#pragma once

#include "Types.h"
#include "Math3D.h"
#include <vector>
#include <cstdint>

namespace isd {

struct Vertex {
    float px, py, pz;
    float nx, ny, nz;
    float u, v;
    float cr, cg, cb, ca;
};

struct MaterialParams {
    TexId albedoTex = TexId::White;
    TexId normalTex = TexId::White;
    TexId emissiveTex = TexId::White;
    Vec4 baseColor{1, 1, 1, 1};
    float metallic = 0.0f;
    float roughness = 0.65f;
    float emissiveScale = 0.0f;
    bool isRoad = false;
    bool isGlass = false;
    bool isMirror = false;
    bool doubleSided = false;
    bool castShadow = true;
};

struct CpuMesh {
    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;
    MaterialParams mat;
    Vec3 boundsCenter{0, 0, 0};
    float boundsRadius = 100.0f;
    int lodLevel = 0; // 0=near, 1=mid, 2=far

    void clear() { vertices.clear(); indices.clear(); }
    bool empty() const { return indices.empty(); }

    void addTri(const Vertex& a, const Vertex& b, const Vertex& c) {
        uint32_t base = static_cast<uint32_t>(vertices.size());
        vertices.push_back(a);
        vertices.push_back(b);
        vertices.push_back(c);
        indices.push_back(base);
        indices.push_back(base + 1);
        indices.push_back(base + 2);
    }

    void addQuad(const Vec3& p0, const Vec3& p1, const Vec3& p2, const Vec3& p3,
                 const Vec3& n, const Vec4& col, float u0 = 0, float v0 = 0, float u1 = 1, float v1 = 1) {
        uint32_t base = static_cast<uint32_t>(vertices.size());
        vertices.push_back({p0.x, p0.y, p0.z, n.x, n.y, n.z, u0, v0, col.x, col.y, col.z, col.w});
        vertices.push_back({p1.x, p1.y, p1.z, n.x, n.y, n.z, u1, v0, col.x, col.y, col.z, col.w});
        vertices.push_back({p2.x, p2.y, p2.z, n.x, n.y, n.z, u1, v1, col.x, col.y, col.z, col.w});
        vertices.push_back({p3.x, p3.y, p3.z, n.x, n.y, n.z, u0, v1, col.x, col.y, col.z, col.w});
        indices.push_back(base);
        indices.push_back(base + 1);
        indices.push_back(base + 2);
        indices.push_back(base);
        indices.push_back(base + 2);
        indices.push_back(base + 3);
    }

    void addBox(const Vec3& center, const Vec3& size, const Vec4& col, float uvScale = 1.0f, float yaw = 0.0f) {
        Vec3 h = size * 0.5f;
        float c = std::cos(yaw), s = std::sin(yaw);
        auto xform = [&](float lx, float ly, float lz) -> Vec3 {
            return {center.x + lx * c + lz * s, center.y + ly, center.z - lx * s + lz * c};
        };
        auto xnorm = [&](float lx, float ly, float lz) -> Vec3 {
            return {lx * c + lz * s, ly, -lx * s + lz * c};
        };
        float sx = size.x * uvScale, sy = size.y * uvScale, sz = size.z * uvScale;
        // +Y top
        addQuad(xform(-h.x, h.y,  h.z), xform( h.x, h.y,  h.z), xform( h.x, h.y, -h.z), xform(-h.x, h.y, -h.z), xnorm(0, 1, 0), col, 0, 0, sx, sz);
        // -Y bottom
        addQuad(xform(-h.x,-h.y, -h.z), xform( h.x,-h.y, -h.z), xform( h.x,-h.y,  h.z), xform(-h.x,-h.y,  h.z), xnorm(0,-1, 0), col, 0, 0, sx, sz);
        // +Z front
        addQuad(xform(-h.x,-h.y,  h.z), xform( h.x,-h.y,  h.z), xform( h.x, h.y,  h.z), xform(-h.x, h.y,  h.z), xnorm(0, 0, 1), col, 0, 0, sx, sy);
        // -Z back
        addQuad(xform( h.x,-h.y, -h.z), xform(-h.x,-h.y, -h.z), xform(-h.x, h.y, -h.z), xform( h.x, h.y, -h.z), xnorm(0, 0,-1), col, 0, 0, sx, sy);
        // +X left
        addQuad(xform( h.x,-h.y,  h.z), xform( h.x,-h.y, -h.z), xform( h.x, h.y, -h.z), xform( h.x, h.y,  h.z), xnorm(1, 0, 0), col, 0, 0, sz, sy);
        // -X right
        addQuad(xform(-h.x,-h.y, -h.z), xform(-h.x,-h.y,  h.z), xform(-h.x, h.y,  h.z), xform(-h.x, h.y, -h.z), xnorm(-1,0, 0), col, 0, 0, sz, sy);
    }

    void addCylinder(const Vec3& center, float radius, float height, int segs, const Vec4& col, bool axisX = false) {
        float hh = height * 0.5f;
        for (int i = 0; i < segs; ++i) {
            float a0 = kTwoPi * float(i) / float(segs);
            float a1 = kTwoPi * float(i + 1) / float(segs);
            float c0 = std::cos(a0), s0 = std::sin(a0);
            float c1 = std::cos(a1), s1 = std::sin(a1);
            if (axisX) {
                Vec3 p0{center.x - hh, center.y + s0 * radius, center.z + c0 * radius};
                Vec3 p1{center.x + hh, center.y + s0 * radius, center.z + c0 * radius};
                Vec3 p2{center.x + hh, center.y + s1 * radius, center.z + c1 * radius};
                Vec3 p3{center.x - hh, center.y + s1 * radius, center.z + c1 * radius};
                Vec3 n = norm3({0, (s0 + s1) * 0.5f, (c0 + c1) * 0.5f});
                addQuad(p0, p1, p2, p3, n, col, float(i) / segs, 0, float(i + 1) / segs, 1);
                addTri({center.x + hh, center.y, center.z, 1, 0, 0, 0.5f, 0.5f, col.x, col.y, col.z, col.w},
                       {p1.x, p1.y, p1.z, 1, 0, 0, 0.5f + 0.5f * c0, 0.5f + 0.5f * s0, col.x, col.y, col.z, col.w},
                       {p2.x, p2.y, p2.z, 1, 0, 0, 0.5f + 0.5f * c1, 0.5f + 0.5f * s1, col.x, col.y, col.z, col.w});
                addTri({center.x - hh, center.y, center.z, -1, 0, 0, 0.5f, 0.5f, col.x, col.y, col.z, col.w},
                       {p3.x, p3.y, p3.z, -1, 0, 0, 0.5f + 0.5f * c1, 0.5f + 0.5f * s1, col.x, col.y, col.z, col.w},
                       {p0.x, p0.y, p0.z, -1, 0, 0, 0.5f + 0.5f * c0, 0.5f + 0.5f * s0, col.x, col.y, col.z, col.w});
            } else {
                Vec3 p0{center.x + c0 * radius, center.y - hh, center.z + s0 * radius};
                Vec3 p1{center.x + c1 * radius, center.y - hh, center.z + s1 * radius};
                Vec3 p2{center.x + c1 * radius, center.y + hh, center.z + s1 * radius};
                Vec3 p3{center.x + c0 * radius, center.y + hh, center.z + s0 * radius};
                Vec3 n = norm3({(c0 + c1) * 0.5f, 0, (s0 + s1) * 0.5f});
                addQuad(p0, p1, p2, p3, n, col, float(i) / segs, 0, float(i + 1) / segs, 1);
                addTri({center.x, center.y + hh, center.z, 0, 1, 0, 0.5f, 0.5f, col.x, col.y, col.z, col.w},
                       {p3.x, p3.y, p3.z, 0, 1, 0, 0.5f + 0.5f * c0, 0.5f + 0.5f * s0, col.x, col.y, col.z, col.w},
                       {p2.x, p2.y, p2.z, 0, 1, 0, 0.5f + 0.5f * c1, 0.5f + 0.5f * s1, col.x, col.y, col.z, col.w});
            }
        }
    }

    void addDome(const Vec3& center, float rx, float ry, float rz, int slices, int stacks, const Vec4& col) {
        for (int st = 0; st < stacks; ++st) {
            float p0 = (kPi * 0.5f) * float(st) / stacks;
            float p1 = (kPi * 0.5f) * float(st + 1) / stacks;
            for (int sl = 0; sl < slices; ++sl) {
                float t0 = kTwoPi * float(sl) / slices;
                float t1 = kTwoPi * float(sl + 1) / slices;
                auto pt = [&](float phi, float th) -> Vec3 {
                    return {
                        center.x + std::cos(phi) * std::cos(th) * rx,
                        center.y + std::sin(phi) * ry,
                        center.z + std::cos(phi) * std::sin(th) * rz
                    };
                };
                Vec3 a = pt(p0, t0), b = pt(p0, t1), c = pt(p1, t1), d = pt(p1, t0);
                Vec3 n = norm3({(a.x - center.x) / std::max(0.1f, rx), (a.y - center.y) / std::max(0.1f, ry), (a.z - center.z) / std::max(0.1f, rz)});
                addQuad(a, b, c, d, n, col, float(sl)/slices, float(st)/stacks, float(sl+1)/slices, float(st+1)/stacks);
            }
        }
    }

    void addRampSlope(const Vec3& p0, const Vec3& p1, float width, float thickness, const Vec4& col, float uvScale = 0.2f) {
        Vec3 dir = p1 - p0;
        float horizLen = std::sqrt(dir.x * dir.x + dir.z * dir.z);
        Vec3 f = (horizLen > 1e-4f) ? norm3({dir.x, 0, dir.z}) : Vec3{0, 0, 1};
        Vec3 r = cross3(f, {0, 1, 0});
        float hw = width * 0.5f;
        Vec3 a = p0 - r * hw, b = p0 + r * hw, c = p1 + r * hw, d = p1 - r * hw;
        Vec3 n = norm3(cross3(b - a, d - a));
        if (n.y < 0) n = n * -1.0f;
        float len = len3(dir);
        addQuad(a, b, c, d, n, col, 0, 0, width * uvScale, len * uvScale);
        // Thickness skirts
        Vec3 off{0, -thickness, 0};
        Vec3 nR = r, nL = r * -1.0f;
        addQuad(b + off, c + off, c, b, nR, col * 0.85f, 0, 0, len * uvScale, 1);
        addQuad(d + off, a + off, a, d, nL, col * 0.85f, 0, 0, len * uvScale, 1);
        addQuad(a + off, b + off, b, a, f * -1.0f, col * 0.8f, 0, 0, 1, 1);
        addQuad(c + off, d + off, d, c, f, col * 0.8f, 0, 0, 1, 1);
        addQuad(d + off, c + off, b + off, a + off, {0, -1, 0}, col * 0.7f, 0, 0, 1, 1);
    }

    void computeBounds() {
        if (vertices.empty()) { boundsCenter = {0, 0, 0}; boundsRadius = 0; return; }
        Vec3 mn{vertices[0].px, vertices[0].py, vertices[0].pz};
        Vec3 mx = mn;
        for (const auto& v : vertices) {
            mn.x = std::min(mn.x, v.px); mn.y = std::min(mn.y, v.py); mn.z = std::min(mn.z, v.pz);
            mx.x = std::max(mx.x, v.px); mx.y = std::max(mx.y, v.py); mx.z = std::max(mx.z, v.pz);
        }
        boundsCenter = (mn + mx) * 0.5f;
        boundsRadius = len3(mx - boundsCenter) + 0.5f;
    }
};

struct InstancedPropGroup {
    CpuMesh mesh;
    std::vector<Mat4> transforms;
    std::vector<Vec4> colors;
    float maxDrawDist = 260.0f;
};

struct VehicleCpuModel {
    CpuMesh bodyPaint;      // Tinted with selected paint + metallic/roughness
    CpuMesh trimDark;       // Bumpers, grille, underbody, interior dashboard/seats
    CpuMesh glass;          // Windshield, side/rear windows (transparent Fresnel)
    CpuMesh chrome;         // Mirrors housings, exhaust tips, trim accents, handlebars
    CpuMesh interiorWheel;  // Animated steering wheel inside cockpit
    CpuMesh mirrorGlass;    // Rear-view + side mirror reflective quads (uses live mirror texture!)
    CpuMesh headlightMesh;  // Emissive front headlights + DRLs
    CpuMesh brakeLightMesh; // Emissive tail/brake lights
    CpuMesh revLightMesh;   // Reverse white lights
    CpuMesh indLeftMesh;    // Amber left indicators
    CpuMesh indRightMesh;   // Amber right indicators
    CpuMesh tireMesh;       // Single wheel tire (reused x4/x3/x2)
    CpuMesh rimMesh;        // Single wheel rim (rebuilt per wheel style)
    CpuMesh caliperMesh;    // Brake caliper accent
    Vec3 mirrorPos{0, 1.25f, 0.35f};
    Vec3 wheelOffsets[4];
    int wheelCount = 4;
    int wheelStyle = 0;
    Vec3 exhaustPos[2] = {{-0.5f, 0.25f, -2.0f}, {0.5f, 0.25f, -2.0f}};
    int exhaustCount = 2;
    Vec3 headPosL{0.62f, 0.65f, 1.95f};
    Vec3 headPosR{-0.62f, 0.65f, 1.95f};
    Vec3 brakePos{0.0f, 0.68f, -1.95f};
    Vec3 cockpitEye{-0.36f, 1.15f, 0.15f}; // Indian RHD default (-X = right side!)
    bool built = false;
};

VehicleCpuModel buildVehicleCpuModel(const VehicleSpec& spec, int wheelStyle);
void rebuildWheelCpuMeshes(VehicleCpuModel& model, const VehicleSpec& spec, int wheelStyle);
CpuMesh buildPedestrianMesh(); // Simple stylized 3D articulated humanoid proxy (multi-part drawn in render)

} // namespace isd
