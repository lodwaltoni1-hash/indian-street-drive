#pragma once

#include <GLES3/gl3.h>
#include <cstdint>
#include <vector>
#include "../math/math.hpp"

namespace isd {

struct Vertex {
    Vec3 pos;
    Vec3 normal;
    Vec2 uv;
    Vec3 color{1, 1, 1};
};

class MeshBuilder {
public:
    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;

    void clear() { vertices.clear(); indices.clear(); }

    void addQuad(const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d,
                 const Vec3& n, const Vec2& uvA, const Vec2& uvB, const Vec2& uvC, const Vec2& uvD,
                 const Vec3& col = {1, 1, 1});

    void addTri(const Vec3& a, const Vec3& b, const Vec3& c,
                const Vec3& n, const Vec2& uvA, const Vec2& uvB, const Vec2& uvC,
                const Vec3& col = {1, 1, 1});

    // Axis-aligned box centered at `center` with full dimensions `size`
    void addBox(const Vec3& center, const Vec3& size, const Vec3& col = {1, 1, 1},
                float uvScale = 1.0f, bool bottomFace = false);

    // Oriented extruded trapezoid / sloped deck (e.g. car body, flyover ramps)
    void addPrism8(const Vec3 p[8], const Vec3& col = {1, 1, 1}, float uvScale = 0.5f);

    // Cylinder oriented along Y axis centered at `center`
    void addCylinderY(const Vec3& center, float radiusBottom, float radiusTop, float height,
                      int segments, const Vec3& col = {1, 1, 1}, bool caps = true);

    // Cylinder oriented along X axis (wheels!)
    void addCylinderX(const Vec3& center, float radius, float width, int segments,
                      const Vec3& col = {1, 1, 1}, bool caps = true);

    // Sphere / dome (trees, lamp globes, sky dome)
    void addSphere(const Vec3& center, float radius, int rings, int sectors,
                   const Vec3& col = {1, 1, 1}, float squashY = 1.0f);

    // Tapered cone pointing toward -Z or +Y (volumetric light cones, traffic cones, roofs)
    void addConeY(const Vec3& baseCenter, float radius, float height, int segments,
                  const Vec3& col = {1, 1, 1});

    void transform(const Mat4& m);
    void append(const MeshBuilder& other);
};

// GPU Mesh supporting both standard draws and GPU-instanced draws (`glDrawElementsInstanced`)
class GpuMesh {
public:
    GpuMesh() = default;
    ~GpuMesh();
    GpuMesh(const GpuMesh&) = delete;
    GpuMesh& operator=(const GpuMesh&) = delete;
    GpuMesh(GpuMesh&& o) noexcept;
    GpuMesh& operator=(GpuMesh&& o) noexcept;

    void upload(const MeshBuilder& mb, GLenum usage = GL_STATIC_DRAW);
    void destroy();

    void draw() const;
    void drawInstanced(const Mat4* matrices, const Vec4* colors, int count) const;
    void drawInstancedRaw(int count) const;

    bool valid() const { return vao_ != 0 && indexCount_ > 0; }
    int indexCount() const { return indexCount_; }
    int triCount() const { return indexCount_ / 3; }

    static GpuMesh createFullscreenQuad();

private:
    GLuint vao_ = 0;
    GLuint vbo_ = 0;
    GLuint ebo_ = 0;
    mutable GLuint instanceMatVbo_ = 0;
    mutable GLuint instanceColVbo_ = 0;
    mutable int instanceCapacity_ = 0;
    int indexCount_ = 0;
};

} // namespace isd
