#pragma once

#include "Types.h"
#include "Catalog.h"
#include "CityWorld.h"
#include "VehiclePhysics.h"
#include "LivingAI.h"
#include "AIRacing.h"
#include "CameraController.h"
#include "GameplayManager.h"
#include "AudioSynth.h"
#include "RendererInterface.h"
#include <vector>
#include <memory>

namespace isd {

class GameEngine {
public:
    GameEngine();
    ~GameEngine();

    bool init(int width, int height, const GraphicsSettings& settings, std::unique_ptr<IRenderer> renderer);
    void setRenderer(std::unique_ptr<IRenderer> renderer, int width, int height);
    void resize(int width, int height);
    void shutdown();

    void stepSimulation(float dt);
    void stepAndRender(float dt);

    // Controls & toggles
    void setInput(const InputState& in);
    void cycleCamera();
    void setCameraMode(CameraMode m);
    void setCameraOrbitDelta(float dyaw, float dpitch, float dzoom);
    void resetCameraOrbit();
    void setCameraSensitivity(float s);
    void setCameraDistance(float d);
    void setGameMode(GameMode mode);
    void setDifficulty(RaceDifficulty diff);
    void setVehicle(int catalogId);
    bool purchaseVehicle(int catalogId);
    bool upgradeVehicle(int catalogId, int slot);
    void setPaintIndex(int idx);
    void setWheelIndex(int idx);
    void setWeather(WeatherType w);
    void setTimeOfDay(float hours);
    void setAutoTimeCycle(bool enable);
    void setGraphicsSettings(const GraphicsSettings& s);
    void setArcadeHandling(bool arcade);
    void setPaused(bool p);
    void setMenuActive(bool inMenu);
    void refuelAndRepair();
    void respawnOnRoad();
    void setGpsTarget(float x, float z, const std::string& label);
    void clearGpsTarget();
    void setAudioVolumes(float master, float engine, float env, float traffic, float music, float effects, bool muted);
    void renderAudio(int16_t* outStereo, int frames, int sampleRate);
    void applySaveState(int coins, uint32_t unlockedMask, const VehicleUpgrades* upgrades,
                        int vehicleId, int paintIdx, int wheelIdx,
                        uint32_t discoveredMask, float bestTT, float bestCP, float bestDrift);

    // Telemetry snapshots for Java HUD
    std::vector<float> getHudSnapshot() const;
    std::vector<float> getPerfStats() const;
    std::vector<float> getBestTimes() const;
    std::vector<float> getMinimapEntities() const; // [count, x, z, kind(0=traffic,1=ai,2=cp,3=gps)...]
    std::vector<int> getUpgradesArray(int vehicleId) const;
    int getCoins() const { return economy_.coins; }
    uint32_t getUnlockedMask() const { return economy_.unlockedVehiclesMask; }
    int getLastRewardAwarded() const { return gameplay_.lastResult().valid ? gameplay_.lastResult().coinsAwarded : 0; }
    bool isRaceFinished() const { return gameplay_.isFinished(); }
    void dismissRaceResult() { gameplay_.dismissResult(); }
    const GpuInfo& gpuInfo() const;
    const RenderStats& renderStats() const { return renderStats_; }
    const VehicleState& playerState() const { return playerState_; }
    const CityWorld& world() const { return world_; }
    const EconomyState& economy() const { return economy_; }
    const GameplayManager& gameplay() const { return gameplay_; }
    const AIRacingSystem& aiRacing() const { return aiRacing_; }
    const LivingAI& livingAI() const { return livingAI_; }
    const std::vector<Particle>& particles() const { return particles_; }

private:
    void rebuildPlayerModel();
    void updateParticles(float dt);
    void emitParticle(const Particle& p);

    CityWorld world_;
    LivingAI livingAI_;
    AIRacingSystem aiRacing_;
    CameraController camera_;
    GameplayManager gameplay_;
    EconomyState economy_;
    AudioSynth audio_;
    GraphicsSettings settings_;
    std::unique_ptr<IRenderer> renderer_;

    std::vector<VehicleCpuModel> catalogModels_;
    VehicleCpuModel playerModel_;
    VehicleState playerState_;
    VehicleSpec playerSpec_;
    InputState pendingInput_;
    bool pendingToggleHL_ = false;
    bool pendingToggleEngine_ = false;
    int pendingIndicator_ = 0;
    int pendingGearShift_ = 0;

    std::vector<Particle> particles_;
    int particleCursor_ = 0;

    int vehicleId_ = 0;
    int paintIdx_ = 2; // Ruby Red hero car default!
    int wheelIdx_ = 0;
    WeatherType weather_ = WeatherType::Clear;
    float timeOfDayHours_ = 16.5f; // Golden late afternoon Indian sunlight!
    bool autoTimeCycle_ = false;
    bool arcadeHandling_ = true;
    bool paused_ = false;
    bool menuActive_ = true;
    float elapsedSec_ = 0.0f;
    float simAccum_ = 0.0f;
    int viewW_ = 1280;
    int viewH_ = 720;
    RenderStats renderStats_;
    GpuInfo fallbackGpuInfo_;
    uint32_t rng_ = 0xCAFEBABEu;
};

} // namespace isd
