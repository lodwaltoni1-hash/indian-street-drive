#pragma once

#include <GLES3/gl3.h>
#include <vector>
#include "../math/math.hpp"
#include "../core/types.hpp"
#include "shader.hpp"
#include "mesh.hpp"
#include "textures.hpp"

namespace isd {

class CityWorld;
class TrafficSystem;
class CameraController;
class GameplayManager;
struct VehicleState;
struct VehicleModel;

struct EnvLighting {
    Vec3 sunDir{0.45f, 0.72f, 0.52f};
    Color3 sunColor{1.0f, 0.96f, 0.88f};
    float sunIntensity = 2.8f;
    Color3 skyZenith{0.18f, 0.42f, 0.82f};
    Color3 skyHorizon{0.72f, 0.82f, 0.92f};
    Color3 groundAmbient{0.26f, 0.24f, 0.22f};
    Color3 fogColor{0.70f, 0.80f, 0.90f};
    float fogDensity = 0.0022f;
    float nightFactor = 0.0f;      // 0=day, 1=night
    float wetness = 0.0f;          // 0=dry, 1=heavy rain
    float cloudCover = 0.2f;       // 0..1
    float exposure = 1.05f;
};

struct Particle {
    Vec3 pos;
    Vec3 vel;
    float life = 0.0f;
    float maxLife = 1.0f;
    float size = 0.2f;
    Vec4 color{1, 1, 1, 1};
};

class Renderer {
public:
    bool init(int width, int height, GraphicsPreset preset);
    void resize(int width, int height);
    void setPreset(GraphicsPreset preset);
    void destroy();

    EnvLighting computeEnvironment(float timeOfDayHours, WeatherType weather) const;

    void updateParticles(float dt, const VehicleState& player, const VehicleSpec& spec,
                         const Vec3& camEye, WeatherType weather, float rainIntensity);

    void renderFrame(const CityWorld& world,
                     const TrafficSystem& traffic,
                     const VehicleState& player,
                     const VehicleSpec& playerSpec,
                     const VehicleModel& playerModel,
                     const VehicleModel* trafficModels, // array of 7 vehicle models for instanced/LOD traffic
                     const CameraController& camera,
                     const GameplayManager& gameplay,
                     int paintIndex,
                     float timeOfDayHours,
                     WeatherType weather,
                     float timeSec,
                     bool headlightsOn,
                     RenderStats& outStats);

    bool initialized() const { return initialized_; }

private:
    void createFramebuffers();
    void destroyFramebuffers();
    bool compileShaders();
    void drawVehicle(const VehicleModel& model, const VehicleState& vs, const VehicleSpec& spec,
                     int paintIndex, bool headlightsOn, bool isNight, bool isShadowPass,
                     const EnvLighting& env, const Mat4& vp);
    void drawSimplifiedCar(const VehicleModel& model, const Vec3& pos, float yaw, float pitch,
                           const Vec4& paintCol, bool brakeOn, bool headlightsOn, bool isNight,
                           bool isShadowPass);
    void bindPbrTextures(TexId albedo, TexId emissive, float roughness, float metallic,
                         float emissiveScale, bool isRoad, bool isGlass);

    bool initialized_ = false;
    int screenW_ = 1280;
    int screenH_ = 720;
    int sceneW_ = 1280;
    int sceneH_ = 720;
    GraphicsPreset preset_ = GraphicsPreset::HIGH;
    QualitySettings quality_{};

    TextureLibrary textures_;

    Shader pbrShader_;
    Shader skyShader_;
    Shader shadowShader_;
    Shader fxConeShader_;
    Shader particleShader_;
    Shader bloomBrightShader_;
    Shader postShader_;

    GpuMesh quadMesh_;
    GpuMesh skyDomeMesh_;
    GpuMesh beaconMesh_;
    GpuMesh rainQuadMesh_;

    // Framebuffers
    GLuint shadowFbo_ = 0;
    GLuint shadowTex_ = 0;
    int shadowSize_ = 1024;

    GLuint sceneFbo_ = 0;
    GLuint sceneColorTex_ = 0;
    GLuint sceneDepthRbo_ = 0;

    GLuint bloomFbo_ = 0;
    GLuint bloomTex_ = 0;

    std::vector<Particle> particles_;
    std::vector<Mat4> scratchMats_;
    std::vector<Vec4> scratchCols_;
    uint32_t rng_ = 424242u;

    int drawCalls_ = 0;
    int triangles_ = 0;
    int visibleBuildings_ = 0;
    float timeSec_ = 0.0f;
    EnvLighting currentEnv_;
    Mat4 lightSpaceMat_ = Mat4::identity();
    Vec3 playerHeadL_{0, 0, 0};
    Vec3 playerHeadR_{0, 0, 0};
    Vec3 playerHeadDir_{0, 0, 1};
    bool playerHeadOn_ = false;
};

} // namespace isd
