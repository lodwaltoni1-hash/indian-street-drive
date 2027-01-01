#include "GLRenderer.h"
#include "ShaderSourceGL.h"
#include "../core/TextureGen.h"
#include "../core/Catalog.h"
#include "../core/Math3D.h"
#include <chrono>
#include <cstring>
#include <cmath>
#include <algorithm>
#include <cstdio>

#ifdef __ANDROID__
#include <android/log.h>
#define ISD_LOGI(...) __android_log_print(ANDROID_LOG_INFO, "ISD_GL", __VA_ARGS__)
#define ISD_LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "ISD_GL", __VA_ARGS__)
#else
#define ISD_LOGI(...) do { std::printf("[GL] "); std::printf(__VA_ARGS__); std::printf("\n"); } while(0)
#define ISD_LOGE(...) do { std::fprintf(stderr, "[GL ERR] "); std::fprintf(stderr, __VA_ARGS__); std::fprintf(stderr, "\n"); } while(0)
#endif

namespace isd {

namespace {
GLuint compileShader(GLenum type, const char* src, const char* name) {
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetShaderInfoLog(s, sizeof(log), nullptr, log);
        ISD_LOGE("Shader %s failed: %s", name, log);
        glDeleteShader(s);
        return 0;
    }
    return s;
}

GLuint linkProgram(const char* vsSrc, const char* fsSrc, const char* name) {
    GLuint vs = compileShader(GL_VERTEX_SHADER, vsSrc, name);
    GLuint fs = compileShader(GL_FRAGMENT_SHADER, fsSrc, name);
    if (!vs || !fs) {
        if (vs) glDeleteShader(vs);
        if (fs) glDeleteShader(fs);
        return 0;
    }
    GLuint p = glCreateProgram();
    glAttachShader(p, vs);
    glAttachShader(p, fs);
    glLinkProgram(p);
    GLint ok = 0;
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    glDeleteShader(vs);
    glDeleteShader(fs);
    if (!ok) {
        char log[1024];
        glGetProgramInfoLog(p, sizeof(log), nullptr, log);
        ISD_LOGE("Program %s link failed: %s", name, log);
        glDeleteProgram(p);
        return 0;
    }
    return p;
}

struct InstData {
    float mat[16];
    float col[4];
};
} // namespace

void GLMesh::upload(const CpuMesh& cpu, bool instanced) {
    destroy();
    mat = cpu.mat;
    boundsCenter = cpu.boundsCenter;
    boundsRadius = cpu.boundsRadius;
    if (cpu.indices.empty()) return;

    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);
    glGenBuffers(1, &vbo);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, cpu.vertices.size() * sizeof(Vertex), cpu.vertices.data(), GL_STATIC_DRAW);

    glGenBuffers(1, &ebo);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, cpu.indices.size() * sizeof(uint32_t), cpu.indices.data(), GL_STATIC_DRAW);

    // layout: 0 pos, 1 norm, 2 uv, 3 color
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, px));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, nx));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, u));
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, cr));

    if (instanced) {
        glGenBuffers(1, &instVbo);
        glBindBuffer(GL_ARRAY_BUFFER, instVbo);
        for (int c = 0; c < 4; ++c) {
            glEnableVertexAttribArray(4 + c);
            glVertexAttribPointer(4 + c, 4, GL_FLOAT, GL_FALSE, sizeof(InstData), (void*)(intptr_t(c * 16)));
            glVertexAttribDivisor(4 + c, 1);
        }
        glEnableVertexAttribArray(8);
        glVertexAttribPointer(8, 4, GL_FLOAT, GL_FALSE, sizeof(InstData), (void*)64);
        glVertexAttribDivisor(8, 1);
    }

    glBindVertexArray(0);
    indexCount = static_cast<GLsizei>(cpu.indices.size());
}

void GLMesh::destroy() {
    if (instVbo) { glDeleteBuffers(1, &instVbo); instVbo = 0; }
    if (ebo) { glDeleteBuffers(1, &ebo); ebo = 0; }
    if (vbo) { glDeleteBuffers(1, &vbo); vbo = 0; }
    if (vao) { glDeleteVertexArrays(1, &vao); vao = 0; }
    indexCount = 0;
}

void GLMesh::draw() const {
    if (!vao || indexCount <= 0) return;
    glBindVertexArray(vao);
    glDrawElements(GL_TRIANGLES, indexCount, GL_UNSIGNED_INT, nullptr);
}

void GLMesh::drawInstanced(const std::vector<Mat4>& transforms, const std::vector<Vec4>& colors) {
    if (!vao || !instVbo || transforms.empty()) return;
    std::vector<InstData> buf(transforms.size());
    for (size_t i = 0; i < transforms.size(); ++i) {
        std::memcpy(buf[i].mat, transforms[i].m, sizeof(float) * 16);
        Vec4 c = (i < colors.size()) ? colors[i] : Vec4{1, 1, 1, 1};
        buf[i].col[0] = c.x; buf[i].col[1] = c.y; buf[i].col[2] = c.z; buf[i].col[3] = c.w;
    }
    glBindBuffer(GL_ARRAY_BUFFER, instVbo);
    glBufferData(GL_ARRAY_BUFFER, buf.size() * sizeof(InstData), buf.data(), GL_STREAM_DRAW);
    glBindVertexArray(vao);
    glDrawElementsInstanced(GL_TRIANGLES, indexCount, GL_UNSIGNED_INT, nullptr, static_cast<GLsizei>(buf.size()));
}

void GLVehicleMesh::upload(const VehicleCpuModel& cpu) {
    destroy();
    bodyPaint.upload(cpu.bodyPaint);
    trimDark.upload(cpu.trimDark);
    glass.upload(cpu.glass);
    chrome.upload(cpu.chrome);
    interiorWheel.upload(cpu.interiorWheel);
    mirrorGlass.upload(cpu.mirrorGlass);
    headlight.upload(cpu.headlightMesh);
    brakeLight.upload(cpu.brakeLightMesh);
    revLight.upload(cpu.revLightMesh);
    indLeft.upload(cpu.indLeftMesh);
    indRight.upload(cpu.indRightMesh);
    tire.upload(cpu.tireMesh);
    rim.upload(cpu.rimMesh);
    caliper.upload(cpu.caliperMesh);
    wheelCount = cpu.wheelCount;
    for (int i = 0; i < 4; ++i) wheelOffsets[i] = cpu.wheelOffsets[i];
    built = true;
}

void GLVehicleMesh::destroy() {
    bodyPaint.destroy(); trimDark.destroy(); glass.destroy(); chrome.destroy();
    interiorWheel.destroy(); mirrorGlass.destroy(); headlight.destroy(); brakeLight.destroy();
    revLight.destroy(); indLeft.destroy(); indRight.destroy(); tire.destroy(); rim.destroy(); caliper.destroy();
    built = false;
}

bool GLRenderer::init(int width, int height, const GraphicsSettings& settings) {
    width_ = std::max(1, width);
    height_ = std::max(1, height);
    settings_ = settings;
    dynamicScale_ = clampf(settings.resolutionScale, 0.5f, 1.0f);

    const char* ver = reinterpret_cast<const char*>(glGetString(GL_VERSION));
    const char* ren = reinterpret_cast<const char*>(glGetString(GL_RENDERER));
    gpuInfo_.deviceName = ren ? ren : "OpenGL ES GPU";
    gpuInfo_.driverVersion = ver ? ver : "OpenGL ES 3.0";
    bool is31 = (ver && std::strstr(ver, "3.1")) || (ver && std::strstr(ver, "3.2"));
    gpuInfo_.gles31Supported = is31;
    gpuInfo_.activeBackend = is31 ? ActiveBackend::GLES31 : ActiveBackend::GLES30;
    gpuInfo_.apiName = is31 ? "OpenGL ES 3.1" : "OpenGL ES 3.0";
    ISD_LOGI("Initialized %s on %s", gpuInfo_.apiName.c_str(), gpuInfo_.deviceName.c_str());

    if (!compilePrograms()) return false;
    glGenVertexArrays(1, &emptyVao_);

    int texSize = (settings_.textureQuality == 0) ? 256 : (settings_.textureQuality == 1 ? 512 : 1024);
    buildTextures(texSize);
    createRenderTargets();

    // Pedestrians shared mesh
    pedMesh_.upload(buildPedestrianMesh());

    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    return true;
}

bool GLRenderer::compilePrograms() {
    progShadow_ = linkProgram(glsl::kShadowVert, glsl::kShadowFrag, "shadow");
    progSky_    = linkProgram(glsl::kSkyVert, glsl::kSkyFrag, "sky");
    progPbr_    = linkProgram(glsl::kPbrVert, glsl::kPbrFrag, "pbr");
    progPart_   = linkProgram(glsl::kParticleVert, glsl::kParticleFrag, "particle");
    progPost_   = linkProgram(glsl::kPostVert, glsl::kPostFrag, "post");
    return progShadow_ && progSky_ && progPbr_ && progPart_ && progPost_;
}

void GLRenderer::buildTextures(int texSize) {
    texMemEst_ = 0;
    const char* exts = reinterpret_cast<const char*>(glGetString(GL_EXTENSIONS));
    bool hasAniso = (exts && std::strstr(exts, "GL_EXT_texture_filter_anisotropic") != nullptr);
    GLfloat maxAniso = 1.0f;
    if (hasAniso) {
        glGetFloatv(0x84FF /* GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT */, &maxAniso);
        maxAniso = std::min(8.0f, maxAniso);
    }

    for (int i = 0; i < static_cast<int>(TexId::Count); ++i) {
        if (textures_[i]) glDeleteTextures(1, &textures_[i]);
        TextureData td = (i == int(TexId::White))
                         ? generateProceduralTexture(TexId::White, 64)
                         : loadTextureAsset(static_cast<TexId>(i), texSize);
        GLuint tid = 0;
        glGenTextures(1, &tid);
        glBindTexture(GL_TEXTURE_2D, tid);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, td.width, td.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, td.rgba.data());
        glGenerateMipmap(GL_TEXTURE_2D);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        if (hasAniso && maxAniso > 1.0f) {
            glTexParameterf(GL_TEXTURE_2D, 0x84FE /* GL_TEXTURE_MAX_ANISOTROPY_EXT */, maxAniso);
        }
        textures_[i] = tid;
        texMemEst_ += uint64_t(td.width * td.height * 4 * 4 / 3);
    }

    // Load 4 Horizon equirectangular sky panoramas!
    for (int s = 0; s < 4; ++s) {
        if (skyTex_[s]) glDeleteTextures(1, &skyTex_[s]);
        TextureData sd = loadSkyPanoramaAsset(s);
        GLuint sid = 0;
        glGenTextures(1, &sid);
        glBindTexture(GL_TEXTURE_2D, sid);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, sd.width, sd.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, sd.rgba.data());
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        skyTex_[s] = sid;
        texMemEst_ += uint64_t(sd.width * sd.height * 4);
    }
    gpuMemEst_ = texMemEst_;
}

void GLRenderer::destroyRenderTargets() {
    if (shadowTex_) { glDeleteTextures(1, &shadowTex_); shadowTex_ = 0; }
    if (shadowFbo_) { glDeleteFramebuffers(1, &shadowFbo_); shadowFbo_ = 0; }
    if (cubeTex_) { glDeleteTextures(1, &cubeTex_); cubeTex_ = 0; }
    if (cubeDepth_) { glDeleteRenderbuffers(1, &cubeDepth_); cubeDepth_ = 0; }
    if (cubeFbo_) { glDeleteFramebuffers(1, &cubeFbo_); cubeFbo_ = 0; }
    if (mirrorTex_) { glDeleteTextures(1, &mirrorTex_); mirrorTex_ = 0; }
    if (mirrorDepth_) { glDeleteRenderbuffers(1, &mirrorDepth_); mirrorDepth_ = 0; }
    if (mirrorFbo_) { glDeleteFramebuffers(1, &mirrorFbo_); mirrorFbo_ = 0; }
    if (sceneColTex_) { glDeleteTextures(1, &sceneColTex_); sceneColTex_ = 0; }
    if (sceneDepth_) { glDeleteRenderbuffers(1, &sceneDepth_); sceneDepth_ = 0; }
    if (sceneFbo_) { glDeleteFramebuffers(1, &sceneFbo_); sceneFbo_ = 0; }
    cubePrimed_ = false;
}

void GLRenderer::createRenderTargets() {
    destroyRenderTargets();
    gpuMemEst_ = texMemEst_;
    renderW_ = std::max(320, int(width_ * dynamicScale_));
    renderH_ = std::max(180, int(height_ * dynamicScale_));

    // 1. Shadow Map
    shadowSize_ = (settings_.shadowQuality <= 1) ? 512 : (settings_.shadowQuality == 2 ? 1024 : 2048);
    glGenFramebuffers(1, &shadowFbo_);
    glBindFramebuffer(GL_FRAMEBUFFER, shadowFbo_);
    glGenTextures(1, &shadowTex_);
    glBindTexture(GL_TEXTURE_2D, shadowTex_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, shadowSize_, shadowSize_, 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, shadowTex_, 0);
    GLenum none = GL_NONE;
    glDrawBuffers(1, &none);
    glReadBuffer(GL_NONE);
    gpuMemEst_ += uint64_t(shadowSize_ * shadowSize_ * 4);

    // 2. Dynamic Environment Cubemap Reflection Probe! (256x256 in RTX Ultra!)
    cubeSize_ = (settings_.enableRTX || settings_.reflectionQuality >= 3) ? 192 : 64;
    glGenFramebuffers(1, &cubeFbo_);
    glBindFramebuffer(GL_FRAMEBUFFER, cubeFbo_);
    glGenTextures(1, &cubeTex_);
    glBindTexture(GL_TEXTURE_CUBE_MAP, cubeTex_);
    for (int f = 0; f < 6; ++f) {
        glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + f, 0, GL_RGBA8, cubeSize_, cubeSize_, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    }
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
    glGenerateMipmap(GL_TEXTURE_CUBE_MAP);
    glGenRenderbuffers(1, &cubeDepth_);
    glBindRenderbuffer(GL_RENDERBUFFER, cubeDepth_);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, cubeSize_, cubeSize_);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, cubeDepth_);
    gpuMemEst_ += uint64_t(cubeSize_ * cubeSize_ * 4 * 6 * 4 / 3);

    // 3. Real-Time Rear-View Mirror RTT! (512x192 in RTX Ultra!)
    mirrorW_ = settings_.enableRTX ? 384 : 256;
    mirrorH_ = settings_.enableRTX ? 144 : 96;
    glGenFramebuffers(1, &mirrorFbo_);
    glBindFramebuffer(GL_FRAMEBUFFER, mirrorFbo_);
    glGenTextures(1, &mirrorTex_);
    glBindTexture(GL_TEXTURE_2D, mirrorTex_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, mirrorW_, mirrorH_, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, mirrorTex_, 0);
    glGenRenderbuffers(1, &mirrorDepth_);
    glBindRenderbuffer(GL_RENDERBUFFER, mirrorDepth_);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, mirrorW_, mirrorH_);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, mirrorDepth_);
    gpuMemEst_ += uint64_t(mirrorW_ * mirrorH_ * 8);

    // 4. HDR Main Scene FBO (with clean RGBA8 fallback if device lacks EXT_color_buffer_float)
    glGenFramebuffers(1, &sceneFbo_);
    glBindFramebuffer(GL_FRAMEBUFFER, sceneFbo_);
    glGenTextures(1, &sceneColTex_);
    glBindTexture(GL_TEXTURE_2D, sceneColTex_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, renderW_, renderH_, 0, GL_RGBA, GL_HALF_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, sceneColTex_, 0);
    glGenRenderbuffers(1, &sceneDepth_);
    glBindRenderbuffer(GL_RENDERBUFFER, sceneDepth_);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, renderW_, renderH_);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, sceneDepth_);

    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        hdrSupported_ = false;
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, renderW_, renderH_, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    gpuMemEst_ += uint64_t(renderW_ * renderH_ * (hdrSupported_ ? 12 : 8));
    gpuInfo_.deviceMemoryMB = gpuMemEst_ / (1024 * 1024);
}

void GLRenderer::resize(int width, int height) {
    if (width <= 0 || height <= 0) return;
    if (width == width_ && height == height_) return;
    width_ = width;
    height_ = height;
    createRenderTargets();
}

void GLRenderer::applySettings(const GraphicsSettings& settings) {
    bool rebuildTex = (settings.textureQuality != settings_.textureQuality);
    bool rebuildRT = (settings.shadowQuality != settings_.shadowQuality) ||
                     (settings.reflectionQuality != settings_.reflectionQuality) ||
                     (settings.enableRTX != settings_.enableRTX) ||
                     (std::fabs(settings.resolutionScale - settings_.resolutionScale) > 0.04f);
    settings_ = settings;
    dynamicScale_ = clampf(settings_.resolutionScale, 0.5f, 1.0f);
    if (rebuildTex) {
        int texSize = (settings_.textureQuality == 0) ? 256 : (settings_.textureQuality == 1 ? 512 : 1024);
        buildTextures(texSize);
    }
    if (rebuildRT) createRenderTargets();
}

void GLRenderer::uploadWorld(const CityWorld& world) {
    for (auto& m : worldMeshes_) m.destroy();
    worldMeshes_.clear();
    for (auto& g : worldInst_) g.mesh.destroy();
    worldInst_.clear();

    for (const auto& cm : world.staticMeshes()) {
        GLMesh gm;
        gm.upload(cm, false);
        worldMeshes_.push_back(std::move(gm));
    }
    for (const auto& ig : world.instancedGroups()) {
        GLInstGroup g;
        g.mesh.upload(ig.mesh, true);
        g.xforms = ig.transforms;
        g.cols = ig.colors;
        g.maxDist = ig.maxDrawDist;
        worldInst_.push_back(std::move(g));
    }
    worldVer_ = world.worldVersion();
}

void GLRenderer::rebuildPlayerModel(const VehicleCpuModel& model) {
    playerMesh_.upload(model);
}

void GLRenderer::drawVehicle(const GLVehicleMesh& vm, const VehicleState& st, const VehicleSpec& spec,
                             const Vec4& paintCol, float metal, float rough,
                             bool isShadowPass, bool useMirrorTex, RenderStats* stats) {
    if (!vm.built) return;
    Mat4 baseM = Mat4::trs(st.pos, st.yaw, st.pitch, st.roll, {1, 1, 1});

    auto drawPart = [&](const GLMesh& part, const Mat4& model, const Vec4& col, float m, float r, float em,
                        bool isGlass, bool isMirror) {
        if (part.indexCount <= 0) return;
        if (isShadowPass) {
            if (isGlass || isMirror) return;
            glUniformMatrix4fv(glGetUniformLocation(progShadow_, "uLightMVP"), 1, GL_FALSE, model.m);
            part.draw();
            return;
        }
        glUniformMatrix4fv(glGetUniformLocation(progPbr_, "uModel"), 1, GL_FALSE, model.m);
        glUniform4f(glGetUniformLocation(progPbr_, "uBaseColor"), col.x, col.y, col.z, col.w);
        glUniform1f(glGetUniformLocation(progPbr_, "uMetallic"), m);
        glUniform1f(glGetUniformLocation(progPbr_, "uRoughness"), r);
        glUniform1f(glGetUniformLocation(progPbr_, "uEmissiveScale"), em);
        glUniform1i(glGetUniformLocation(progPbr_, "uIsRoad"), 0);
        glUniform1i(glGetUniformLocation(progPbr_, "uIsGlass"), isGlass ? 1 : 0);
        glUniform1i(glGetUniformLocation(progPbr_, "uIsMirror"), isMirror ? 1 : 0);
        glUniform1i(glGetUniformLocation(progPbr_, "uUseMirrorTex"), (isMirror && useMirrorTex) ? 1 : 0);
        glUniform1i(glGetUniformLocation(progPbr_, "uInstanced"), 0);

        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, textures_[int(part.mat.albedoTex)]);
        glActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D, textures_[int(TexId::White)]);
        part.draw();
        if (stats) { stats->drawCalls++; stats->triangles += part.indexCount / 3; }
    };

    if (!isShadowPass) {
        // Note: mirrorGlass uses uMirrorTex bound to unit 5
        glActiveTexture(GL_TEXTURE5);
        glBindTexture(GL_TEXTURE_2D, mirrorTex_);
    }

    drawPart(vm.bodyPaint, baseM, paintCol, metal, rough, 0.0f, false, false);
    drawPart(vm.trimDark, baseM, {1, 1, 1, 1}, 0.14f, 0.72f, 0.0f, false, false);
    drawPart(vm.chrome, baseM, {1, 1, 1, 1}, 0.96f, 0.12f, 0.0f, false, false);
    drawPart(vm.interiorWheel, baseM * Mat4::rotateZ(st.steerAngle * 0.2f), {1, 1, 1, 1}, 0.1f, 0.65f, 0.0f, false, false);

    // Functional emissive vehicle lights!
    float hlEm = st.headlightsOn ? 3.2f : 0.15f;
    float blEm = st.braking ? 4.2f : (st.headlightsOn ? 1.1f : 0.1f);
    float rvEm = st.reversing ? 3.5f : 0.0f;
    float ilEm = (st.indicatorLit && (st.indicators == IndicatorState::Left || st.indicators == IndicatorState::Hazard)) ? 3.8f : 0.0f;
    float irEm = (st.indicatorLit && (st.indicators == IndicatorState::Right || st.indicators == IndicatorState::Hazard)) ? 3.8f : 0.0f;
    drawPart(vm.headlight, baseM, st.headlightsOn ? Vec4{1, 0.96f, 0.85f, 1} : Vec4{0.4f, 0.4f, 0.42f, 1}, 0.1f, 0.2f, hlEm, false, false);
    drawPart(vm.brakeLight, baseM, st.braking ? Vec4{1, 0.12f, 0.08f, 1} : Vec4{0.45f, 0.05f, 0.05f, 1}, 0.1f, 0.2f, blEm, false, false);
    if (rvEm > 0.0f) drawPart(vm.revLight, baseM, {1, 1, 1, 1}, 0.1f, 0.2f, rvEm, false, false);
    if (ilEm > 0.0f) drawPart(vm.indLeft, baseM, {1, 0.62f, 0.06f, 1}, 0.1f, 0.2f, ilEm, false, false);
    if (irEm > 0.0f) drawPart(vm.indRight, baseM, {1, 0.62f, 0.06f, 1}, 0.1f, 0.2f, irEm, false, false);

    // 4/3/2 Independent Suspension-Animated Wheels!
    for (int i = 0; i < vm.wheelCount; ++i) {
        Vec3 off = vm.wheelOffsets[i];
        float suspShift = (st.wheels[i].compression - 0.35f) * spec.suspensionRest * 0.45f;
        Vec3 wp{off.x, off.y + suspShift, off.z};
        Mat4 wm = baseM * Mat4::translate(wp) * Mat4::rotateY(st.wheels[i].steerAngle) * Mat4::rotateX(st.wheels[i].spinAngle);
        drawPart(vm.tire, wm, {1, 1, 1, 1}, 0.05f, 0.88f, 0.0f, false, false);
        drawPart(vm.rim, wm, vm.rim.mat.baseColor, vm.rim.mat.metallic, vm.rim.mat.roughness, 0.0f, false, false);
        Mat4 cm = baseM * Mat4::translate(wp) * Mat4::rotateY(st.wheels[i].steerAngle);
        drawPart(vm.caliper, cm, {1, 1, 1, 1}, 0.4f, 0.32f, 0.0f, false, false);
    }

    if (!isShadowPass) {
        // Reflective mirror glass + transparent Fresnel windshield
        drawPart(vm.mirrorGlass, baseM, {1, 1, 1, 1}, 1.0f, 0.02f, 0.0f, false, true);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(GL_FALSE);
        drawPart(vm.glass, baseM, vm.glass.mat.baseColor, 0.85f, 0.06f, 0.0f, true, false);
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
    }
}

void GLRenderer::drawScenePass(const FrameRenderInput& in, const EnvLighting& env,
                               const Mat4& vp, const Mat4& lightVP, const Vec3& camPos,
                               bool skipPlayer, bool isShadowPass, bool useMirrorTex, RenderStats* stats) {
    Frustum frustum;
    frustum.setFromVP(vp);
    float drawDist = settings_.drawDistance;

    if (!isShadowPass) {
        // Sky dome first
        glDepthMask(GL_FALSE);
        glDisable(GL_CULL_FACE);
        glUseProgram(progSky_);
        // Invert VP? Fast approximation: zero translation via view inverse — use look dir directly!
        // Compute inverse of rotation-only VP cleanly via transpose of 3x3 + scale
        Mat4 invVP = Mat4::identity();
        // Actually compute exact 4x4 cofactor inverse for clean sky directions across all aspect/FOVs
        const float* m = vp.m;
        float inv[16], det;
        inv[0] = m[5]*m[10]*m[15] - m[5]*m[11]*m[14] - m[9]*m[6]*m[15] + m[9]*m[7]*m[14] + m[13]*m[6]*m[11] - m[13]*m[7]*m[10];
        inv[4] = -m[4]*m[10]*m[15] + m[4]*m[11]*m[14] + m[8]*m[6]*m[15] - m[8]*m[7]*m[14] - m[12]*m[6]*m[11] + m[12]*m[7]*m[10];
        inv[8] = m[4]*m[9]*m[15] - m[4]*m[11]*m[13] - m[8]*m[5]*m[15] + m[8]*m[7]*m[13] + m[12]*m[5]*m[11] - m[12]*m[7]*m[9];
        inv[12] = -m[4]*m[9]*m[14] + m[4]*m[10]*m[13] + m[8]*m[5]*m[14] - m[8]*m[6]*m[13] - m[12]*m[5]*m[10] + m[12]*m[6]*m[9];
        inv[1] = -m[1]*m[10]*m[15] + m[1]*m[11]*m[14] + m[9]*m[2]*m[15] - m[9]*m[3]*m[14] - m[13]*m[2]*m[11] + m[13]*m[3]*m[10];
        inv[5] = m[0]*m[10]*m[15] - m[0]*m[11]*m[14] - m[8]*m[2]*m[15] + m[8]*m[3]*m[14] + m[12]*m[2]*m[11] - m[12]*m[3]*m[10];
        inv[9] = -m[0]*m[9]*m[15] + m[0]*m[11]*m[13] + m[8]*m[1]*m[15] - m[8]*m[3]*m[13] - m[12]*m[1]*m[11] + m[12]*m[3]*m[9];
        inv[13] = m[0]*m[9]*m[14] - m[0]*m[10]*m[13] - m[8]*m[1]*m[14] + m[8]*m[2]*m[13] + m[12]*m[1]*m[10] - m[12]*m[2]*m[9];
        inv[2] = m[1]*m[6]*m[15] - m[1]*m[7]*m[14] - m[5]*m[2]*m[15] + m[5]*m[3]*m[14] + m[13]*m[2]*m[7] - m[13]*m[3]*m[6];
        inv[6] = -m[0]*m[6]*m[15] + m[0]*m[7]*m[14] + m[4]*m[2]*m[15] - m[4]*m[3]*m[14] - m[12]*m[2]*m[7] + m[12]*m[3]*m[6];
        inv[10] = m[0]*m[5]*m[15] - m[0]*m[7]*m[13] - m[4]*m[1]*m[15] + m[4]*m[3]*m[13] + m[12]*m[1]*m[7] - m[12]*m[3]*m[5];
        inv[14] = -m[0]*m[5]*m[14] + m[0]*m[6]*m[13] + m[4]*m[1]*m[14] - m[4]*m[2]*m[13] - m[12]*m[1]*m[6] + m[12]*m[2]*m[5];
        inv[3] = -m[1]*m[6]*m[11] + m[1]*m[7]*m[10] + m[5]*m[2]*m[11] - m[5]*m[3]*m[10] - m[9]*m[2]*m[7] + m[9]*m[3]*m[6];
        inv[7] = m[0]*m[6]*m[11] - m[0]*m[7]*m[10] - m[4]*m[2]*m[11] + m[4]*m[3]*m[10] + m[8]*m[2]*m[7] - m[8]*m[3]*m[6];
        inv[11] = -m[0]*m[5]*m[11] + m[0]*m[7]*m[9] + m[4]*m[1]*m[11] - m[4]*m[3]*m[9] - m[8]*m[1]*m[7] + m[8]*m[3]*m[5];
        inv[15] = m[0]*m[5]*m[10] - m[0]*m[6]*m[9] - m[4]*m[1]*m[10] + m[4]*m[2]*m[9] + m[8]*m[1]*m[6] - m[8]*m[2]*m[5];
        det = m[0]*inv[0] + m[1]*inv[4] + m[2]*inv[8] + m[3]*inv[12];
        if (std::fabs(det) > 1e-8f) {
            float id = 1.0f / det;
            for (int i = 0; i < 16; ++i) invVP.m[i] = inv[i] * id;
        }
        glUniformMatrix4fv(glGetUniformLocation(progSky_, "uInvViewProj"), 1, GL_FALSE, invVP.m);
        int skyIdx = (in.timeOfDayHours >= 5.0f && in.timeOfDayHours < 9.5f) ? 0
                   : (in.timeOfDayHours >= 9.5f && in.timeOfDayHours < 16.0f) ? 1
                   : (in.timeOfDayHours >= 16.0f && in.timeOfDayHours < 20.0f) ? 2 : 3;
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, skyTex_[skyIdx]);
        glUniform1i(glGetUniformLocation(progSky_, "uSkyTex"), 0);
        glUniform1i(glGetUniformLocation(progSky_, "uUseSkyTex"), skyTex_[skyIdx] ? 1 : 0);
        glUniform3f(glGetUniformLocation(progSky_, "uSunDir"), env.sunDir.x, env.sunDir.y, env.sunDir.z);
        glUniform3f(glGetUniformLocation(progSky_, "uSunColor"), env.sunColor.x, env.sunColor.y, env.sunColor.z);
        glUniform3f(glGetUniformLocation(progSky_, "uSkyZenith"), env.skyZenith.x, env.skyZenith.y, env.skyZenith.z);
        glUniform3f(glGetUniformLocation(progSky_, "uSkyHorizon"), env.skyHorizon.x, env.skyHorizon.y, env.skyHorizon.z);
        glUniform1f(glGetUniformLocation(progSky_, "uNightFactor"), env.nightFactor);
        glUniform1f(glGetUniformLocation(progSky_, "uCloudCover"), env.cloudCover);
        glUniform1f(glGetUniformLocation(progSky_, "uTime"), in.elapsedSec);
        glBindVertexArray(emptyVao_);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glDepthMask(GL_TRUE);

        // Bind PBR shader + frame uniforms
        glUseProgram(progPbr_);
        glUniformMatrix4fv(glGetUniformLocation(progPbr_, "uViewProj"), 1, GL_FALSE, vp.m);
        glUniformMatrix4fv(glGetUniformLocation(progPbr_, "uLightSpace"), 1, GL_FALSE, lightVP.m);
        glUniform3f(glGetUniformLocation(progPbr_, "uCamPos"), camPos.x, camPos.y, camPos.z);
        glUniform3f(glGetUniformLocation(progPbr_, "uSunDir"), env.sunDir.x, env.sunDir.y, env.sunDir.z);
        glUniform3f(glGetUniformLocation(progPbr_, "uSunColor"), env.sunColor.x, env.sunColor.y, env.sunColor.z);
        glUniform1f(glGetUniformLocation(progPbr_, "uSunIntensity"), env.sunIntensity);
        glUniform3f(glGetUniformLocation(progPbr_, "uSkyZenith"), env.skyZenith.x, env.skyZenith.y, env.skyZenith.z);
        glUniform3f(glGetUniformLocation(progPbr_, "uSkyHorizon"), env.skyHorizon.x, env.skyHorizon.y, env.skyHorizon.z);
        glUniform3f(glGetUniformLocation(progPbr_, "uFogColor"), env.fogColor.x, env.fogColor.y, env.fogColor.z);
        glUniform1f(glGetUniformLocation(progPbr_, "uFogDensity"), env.fogDensity);
        glUniform1f(glGetUniformLocation(progPbr_, "uNightFactor"), env.nightFactor);
        glUniform1f(glGetUniformLocation(progPbr_, "uWetness"), env.wetness);
        glUniform1i(glGetUniformLocation(progPbr_, "uUseShadows"), settings_.shadowQuality > 0 ? 1 : 0);
        glUniform1i(glGetUniformLocation(progPbr_, "uUseReflections"), settings_.reflectionQuality > 0 ? 1 : 0);
        glUniform1i(glGetUniformLocation(progPbr_, "uUseAO"), settings_.enableAO ? 1 : 0);
        glUniform1i(glGetUniformLocation(progPbr_, "uUseSSR"), settings_.reflectionQuality >= 3 ? 1 : 0);

        if (in.playerState && in.playerModel) {
            Vec3 f = forwardFromYaw(in.playerState->yaw);
            Vec3 r = rightFromYaw(in.playerState->yaw);
            Vec3 hpL = in.playerState->pos + r * in.playerModel->headPosL.x + Vec3{0, in.playerModel->headPosL.y, 0} + f * in.playerModel->headPosL.z;
            Vec3 hpR = in.playerState->pos + r * in.playerModel->headPosR.x + Vec3{0, in.playerModel->headPosR.y, 0} + f * in.playerModel->headPosR.z;
            Vec3 bp = in.playerState->pos + f * in.playerModel->brakePos.z + Vec3{0, in.playerModel->brakePos.y, 0};
            glUniform1i(glGetUniformLocation(progPbr_, "uHeadlightsOn"), in.playerState->headlightsOn ? 1 : 0);
            glUniform3f(glGetUniformLocation(progPbr_, "uHeadPosL"), hpL.x, hpL.y, hpL.z);
            glUniform3f(glGetUniformLocation(progPbr_, "uHeadPosR"), hpR.x, hpR.y, hpR.z);
            glUniform3f(glGetUniformLocation(progPbr_, "uHeadDir"), f.x, -0.09f, f.z);
            glUniform3f(glGetUniformLocation(progPbr_, "uBrakePos"), bp.x, bp.y, bp.z);
        }

        glUniform1i(glGetUniformLocation(progPbr_, "uAlbedoTex"), 0);
        glUniform1i(glGetUniformLocation(progPbr_, "uNormalTex"), 1);
        glUniform1i(glGetUniformLocation(progPbr_, "uEmissiveTex"), 2);
        glUniform1i(glGetUniformLocation(progPbr_, "uShadowMap"), 3);
        glUniform1i(glGetUniformLocation(progPbr_, "uEnvCube"), 4);
        glUniform1i(glGetUniformLocation(progPbr_, "uMirrorTex"), 5);
        glActiveTexture(GL_TEXTURE3); glBindTexture(GL_TEXTURE_2D, shadowTex_);
        glActiveTexture(GL_TEXTURE4); glBindTexture(GL_TEXTURE_CUBE_MAP, cubeTex_);
        glActiveTexture(GL_TEXTURE5); glBindTexture(GL_TEXTURE_2D, mirrorTex_);
    } else {
        glUseProgram(progShadow_);
    }

    // 1. Static City World Meshes (double-sided for safety on ramps/roads)
    glDisable(GL_CULL_FACE);
    Mat4 identity = Mat4::identity();
    for (const auto& m : worldMeshes_) {
        if (m.indexCount <= 0) continue;
        if (isShadowPass && !m.mat.castShadow) continue;
        if (!isShadowPass && !frustum.sphereVisible(m.boundsCenter, m.boundsRadius)) continue;
        if (isShadowPass) {
            glUniformMatrix4fv(glGetUniformLocation(progShadow_, "uLightMVP"), 1, GL_FALSE, identity.m);
        } else {
            glUniformMatrix4fv(glGetUniformLocation(progPbr_, "uModel"), 1, GL_FALSE, identity.m);
            glUniform4f(glGetUniformLocation(progPbr_, "uBaseColor"), m.mat.baseColor.x, m.mat.baseColor.y, m.mat.baseColor.z, m.mat.baseColor.w);
            glUniform1f(glGetUniformLocation(progPbr_, "uMetallic"), m.mat.metallic);
            glUniform1f(glGetUniformLocation(progPbr_, "uRoughness"), m.mat.roughness);
            glUniform1f(glGetUniformLocation(progPbr_, "uEmissiveScale"), m.mat.emissiveScale);
            glUniform1i(glGetUniformLocation(progPbr_, "uIsRoad"), m.mat.isRoad ? 1 : 0);
            glUniform1i(glGetUniformLocation(progPbr_, "uIsGlass"), m.mat.isGlass ? 1 : 0);
            glUniform1i(glGetUniformLocation(progPbr_, "uIsMirror"), 0);
            glUniform1i(glGetUniformLocation(progPbr_, "uInstanced"), 0);
            glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, textures_[int(m.mat.albedoTex)]);
            glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, textures_[int(m.mat.normalTex)]);
            glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D, textures_[int(m.mat.emissiveTex)]);
        }
        m.draw();
        if (stats && !isShadowPass) { stats->drawCalls++; stats->triangles += m.indexCount / 3; }
    }

    // 2. Instanced Props (Trees, Streetlights, Traffic Signals) with Distance LOD Culling!
    if (!isShadowPass) {
        glUniform1i(glGetUniformLocation(progPbr_, "uInstanced"), 1);
        glUniform1i(glGetUniformLocation(progPbr_, "uIsRoad"), 0);
        glUniform1i(glGetUniformLocation(progPbr_, "uIsGlass"), 0);
        glUniform1i(glGetUniformLocation(progPbr_, "uIsMirror"), 0);
        for (auto& g : worldInst_) {
            glUniform1f(glGetUniformLocation(progPbr_, "uMetallic"), g.mesh.mat.metallic);
            glUniform1f(glGetUniformLocation(progPbr_, "uRoughness"), g.mesh.mat.roughness);
            glUniform1f(glGetUniformLocation(progPbr_, "uEmissiveScale"), g.mesh.mat.emissiveScale);
            glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, textures_[int(g.mesh.mat.albedoTex)]);
            glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D, textures_[int(TexId::White)]);
            std::vector<Mat4> visX; std::vector<Vec4> visC;
            float maxD = std::min(g.maxDist, drawDist);
            for (size_t i = 0; i < g.xforms.size(); ++i) {
                Vec3 pos{g.xforms[i].m[12], g.xforms[i].m[13], g.xforms[i].m[14]};
                if (distXZ(pos, camPos) < maxD && frustum.sphereVisible(pos, 6.0f)) {
                    visX.push_back(g.xforms[i]);
                    visC.push_back(g.cols[i]);
                }
            }
            if (!visX.empty()) {
                g.mesh.drawInstanced(visX, visC);
                if (stats) { stats->drawCalls++; stats->triangles += (g.mesh.indexCount / 3) * int(visX.size()); }
            }
        }
        glUniform1i(glGetUniformLocation(progPbr_, "uInstanced"), 0);
    }

    // 3. Lazy-upload catalog vehicle meshes once
    if (!catalogUploaded_ && in.catalogModels) {
        catalogMeshes_.resize(in.catalogModels->size());
        for (size_t i = 0; i < in.catalogModels->size(); ++i) {
            catalogMeshes_[i].upload((*in.catalogModels)[i]);
        }
        catalogUploaded_ = true;
    }

    // 4. Player vehicle
    if (!skipPlayer && in.playerState && in.playerSpec && playerMesh_.built) {
        const auto& paints = getPaintCatalog();
        const PaintSpec& p = paints[std::clamp(in.paintIndex, 0, int(paints.size()) - 1)];
        drawVehicle(playerMesh_, *in.playerState, *in.playerSpec, p.color, p.metallic, p.roughness, isShadowPass, useMirrorTex, stats);
    }

    // 5. Living City Indian Traffic (auto-rickshaws, buses, bikes, scooters, cars, trucks!)
    if (!isShadowPass && in.livingAI && catalogUploaded_ && in.gameplay && in.gameplay->mode() != GameMode::Garage) {
        int visT = 0;
        for (const auto& t : in.livingAI->traffic()) {
            if (distXZ(t.pos, camPos) > drawDist * 0.72f || !frustum.sphereVisible(t.pos, 5.5f)) continue;
            int id = std::clamp(t.vehicleCatalogId, 0, int(catalogMeshes_.size()) - 1);
            VehicleState dummy{};
            dummy.pos = t.pos; dummy.yaw = t.yaw;
            dummy.braking = t.braking; dummy.headlightsOn = (env.nightFactor > 0.2f);
            for (int w = 0; w < 4; ++w) { dummy.wheels[w].spinAngle = t.wheelSpin; dummy.wheels[w].compression = 0.35f; }
            drawVehicle(catalogMeshes_[id], dummy, getVehicleSpec(id), t.color, 0.45f, 0.32f, false, false, stats);
            visT++;
        }
        if (stats) stats->visibleTraffic = visT;

        // Animated pedestrians on footpaths!
        int visP = 0;
        for (const auto& ped : in.livingAI->pedestrians()) {
            if (distXZ(ped.pos, camPos) > 130.0f || !frustum.sphereVisible(ped.pos, 2.5f)) continue;
            float bob = ped.stopped ? 0.0f : std::fabs(std::sin(ped.walkPhase)) * 0.06f;
            Mat4 pm = Mat4::trs({ped.pos.x, ped.pos.y + bob, ped.pos.z}, ped.yaw, 0, 0, {1, 1, 1});
            glUniformMatrix4fv(glGetUniformLocation(progPbr_, "uModel"), 1, GL_FALSE, pm.m);
            glUniform4f(glGetUniformLocation(progPbr_, "uBaseColor"), ped.shirtColor.x, ped.shirtColor.y, ped.shirtColor.z, 1.0f);
            glUniform1f(glGetUniformLocation(progPbr_, "uMetallic"), 0.0f);
            glUniform1f(glGetUniformLocation(progPbr_, "uRoughness"), 0.85f);
            glUniform1f(glGetUniformLocation(progPbr_, "uEmissiveScale"), 0.0f);
            glUniform1i(glGetUniformLocation(progPbr_, "uIsRoad"), 0);
            glUniform1i(glGetUniformLocation(progPbr_, "uIsGlass"), 0);
            glUniform1i(glGetUniformLocation(progPbr_, "uIsMirror"), 0);
            glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, textures_[int(TexId::White)]);
            pedMesh_.draw();
            if (stats) { stats->drawCalls++; stats->triangles += pedMesh_.indexCount / 3; }
            visP++;
        }
        if (stats) stats->visiblePedestrians = visP;
    }

    // 6. Competitive AI Racing Opponents!
    if (in.aiRacing && in.aiRacing->isActive() && catalogUploaded_) {
        const auto& paints = getPaintCatalog();
        for (const auto& r : in.aiRacing->racers()) {
            if (distXZ(r.state.pos, camPos) > drawDist) continue;
            int id = std::clamp(r.vehicleCatalogId, 0, int(catalogMeshes_.size()) - 1);
            const PaintSpec& p = paints[std::clamp(r.paintIndex, 0, int(paints.size()) - 1)];
            drawVehicle(catalogMeshes_[id], r.state, r.spec, p.color, p.metallic, p.roughness, isShadowPass, false, stats);
        }
    }
}

void GLRenderer::renderCubemapFace(const FrameRenderInput& in, const EnvLighting& env, int faceIdx) {
    if (!cubeFbo_ || !cubeTex_ || !in.playerState) return;
    static const Vec3 dirs[6] = {{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}};
    static const Vec3 ups[6]  = {{0,-1,0},{0,-1,0},{0,0,1},{0,0,-1},{0,-1,0},{0,-1,0}};
    Vec3 probePos = in.playerState->pos + Vec3{0, 1.35f, 0};
    Mat4 proj = Mat4::perspective(kPi * 0.5f, 1.0f, 0.5f, 260.0f);
    Mat4 view = Mat4::lookAt(probePos, probePos + dirs[faceIdx], ups[faceIdx]);
    glBindFramebuffer(GL_FRAMEBUFFER, cubeFbo_);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_CUBE_MAP_POSITIVE_X + faceIdx, cubeTex_, 0);
    glViewport(0, 0, cubeSize_, cubeSize_);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    drawScenePass(in, env, proj * view, Mat4::identity(), probePos, true, false, false, nullptr);
}

void GLRenderer::renderMirrorPass(const FrameRenderInput& in, const EnvLighting& env, const Mat4& lightVP) {
    if (!mirrorFbo_ || !in.playerState || !in.playerSpec || !in.playerModel || !in.camera) return;
    Vec3 eye, target;
    in.camera->computeMirrorView(*in.playerState, *in.playerSpec, *in.playerModel, eye, target);
    Mat4 proj = Mat4::perspective(55.0f * kDegToRad, float(mirrorW_) / float(mirrorH_), 0.4f, 220.0f);
    Mat4 view = Mat4::lookAt(eye, target, {0, 1, 0});
    glBindFramebuffer(GL_FRAMEBUFFER, mirrorFbo_);
    glViewport(0, 0, mirrorW_, mirrorH_);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    drawScenePass(in, env, proj * view, lightVP, eye, true, false, false, nullptr);
}

void GLRenderer::renderFrame(const FrameRenderInput& in, RenderStats& outStats) {
    auto t0 = std::chrono::steady_clock::now();
    outStats = RenderStats{};
    outStats.backend = gpuInfo_.activeBackend;
    outStats.gpuMemoryBytes = gpuMemEst_;
    outStats.dynamicResScale = dynamicScale_;
    if (!in.world || !in.camera || !in.playerState || !in.playerSpec) return;
    if (in.world->worldVersion() != worldVer_) uploadWorld(*in.world);

    EnvLighting env = computeEnvironmentLighting(in.timeOfDayHours, in.weather);

    // Shadow matrix centered tightly around player
    Vec3 center = in.playerState->pos;
    float halfBox = (settings_.shadowQuality >= 3) ? 85.0f : 65.0f;
    Mat4 lightProj = Mat4::ortho(-halfBox, halfBox, -halfBox, halfBox, 10.0f, 220.0f);
    Mat4 lightView = Mat4::lookAt(center + env.sunDir * 95.0f, center, {0, 1, 0});
    Mat4 lightVP = lightProj * lightView;

    // 1. Dynamic Shadow Map Pass
    if (settings_.shadowQuality > 0) {
        glBindFramebuffer(GL_FRAMEBUFFER, shadowFbo_);
        glViewport(0, 0, shadowSize_, shadowSize_);
        glClear(GL_DEPTH_BUFFER_BIT);
        glUseProgram(progShadow_);
        // Temporarily override projection inside lightVP
        // Build light-space VP multiplication directly inside drawScenePass using shadow shader
        // Notice: uLightMVP expects full VP*M! Multiply by lightVP cleanly below using player + static world:
        glDisable(GL_CULL_FACE);
        glUniformMatrix4fv(glGetUniformLocation(progShadow_, "uLightMVP"), 1, GL_FALSE, lightVP.m);
        for (const auto& m : worldMeshes_) {
            if (!m.mat.castShadow) continue;
            m.draw();
        }
        if (playerMesh_.built) {
            Mat4 pm = lightVP * Mat4::trs(in.playerState->pos, in.playerState->yaw, in.playerState->pitch, in.playerState->roll, {1, 1, 1});
            glUniformMatrix4fv(glGetUniformLocation(progShadow_, "uLightMVP"), 1, GL_FALSE, pm.m);
            playerMesh_.bodyPaint.draw();
        }
    }

    // 2. Time-sliced Dynamic Cubemap Reflection Probe Pass (prime all 6 faces on frame 1, then 1 face/frame!)
    if (settings_.reflectionQuality > 0) {
        int faces = cubePrimed_ ? 1 : 6;
        for (int i = 0; i < faces; ++i) {
            renderCubemapFace(in, env, cubeFaceCursor_);
            cubeFaceCursor_ = (cubeFaceCursor_ + 1) % 6;
            outStats.cubemapUpdates++;
        }
        glBindTexture(GL_TEXTURE_CUBE_MAP, cubeTex_);
        glGenerateMipmap(GL_TEXTURE_CUBE_MAP);
        cubePrimed_ = true;
    }

    // 3. Real-Time Rear-View Mirror RTT Pass!
    bool useMirror = (settings_.reflectionQuality >= 2);
    if (useMirror) {
        renderMirrorPass(in, env, lightVP);
        outStats.mirrorRendered = true;
    }

    // 4. Main HDR Scene Pass
    float aspect = float(renderW_) / float(std::max(1, renderH_));
    Mat4 proj = Mat4::perspective(in.camera->fovDeg() * kDegToRad, aspect, 0.35f, settings_.drawDistance + 120.0f);
    Mat4 view = Mat4::lookAt(in.camera->eye(), in.camera->target(), {0, 1, 0});
    Mat4 vp = proj * view;

    glBindFramebuffer(GL_FRAMEBUFFER, skipDefaultBlit_ ? 0 : sceneFbo_);
    glViewport(0, 0, renderW_, renderH_);
    glClearColor(env.fogColor.x, env.fogColor.y, env.fogColor.z, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    drawScenePass(in, env, vp, lightVP, in.camera->eye(), false, false, useMirror, &outStats);

    // 5. Particles (Tire smoke, drift plumes, dust, exhaust, nitro flames, sparks, rain!)
    if (in.particles && !in.particles->empty()) {
        Vec3 fwd = norm3(in.camera->target() - in.camera->eye());
        Vec3 rgt = norm3(cross3(fwd, {0, 1, 0}));
        Vec3 up = cross3(rgt, fwd);
        glUseProgram(progPart_);
        glEnable(GL_BLEND);
        glDepthMask(GL_FALSE);
        glDisable(GL_CULL_FACE);
        glUniformMatrix4fv(glGetUniformLocation(progPart_, "uViewProj"), 1, GL_FALSE, vp.m);
        glUniform3f(glGetUniformLocation(progPart_, "uCamRight"), rgt.x, rgt.y, rgt.z);
        glUniform3f(glGetUniformLocation(progPart_, "uCamUp"), up.x, up.y, up.z);
        glBindVertexArray(emptyVao_);
        int active = 0;
        for (const auto& p : *in.particles) {
            if (p.life <= 0.0f) continue;
            float fade = clampf(p.life / std::max(0.01f, p.maxLife), 0.0f, 1.0f);
            bool additive = (p.kind == 3 || p.kind == 5);
            glBlendFunc(GL_SRC_ALPHA, additive ? GL_ONE : GL_ONE_MINUS_SRC_ALPHA);
            glUniform3f(glGetUniformLocation(progPart_, "uCenter"), p.pos.x, p.pos.y, p.pos.z);
            glUniform1f(glGetUniformLocation(progPart_, "uSize"), p.size);
            glUniform1i(glGetUniformLocation(progPart_, "uIsRain"), (p.kind == 4) ? 1 : 0);
            glUniform4f(glGetUniformLocation(progPart_, "uColor"), p.color.x, p.color.y, p.color.z, p.color.w * fade);
            glDrawArrays(GL_TRIANGLES, 0, 6);
            active++;
        }
        outStats.activeParticles = active;
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
    }

    // 6. Objective / Checkpoint / Parking 3D glowing beacon column
    if (in.gameplay && in.gameplay->hasObjectiveMarker()) {
        Vec3 mp = in.gameplay->objectiveMarkerPos();
        glUseProgram(progPart_);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        glDepthMask(GL_FALSE);
        glUniformMatrix4fv(glGetUniformLocation(progPart_, "uViewProj"), 1, GL_FALSE, vp.m);
        glUniform3f(glGetUniformLocation(progPart_, "uCamRight"), 1, 0, 0);
        glUniform3f(glGetUniformLocation(progPart_, "uCamUp"), 0, 1, 0);
        glUniform1i(glGetUniformLocation(progPart_, "uIsRain"), 1);
        float pulse = 0.65f + 0.35f * std::sin(in.elapsedSec * 4.5f);
        glUniform3f(glGetUniformLocation(progPart_, "uCenter"), mp.x, mp.y + 4.5f, mp.z);
        glUniform1f(glGetUniformLocation(progPart_, "uSize"), 1.6f);
        glUniform4f(glGetUniformLocation(progPart_, "uColor"), 1.0f, 0.72f, 0.12f, 0.55f * pulse);
        glBindVertexArray(emptyVao_);
        glDrawArrays(GL_TRIANGLES, 0, 6);
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
    }

    // 7. Post-process ACES tone mapping + bloom + rain lens drops + FXAA -> Screen!
    if (!skipDefaultBlit_) {
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glViewport(0, 0, width_, height_);
        glDisable(GL_DEPTH_TEST);
        glUseProgram(progPost_);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, sceneColTex_);
        glUniform1i(glGetUniformLocation(progPost_, "uScene"), 0);
        glUniform1f(glGetUniformLocation(progPost_, "uExposure"), env.exposure);
        glUniform1f(glGetUniformLocation(progPost_, "uBloomStrength"), settings_.enableBloom ? 0.42f : 0.0f);
        glUniform1f(glGetUniformLocation(progPost_, "uRainDrops"), env.rainIntensity);
        glUniform1f(glGetUniformLocation(progPost_, "uTime"), in.elapsedSec);
        glUniform1i(glGetUniformLocation(progPost_, "uEnableFXAA"), settings_.antiAliasing ? 1 : 0);
        glUniform1i(glGetUniformLocation(progPost_, "uEnableRTX"), settings_.enableRTX ? 1 : 0);
        Vec3 sunWorld = in.camera->eye() + env.sunDir * 400.0f;
        float sw = vp.m[3] * sunWorld.x + vp.m[7] * sunWorld.y + vp.m[11] * sunWorld.z + vp.m[15];
        float sx = (vp.m[0] * sunWorld.x + vp.m[4] * sunWorld.y + vp.m[8] * sunWorld.z + vp.m[12]) / std::max(0.01f, sw);
        float sy = (vp.m[1] * sunWorld.x + vp.m[5] * sunWorld.y + vp.m[9] * sunWorld.z + vp.m[13]) / std::max(0.01f, sw);
        float sunVis = (sw > 0.0f && env.nightFactor < 0.65f && env.rainIntensity < 0.5f)
                       ? clampf((1.0f - env.nightFactor) * 0.72f, 0.0f, 0.72f) : 0.0f;
        glUniform2f(glGetUniformLocation(progPost_, "uSunScreenPos"), sx * 0.5f + 0.5f, sy * 0.5f + 0.5f);
        glUniform1f(glGetUniformLocation(progPost_, "uSunVis"), sunVis);
        glUniform1f(glGetUniformLocation(progPost_, "uSpeedVig"), clampf((in.playerState->speedKmh - 100.0f) / 200.0f, 0.0f, 1.0f));
        glUniform2f(glGetUniformLocation(progPost_, "uInvRes"), 1.0f / float(renderW_), 1.0f / float(renderH_));
        glBindVertexArray(emptyVao_);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glEnable(GL_DEPTH_TEST);
    }

    auto t1 = std::chrono::steady_clock::now();
    float ms = std::chrono::duration<float, std::milli>(t1 - t0).count();
    smoothMs_ = lerpf(smoothMs_, std::max(0.5f, ms), 0.12f);
    outStats.frameTimeMs = smoothMs_;
    outStats.fps = clampf(1000.0f / smoothMs_, 1.0f, 240.0f);

    // Optional adaptive resolution scaling for thermal/frame-pacing control
    if (settings_.dynamicScaling && in.elapsedSec > 2.0f) {
        float budget = 1000.0f / float(std::max(30, settings_.targetFps));
        if (smoothMs_ > budget * 1.18f && dynamicScale_ > 0.60f) {
            dynamicScale_ = std::max(0.60f, dynamicScale_ - 0.05f);
            createRenderTargets();
        }
    }
}

void GLRenderer::shutdown() {
    destroyRenderTargets();
    for (auto& m : worldMeshes_) m.destroy();
    worldMeshes_.clear();
    for (auto& g : worldInst_) g.mesh.destroy();
    worldInst_.clear();
    for (auto& v : catalogMeshes_) v.destroy();
    catalogMeshes_.clear();
    catalogUploaded_ = false;
    playerMesh_.destroy();
    pedMesh_.destroy();
    for (int i = 0; i < static_cast<int>(TexId::Count); ++i) {
        if (textures_[i]) { glDeleteTextures(1, &textures_[i]); textures_[i] = 0; }
    }
    for (int s = 0; s < 4; ++s) {
        if (skyTex_[s]) { glDeleteTextures(1, &skyTex_[s]); skyTex_[s] = 0; }
    }
    if (emptyVao_) { glDeleteVertexArrays(1, &emptyVao_); emptyVao_ = 0; }
    if (progShadow_) { glDeleteProgram(progShadow_); progShadow_ = 0; }
    if (progSky_) { glDeleteProgram(progSky_); progSky_ = 0; }
    if (progPbr_) { glDeleteProgram(progPbr_); progPbr_ = 0; }
    if (progPart_) { glDeleteProgram(progPart_); progPart_ = 0; }
    if (progPost_) { glDeleteProgram(progPost_); progPost_ = 0; }
}

} // namespace isd
