#pragma once

#include <vector>
#include "../math/math.hpp"
#include "../core/types.hpp"

namespace isd {

class CityWorld;
struct VehicleState;

class GameplayManager {
public:
    void startMode(GameMode mode, VehicleState& vs, const CityWorld& world);
    void update(float dt, const VehicleState& vs, const CityWorld& world);

    GameMode mode() const { return mode_; }
    bool missionActive() const { return missionActive_; }
    bool missionCompleted() const { return missionCompleted_; }
    int checkpointIndex() const { return cpIndex_; }
    int totalCheckpoints() const { return int(checkpoints_.size()); }
    float missionTimer() const { return missionTimer_; }
    float bestTimeForMode(GameMode m) const;
    Vec3 currentTarget() const { return currentTarget_; }
    float distanceToTarget() const { return distToTarget_; }
    float parkingAccuracy() const { return parkingAccuracy_; }
    int lastReward() const { return lastReward_; }
    int credits() const { return credits_; }
    int discoveredCount() const;
    uint32_t discoveredMask() const { return discoveredMask_; }
    void setSaveProgress(int credits, uint32_t discMask, float bestTT, float bestCP);
    float bestTimeTrial() const { return bestTimeTrial_; }
    float bestCheckpoint() const { return bestCheckpoint_; }

    const std::vector<Vec3>& checkpoints() const { return checkpoints_; }
    float parkingBayYaw() const { return parkingBayYaw_; }
    Vec3 parkingBayPos() const { return parkingBayPos_; }

private:
    GameMode mode_ = GameMode::MENU;
    bool missionActive_ = false;
    bool missionCompleted_ = false;
    std::vector<Vec3> checkpoints_;
    int cpIndex_ = 0;
    float missionTimer_ = 0.0f;
    float bestTimeTrial_ = 0.0f;
    float bestCheckpoint_ = 0.0f;
    Vec3 currentTarget_{0, 0, 0};
    float distToTarget_ = 0.0f;
    Vec3 parkingBayPos_{106.0f, 0.0f, 62.0f};
    float parkingBayYaw_ = 0.0f;
    float parkingAccuracy_ = 0.0f;
    int lastReward_ = 0;
    int credits_ = 2500;
    uint32_t discoveredMask_ = 0;
};

} // namespace isd
