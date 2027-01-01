#include "GameEngine.h"
#include "Math3D.h"
#include <cmath>
#include <algorithm>

namespace isd {

EnvLighting computeEnvironmentLighting(float timeOfDayHours, WeatherType weather) {
    EnvLighting e;
    float h = std::fmod(std::max(0.0f, timeOfDayHours), 24.0f);
    // Sun arc: rises 6:00, zenith 12:30, sets 19:00
    float sunAngle = ((h - 6.0f) / 13.0f) * kPi;
    float elev = std::sin(sunAngle);
    float az = (h / 24.0f) * kTwoPi;
    e.sunDir = norm3({std::cos(az) * 0.65f, std::max(0.08f, elev), std::sin(az) * 0.65f});
    if (elev < 0.0f) {
        // Moonlight direction at night
        e.sunDir = norm3({-0.4f, 0.55f, 0.6f});
    }

    e.nightFactor = clampf(1.0f - smoothstepf(-0.08f, 0.25f, elev), 0.0f, 1.0f);
    float duskFactor = clampf(1.0f - std::fabs(elev - 0.12f) / 0.22f, 0.0f, 1.0f) * (1.0f - e.nightFactor * 0.5f);

    // Rich sunlit / golden-hour / monsoon / night sky palettes
    Vec3 dayZen{0.14f, 0.39f, 0.80f}, dayHor{0.68f, 0.81f, 0.94f};
    Vec3 duskZen{0.20f, 0.22f, 0.48f}, duskHor{0.96f, 0.56f, 0.28f};
    Vec3 nightZen{0.02f, 0.04f, 0.11f}, nightHor{0.08f, 0.11f, 0.22f};

    e.skyZenith = lerp3(lerp3(dayZen, duskZen, duskFactor), nightZen, e.nightFactor);
    e.skyHorizon = lerp3(lerp3(dayHor, duskHor, duskFactor), nightHor, e.nightFactor);
    e.sunColor = lerp3(lerp3({1.0f, 0.97f, 0.90f}, {1.0f, 0.64f, 0.34f}, duskFactor), {0.36f, 0.48f, 0.72f}, e.nightFactor);
    e.sunIntensity = lerpf(lerpf(2.8f, 2.2f, duskFactor), 0.45f, e.nightFactor);
    e.groundAmbient = lerp3({0.28f, 0.26f, 0.22f}, {0.06f, 0.07f, 0.12f}, e.nightFactor);
    e.fogColor = e.skyHorizon;
    e.fogDensity = 0.0012f;
    e.cloudCover = 0.22f;
    e.wetness = 0.0f;
    e.rainIntensity = 0.0f;
    e.exposure = lerpf(1.06f, 1.28f, e.nightFactor);

    if (weather == WeatherType::Cloudy) {
        e.cloudCover = 0.72f;
        e.sunIntensity *= 0.62f;
        e.skyZenith = lerp3(e.skyZenith, {0.38f, 0.42f, 0.48f}, 0.55f);
        e.skyHorizon = lerp3(e.skyHorizon, {0.58f, 0.62f, 0.66f}, 0.55f);
        e.fogColor = e.skyHorizon;
        e.fogDensity = 0.0018f;
    } else if (weather == WeatherType::LightRain) {
        e.cloudCover = 0.85f;
        e.wetness = 0.62f;
        e.rainIntensity = 0.55f;
        e.sunIntensity *= 0.48f;
        float nf = 1.0f - e.nightFactor * 0.78f;
        e.skyZenith = lerp3(e.skyZenith, Vec3{0.22f, 0.26f, 0.34f} * nf, 0.68f);
        e.skyHorizon = lerp3(e.skyHorizon, Vec3{0.42f, 0.48f, 0.54f} * nf, 0.68f);
        e.fogColor = e.skyHorizon;
        e.fogDensity = 0.0026f;
    } else if (weather == WeatherType::HeavyRain) {
        e.cloudCover = 0.96f;
        e.wetness = 0.96f;
        e.rainIntensity = 1.0f;
        e.sunIntensity *= 0.36f;
        float nf = 1.0f - e.nightFactor * 0.82f;
        e.skyZenith = lerp3(e.skyZenith, Vec3{0.12f, 0.16f, 0.24f} * nf, 0.78f);
        e.skyHorizon = lerp3(e.skyHorizon, Vec3{0.24f, 0.30f, 0.38f} * nf, 0.78f);
        e.fogColor = e.skyHorizon;
        e.fogDensity = 0.0036f;
    }
    return e;
}

GameEngine::GameEngine() {
    particles_.resize(320);
    for (auto& p : particles_) p.life = 0.0f;
}

GameEngine::~GameEngine() {
    shutdown();
}

bool GameEngine::init(int width, int height, const GraphicsSettings& settings, std::unique_ptr<IRenderer> renderer) {
    viewW_ = std::max(1, width);
    viewH_ = std::max(1, height);
    settings_ = settings;

    world_.build();
    livingAI_.init(world_);

    // Build shared vehicle model catalog for traffic & AI racers
    const auto& cat = getVehicleCatalog();
    catalogModels_.clear();
    catalogModels_.reserve(cat.size());
    for (const auto& spec : cat) {
        catalogModels_.push_back(buildVehicleCpuModel(spec, 0));
    }

    playerSpec_ = applyUpgrades(getVehicleSpec(vehicleId_), economy_.upgrades[vehicleId_]);
    rebuildPlayerModel();
    gameplay_.startMode(GameMode::FreeRoam, RaceDifficulty::Normal, vehicleId_, playerState_, playerSpec_, world_, aiRacing_);
    camera_.reset(playerState_);

    renderer_ = std::move(renderer);
    if (renderer_) {
        if (!renderer_->init(viewW_, viewH_, settings_)) {
            fallbackGpuInfo_ = renderer_->gpuInfo();
            renderer_.reset();
            return false;
        }
        renderer_->uploadWorld(world_);
        renderer_->rebuildPlayerModel(playerModel_);
    }
    return true;
}

void GameEngine::setRenderer(std::unique_ptr<IRenderer> renderer, int width, int height) {
    if (renderer_) renderer_->shutdown();
    renderer_ = std::move(renderer);
    viewW_ = std::max(1, width);
    viewH_ = std::max(1, height);
    if (renderer_ && renderer_->init(viewW_, viewH_, settings_)) {
        renderer_->uploadWorld(world_);
        renderer_->rebuildPlayerModel(playerModel_);
    }
}

void GameEngine::resize(int width, int height) {
    viewW_ = std::max(1, width);
    viewH_ = std::max(1, height);
    if (renderer_) renderer_->resize(viewW_, viewH_);
}

void GameEngine::shutdown() {
    if (renderer_) {
        renderer_->shutdown();
        renderer_.reset();
    }
}

void GameEngine::rebuildPlayerModel() {
    playerSpec_ = applyUpgrades(getVehicleSpec(vehicleId_), economy_.upgrades[vehicleId_]);
    playerModel_ = buildVehicleCpuModel(playerSpec_, wheelIdx_);
    if (renderer_) renderer_->rebuildPlayerModel(playerModel_);
}

void GameEngine::setInput(const InputState& in) {
    if (in.toggleHeadlights) pendingToggleHL_ = true;
    if (in.toggleEngine) pendingToggleEngine_ = true;
    if (in.indicatorToggle != 0) pendingIndicator_ = in.indicatorToggle;
    if (in.gearShiftRequest != 0) pendingGearShift_ = in.gearShiftRequest;
    pendingInput_.throttle = in.throttle;
    pendingInput_.brake = in.brake;
    pendingInput_.steer = in.steer;
    pendingInput_.handbrake = in.handbrake;
    pendingInput_.reverse = in.reverse;
    pendingInput_.nitro = in.nitro;
    pendingInput_.horn = in.horn;
    pendingInput_.manualGearMode = in.manualGearMode;
}

void GameEngine::cycleCamera() { camera_.cycleMode(); }
void GameEngine::setCameraMode(CameraMode m) { camera_.setMode(m); }
void GameEngine::setCameraOrbitDelta(float dyaw, float dpitch, float dzoom) { camera_.setOrbitDelta(dyaw, dpitch, dzoom); }
void GameEngine::resetCameraOrbit() { camera_.resetOrbit(); }
void GameEngine::setCameraSensitivity(float s) { camera_.setSensitivity(s); }
void GameEngine::setCameraDistance(float d) { camera_.setDistanceScale(d); }

void GameEngine::setGameMode(GameMode mode) {
    gameplay_.startMode(mode, gameplay_.difficulty(), vehicleId_, playerState_, playerSpec_, world_, aiRacing_);
    camera_.reset(playerState_);
}

void GameEngine::setDifficulty(RaceDifficulty diff) {
    gameplay_.startMode(gameplay_.mode(), diff, vehicleId_, playerState_, playerSpec_, world_, aiRacing_);
}

void GameEngine::setVehicle(int catalogId) {
    int maxId = int(getVehicleCatalog().size()) - 1;
    catalogId = std::clamp(catalogId, 0, maxId);
    vehicleId_ = catalogId;
    rebuildPlayerModel();
    playerState_.nitro = playerSpec_.nitroCapacity;
}

bool GameEngine::purchaseVehicle(int catalogId) {
    const auto& spec = getVehicleSpec(catalogId);
    if (economy_.purchaseVehicle(catalogId, spec.unlockCost)) {
        setVehicle(catalogId);
        return true;
    }
    return false;
}

bool GameEngine::upgradeVehicle(int catalogId, int slot) {
    if (!economy_.isVehicleUnlocked(catalogId)) return false;
    const auto& u = economy_.upgrades[catalogId];
    int lvl = (slot == 0) ? u.engine : (slot == 1 ? u.brakes : (slot == 2 ? u.suspension : (slot == 3 ? u.handling : u.nitro)));
    int cost = getUpgradeCost(lvl);
    if (economy_.upgradeVehicle(catalogId, slot, cost)) {
        if (catalogId == vehicleId_) rebuildPlayerModel();
        return true;
    }
    return false;
}

void GameEngine::setPaintIndex(int idx) {
    paintIdx_ = std::clamp(idx, 0, int(getPaintCatalog().size()) - 1);
}

void GameEngine::setWheelIndex(int idx) {
    wheelIdx_ = std::clamp(idx, 0, int(getWheelCatalog().size()) - 1);
    rebuildWheelCpuMeshes(playerModel_, playerSpec_, wheelIdx_);
    if (renderer_) renderer_->rebuildPlayerModel(playerModel_);
}

void GameEngine::setWeather(WeatherType w) { weather_ = w; }
void GameEngine::setTimeOfDay(float hours) { timeOfDayHours_ = std::fmod(std::max(0.0f, hours), 24.0f); }
void GameEngine::setAutoTimeCycle(bool enable) { autoTimeCycle_ = enable; }
void GameEngine::setGraphicsSettings(const GraphicsSettings& s) {
    settings_ = s;
    if (renderer_) renderer_->applySettings(settings_);
}
void GameEngine::setArcadeHandling(bool arcade) { arcadeHandling_ = arcade; }
void GameEngine::setPaused(bool p) { paused_ = p; }
void GameEngine::setMenuActive(bool inMenu) { menuActive_ = inMenu; }
void GameEngine::refuelAndRepair() { playerState_.fuel = 100.0f; playerState_.health = 100.0f; playerState_.nitro = playerSpec_.nitroCapacity; }
void GameEngine::respawnOnRoad() {
    playerState_.pos.y = world_.getGroundHeight(playerState_.pos.x, playerState_.pos.z, playerState_.pos.y) + 0.1f;
    playerState_.vel = {0, 0, 0};
    playerState_.pitch = 0; playerState_.roll = 0;
    playerState_.airborne = false;
    playerState_.health = std::max(playerState_.health, 50.0f);
}
void GameEngine::setGpsTarget(float x, float z, const std::string& label) { gameplay_.setGpsTarget({x, 0, z}, label); }
void GameEngine::clearGpsTarget() { gameplay_.clearGpsTarget(); }
void GameEngine::setAudioVolumes(float master, float engine, float env, float traffic, float music, float effects, bool muted) {
    audio_.setVolumes(master, engine, env, traffic, music, effects, muted);
}
void GameEngine::renderAudio(int16_t* outStereo, int frames, int sampleRate) {
    audio_.renderSamples(outStereo, frames, sampleRate);
}

void GameEngine::applySaveState(int coins, uint32_t unlockedMask, const VehicleUpgrades* upgrades,
                                int vehicleId, int paintIdx, int wheelIdx,
                                uint32_t discoveredMask, float bestTT, float bestCP, float bestDrift) {
    economy_.coins = std::max(0, coins);
    economy_.unlockedVehiclesMask = unlockedMask | 0x3u; // Starter cars always owned
    if (upgrades) {
        for (int i = 0; i < 12; ++i) economy_.upgrades[i] = upgrades[i];
    }
    paintIdx_ = std::clamp(paintIdx, 0, int(getPaintCatalog().size()) - 1);
    wheelIdx_ = std::clamp(wheelIdx, 0, int(getWheelCatalog().size()) - 1);
    int vId = std::clamp(vehicleId, 0, int(getVehicleCatalog().size()) - 1);
    if (economy_.isVehicleUnlocked(vId)) vehicleId_ = vId;
    gameplay_.setSavedProgress(discoveredMask, bestTT, bestCP, bestDrift);
    rebuildPlayerModel();
}

void GameEngine::emitParticle(const Particle& p) {
    int maxP = (settings_.particleQuality == 0) ? 70 : (settings_.particleQuality == 1 ? 150 : (settings_.particleQuality == 2 ? 240 : 320));
    if (maxP <= 0) return;
    particleCursor_ = (particleCursor_ + 1) % maxP;
    particles_[particleCursor_] = p;
}

void GameEngine::updateParticles(float dt) {
    auto rnd = [&]() -> float {
        rng_ ^= rng_ << 13; rng_ ^= rng_ >> 17; rng_ ^= rng_ << 5;
        return float(rng_ & 0xFFFFu) / 65535.0f;
    };
    Vec3 fwd = forwardFromYaw(playerState_.yaw);
    Vec3 rgt = rightFromYaw(playerState_.yaw);

    // 1. Tire smoke / drifting smoke + dust on dirt roads
    if ((playerState_.drifting || playerState_.handbrakeOn || (playerState_.braking && playerState_.speedKmh > 40.0f)) && !playerState_.airborne) {
        for (int i = 2; i < 4; ++i) {
            Particle p;
            p.pos = playerState_.wheels[i].contactPoint + Vec3{(rnd() - 0.5f) * 0.25f, 0.14f, (rnd() - 0.5f) * 0.25f};
            p.vel = {(rnd() - 0.5f) * 1.4f, 0.9f + rnd() * 1.2f, (rnd() - 0.5f) * 1.4f};
            p.color = {0.88f, 0.88f, 0.90f, 0.62f};
            p.size = 0.42f + rnd() * 0.3f;
            p.growth = 1.75f;
            p.life = p.maxLife = 0.75f + rnd() * 0.45f;
            p.kind = 0;
            emitParticle(p);
        }
    }
    if (playerState_.surfaceRoughness > 0.3f && playerState_.speedKmh > 14.0f && !playerState_.airborne) {
        Particle p;
        p.pos = playerState_.pos - fwd * (playerSpec_.length * 0.42f) + rgt * ((rnd() - 0.5f) * playerSpec_.width) + Vec3{0, 0.16f, 0};
        p.vel = {(rnd() - 0.5f) * 2.0f, 0.8f + rnd() * 0.9f, (rnd() - 0.5f) * 2.0f};
        p.color = {0.72f, 0.56f, 0.38f, 0.48f};
        p.size = 0.45f; p.growth = 2.0f;
        p.life = p.maxLife = 0.65f + rnd() * 0.35f;
        p.kind = 1;
        emitParticle(p);
    }

    // 2. Exhaust puffs & vivid nitro flame jets!
    if (playerState_.engineOn && (playerState_.nitroActive || (pendingInput_.throttle > 0.6f && rnd() > 0.65f))) {
        for (int e = 0; e < playerModel_.exhaustCount; ++e) {
            Vec3 ep = playerState_.pos + rgt * playerModel_.exhaustPos[e].x + Vec3{0, playerModel_.exhaustPos[e].y, 0} + fwd * playerModel_.exhaustPos[e].z;
            Particle p;
            p.pos = ep;
            p.vel = fwd * -3.5f + Vec3{(rnd() - 0.5f) * 0.5f, 0.2f + rnd() * 0.4f, (rnd() - 0.5f) * 0.5f};
            if (playerState_.nitroActive) {
                p.color = {0.20f, 0.72f, 1.0f, 0.95f};
                p.size = 0.28f; p.growth = 0.4f;
                p.life = p.maxLife = 0.16f;
                p.kind = 5;
            } else {
                p.color = {0.65f, 0.66f, 0.70f, 0.26f};
                p.size = 0.18f; p.growth = 0.95f;
                p.life = p.maxLife = 0.42f;
                p.kind = 2;
            }
            emitParticle(p);
        }
    }

    // 3. Collision sparks
    if (playerState_.lastImpactStrength > 0.25f) {
        for (int s = 0; s < 3; ++s) {
            Particle p;
            p.pos = playerState_.pos + fwd * (playerSpec_.length * 0.45f) + Vec3{0, 0.55f, 0};
            p.vel = {(rnd() - 0.5f) * 8.0f, 2.5f + rnd() * 4.0f, (rnd() - 0.5f) * 8.0f};
            p.color = {1.0f, 0.74f, 0.20f, 1.0f};
            p.size = 0.12f; p.growth = -0.1f;
            p.life = p.maxLife = 0.35f;
            p.kind = 3;
            emitParticle(p);
        }
    }

    // 4. Rain particles around camera
    if (weather_ == WeatherType::LightRain || weather_ == WeatherType::HeavyRain) {
        int drops = (weather_ == WeatherType::HeavyRain) ? 6 : 3;
        for (int d = 0; d < drops; ++d) {
            Particle p;
            p.pos = camera_.eye() + Vec3{(rnd() - 0.5f) * 28.0f, 8.0f + rnd() * 6.0f, (rnd() - 0.5f) * 28.0f};
            p.vel = {-1.2f, -22.0f, 0.8f};
            p.color = {0.78f, 0.86f, 0.96f, 0.45f};
            p.size = 0.08f; p.growth = 0.0f;
            p.life = p.maxLife = 0.55f;
            p.kind = 4;
            emitParticle(p);
        }
    }

    // Step existing particles
    for (auto& p : particles_) {
        if (p.life <= 0.0f) continue;
        p.life -= dt;
        p.pos += p.vel * dt;
        p.size = std::max(0.02f, p.size + p.growth * dt);
        if (p.kind == 3) p.vel.y -= 14.0f * dt;
    }
}

void GameEngine::stepSimulation(float dt) {
    dt = clampf(dt, 0.001f, 0.05f);
    elapsedSec_ += dt;

    if (paused_) return;
    if (autoTimeCycle_) {
        timeOfDayHours_ = std::fmod(timeOfDayHours_ + dt * 0.08f, 24.0f);
    }

    world_.update(dt);

    // Apply edge toggles once per frame
    InputState frameIn = pendingInput_;
    if (gameplay_.mode() == GameMode::Garage || menuActive_) {
        frameIn.throttle = 0.0f; frameIn.brake = 0.0f; frameIn.steer = 0.0f;
        frameIn.handbrake = true; frameIn.nitro = false; frameIn.horn = false;
    }
    if (gameplay_.raceCountdownActive()) {
        frameIn.throttle = 0.0f; frameIn.brake = 1.0f; frameIn.nitro = false;
    }
    frameIn.toggleHeadlights = pendingToggleHL_; pendingToggleHL_ = false;
    frameIn.toggleEngine = pendingToggleEngine_; pendingToggleEngine_ = false;
    frameIn.indicatorToggle = pendingIndicator_; pendingIndicator_ = 0;
    frameIn.gearShiftRequest = pendingGearShift_; pendingGearShift_ = 0;

    // Fixed-timestep physics substeps for rock-solid suspension stability!
    simAccum_ += dt;
    constexpr float kSubDt = 1.0f / 60.0f;
    bool firstSub = true;
    int subSteps = 0;
    while (simAccum_ >= kSubDt && subSteps < 4) {
        InputState stepIn = frameIn;
        if (!firstSub) {
            stepIn.toggleHeadlights = false;
            stepIn.toggleEngine = false;
            stepIn.indicatorToggle = 0;
            stepIn.gearShiftRequest = 0;
        }
        VehiclePhysics::step(playerState_, playerSpec_, stepIn, world_, weather_, arcadeHandling_, kSubDt);
        firstSub = false;
        simAccum_ -= kSubDt;
        subSteps++;
    }

    // Living City traffic & pedestrians
    Vec3 trafficPush{0, 0, 0};
    float trafficImpact = 0.0f;
    bool activeTraffic = (gameplay_.mode() != GameMode::Garage && gameplay_.mode() != GameMode::CircuitRace && gameplay_.mode() != GameMode::AIChampionship && gameplay_.mode() != GameMode::TimeTrial);
    livingAI_.update(dt, world_, playerState_.pos, playerSpec_.width * 0.52f, playerState_.hornOn, activeTraffic, trafficPush, trafficImpact);
    if (trafficImpact > 0.1f) {
        VehiclePhysics::applyExternalCollision(playerState_, playerSpec_, trafficPush, trafficImpact);
    }

    // AI Racing opponents
    int pPos = 1;
    aiRacing_.update(dt, world_, weather_, gameplay_.elapsedSec(), !gameplay_.raceCountdownActive() && !menuActive_, playerState_, playerSpec_, pPos);
    gameplay_.setPositionFromAI(pPos);

    // Gameplay objectives & economy rewards
    gameplay_.update(dt, playerState_, world_, aiRacing_, economy_);

    // Update particles & camera
    updateParticles(dt);
    camera_.update(dt, playerState_, playerSpec_, playerModel_, world_, gameplay_.mode(), elapsedSec_);

    // Audio synthesis feed (silent while on main menu!)
    float nearestTraffic = 999.0f;
    for (const auto& t : livingAI_.traffic()) {
        float d = distXZ(playerState_.pos, t.pos);
        if (d < nearestTraffic) nearestTraffic = d;
    }
    float trafficProx = clampf(1.0f - nearestTraffic / 40.0f, 0.0f, 1.0f);
    audio_.updateState(playerState_.rpm, playerSpec_.redlineRpm, playerState_.speedMs, pendingInput_.throttle,
                       playerState_.engineOn, playerState_.braking, playerState_.drifting,
                       playerState_.nitroActive, playerState_.hornOn, playerState_.gear,
                       playerState_.lastImpactStrength, trafficProx,
                       weather_ == WeatherType::LightRain || weather_ == WeatherType::HeavyRain,
                       menuActive_ || paused_ || gameplay_.mode() == GameMode::Garage,
                       playerSpec_.vClass);
}

void GameEngine::stepAndRender(float dt) {
    stepSimulation(dt);
    if (renderer_) {
        FrameRenderInput fri;
        fri.world = &world_;
        fri.livingAI = &livingAI_;
        fri.aiRacing = &aiRacing_;
        fri.playerState = &playerState_;
        fri.playerSpec = &playerSpec_;
        fri.playerModel = &playerModel_;
        fri.catalogModels = &catalogModels_;
        fri.camera = &camera_;
        fri.gameplay = &gameplay_;
        fri.particles = &particles_;
        fri.paintIndex = paintIdx_;
        fri.timeOfDayHours = timeOfDayHours_;
        fri.weather = weather_;
        fri.elapsedSec = elapsedSec_;
        fri.settings = &settings_;
        renderer_->renderFrame(fri, renderStats_);
    }
}

const GpuInfo& GameEngine::gpuInfo() const {
    if (renderer_) return renderer_->gpuInfo();
    return fallbackGpuInfo_;
}

std::vector<float> GameEngine::getHudSnapshot() const {
    float gpsDist = gameplay_.hasGps() ? distXZ(playerState_.pos, gameplay_.gpsTarget()) : -1.0f;
    return {
        playerState_.speedKmh,                       // 0
        playerState_.rpm,                            // 1
        playerSpec_.redlineRpm,                      // 2
        float(playerState_.gear),                    // 3 (-1=R, 0=N, 1..6)
        playerState_.nitro,                          // 4
        playerSpec_.nitroCapacity,                   // 5
        playerState_.fuel,                           // 6
        playerState_.health,                         // 7
        float(gameplay_.playerPosition()),           // 8
        float(aiRacing_.isActive() ? aiRacing_.racers().size() + 1 : 1), // 9
        float(gameplay_.currentLap()),               // 10
        float(gameplay_.totalLaps()),                // 11
        float(gameplay_.checkpointIdx()),            // 12
        float(gameplay_.checkpointTotal()),          // 13
        gameplay_.elapsedSec(),                      // 14
        gameplay_.countdownSec(),                    // 15
        playerState_.driftScore,                     // 16
        playerState_.driftCombo,                     // 17
        playerState_.stuntScore,                     // 18
        playerState_.drifting ? 1.0f : 0.0f,         // 19
        playerState_.headlightsOn ? 1.0f : 0.0f,     // 20
        playerState_.engineOn ? 1.0f : 0.0f,         // 21
        float(playerState_.indicators),              // 22
        playerState_.indicatorLit ? 1.0f : 0.0f,     // 23
        float(economy_.coins),                       // 24
        float(gameplay_.discoveredCount()),          // 25
        float(world_.pois().size()),                 // 26
        float(playerState_.distId),                  // 27
        playerState_.pos.x,                          // 28
        playerState_.pos.z,                          // 29
        playerState_.yaw,                            // 30
        gpsDist,                                     // 31
        gameplay_.hasGps() ? gameplay_.gpsTarget().x : 0.0f, // 32
        gameplay_.hasGps() ? gameplay_.gpsTarget().z : 0.0f, // 33
        gameplay_.isFinished() ? 1.0f : 0.0f,        // 34
        float(gameplay_.lastResult().coinsAwarded),  // 35
        float(gameplay_.lastResult().position),      // 36
        float(camera_.mode()),                       // 37
        playerState_.steerAngle / std::max(0.1f, playerSpec_.steerMaxRad), // 38
        float(world_.getSignalPhase(true)),          // 39
        playerSpec_.statTopSpeed,                    // 40
        playerSpec_.statAccel,                       // 41
        playerSpec_.statHandling,                    // 42
        playerSpec_.statBraking,                     // 43
        playerSpec_.statGrip,                        // 44
        float(gameplay_.mode()),                     // 45
        gameplay_.lastResult().duplicateBlocked ? 1.0f : 0.0f, // 46
        float(economy_.championshipPoints),          // 47
        float(economy_.championshipRound + 1)        // 48
    };
}

std::vector<float> GameEngine::getPerfStats() const {
    return {
        renderStats_.fps,
        renderStats_.frameTimeMs,
        float(renderStats_.drawCalls),
        float(renderStats_.triangles),
        float(renderStats_.visibleTraffic),
        float(renderStats_.visiblePedestrians),
        float(renderStats_.activeParticles),
        float(renderStats_.backend),
        float(renderStats_.gpuMemoryBytes / (1024 * 1024)),
        renderStats_.dynamicResScale,
        renderStats_.mirrorRendered ? 1.0f : 0.0f,
        float(renderStats_.cubemapUpdates)
    };
}

std::vector<float> GameEngine::getBestTimes() const {
    return {gameplay_.bestTimeTrial(), gameplay_.bestCheckpoint(), gameplay_.bestDriftScore()};
}

std::vector<float> GameEngine::getMinimapEntities() const {
    std::vector<float> out;
    out.reserve(160);
    for (const auto& t : livingAI_.traffic()) {
        if (distXZ(t.pos, playerState_.pos) < 180.0f) {
            out.push_back(t.pos.x); out.push_back(t.pos.z); out.push_back(0.0f);
        }
    }
    for (const auto& r : aiRacing_.racers()) {
        out.push_back(r.state.pos.x); out.push_back(r.state.pos.z); out.push_back(1.0f);
    }
    if (gameplay_.hasObjectiveMarker()) {
        out.push_back(gameplay_.objectiveMarkerPos().x);
        out.push_back(gameplay_.objectiveMarkerPos().z);
        out.push_back(2.0f);
    }
    if (gameplay_.hasGps()) {
        out.push_back(gameplay_.gpsTarget().x);
        out.push_back(gameplay_.gpsTarget().z);
        out.push_back(3.0f);
    }
    return out;
}

std::vector<int> GameEngine::getUpgradesArray(int vehicleId) const {
    vehicleId = std::clamp(vehicleId, 0, 11);
    const auto& u = economy_.upgrades[vehicleId];
    return {u.engine, u.brakes, u.suspension, u.handling, u.nitro};
}

} // namespace isd
