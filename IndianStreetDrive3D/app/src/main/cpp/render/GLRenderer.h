#pragma once

#include "../core/RendererInterface.h"
#include <GLES3/gl3.h>
#include <vector>

namespace isd {

struct GLMesh {
    GLuint vao = 0;
    GLuint vbo = 0;
    GLuint ebo = 0;
    GLuint instVbo = 0;
    GLsizei indexCount = 0;
    MaterialParams mat;
    Vec3 boundsCenter{0, 0, 0};
    float boundsRadius = 100.0f;

    void upload(const CpuMesh& cpu, bool instanced = false);
    void destroy();
    void draw() const;
    void drawInstanced(const std::vector<Mat4>& transforms, const std::vector<Vec4>& colors);
};

struct GLVehicleMesh {
    GLMesh bodyPaint, trimDark, glass, chrome, interiorWheel, mirrorGlass;
    GLMesh headlight, brakeLight, revLight, indLeft, indRight;
    GLMesh tire, rim, caliper;
    Vec3 wheelOffsets[4];
    int wheelCount = 4;
    bool built = false;

    void upload(const VehicleCpuModel& cpu);
    void destroy();
};

class GLRenderer : public IRenderer {
public:
    GLRenderer() = default;
    ~GLRenderer() override { shutdown(); }

    bool init(int width, int height, const GraphicsSettings& settings) override;
    void resize(int width, int height) override;
    void applySettings(const GraphicsSettings& settings) override;
    void uploadWorld(const CityWorld& world) override;
    void rebuildPlayerModel(const VehicleCpuModel& model) override;
    void renderFrame(const FrameRenderInput& input, RenderStats& outStats) override;
    void shutdown() override;
    const GpuInfo& gpuInfo() const override { return gpuInfo_; }
    ActiveBackend backend() const override { return gpuInfo_.activeBackend; }

    // For host offscreen screenshot preview!
    void setSkipPostToDefault(bool skip) { skipDefaultBlit_ = skip; }

private:
    bool compilePrograms();
    void buildTextures(int texSize);
    void createRenderTargets();
    void destroyRenderTargets();
    void drawScenePass(const FrameRenderInput& in, const EnvLighting& env,
                       const Mat4& vp, const Mat4& lightVP, const Vec3& camPos,
                       bool skipPlayer, bool isShadowPass, bool useMirrorTex, RenderStats* stats);
    void drawVehicle(const GLVehicleMesh& vm, const VehicleState& st, const VehicleSpec& spec,
                     const Vec4& paintCol, float metal, float rough, bool isShadowPass, bool useMirrorTex,
                     RenderStats* stats);
    void renderCubemapFace(const FrameRenderInput& in, const EnvLighting& env, int faceIdx);
    void renderMirrorPass(const FrameRenderInput& in, const EnvLighting& env, const Mat4& lightVP);
    void drawObjectiveRing(const Mat4& vp, const Vec3& pos, float radius, const Vec4& col, float timeSec);

    int width_ = 1280, height_ = 720;
    int renderW_ = 1280, renderH_ = 720;
    float dynamicScale_ = 1.0f;
    GraphicsSettings settings_;
    GpuInfo gpuInfo_;

    GLuint progShadow_ = 0, progSky_ = 0, progPbr_ = 0, progPart_ = 0, progPost_ = 0;
    GLuint emptyVao_ = 0;
    GLuint textures_[static_cast<int>(TexId::Count)] = {};
    GLuint skyTex_[4] = {};

    // Render targets: Shadow Map, Dynamic Cubemap Reflection Probe, Rear-View Mirror RTT, HDR Scene FBO
    GLuint shadowFbo_ = 0, shadowTex_ = 0; int shadowSize_ = 1024;
    GLuint cubeFbo_ = 0, cubeTex_ = 0, cubeDepth_ = 0; int cubeSize_ = 128; int cubeFaceCursor_ = 0; bool cubePrimed_ = false;
    GLuint mirrorFbo_ = 0, mirrorTex_ = 0, mirrorDepth_ = 0; int mirrorW_ = 256, mirrorH_ = 96;
    GLuint sceneFbo_ = 0, sceneColTex_ = 0, sceneDepth_ = 0;
    bool hdrSupported_ = true;

    std::vector<GLMesh> worldMeshes_;
    struct GLInstGroup { GLMesh mesh; std::vector<Mat4> xforms; std::vector<Vec4> cols; float maxDist = 260.0f; };
    std::vector<GLInstGroup> worldInst_;
    std::vector<GLVehicleMesh> catalogMeshes_;
    GLVehicleMesh playerMesh_;
    GLMesh pedMesh_;
    bool catalogUploaded_ = false;
    bool skipDefaultBlit_ = false;
    uint64_t texMemEst_ = 0;
    uint64_t gpuMemEst_ = 0;
    float smoothMs_ = 16.6f;
    uint32_t worldVer_ = 0;
};

} // namespace isd
