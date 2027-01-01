#pragma once

#include "Types.h"
#include "CityWorld.h"
#include "AIRacing.h"
#include <vector>
#include <unordered_set>
#include <string>

namespace isd {

struct EconomyState {
    int coins = 0;
    uint32_t unlockedVehiclesMask = 0x3u; // Starter unlocked: bit 0 (Kite Hatch), bit 1 (Chakri Auto)
    VehicleUpgrades upgrades[12];
    int championshipRound = 0;
    int championshipPoints = 0;
    std::unordered_set<uint32_t> rewardedSessions; // Prevents duplicate race rewards!

    bool isVehicleUnlocked(int id) const {
        if (id < 0 || id >= 12) return false;
        return (unlockedVehiclesMask & (1u << id)) != 0;
    }
    bool purchaseVehicle(int id, int cost) {
        if (id < 0 || id >= 12 || isVehicleUnlocked(id)) return false;
        if (coins < cost) return false;
        coins -= cost;
        unlockedVehiclesMask |= (1u << id);
        return true;
    }
    bool upgradeVehicle(int id, int slot, int cost) {
        if (id < 0 || id >= 12 || coins < cost) return false;
        int* lvl = nullptr;
        switch (slot) {
            case 0: lvl = &upgrades[id].engine; break;
            case 1: lvl = &upgrades[id].brakes; break;
            case 2: lvl = &upgrades[id].suspension; break;
            case 3: lvl = &upgrades[id].handling; break;
            case 4: lvl = &upgrades[id].nitro; break;
            default: return false;
        }
        if (*lvl >= 5) return false;
        coins -= cost;
        (*lvl)++;
        return true;
    }
};

struct RaceResult {
    bool valid = false;
    GameMode mode = GameMode::QuickRace;
    int position = 1;      // 1..6
    int totalRacers = 6;
    float timeSec = 0.0f;
    float score = 0.0f;
    int coinsAwarded = 0;
    bool duplicateBlocked = false;
    std::string summary;
};

class GameplayManager {
public:
    void startMode(GameMode mode,
                   RaceDifficulty difficulty,
                   int playerVehicleId,
                   VehicleState& playerState,
                   const VehicleSpec& playerSpec,
                   const CityWorld& world,
                   AIRacingSystem& aiRacing);

    void update(float dt,
                const VehicleState& playerState,
                const CityWorld& world,
                const AIRacingSystem& aiRacing,
                EconomyState& economy);

    void setGpsTarget(const Vec3& pos, const std::string& label);
    void clearGpsTarget();

    // Queries
    GameMode mode() const { return mode_; }
    RaceDifficulty difficulty() const { return difficulty_; }
    bool isRacingMode() const;
    bool raceCountdownActive() const { return countdownTimer_ > 0.0f; }
    float countdownSec() const { return countdownTimer_; }
    float elapsedSec() const { return elapsed_; }
    int playerPosition() const { return playerPos_; }
    int currentLap() const { return currentLap_; }
    int totalLaps() const { return totalLaps_; }
    int checkpointIdx() const { return cpIdx_; }
    int checkpointTotal() const { return int(checkpoints_.size()); }
    bool hasObjectiveMarker() const { return hasMarker_; }
    Vec3 objectiveMarkerPos() const { return markerPos_; }
    float objectiveMarkerRadius() const { return markerRadius_; }
    bool hasGps() const { return hasGps_; }
    Vec3 gpsTarget() const { return gpsPos_; }
    const std::string& gpsLabel() const { return gpsLabel_; }
    uint32_t discoveredMask() const { return discoveredMask_; }
    int discoveredCount() const;
    float bestTimeTrial() const { return bestTT_; }
    float bestCheckpoint() const { return bestCP_; }
    float bestDriftScore() const { return bestDrift_; }
    bool isFinished() const { return finished_; }
    const RaceResult& lastResult() const { return lastResult_; }
    void dismissResult() { finished_ = false; lastResult_.valid = false; }
    void setPositionFromAI(int p) { playerPos_ = p; }
    void setSavedProgress(uint32_t discovered, float bestTT, float bestCP, float bestDrift);
    uint32_t currentSessionId() const { return sessionId_; }
    const std::vector<Vec3>& activeCheckpoints() const { return checkpoints_; }
    const std::string& statusBanner() const { return statusBanner_; }

    static int rewardForPosition(int pos); // 1st=100, 2nd=50, 3rd=25

private:
    void finishSession(int pos, float score, EconomyState& economy, const std::string& msg);

    GameMode mode_ = GameMode::FreeRoam;
    RaceDifficulty difficulty_ = RaceDifficulty::Normal;
    uint32_t sessionId_ = 0;
    float countdownTimer_ = 0.0f;
    float elapsed_ = 0.0f;
    int playerPos_ = 1;
    int totalRacers_ = 1;
    int currentLap_ = 1;
    int totalLaps_ = 1;
    bool finished_ = false;
    bool resultAwarded_ = false;

    std::vector<Vec3> checkpoints_;
    int cpIdx_ = 0;
    ParkingBay activeBay_{};
    float parkHoldTimer_ = 0.0f;

    bool hasMarker_ = false;
    Vec3 markerPos_{0, 0, 0};
    float markerRadius_ = 8.0f;

    bool hasGps_ = false;
    Vec3 gpsPos_{0, 0, 0};
    std::string gpsLabel_;

    uint32_t discoveredMask_ = 0;
    float bestTT_ = 0.0f;
    float bestCP_ = 0.0f;
    float bestDrift_ = 0.0f;
    RaceResult lastResult_;
    std::string statusBanner_;
};

} // namespace isd
