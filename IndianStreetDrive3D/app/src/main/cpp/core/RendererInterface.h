#pragma once

#include "Types.h"
#include "MeshData.h"
#include "CityWorld.h"
#include "LivingAI.h"
#include "AIRacing.h"
#include "CameraController.h"
#include "GameplayManager.h"
#include <vector>

namespace isd {

struct EnvLighting {
    Vec3 sunDir{0.4f, 0.8f, 0.4f};
    Vec3 sunColor{1.0f, 0.96f, 0.88f};
    float sunIntensity = 2.6f;
    Vec3 skyZenith{0.18f, 0.42f, 0.82f};
    Vec3 skyHorizon{0.70f, 0.80f, 0.92f};
    Vec3 groundAmbient{0.24f, 0.23f, 0.20f};
    Vec3 fogColor{0.68f, 0.78f, 0.90f};
    float fogDensity = 0.0014f;
    float nightFactor = 0.0f;
    float cloudCover = 0.25f;
    float wetness = 0.0f;
    float rainIntensity = 0.0f;
    float exposure = 1.05f;
};

struct FrameRenderInput {
    const CityWorld* world = nullptr;
    const LivingAI* livingAI = nullptr;
    const AIRacingSystem* aiRacing = nullptr;
    const VehicleState* playerState = nullptr;
    const VehicleSpec* playerSpec = nullptr;
    const VehicleCpuModel* playerModel = nullptr;
    const std::vector<VehicleCpuModel>* catalogModels = nullptr;
    const CameraController* camera = nullptr;
    const GameplayManager* gameplay = nullptr;
    const std::vector<Particle>* particles = nullptr;
    int paintIndex = 0;
    float timeOfDayHours = 15.5f;
    WeatherType weather = WeatherType::Clear;
    float elapsedSec = 0.0f;
    const GraphicsSettings* settings = nullptr;
};

EnvLighting computeEnvironmentLighting(float timeOfDayHours, WeatherType weather);

class IRenderer {
public:
    virtual ~IRenderer() = default;
    virtual bool init(int width, int height, const GraphicsSettings& settings) = 0;
    virtual void resize(int width, int height) = 0;
    virtual void applySettings(const GraphicsSettings& settings) = 0;
    virtual void uploadWorld(const CityWorld& world) = 0;
    virtual void rebuildPlayerModel(const VehicleCpuModel& model) = 0;
    virtual void renderFrame(const FrameRenderInput& input, RenderStats& outStats) = 0;
    virtual void shutdown() = 0;
    virtual const GpuInfo& gpuInfo() const = 0;
    virtual ActiveBackend backend() const = 0;
};

} // namespace isd
