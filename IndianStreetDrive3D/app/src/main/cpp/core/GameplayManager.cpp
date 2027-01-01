#include "GameplayManager.h"
#include "VehiclePhysics.h"
#include "Math3D.h"
#include <cmath>
#include <cstdio>

namespace isd {

int GameplayManager::rewardForPosition(int pos) {
    if (pos == 1) return 100;
    if (pos == 2) return 50;
    if (pos == 3) return 25;
    return 0;
}

void GameplayManager::setSavedProgress(uint32_t discovered, float bestTT, float bestCP, float bestDrift) {
    discoveredMask_ = discovered;
    bestTT_ = bestTT;
    bestCP_ = bestCP;
    bestDrift_ = bestDrift;
}

int GameplayManager::discoveredCount() const {
    int c = 0;
    for (int i = 0; i < 32; ++i) {
        if ((discoveredMask_ >> i) & 1u) c++;
    }
    return c;
}

bool GameplayManager::isRacingMode() const {
    return mode_ == GameMode::QuickRace || mode_ == GameMode::StreetRace ||
           mode_ == GameMode::CircuitRace || mode_ == GameMode::AIChampionship;
}

void GameplayManager::setGpsTarget(const Vec3& pos, const std::string& label) {
    hasGps_ = true;
    gpsPos_ = pos;
    gpsLabel_ = label;
}

void GameplayManager::clearGpsTarget() {
    hasGps_ = false;
    gpsLabel_.clear();
}

void GameplayManager::startMode(GameMode mode,
                                RaceDifficulty difficulty,
                                int playerVehicleId,
                                VehicleState& playerState,
                                const VehicleSpec& playerSpec,
                                const CityWorld& world,
                                AIRacingSystem& aiRacing) {
    mode_ = mode;
    difficulty_ = difficulty;
    sessionId_++;
    countdownTimer_ = 0.0f;
    elapsed_ = 0.0f;
    playerPos_ = 1;
    totalRacers_ = 1;
    currentLap_ = 1;
    totalLaps_ = 1;
    finished_ = false;
    resultAwarded_ = false;
    lastResult_ = RaceResult{};
    checkpoints_.clear();
    cpIdx_ = 0;
    parkHoldTimer_ = 0.0f;
    hasMarker_ = false;
    aiRacing.clear();
    statusBanner_.clear();

    switch (mode) {
        case GameMode::FreeRoam: {
            // Iconic hero spawn: South-Central boulevard facing North toward Chandni Bazaar, Cyber IT Park & NH44 Flyover!
            VehiclePhysics::reset(playerState, playerSpec, {3.5f, 0.0f, 206.0f}, kPi);
            statusBanner_ = "FREE ROAM • EXPLORE 8 DISTRICTS";
            break;
        }
        case GameMode::Garage: {
            VehiclePhysics::reset(playerState, playerSpec, {0.0f, 0.0f, 0.0f}, 0.4f);
            statusBanner_ = "3D GARAGE & CUSTOMIZATION";
            break;
        }
        case GameMode::QuickRace: {
            const auto& wps = world.quickRaceWaypoints();
            totalLaps_ = 1;
            totalRacers_ = 6;
            countdownTimer_ = 3.0f;
            if (wps.size() >= 3) {
                Vec3 dir = norm3(wps[1] - wps[0]);
                VehiclePhysics::reset(playerState, playerSpec, wps[0], std::atan2(dir.x, dir.z));
                aiRacing.setupRace(wps, true, totalLaps_, difficulty, playerVehicleId, 5);
                checkpoints_ = wps;
                cpIdx_ = 1;
                hasMarker_ = true; markerPos_ = wps[1]; markerRadius_ = 12.0f;
            }
            statusBanner_ = "QUICK RACE • NH44 EXPRESSWAY";
            break;
        }
        case GameMode::StreetRace: {
            const auto& wps = world.streetRaceWaypoints();
            totalLaps_ = 2;
            totalRacers_ = 6;
            countdownTimer_ = 3.0f;
            if (wps.size() >= 3) {
                Vec3 dir = norm3(wps[1] - wps[0]);
                VehiclePhysics::reset(playerState, playerSpec, wps[0], std::atan2(dir.x, dir.z));
                aiRacing.setupRace(wps, true, totalLaps_, difficulty, playerVehicleId, 5);
                checkpoints_ = wps;
                cpIdx_ = 1;
                hasMarker_ = true; markerPos_ = wps[1]; markerRadius_ = 11.0f;
            }
            statusBanner_ = "STREET RACE • DOWNTOWN & FLYOVER";
            break;
        }
        case GameMode::CircuitRace:
        case GameMode::AIChampionship: {
            const auto& wps = world.circuitWaypoints();
            totalLaps_ = (mode == GameMode::AIChampionship) ? 3 : 2;
            totalRacers_ = 6;
            countdownTimer_ = 3.0f;
            if (wps.size() >= 3) {
                Vec3 dir = norm3(wps[1] - wps[0]);
                VehiclePhysics::reset(playerState, playerSpec, wps[0], std::atan2(dir.x, dir.z));
                aiRacing.setupRace(wps, true, totalLaps_, difficulty, playerVehicleId, 5);
                checkpoints_ = wps;
                cpIdx_ = 1;
                hasMarker_ = true; markerPos_ = wps[1]; markerRadius_ = 12.0f;
            }
            statusBanner_ = (mode == GameMode::AIChampionship)
                            ? "AI CHAMPIONSHIP • 3 LAPS" : "CIRCUIT RACE • BUDDH CIRCUIT";
            break;
        }
        case GameMode::TimeTrial: {
            const auto& wps = world.circuitWaypoints();
            totalLaps_ = 1;
            countdownTimer_ = 2.0f;
            if (wps.size() >= 3) {
                Vec3 dir = norm3(wps[1] - wps[0]);
                VehiclePhysics::reset(playerState, playerSpec, wps[0], std::atan2(dir.x, dir.z));
                checkpoints_ = wps;
                cpIdx_ = 1;
                hasMarker_ = true; markerPos_ = wps[1]; markerRadius_ = 12.0f;
            }
            statusBanner_ = "TIME TRIAL • BEAT YOUR BEST LAP";
            break;
        }
        case GameMode::CheckpointRace: {
            checkpoints_ = world.checkpointRoute();
            totalLaps_ = 1;
            countdownTimer_ = 2.0f;
            if (checkpoints_.size() >= 2) {
                Vec3 dir = norm3(checkpoints_[1] - checkpoints_[0]);
                VehiclePhysics::reset(playerState, playerSpec, checkpoints_[0], std::atan2(dir.x, dir.z));
                cpIdx_ = 1;
                hasMarker_ = true; markerPos_ = checkpoints_[1]; markerRadius_ = 11.0f;
            }
            statusBanner_ = "CHECKPOINT RACE • CITY TOUR";
            break;
        }
        case GameMode::DriftChallenge: {
            // Wide Buddh Circuit apron / parking drift zone
            VehiclePhysics::reset(playerState, playerSpec, {410.0f, 0.0f, 40.0f}, kPi);
            countdownTimer_ = 1.5f;
            statusBanner_ = "DRIFT CHALLENGE • 60s TARGET 2500 PTS";
            break;
        }
        case GameMode::ParkingChallenge: {
            const auto& bays = world.parkingBays();
            VehiclePhysics::reset(playerState, playerSpec, {34.0f, 0.0f, 186.0f}, kPi);
            if (!bays.empty()) {
                activeBay_ = bays[2];
                hasMarker_ = true;
                markerPos_ = activeBay_.center;
                markerRadius_ = 3.2f;
            }
            statusBanner_ = "PARKING CHALLENGE • PARK IN MARKED BAY";
            break;
        }
        case GameMode::StuntParkour: {
            const auto& scps = world.stuntCheckpoints();
            VehiclePhysics::reset(playerState, playerSpec, {415.0f, 0.0f, 152.0f}, 0.0f);
            for (const auto& s : scps) checkpoints_.push_back(s.pos);
            if (!checkpoints_.empty()) {
                cpIdx_ = 0;
                hasMarker_ = true; markerPos_ = checkpoints_[0]; markerRadius_ = 9.0f;
            }
            statusBanner_ = "STUNT & PARKOUR • CLEAR ALL RAMPS";
            break;
        }
        default:
            break;
    }
}

void GameplayManager::finishSession(int pos, float score, EconomyState& economy, const std::string& msg) {
    if (finished_) return;
    finished_ = true;
    lastResult_.valid = true;
    lastResult_.mode = mode_;
    lastResult_.position = pos;
    lastResult_.totalRacers = totalRacers_;
    lastResult_.timeSec = elapsed_;
    lastResult_.score = score;
    lastResult_.summary = msg;

    // Anti-duplicate guard keyed strictly by unique sessionId_
    if (resultAwarded_ || economy.rewardedSessions.count(sessionId_) > 0) {
        lastResult_.coinsAwarded = 0;
        lastResult_.duplicateBlocked = true;
        return;
    }
    resultAwarded_ = true;
    economy.rewardedSessions.insert(sessionId_);

    int award = 0;
    if (isRacingMode()) {
        award = rewardForPosition(pos); // Exact requirement: 1st=100, 2nd=50, 3rd=25
        if (mode_ == GameMode::AIChampionship) {
            economy.championshipPoints += (pos == 1 ? 25 : (pos == 2 ? 18 : (pos == 3 ? 12 : 6)));
            economy.championshipRound = (economy.championshipRound + 1) % 3;
        }
    } else {
        // Challenge reward payouts
        if (mode_ == GameMode::TimeTrial) award = 50;
        else if (mode_ == GameMode::CheckpointRace) award = 50;
        else if (mode_ == GameMode::DriftChallenge) award = (score >= 2500.0f ? 100 : (score >= 1200.0f ? 50 : 25));
        else if (mode_ == GameMode::ParkingChallenge) award = 50;
        else if (mode_ == GameMode::StuntParkour) award = 100;
    }
    economy.coins += award;
    lastResult_.coinsAwarded = award;
    lastResult_.duplicateBlocked = false;
}

void GameplayManager::update(float dt,
                             const VehicleState& playerState,
                             const CityWorld& world,
                             const AIRacingSystem& aiRacing,
                             EconomyState& economy) {
    // Track district discovery across Free Roam & races
    int distId = static_cast<int>(world.getDistrictAt(playerState.pos.x, playerState.pos.z));
    if (distId >= 0 && distId < 16) discoveredMask_ |= (1u << distId);
    for (size_t i = 0; i < world.pois().size() && i < 32; ++i) {
        if (distXZ(playerState.pos, world.pois()[i].pos) < world.pois()[i].radius) {
            discoveredMask_ |= (1u << i);
        }
    }

    if (finished_ || mode_ == GameMode::FreeRoam || mode_ == GameMode::Garage) return;

    if (countdownTimer_ > 0.0f) {
        countdownTimer_ = std::max(0.0f, countdownTimer_ - dt);
        return;
    }
    elapsed_ += dt;

    if (isRacingMode()) {
        currentLap_ = aiRacing.playerLap();
        int nextWp = aiRacing.playerWaypointIdx() % std::max(1, int(checkpoints_.size()));
        if (!checkpoints_.empty()) {
            markerPos_ = checkpoints_[nextWp];
            hasMarker_ = true;
            cpIdx_ = nextWp;
        }
        if (currentLap_ > totalLaps_) {
            char buf[96];
            std::snprintf(buf, sizeof(buf), "Finished P%d / %d in %.1fs", playerPos_, totalRacers_, elapsed_);
            finishSession(playerPos_, float(playerPos_), economy, buf);
        }
    } else if (mode_ == GameMode::TimeTrial || mode_ == GameMode::CheckpointRace || mode_ == GameMode::StuntParkour) {
        if (!checkpoints_.empty() && cpIdx_ < int(checkpoints_.size())) {
            Vec3 cp = checkpoints_[cpIdx_];
            float d = distXZ(playerState.pos, cp);
            float dy = std::fabs(playerState.pos.y - cp.y);
            if (d < markerRadius_ && dy < 4.5f) {
                cpIdx_++;
                if (cpIdx_ >= int(checkpoints_.size())) {
                    if (mode_ == GameMode::TimeTrial && (bestTT_ <= 0.0f || elapsed_ < bestTT_)) bestTT_ = elapsed_;
                    if (mode_ == GameMode::CheckpointRace && (bestCP_ <= 0.0f || elapsed_ < bestCP_)) bestCP_ = elapsed_;
                    char buf[96];
                    std::snprintf(buf, sizeof(buf), "Completed in %.1fs!", elapsed_);
                    finishSession(1, elapsed_, economy, buf);
                } else {
                    markerPos_ = checkpoints_[cpIdx_];
                }
            }
        }
    } else if (mode_ == GameMode::DriftChallenge) {
        if (elapsed_ >= 60.0f) {
            if (playerState.driftScore > bestDrift_) bestDrift_ = playerState.driftScore;
            char buf[96];
            std::snprintf(buf, sizeof(buf), "Drift Score: %.0f pts", playerState.driftScore);
            int p = (playerState.driftScore >= 2500.0f) ? 1 : (playerState.driftScore >= 1200.0f ? 2 : 3);
            finishSession(p, playerState.driftScore, economy, buf);
        }
    } else if (mode_ == GameMode::ParkingChallenge) {
        float d = distXZ(playerState.pos, activeBay_.center);
        if (d < 2.2f && playerState.speedKmh < 4.0f) {
            parkHoldTimer_ += dt;
            if (parkHoldTimer_ >= 1.2f) {
                char buf[96];
                std::snprintf(buf, sizeof(buf), "Parked cleanly in %.1fs!", elapsed_);
                finishSession(1, elapsed_, economy, buf);
            }
        } else {
            parkHoldTimer_ = std::max(0.0f, parkHoldTimer_ - dt * 0.5f);
        }
    }
}

} // namespace isd
