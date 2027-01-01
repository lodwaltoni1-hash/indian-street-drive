#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include "../math/math.hpp"

namespace isd {

enum class GraphicsPreset : int {
    LOW = 0,
    MEDIUM = 1,
    HIGH = 2,
    ULTRA = 3
};

enum class WeatherType : int {
    CLEAR = 0,
    CLOUDY = 1,
    LIGHT_RAIN = 2,
    HEAVY_RAIN = 3,
    FOG = 4
};

enum class CameraMode : int {
    CHASE = 0,
    COCKPIT = 1,
    HOOD = 2,
    CINEMATIC = 3
};

enum class GameMode : int {
    MENU = 0,
    GARAGE = 1,
    FREE_ROAM = 2,
    TIME_TRIAL = 3,
    PARKING = 4,
    CHECKPOINTS = 5
};

enum class VehicleCategory : int {
    HATCHBACK = 0,
    EVERYDAY_SEDAN = 1,
    SUV = 2,
    LUXURY_SEDAN = 3,
    SPORTS = 4,
    SUPERCAR = 5,
    AUTO_RICKSHAW = 6
};

enum class Drivetrain : int {
    FWD = 0,
    RWD = 1,
    AWD = 2
};

enum class ControlScheme : int {
    STEERING_WHEEL = 0,
    BUTTONS = 1
};

struct QualitySettings {
    int shadowMapSize = 1024;
    bool enableShadows = true;
    bool enableBloom = true;
    bool enableReflections = true;
    bool enableVolumetrics = true;
    bool enableAO = true;
    bool enableMotionBlur = false;
    bool enableRainDrops = true;
    bool enableFXAA = true;
    float renderScale = 1.0f;      // Dynamic resolution scaling (0.60 - 1.0)
    float viewDistance = 380.0f;
    float lodBias = 1.0f;
    int maxTraffic = 20;
    int maxParticles = 450;
    int textureSize = 512;
};

inline QualitySettings getQualitySettings(GraphicsPreset preset) {
    QualitySettings q;
    switch (preset) {
        case GraphicsPreset::LOW:
            q.shadowMapSize = 512;
            q.enableShadows = false;
            q.enableBloom = false;
            q.enableReflections = false;
            q.enableVolumetrics = false;
            q.enableAO = false;
            q.enableMotionBlur = false;
            q.enableRainDrops = false;
            q.enableFXAA = false;
            q.renderScale = 0.72f;
            q.viewDistance = 240.0f;
            q.lodBias = 0.65f;
            q.maxTraffic = 10;
            q.maxParticles = 120;
            q.textureSize = 256;
            break;
        case GraphicsPreset::MEDIUM:
            q.shadowMapSize = 1024;
            q.enableShadows = true;
            q.enableBloom = true;
            q.enableReflections = true;
            q.enableVolumetrics = false;
            q.enableAO = false;
            q.enableMotionBlur = false;
            q.enableRainDrops = true;
            q.enableFXAA = false;
            q.renderScale = 0.85f;
            q.viewDistance = 320.0f;
            q.lodBias = 0.9f;
            q.maxTraffic = 18;
            q.maxParticles = 280;
            q.textureSize = 512;
            break;
        case GraphicsPreset::HIGH:
            q.shadowMapSize = 2048;
            q.enableShadows = true;
            q.enableBloom = true;
            q.enableReflections = true;
            q.enableVolumetrics = true;
            q.enableAO = true;
            q.enableMotionBlur = false;
            q.enableRainDrops = true;
            q.enableFXAA = true;
            q.renderScale = 1.0f;
            q.viewDistance = 420.0f;
            q.lodBias = 1.2f;
            q.maxTraffic = 28;
            q.maxParticles = 520;
            q.textureSize = 512;
            break;
        case GraphicsPreset::ULTRA:
            q.shadowMapSize = 2048;
            q.enableShadows = true;
            q.enableBloom = true;
            q.enableReflections = true;
            q.enableVolumetrics = true;
            q.enableAO = true;
            q.enableMotionBlur = true;
            q.enableRainDrops = true;
            q.enableFXAA = true;
            q.renderScale = 1.0f;
            q.viewDistance = 540.0f;
            q.lodBias = 1.55f;
            q.maxTraffic = 38;
            q.maxParticles = 800;
            q.textureSize = 512;
            break;
    }
    return q;
}

struct InputState {
    float steer = 0.0f;      // -1 left, +1 right
    float throttle = 0.0f;   // 0..1
    float brake = 0.0f;      // 0..1
    bool reverse = false;
    bool handbrake = false;
    bool horn = false;
    bool headlightsOn = true;
};

struct PaintColor {
    const char* name;
    uint32_t hex;
    float metallic;
    float roughness;
};

struct WheelStyle {
    const char* name;
    int spokeCount;
    uint32_t rimHex;
    uint32_t caliperHex;
};

struct VehicleSpec {
    int id = 0;
    const char* name = "";
    const char* subtitle = "";
    VehicleCategory category = VehicleCategory::HATCHBACK;
    Drivetrain drivetrain = Drivetrain::FWD;
    float massKg = 1150.0f;
    float length = 4.0f;
    float width = 1.78f;
    float height = 1.48f;
    float wheelbase = 2.52f;
    float wheelRadius = 0.34f;
    float wheelWidth = 0.22f;
    float groundClearance = 0.19f;
    float hoodLength = 1.0f;
    float cabinLength = 1.7f;
    float cabinHeight = 0.60f;
    float trunkLength = 0.45f;
    bool hasSpoiler = false;
    bool isThreeWheeler = false;
    bool isSUV = false;
    float maxPowerKw = 75.0f;
    float maxTorqueNm = 160.0f;
    float maxSpeedKmh = 168.0f;
    float redlineRpm = 6400.0f;
    float brakeForceN = 10500.0f;
    float tireGrip = 1.08f;
    float driftFactor = 0.85f;
    float suspensionStiffness = 28000.0f;
    float suspensionDamping = 3800.0f;
    float downforceCoeff = 0.15f;
    float dragCoeff = 0.32f;
    float enginePitchBase = 52.0f;   // Hz fundamental at idle
    int engineCylinders = 4;
    float turboLevel = 0.0f;
    int defaultPaintIndex = 0;
    int defaultWheelIndex = 0;
    int unlockCost = 0;
    float fuelCapacityL = 42.0f;
};

struct PoiLandmark {
    int id = 0;
    const char* name = "";
    const char* district = "";
    Vec3 position{0, 0, 0};
    bool isPetrolStation = false;
    bool isParkingZone = false;
};

struct RenderStats {
    float fps = 0.0f;
    float frameMs = 0.0f;
    float physicsMs = 0.0f;
    int drawCalls = 0;
    int triangles = 0;
    int visibleBuildings = 0;
    int activeTraffic = 0;
    int activeParticles = 0;
    float renderScale = 1.0f;
};

// Lightweight snapshot read by Android UI/HUD every frame without string allocations
struct HudSnapshot {
    float speedKmh = 0.0f;
    float rpm = 900.0f;
    float redlineRpm = 6400.0f;
    int gear = 1;                  // -1 R, 0 N, 1..6
    float fuelPct = 1.0f;
    float damagePct = 0.0f;        // 0 = pristine, 1 = heavily dented
    float gripFactor = 1.0f;
    float steerAngle = 0.0f;
    bool isDrifting = false;
    bool headlightsOn = true;
    bool atPetrolStation = false;
    float timeOfDayHours = 10.5f;  // 0..24
    int weather = 0;
    int cameraMode = 0;
    int gameMode = 0;
    int graphicsPreset = 2;
    int targetFps = 60;
    bool arcadeHandling = false;
    int currentVehicleId = 0;
    int paintIndex = 0;
    int wheelIndex = 0;
    int credits = 0;
    int discoveredCount = 0;
    int totalLandmarks = 0;
    // Player world pos & heading for minimap & map
    float playerX = 0.0f;
    float playerY = 0.0f;
    float playerZ = 0.0f;
    float playerYaw = 0.0f;
    // Active mission state
    bool missionActive = false;
    bool missionCompleted = false;
    int missionCheckpoint = 0;
    int missionTotalCheckpoints = 0;
    float missionTimerSec = 0.0f;
    float missionBestSec = 0.0f;
    float missionTargetX = 0.0f;
    float missionTargetZ = 0.0f;
    float missionDistanceM = 0.0f;
    float parkingAccuracyPct = 0.0f;
    int lastReward = 0;
    // Nearby POI banner
    int nearbyPoiId = -1;
    // Real perf telemetry
    float fps = 0.0f;
    float frameMs = 0.0f;
    float renderScale = 1.0f;
    int drawCalls = 0;
    int triangles = 0;
    int activeTraffic = 0;
    // Audio state
    float audioEngineFreq = 55.0f;
    float audioThrottle = 0.0f;
    float audioTireSlip = 0.0f;
    float audioImpact = 0.0f;
    bool audioRain = false;
    float audioRainIntensity = 0.0f;
    bool audioHorn = false;
    bool audioGearShift = false;
};

} // namespace isd
