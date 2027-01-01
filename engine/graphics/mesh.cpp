#include "mesh.hpp"
#include <utility>

namespace isd {

void MeshBuilder::addQuad(const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d,
                          const Vec3& n, const Vec2& uvA, const Vec2& uvB,
                          const Vec2& uvC, const Vec2& uvD, const Vec3& col) {
    uint32_t base = static_cast<uint32_t>(vertices.size());
    Vec3 nn = n.normalized();
    vertices.push_back({a, nn, uvA, col});
    vertices.push_back({b, nn, uvB, col});
    vertices.push_back({c, nn, uvC, col});
    vertices.push_back({d, nn, uvD, col});
    indices.push_back(base);
    indices.push_back(base + 1);
    indices.push_back(base + 2);
    indices.push_back(base);
    indices.push_back(base + 2);
    indices.push_back(base + 3);
}

void MeshBuilder::addTri(const Vec3& a, const Vec3& b, const Vec3& c,
                         const Vec3& n, const Vec2& uvA, const Vec2& uvB,
                         const Vec2& uvC, const Vec3& col) {
    uint32_t base = static_cast<uint32_t>(vertices.size());
    Vec3 nn = n.normalized();
    vertices.push_back({a, nn, uvA, col});
    vertices.push_back({b, nn, uvB, col});
    vertices.push_back({c, nn, uvC, col});
    indices.push_back(base);
    indices.push_back(base + 1);
    indices.push_back(base + 2);
}

void MeshBuilder::addBox(const Vec3& c, const Vec3& s, const Vec3& col,
                         float uvScale, bool bottomFace) {
    float hx = s.x * 0.5f, hy = s.y * 0.5f, hz = s.z * 0.5f;
    float ux = s.x * uvScale, uy = s.y * uvScale, uz = s.z * uvScale;

    // +Z front
    addQuad({c.x - hx, c.y - hy, c.z + hz}, {c.x + hx, c.y - hy, c.z + hz},
            {c.x + hx, c.y + hy, c.z + hz}, {c.x - hx, c.y + hy, c.z + hz},
            {0, 0, 1}, {0, 0}, {ux, 0}, {ux, uy}, {0, uy}, col);
    // -Z back
    addQuad({c.x + hx, c.y - hy, c.z - hz}, {c.x - hx, c.y - hy, c.z - hz},
            {c.x - hx, c.y + hy, c.z - hz}, {c.x + hx, c.y + hy, c.z - hz},
            {0, 0, -1}, {0, 0}, {ux, 0}, {ux, uy}, {0, uy}, col);
    // +X right
    addQuad({c.x + hx, c.y - hy, c.z + hz}, {c.x + hx, c.y - hy, c.z - hz},
            {c.x + hx, c.y + hy, c.z - hz}, {c.x + hx, c.y + hy, c.z + hz},
            {1, 0, 0}, {0, 0}, {uz, 0}, {uz, uy}, {0, uy}, col);
    // -X left
    addQuad({c.x - hx, c.y - hy, c.z - hz}, {c.x - hx, c.y - hy, c.z + hz},
            {c.x - hx, c.y + hy, c.z + hz}, {c.x - hx, c.y + hy, c.z - hz},
            {-1, 0, 0}, {0, 0}, {uz, 0}, {uz, uy}, {0, uy}, col);
    // +Y top
    addQuad({c.x - hx, c.y + hy, c.z + hz}, {c.x + hx, c.y + hy, c.z + hz},
            {c.x + hx, c.y + hy, c.z - hz}, {c.x - hx, c.y + hy, c.z - hz},
            {0, 1, 0}, {0, 0}, {ux, 0}, {ux, uz}, {0, uz}, col);
    // -Y bottom
    if (bottomFace) {
        addQuad({c.x - hx, c.y - hy, c.z - hz}, {c.x + hx, c.y - hy, c.z - hz},
                {c.x + hx, c.y - hy, c.z + hz}, {c.x - hx, c.y - hy, c.z + hz},
                {0, -1, 0}, {0, 0}, {ux, 0}, {ux, uz}, {0, uz}, col);
    }
}

void MeshBuilder::addPrism8(const Vec3 p[8], const Vec3& col, float uvScale) {
    // p[0..3]: bottom (fl, fr, br, bl) where f=+Z, b=-Z, l=-X, r=+X
    // p[4..7]: top    (fl, fr, br, bl)
    auto face = [&](int i0, int i1, int i2, int i3) {
        Vec3 e1 = p[i1] - p[i0];
        Vec3 e2 = p[i3] - p[i0];
        Vec3 n = e1.cross(e2);
        if (n.lengthSq() < 1e-8f) n = {0, 1, 0};
        float u = e1.length() * uvScale;
        float v = e2.length() * uvScale;
        addQuad(p[i0], p[i1], p[i2], p[i3], n, {0, 0}, {u, 0}, {u, v}, {0, v}, col);
    };
    face(0, 1, 5, 4); // front (+Z): (fr-fl) x (top-fl) = (+X) x (+Y) = +Z (CCW!)
    face(2, 3, 7, 6); // back  (-Z): (-X) x (+Y) = -Z (CCW!)
    face(1, 2, 6, 5); // right (+X): (-Z) x (+Y) = +X (CCW!)
    face(3, 0, 4, 7); // left  (-X): (+Z) x (+Y) = -X (CCW!)
    face(4, 5, 6, 7); // top   (+Y): (+X) x (-Z) = +Y (CCW!)
    face(3, 2, 1, 0); // bottom(-Y): (+X) x (+Z) = -Y (CCW!)
}

void MeshBuilder::addCylinderY(const Vec3& c, float rBot, float rTop, float h,
                               int segs, const Vec3& col, bool caps) {
    float hy = h * 0.5f;
    uint32_t base = static_cast<uint32_t>(vertices.size());
    float slope = (rBot - rTop) / std::max(h, 0.001f);
    for (int i = 0; i <= segs; ++i) {
        float t = float(i) / segs;
        float a = t * TAU;
        float ca = std::cos(a), sa = std::sin(a);
        Vec3 n = Vec3{ca, slope, sa}.normalized();
        vertices.push_back({{c.x + ca * rBot, c.y - hy, c.z + sa * rBot}, n, {t, 0}, col});
        vertices.push_back({{c.x + ca * rTop, c.y + hy, c.z + sa * rTop}, n, {t, 1}, col});
    }
    for (int i = 0; i < segs; ++i) {
        uint32_t k = base + i * 2;
        // As angle increases from +X toward +Z (CW from above), outward winding is k, k+3, k+2 and k, k+1, k+3
        indices.push_back(k); indices.push_back(k + 3); indices.push_back(k + 2);
        indices.push_back(k); indices.push_back(k + 1); indices.push_back(k + 3);
    }
    if (caps) {
        if (rTop > 0.001f) {
            uint32_t tc = static_cast<uint32_t>(vertices.size());
            vertices.push_back({{c.x, c.y + hy, c.z}, {0, 1, 0}, {0.5f, 0.5f}, col});
            for (int i = 0; i <= segs; ++i) {
                float a = float(i) / segs * TAU;
                vertices.push_back({{c.x + std::cos(a) * rTop, c.y + hy, c.z + std::sin(a) * rTop},
                                    {0, 1, 0}, {0.5f + 0.5f * std::cos(a), 0.5f + 0.5f * std::sin(a)}, col});
            }
            for (int i = 0; i < segs; ++i) {
                indices.push_back(tc); indices.push_back(tc + 1 + i + 1); indices.push_back(tc + 1 + i);
            }
        }
        if (rBot > 0.001f) {
            uint32_t bc = static_cast<uint32_t>(vertices.size());
            vertices.push_back({{c.x, c.y - hy, c.z}, {0, -1, 0}, {0.5f, 0.5f}, col});
            for (int i = 0; i <= segs; ++i) {
                float a = float(i) / segs * TAU;
                vertices.push_back({{c.x + std::cos(a) * rBot, c.y - hy, c.z + std::sin(a) * rBot},
                                    {0, -1, 0}, {0.5f + 0.5f * std::cos(a), 0.5f + 0.5f * std::sin(a)}, col});
            }
            for (int i = 0; i < segs; ++i) {
                indices.push_back(bc); indices.push_back(bc + 1 + i); indices.push_back(bc + 1 + i + 1);
            }
        }
    }
}

void MeshBuilder::addCylinderX(const Vec3& c, float r, float w, int segs,
                               const Vec3& col, bool caps) {
    float hx = w * 0.5f;
    uint32_t base = static_cast<uint32_t>(vertices.size());
    for (int i = 0; i <= segs; ++i) {
        float t = float(i) / segs;
        float a = t * TAU;
        float ca = std::cos(a), sa = std::sin(a);
        Vec3 n{0, ca, sa};
        vertices.push_back({{c.x - hx, c.y + ca * r, c.z + sa * r}, n, {t, 0}, col});
        vertices.push_back({{c.x + hx, c.y + ca * r, c.z + sa * r}, n, {t, 1}, col});
    }
    for (int i = 0; i < segs; ++i) {
        uint32_t k = base + i * 2;
        indices.push_back(k); indices.push_back(k + 3); indices.push_back(k + 2);
        indices.push_back(k); indices.push_back(k + 1); indices.push_back(k + 3);
    }
    if (caps) {
        for (int side = -1; side <= 1; side += 2) {
            uint32_t cc = static_cast<uint32_t>(vertices.size());
            Vec3 n{float(side), 0, 0};
            vertices.push_back({{c.x + hx * side, c.y, c.z}, n, {0.5f, 0.5f}, col});
            for (int i = 0; i <= segs; ++i) {
                float a = float(i) / segs * TAU;
                float ca = std::cos(a), sa = std::sin(a);
                vertices.push_back({{c.x + hx * side, c.y + ca * r, c.z + sa * r},
                                    n, {0.5f + 0.5f * ca, 0.5f + 0.5f * sa}, col});
            }
            for (int i = 0; i < segs; ++i) {
                if (side > 0) {
                    indices.push_back(cc); indices.push_back(cc + 1 + i + 1); indices.push_back(cc + 1 + i);
                } else {
                    indices.push_back(cc); indices.push_back(cc + 1 + i); indices.push_back(cc + 1 + i + 1);
                }
            }
        }
    }
}

void MeshBuilder::addSphere(const Vec3& c, float r, int rings, int sectors,
                            const Vec3& col, float squashY) {
    uint32_t base = static_cast<uint32_t>(vertices.size());
    for (int ir = 0; ir <= rings; ++ir) {
        float v = float(ir) / rings;
        float phi = v * PI;
        float sp = std::sin(phi), cp = std::cos(phi);
        for (int is = 0; is <= sectors; ++is) {
            float u = float(is) / sectors;
            float theta = u * TAU;
            Vec3 n{sp * std::cos(theta), cp, sp * std::sin(theta)};
            vertices.push_back({{c.x + n.x * r, c.y + n.y * r * squashY, c.z + n.z * r}, n, {u, v}, col});
        }
    }
    int stride = sectors + 1;
    for (int ir = 0; ir < rings; ++ir) {
        for (int is = 0; is < sectors; ++is) {
            uint32_t a = base + ir * stride + is;
            uint32_t b = a + stride;
            // Outward CCW winding!
            indices.push_back(a); indices.push_back(b + 1); indices.push_back(b);
            indices.push_back(a); indices.push_back(a + 1); indices.push_back(b + 1);
        }
    }
}

void MeshBuilder::addConeY(const Vec3& baseCenter, float radius, float height, int segs,
                           const Vec3& col) {
    Vec3 tip{baseCenter.x, baseCenter.y + height, baseCenter.z};
    float slope = radius / std::max(height, 0.001f);
    for (int i = 0; i < segs; ++i) {
        float a0 = float(i) / segs * TAU;
        float a1 = float(i + 1) / segs * TAU;
        Vec3 p0{baseCenter.x + std::cos(a0) * radius, baseCenter.y, baseCenter.z + std::sin(a0) * radius};
        Vec3 p1{baseCenter.x + std::cos(a1) * radius, baseCenter.y, baseCenter.z + std::sin(a1) * radius};
        float am = 0.5f * (a0 + a1);
        Vec3 n = Vec3{std::cos(am), slope, std::sin(am)}.normalized();
        addTri(p0, p1, tip, n, {0, 0}, {1, 0}, {0.5f, 1}, col);
    }
}

void MeshBuilder::transform(const Mat4& m) {
    for (auto& v : vertices) {
        v.pos = m.transformPoint(v.pos);
        v.normal = m.transformDir(v.normal).normalized();
    }
}

void MeshBuilder::append(const MeshBuilder& other) {
    uint32_t base = static_cast<uint32_t>(vertices.size());
    vertices.insert(vertices.end(), other.vertices.begin(), other.vertices.end());
    for (uint32_t idx : other.indices) {
        indices.push_back(base + idx);
    }
}

// --- GpuMesh ---

GpuMesh::~GpuMesh() {
    destroy();
}

GpuMesh::GpuMesh(GpuMesh&& o) noexcept
    : vao_(o.vao_), vbo_(o.vbo_), ebo_(o.ebo_),
      instanceMatVbo_(o.instanceMatVbo_), instanceColVbo_(o.instanceColVbo_),
      instanceCapacity_(o.instanceCapacity_), indexCount_(o.indexCount_) {
    o.vao_ = o.vbo_ = o.ebo_ = o.instanceMatVbo_ = o.instanceColVbo_ = 0;
    o.instanceCapacity_ = o.indexCount_ = 0;
}

GpuMesh& GpuMesh::operator=(GpuMesh&& o) noexcept {
    if (this != &o) {
        destroy();
        vao_ = o.vao_; vbo_ = o.vbo_; ebo_ = o.ebo_;
        instanceMatVbo_ = o.instanceMatVbo_; instanceColVbo_ = o.instanceColVbo_;
        instanceCapacity_ = o.instanceCapacity_; indexCount_ = o.indexCount_;
        o.vao_ = o.vbo_ = o.ebo_ = o.instanceMatVbo_ = o.instanceColVbo_ = 0;
        o.instanceCapacity_ = o.indexCount_ = 0;
    }
    return *this;
}

void GpuMesh::destroy() {
    if (vao_) { glDeleteVertexArrays(1, &vao_); vao_ = 0; }
    if (vbo_) { glDeleteBuffers(1, &vbo_); vbo_ = 0; }
    if (ebo_) { glDeleteBuffers(1, &ebo_); ebo_ = 0; }
    if (instanceMatVbo_) { glDeleteBuffers(1, &instanceMatVbo_); instanceMatVbo_ = 0; }
    if (instanceColVbo_) { glDeleteBuffers(1, &instanceColVbo_); instanceColVbo_ = 0; }
    instanceCapacity_ = 0;
    indexCount_ = 0;
}

void GpuMesh::upload(const MeshBuilder& mb, GLenum usage) {
    destroy();
    if (mb.vertices.empty() || mb.indices.empty()) return;

    glGenVertexArrays(1, &vao_);
    glGenBuffers(1, &vbo_);
    glGenBuffers(1, &ebo_);

    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, mb.vertices.size() * sizeof(Vertex), mb.vertices.data(), usage);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo_);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, mb.indices.size() * sizeof(uint32_t), mb.indices.data(), usage);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, pos));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, normal));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, uv));
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, color));

    // Pre-allocate instancing attributes at slots 4..7 (mat4) and 8 (vec4 color)
    glGenBuffers(1, &instanceMatVbo_);
    glGenBuffers(1, &instanceColVbo_);
    Mat4 identity = Mat4::identity();
    Vec4 white{1, 1, 1, 1};
    glBindBuffer(GL_ARRAY_BUFFER, instanceMatVbo_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(Mat4), &identity, GL_DYNAMIC_DRAW);
    for (int i = 0; i < 4; ++i) {
        glEnableVertexAttribArray(4 + i);
        glVertexAttribPointer(4 + i, 4, GL_FLOAT, GL_FALSE, sizeof(Mat4), (void*)(i * sizeof(float) * 4));
        glVertexAttribDivisor(4 + i, 1);
    }
    glBindBuffer(GL_ARRAY_BUFFER, instanceColVbo_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(Vec4), &white, GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(8);
    glVertexAttribPointer(8, 4, GL_FLOAT, GL_FALSE, sizeof(Vec4), (void*)0);
    glVertexAttribDivisor(8, 1);
    instanceCapacity_ = 1;

    glBindVertexArray(0);
    indexCount_ = static_cast<int>(mb.indices.size());
}

void GpuMesh::draw() const {
    if (!vao_ || !indexCount_) return;
    glBindVertexArray(vao_);
    glDrawElements(GL_TRIANGLES, indexCount_, GL_UNSIGNED_INT, nullptr);
    glBindVertexArray(0);
}

void GpuMesh::drawInstanced(const Mat4* matrices, const Vec4* colors, int count) const {
    if (!vao_ || !indexCount_ || count <= 0) return;
    glBindVertexArray(vao_);
    if (count > instanceCapacity_) {
        instanceCapacity_ = count * 2;
        glBindBuffer(GL_ARRAY_BUFFER, instanceMatVbo_);
        glBufferData(GL_ARRAY_BUFFER, instanceCapacity_ * sizeof(Mat4), nullptr, GL_DYNAMIC_DRAW);
        glBindBuffer(GL_ARRAY_BUFFER, instanceColVbo_);
        glBufferData(GL_ARRAY_BUFFER, instanceCapacity_ * sizeof(Vec4), nullptr, GL_DYNAMIC_DRAW);
    }
    glBindBuffer(GL_ARRAY_BUFFER, instanceMatVbo_);
    glBufferSubData(GL_ARRAY_BUFFER, 0, count * sizeof(Mat4), matrices);
    glBindBuffer(GL_ARRAY_BUFFER, instanceColVbo_);
    glBufferSubData(GL_ARRAY_BUFFER, 0, count * sizeof(Vec4), colors);
    glDrawElementsInstanced(GL_TRIANGLES, indexCount_, GL_UNSIGNED_INT, nullptr, count);
    glBindVertexArray(0);
}

void GpuMesh::drawInstancedRaw(int count) const {
    if (!vao_ || !indexCount_ || count <= 0) return;
    glBindVertexArray(vao_);
    glDrawElementsInstanced(GL_TRIANGLES, indexCount_, GL_UNSIGNED_INT, nullptr, count);
    glBindVertexArray(0);
}

GpuMesh GpuMesh::createFullscreenQuad() {
    MeshBuilder mb;
    mb.addQuad({-1, -1, 0}, {1, -1, 0}, {1, 1, 0}, {-1, 1, 0},
               {0, 0, 1}, {0, 0}, {1, 0}, {1, 1}, {0, 1});
    GpuMesh m;
    m.upload(mb);
    return m;
}

} // namespace isd
