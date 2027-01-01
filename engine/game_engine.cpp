#include "game_engine.hpp"
#include "vehicle/vehicle_catalog.hpp"
#include <chrono>
#include <cmath>

namespace isd {

bool GameEngine::init(int width, int height, GraphicsPreset initialPreset) {
    width_ = std::max(320, width);
    height_ = std::max(180, height);
    preset_ = initialPreset;

    if (!renderer_.init(width_, height_, preset_)) {
        return false;
    }

    world_.build();
    traffic_.init(world_);

    // Build all 7 vehicle category models once (reused for AI traffic & garage previews!)
    for (int i = 0; i < 7; ++i) {
        const auto& spec = getVehicleSpec(i);
        buildVehicleModel(vehicleModels_[i], spec, spec.defaultWheelIndex);
    }

    currentVehicleId_ = 4; // Ghat GT sports coupe
    const auto& spec = getVehicleSpec(currentVehicleId_);
    paintIndex_ = 1; // Saffron Flame
    wheelIndex_ = 3; // Bronze Forged
    rebuildPlayerModel();

    physics_.reset(player_, spec, {13.0f, 0.0f, -120.0f}, 0.0f);
    gameplay_.startMode(GameMode::MENU, player_, world_);
    camera_.reset(player_);
    initialized_ = true;
    updateHudSnapshot();
    return true;
}

void GameEngine::resize(int width, int height) {
    if (width <= 0 || height <= 0) return;
    width_ = width;
    height_ = height;
    if (initialized_) renderer_.resize(width_, height_);
}

void GameEngine::shutdown() {
    if (!initialized_) return;
    playerModel_.destroy();
    for (int i = 0; i < 7; ++i) vehicleModels_[i].destroy();
    world_.destroy();
    renderer_.destroy();
    initialized_ = false;
}

void GameEngine::rebuildPlayerModel() {
    const auto& spec = getVehicleSpec(currentVehicleId_);
    buildVehicleModel(playerModel_, spec, wheelIndex_);
}

void GameEngine::setVehicle(int id) {
    if (id < 0 || id >= 7) return;
    currentVehicleId_ = id;
    const auto& spec = getVehicleSpec(id);
    paintIndex_ = spec.defaultPaintIndex;
    wheelIndex_ = spec.defaultWheelIndex;
    rebuildPlayerModel();
    Vec3 keepPos = player_.pos;
    float keepYaw = player_.yaw;
    physics_.reset(player_, spec, keepPos, keepYaw);
}

void GameEngine::setPaintIndex(int idx) {
    const auto& p = getPaintCatalog();
    paintIndex_ = (idx % int(p.size()) + int(p.size())) % int(p.size());
}

void GameEngine::setWheelIndex(int idx) {
    const auto& w = getWheelCatalog();
    wheelIndex_ = (idx % int(w.size()) + int(w.size())) % int(w.size());
    buildWheelStyleMeshes(playerModel_, getVehicleSpec(currentVehicleId_), wheelIndex_);
}

void GameEngine::setGameMode(GameMode m) {
    gameplay_.startMode(m, player_, world_);
    const auto& spec = getVehicleSpec(currentVehicleId_);
    Vec3 spawnPos = player_.pos;
    float spawnYaw = player_.yaw;
    physics_.reset(player_, spec, spawnPos, spawnYaw);
    camera_.reset(player_);
    if (m == GameMode::MENU || m == GameMode::GARAGE) {
        paused_ = false;
        audio_.setPaused(false);
    }
}

void GameEngine::setTimeOfDay(float hours) {
    timeOfDayHours_ = std::fmod(hours, 24.0f);
    if (timeOfDayHours_ < 0.0f) timeOfDayHours_ += 24.0f;
}

void GameEngine::setGraphicsPreset(GraphicsPreset p) {
    preset_ = p;
    renderer_.setPreset(p);
}

void GameEngine::setPaused(bool paused) {
    paused_ = paused;
    audio_.setPaused(paused);
}

void GameEngine::refuelAndRepair() {
    const auto& spec = getVehicleSpec(currentVehicleId_);
    player_.fuelL = spec.fuelCapacityL;
    player_.damage = 0.0f;
}

void GameEngine::respawnOnRoad() {
    const auto& spec = getVehicleSpec(currentVehicleId_);
    physics_.reset(player_, spec, {13.0f, 0.0f, -150.0f}, 0.0f);
    camera_.reset(player_);
}

void GameEngine::setAudioVolumes(float master, float engine, float sfx, float ambience) {
    audio_.setVolumes(master, engine, sfx, ambience);
}

void GameEngine::renderAudio(int16_t* outSamples, int count, int sampleRate) {
    audio_.renderSamples(outSamples, count, sampleRate);
}

void GameEngine::applySavedProgress(int credits, uint32_t discoveredMask, float bestTT, float bestCP,
                                    int vehicleId, int paintIdx, int wheelIdx) {
    gameplay_.setSaveProgress(credits, discoveredMask, bestTT, bestCP);
    if (vehicleId >= 0 && vehicleId < 7) {
        currentVehicleId_ = vehicleId;
        paintIndex_ = paintIdx;
        wheelIndex_ = wheelIdx;
        rebuildPlayerModel();
    }
}

void GameEngine::stepAndRender(float dt) {
    if (!initialized_) return;
    float cdt = clampf(dt, 0.001f, 0.05f);
    auto t0 = std::chrono::steady_clock::now();

    const VehicleSpec& spec = getVehicleSpec(currentVehicleId_);

    if (!paused_) {
        timeSec_ += cdt;
        if (autoTimeCycle_ && gameplay_.mode() >= GameMode::FREE_ROAM) {
            timeOfDayHours_ = std::fmod(timeOfDayHours_ + cdt * 0.035f, 24.0f);
        }

        world_.update(cdt);

        if (gameplay_.mode() >= GameMode::FREE_ROAM) {
            physics_.step(player_, spec, input_, world_, weather_, arcadeMode_, cdt);
        } else {
            player_.vel = {0, 0, 0};
            player_.rpm = 900.0f;
            player_.gear = 1;
        }

        // Update AI traffic & resolve player/traffic impacts
        Vec3 trafficPush{0, 0, 0};
        float trafficImpact = 0.0f;
        int maxTraffic = getQualitySettings(preset_).maxTraffic;
        traffic_.update(cdt, maxTraffic, world_, player_.pos, spec.width * 0.56f, trafficPush, trafficImpact);
        if (trafficImpact > 0.0f && gameplay_.mode() >= GameMode::FREE_ROAM) {
            player_.pos += trafficPush;
            player_.vel *= 0.72f;
            player_.impactPulse = std::max(player_.impactPulse, trafficImpact);
            player_.damage = clampf(player_.damage + trafficImpact * 0.04f, 0.0f, 1.0f);
        }

        gameplay_.update(cdt, player_, world_);

        float rainInt = (weather_ == WeatherType::HEAVY_RAIN) ? 1.0f : (weather_ == WeatherType::LIGHT_RAIN ? 0.55f : 0.0f);
        renderer_.updateParticles(cdt, player_, spec, camera_.eye(), weather_, rainInt);

        // Push audio synthesis params
        float rpmNorm = clampf(player_.rpm / spec.redlineRpm, 0.1f, 1.0f);
        float engFreq = spec.enginePitchBase * (0.95f + rpmNorm * 2.55f);
        audio_.updateState(engFreq, input_.throttle, player_.tireSlip, player_.impactPulse,
                           input_.horn && gameplay_.mode() >= GameMode::FREE_ROAM,
                           rainInt, spec.engineCylinders, spec.turboLevel, player_.gearJustShifted);
    }

    auto tPhys = std::chrono::steady_clock::now();
    stats_.physicsMs = std::chrono::duration<float, std::milli>(tPhys - t0).count();

    float aspect = float(width_) / float(std::max(1, height_));
    camera_.update(paused_ ? 0.0f : cdt, player_, spec, playerModel_, world_, gameplay_.mode(), aspect, orbitYawOffset_);

    renderer_.renderFrame(world_, traffic_, player_, spec, playerModel_, vehicleModels_,
                          camera_, gameplay_, paintIndex_, timeOfDayHours_, weather_, timeSec_,
                          player_.headlightsOn, stats_);

    auto tEnd = std::chrono::steady_clock::now();
    float frameMs = std::chrono::duration<float, std::milli>(tEnd - t0).count();
    float instFps = 1000.0f / std::max(frameMs, 0.5f);
    fpsSmooth_ = lerpf(fpsSmooth_, instFps, 0.12f);
    stats_.frameMs = frameMs;
    stats_.fps = fpsSmooth_;
    int activeT = 0;
    for (const auto& c : traffic_.cars()) if (c.active) ++activeT;
    stats_.activeTraffic = activeT;

    updateHudSnapshot();
}

void GameEngine::updateHudSnapshot() {
    const VehicleSpec& spec = getVehicleSpec(currentVehicleId_);
    hud_.speedKmh = player_.speedKmh;
    hud_.rpm = player_.rpm;
    hud_.redlineRpm = spec.redlineRpm;
    hud_.gear = player_.gear;
    hud_.fuelPct = clampf(player_.fuelL / std::max(spec.fuelCapacityL, 1.0f), 0.0f, 1.0f);
    hud_.damagePct = player_.damage;
    hud_.gripFactor = player_.gripFactor;
    hud_.steerAngle = player_.steerAngle;
    hud_.isDrifting = player_.isDrifting;
    hud_.headlightsOn = player_.headlightsOn;
    hud_.atPetrolStation = (world_.findNearestPetrolStation(player_.pos, 18.0f) != nullptr);
    hud_.timeOfDayHours = timeOfDayHours_;
    hud_.weather = int(weather_);
    hud_.cameraMode = int(camera_.mode());
    hud_.gameMode = int(gameplay_.mode());
    hud_.graphicsPreset = int(preset_);
    hud_.targetFps = targetFps_;
    hud_.arcadeHandling = arcadeMode_;
    hud_.currentVehicleId = currentVehicleId_;
    hud_.paintIndex = paintIndex_;
    hud_.wheelIndex = wheelIndex_;
    hud_.credits = gameplay_.credits();
    hud_.discoveredCount = gameplay_.discoveredCount();
    hud_.totalLandmarks = int(world_.landmarks().size());
    hud_.playerX = player_.pos.x;
    hud_.playerY = player_.pos.y;
    hud_.playerZ = player_.pos.z;
    hud_.playerYaw = player_.yaw;
    hud_.missionActive = gameplay_.missionActive();
    hud_.missionCompleted = gameplay_.missionCompleted();
    hud_.missionCheckpoint = gameplay_.checkpointIndex();
    hud_.missionTotalCheckpoints = gameplay_.totalCheckpoints();
    hud_.missionTimerSec = gameplay_.missionTimer();
    hud_.missionBestSec = gameplay_.bestTimeForMode(gameplay_.mode());
    hud_.missionTargetX = gameplay_.currentTarget().x;
    hud_.missionTargetZ = gameplay_.currentTarget().z;
    hud_.missionDistanceM = gameplay_.distanceToTarget();
    hud_.parkingAccuracyPct = gameplay_.parkingAccuracy();
    hud_.lastReward = gameplay_.lastReward();
    hud_.nearbyPoiId = world_.findNearbyPoi(player_.pos, 32.0f);
    hud_.fps = stats_.fps;
    hud_.frameMs = stats_.frameMs;
    hud_.renderScale = stats_.renderScale;
    hud_.drawCalls = stats_.drawCalls;
    hud_.triangles = stats_.triangles;
    hud_.activeTraffic = stats_.activeTraffic;
}

} // namespace isd
