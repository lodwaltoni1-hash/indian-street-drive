#pragma once

#include <memory>
#include "core/types.hpp"
#include "graphics/renderer.hpp"
#include "world/city.hpp"
#include "world/traffic.hpp"
#include "vehicle/vehicle_mesh.hpp"
#include "vehicle/physics.hpp"
#include "camera/camera.hpp"
#include "gameplay/game_modes.hpp"
#include "audio/audio_synth.hpp"

namespace isd {

class GameEngine {
public:
    bool init(int width, int height, GraphicsPreset initialPreset = GraphicsPreset::HIGH);
    void resize(int width, int height);
    void shutdown();

    void stepAndRender(float dt);

    // Player controls
    void setInput(const InputState& input) { input_ = input; }
    void cycleCamera() { camera_.cycleMode(); }
    void setCameraMode(CameraMode m) { camera_.setMode(m); }
    void setGameMode(GameMode m);
    void setVehicle(int id);
    void setPaintIndex(int idx);
    void setWheelIndex(int idx);
    void setWeather(WeatherType w) { weather_ = w; }
    void setTimeOfDay(float hours);
    void setAutoTimeCycle(bool enable) { autoTimeCycle_ = enable; }
    void setGraphicsPreset(GraphicsPreset p);
    void setTargetFps(int fps) { targetFps_ = fps; }
    void setArcadeHandling(bool arcade) { arcadeMode_ = arcade; }
    void setOrbitYawOffset(float yaw) { orbitYawOffset_ = yaw; }
    void setPaused(bool paused);
    void refuelAndRepair();
    void toggleHeadlights() { player_.headlightsOn = !player_.headlightsOn; }
    void respawnOnRoad();

    // Audio bridge (called from Android AudioTrack thread)
    void setAudioVolumes(float master, float engine, float sfx, float ambience);
    void renderAudio(int16_t* outSamples, int count, int sampleRate = 44100);

    // Persistence bridge
    void applySavedProgress(int credits, uint32_t discoveredMask, float bestTT, float bestCP,
                            int vehicleId, int paintIdx, int wheelIdx);
    uint32_t discoveredMask() const { return gameplay_.discoveredMask(); }
    float bestTimeTrial() const { return gameplay_.bestTimeTrial(); }
    float bestCheckpoint() const { return gameplay_.bestCheckpoint(); }

    // Telemetry snapshot for native HUD
    const HudSnapshot& hud() const { return hud_; }
    const RenderStats& stats() const { return stats_; }
    const CityWorld& world() const { return world_; }

private:
    void rebuildPlayerModel();
    void updateHudSnapshot();

    Renderer renderer_;
    CityWorld world_;
    TrafficSystem traffic_;
    VehiclePhysics physics_;
    CameraController camera_;
    GameplayManager gameplay_;
    AudioSynth audio_;

    VehicleModel vehicleModels_[7];
    VehicleModel playerModel_;
    VehicleState player_;
    InputState input_;

    int width_ = 1280;
    int height_ = 720;
    int currentVehicleId_ = 5; // Start showcasing the Agni V12 Supercar on Menu!
    int paintIndex_ = 1;       // Saffron Flame!
    int wheelIndex_ = 4;
    GraphicsPreset preset_ = GraphicsPreset::HIGH;
    int targetFps_ = 60;
    WeatherType weather_ = WeatherType::CLEAR;
    float timeOfDayHours_ = 16.8f; // Dramatic golden late-afternoon Indian sunlight!
    bool autoTimeCycle_ = true;
    bool arcadeMode_ = false;
    bool paused_ = false;
    float orbitYawOffset_ = 0.0f;
    float timeSec_ = 0.0f;
    float fpsSmooth_ = 60.0f;
    bool initialized_ = false;

    HudSnapshot hud_{};
    RenderStats stats_{};
};

} // namespace isd
