#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include <array>

namespace isd {

// -----------------------------------------------------------------------------
// Fundamental math types
// -----------------------------------------------------------------------------
struct Vec2 {
    float x = 0.0f, y = 0.0f;
};

struct Vec3 {
    float x = 0.0f, y = 0.0f, z = 0.0f;
};

struct Vec4 {
    float x = 0.0f, y = 0.0f, z = 0.0f, w = 1.0f;
};

struct Mat4 {
    // Column-major 4x4 matrix (OpenGL / Vulkan clip conventions handled at proj)
    float m[16] = {
        1, 0, 0, 0,
        0, 1, 0, 0,
        0, 0, 1, 0,
        0, 0, 0, 1
    };

    static Mat4 identity();
    static Mat4 translate(const Vec3& t);
    static Mat4 scale(const Vec3& s);
    static Mat4 rotateY(float rad);
    static Mat4 rotateX(float rad);
    static Mat4 rotateZ(float rad);
    static Mat4 trs(const Vec3& t, float yaw, float pitch, float roll, const Vec3& s);
    static Mat4 perspective(float fovYRad, float aspect, float zNear, float zFar, bool vulkanClip = false);
    static Mat4 ortho(float l, float r, float b, float t, float zNear, float zFar, bool vulkanClip = false);
    static Mat4 lookAt(const Vec3& eye, const Vec3& target, const Vec3& up);
    Mat4 operator*(const Mat4& o) const;
    Vec3 transformPoint(const Vec3& p) const;
    Vec3 transformDir(const Vec3& d) const;
};

struct AABB {
    Vec3 min{0, 0, 0};
    Vec3 max{0, 0, 0};
};

struct Plane {
    Vec3 n{0, 1, 0};
    float d = 0.0f;
};

struct Frustum {
    Plane planes[6];
    void setFromVP(const Mat4& vp);
    bool sphereVisible(const Vec3& center, float radius) const;
    bool aabbVisible(const AABB& box) const;
};

// -----------------------------------------------------------------------------
// Engine enumerations
// -----------------------------------------------------------------------------
enum class RenderBackend : int {
    Auto = 0,
    Vulkan = 1,
    OpenGLES = 2
};

enum class ActiveBackend : int {
    None = 0,
    Vulkan11 = 1,
    GLES31 = 2,
    GLES30 = 3
};

enum class GraphicsPreset : int {
    Low = 0,
    Medium = 1,
    High = 2,
    Ultra = 3
};

enum class WeatherType : int {
    Clear = 0,
    Cloudy = 1,
    LightRain = 2,
    HeavyRain = 3
};

enum class CameraMode : int {
    Chase = 0,
    Cockpit = 1,
    Hood = 2,
    Bumper = 3,
    Cinematic = 4,
    Garage = 5
};

enum class ControlLayout : int {
    SteeringWheel = 0,
    Buttons = 1,
    Tilt = 2
};

enum class GameMode : int {
    FreeRoam = 0,
    QuickRace = 1,
    StreetRace = 2,
    CircuitRace = 3,
    TimeTrial = 4,
    CheckpointRace = 5,
    AIChampionship = 6,
    DriftChallenge = 7,
    ParkingChallenge = 8,
    StuntParkour = 9,
    Garage = 10,
    Count = 11
};

enum class DistrictId : int {
    Residential = 0,
    CommercialMarket = 1,
    CityCentre = 2,
    Industrial = 3,
    Highway = 4,
    VillageOutskirts = 5,
    FlyoverDistrict = 6,
    RacingCircuit = 7,
    StuntArena = 8,
    Count = 9
};

enum class VehicleClass : int {
    AutoRickshaw = 0,
    Hatchback = 1,
    Sedan = 2,
    SUV = 3,
    LuxurySedan = 4,
    SportsCoupe = 5,
    Hypercar = 6,
    Motorcycle = 7,
    Scooter = 8,
    Bus = 9,
    Truck = 10
};

enum class DriveType : int {
    FWD = 0,
    RWD = 1,
    AWD = 2
};

enum class AIPersonality : int {
    Beginner = 0,
    Balanced = 1,
    Aggressive = 2,
    Professional = 3,
    Expert = 4
};

enum class RaceDifficulty : int {
    Easy = 0,    // Target win probability ~1:2
    Normal = 1,  // Target win probability ~1:5
    Hard = 2,    // Target win probability ~1:10
    Expert = 3   // Elite challenge
};

enum class IndicatorState : int {
    Off = 0,
    Left = 1,
    Right = 2,
    Hazard = 3
};

enum class TexId : int {
    White = 0,
    Asphalt = 1,
    AsphaltNormal = 2,
    AsphaltRough = 3,
    CircuitTarmac = 4,
    Footpath = 5,
    BuildingResidential = 6,
    BuildingMarket = 7,
    BuildingGlass = 8,
    BuildingIndustrial = 9,
    BuildingVillage = 10,
    GroundGrass = 11,
    GroundDirt = 12,
    MetalBrushed = 13,
    ShopSignChai = 14,
    ShopSignDhaba = 15,
    ShopSignMart = 16,
    ShopSignSweets = 17,
    ShopSignPetrol = 18,
    LicensePlate = 19,
    CheckerKerb = 20,
    EmissiveWindows = 21,
    TireTread = 22,
    StuntGrid = 23,
    Count = 24
};

// -----------------------------------------------------------------------------
// Graphics & Performance
// -----------------------------------------------------------------------------
struct GraphicsSettings {
    GraphicsPreset preset = GraphicsPreset::High;
    RenderBackend preferredBackend = RenderBackend::Auto;
    int shadowQuality = 2;       // 0=Off, 1=Low(512), 2=Med(1024), 3=High(2048)
    int reflectionQuality = 2;   // 0=SkyOnly, 1=Cubemap, 2=Cube+Mirror, 3=Cube+Mirror+SSR
    int textureQuality = 2;      // 0=Low(128), 1=Med(256), 2=High(512)
    int particleQuality = 2;     // 0=Low, 1=Med, 2=High, 3=Ultra
    float drawDistance = 420.0f; // meters
    bool antiAliasing = true;    // FXAA
    float resolutionScale = 1.0f;// 0.5 .. 1.0
    int targetFps = 60;          // 30 / 60 / 90 / 120
    bool dynamicScaling = true;
    bool enableBloom = true;
    bool enableAO = true;
    bool enableRTX = true; // RTX-style SSR, god rays, clearcoat sparkle, lens flare
};

struct GpuInfo {
    std::string apiName = "Uninitialized";
    std::string deviceName = "Unknown GPU";
    std::string driverVersion = "0";
    uint32_t vendorId = 0;
    uint32_t deviceType = 0;
    uint64_t deviceMemoryMB = 0;
    bool vulkanSupported = false;
    bool rtHwSupported = false;
    bool gles31Supported = false;
    ActiveBackend activeBackend = ActiveBackend::None;
    std::string fallbackReason;
};

struct RenderStats {
    float frameTimeMs = 16.6f;
    float fps = 60.0f;
    int drawCalls = 0;
    int triangles = 0;
    int visibleTraffic = 0;
    int visiblePedestrians = 0;
    int activeParticles = 0;
    int cubemapUpdates = 0;
    bool mirrorRendered = false;
    ActiveBackend backend = ActiveBackend::None;
    uint64_t gpuMemoryBytes = 0;
    float dynamicResScale = 1.0f;
};

// -----------------------------------------------------------------------------
// Vehicle specification, upgrades & live state
// -----------------------------------------------------------------------------
struct VehicleUpgrades {
    int engine = 0;      // 0..5
    int brakes = 0;      // 0..5
    int suspension = 0;  // 0..5
    int handling = 0;    // 0..5
    int nitro = 0;       // 0..5
};

struct VehicleSpec {
    int id = 0;
    std::string name;
    std::string category;
    VehicleClass vClass = VehicleClass::Hatchback;
    DriveType driveType = DriveType::FWD;
    int unlockCost = 0; // 0 for starter vehicles, 1000-coin increments for unlockable cars

    // Dimensions (meters)
    float length = 4.0f;
    float width = 1.75f;
    float height = 1.48f;
    float groundClearance = 0.16f;
    float wheelbase = 2.55f;
    float trackWidth = 1.52f;
    float wheelRadius = 0.32f;
    float wheelWidth = 0.22f;
    int wheelCount = 4; // 3 for auto, 2 for bike/scooter, 4 for cars/bus/truck

    // Physics
    float massKg = 1150.0f;
    float cogHeight = 0.52f;
    float maxTorqueNm = 200.0f;
    float peakRpm = 5800.0f;
    float redlineRpm = 6800.0f;
    float idleRpm = 850.0f;
    float maxSpeedKmh = 165.0f;
    float brakeForceN = 9500.0f;
    float dragCoeff = 0.33f;
    float frontalArea = 2.15f;
    float suspensionRest = 0.28f;
    float suspensionStiffness = 38000.0f;
    float suspensionDamping = 4200.0f;
    float tireGrip = 1.15f;
    float lateralGrip = 1.25f;
    float driftStability = 0.7f;
    float steerMaxRad = 0.58f;
    float steerSpeed = 3.2f;
    float gearRatios[7] = { -3.2f, 3.45f, 2.05f, 1.38f, 1.00f, 0.78f, 0.62f }; // 0=Rev, 1..6=Fwd
    float finalDrive = 3.9f;
    int numGears = 5;
    float fuelCapacityL = 45.0f;
    float nitroPower = 1.45f;
    float nitroCapacity = 100.0f;
    float nitroDrainRate = 28.0f;
    float nitroRechargeRate = 8.0f;
    bool rightHandDrive = true;

    // UI rating previews (0..100 baseline)
    float statTopSpeed = 50.0f;
    float statAccel = 50.0f;
    float statHandling = 50.0f;
    float statBraking = 50.0f;
    float statGrip = 50.0f;
};

struct PaintSpec {
    std::string name;
    Vec4 color;
    float metallic;
    float roughness;
    float clearcoat;
};

struct WheelSpec {
    std::string name;
    Vec4 color;
    float metallic;
    float roughness;
    int spokes;
};

struct InputState {
    float throttle = 0.0f;       // 0..1
    float brake = 0.0f;          // 0..1
    float steer = 0.0f;          // -1 (left) .. +1 (right)
    bool handbrake = false;
    bool reverse = false;        // Reverse pedal / button hold
    bool nitro = false;
    bool horn = false;
    bool manualGearMode = false;
    int gearShiftRequest = 0;    // -1 down, +1 up (edge)
    bool toggleHeadlights = false;
    int indicatorToggle = 0;     // 0=none, 1=left, 2=right, 3=hazard
    bool toggleEngine = false;
};

struct WheelState {
    float compression = 0.0f;    // 0..1
    float restCompression = 0.35f;
    float steerAngle = 0.0f;     // rad
    float spinAngle = 0.0f;      // rad
    float angularVel = 0.0f;     // rad/s
    float slipRatio = 0.0f;      // longitudinal slip
    float slipAngle = 0.0f;      // rad lateral slip
    float loadN = 0.0f;          // vertical tire normal load
    bool grounded = true;
    Vec3 contactPoint{0, 0, 0};
};

struct VehicleState {
    Vec3 pos{0, 0, 0};
    Vec3 vel{0, 0, 0};
    float yaw = 0.0f;            // rad, 0 = +Z
    float pitch = 0.0f;          // rad (weight transfer / slopes / jump)
    float roll = 0.0f;           // rad (cornering body roll)
    float yawVel = 0.0f;
    float pitchVel = 0.0f;
    float rollVel = 0.0f;

    float speedMs = 0.0f;
    float speedKmh = 0.0f;
    float forwardSpeed = 0.0f;
    float lateralSpeed = 0.0f;

    float steerAngle = 0.0f;
    float rpm = 850.0f;
    int gear = 1;                // -1=R, 0=N, 1..6=Fwd
    float shiftTimer = 0.0f;
    bool engineOn = true;

    float nitro = 100.0f;
    bool nitroActive = false;
    float fuel = 100.0f;         // 0..100 %
    float health = 100.0f;       // 0..100 %

    bool headlightsOn = true;
    bool braking = false;
    bool reversing = false;
    bool handbrakeOn = false;
    bool drifting = false;
    bool airborne = false;
    float airTime = 0.0f;
    float driftAngleDeg = 0.0f;
    float lastImpactStrength = 0.0f;
    bool hornOn = false;
    IndicatorState indicators = IndicatorState::Off;
    float indicatorBlinkTimer = 0.0f;
    bool indicatorLit = false;

    WheelState wheels[4];
    float groundY = 0.0f;
    float surfaceGrip = 1.0f;
    float surfaceRoughness = 0.0f; // dust/dirt factor
    int distId = 0;

    // Telemetry
    float totalDistanceM = 0.0f;
    float driftScore = 0.0f;
    float driftCombo = 1.0f;
    float driftBankTimer = 0.0f;
    float bestDrift = 0.0f;
    float stuntScore = 0.0f;
    float lastJumpDistM = 0.0f;
};

struct PoiLandmark {
    std::string name;
    DistrictId district = DistrictId::CityCentre;
    Vec3 pos{0, 0, 0};
    float radius = 25.0f;
    int kind = 0; // 0=district, 1=petrol, 2=parking, 3=circuit, 4=stunt, 5=market
};

struct Particle {
    Vec3 pos{0, 0, 0};
    Vec3 vel{0, 0, 0};
    Vec4 color{1, 1, 1, 1};
    float size = 0.5f;
    float growth = 1.0f;
    float life = 0.0f;
    float maxLife = 1.0f;
    int kind = 0; // 0=tireSmoke, 1=dust, 2=exhaust, 3=spark, 4=rain, 5=nitroFlame
};

} // namespace isd
