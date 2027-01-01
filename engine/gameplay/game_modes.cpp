#include "game_modes.hpp"
#include "../world/city.hpp"
#include "../vehicle/physics.hpp"
#include <cmath>

namespace isd {

void GameplayManager::setSaveProgress(int credits, uint32_t discMask, float bestTT, float bestCP) {
    credits_ = std::max(0, credits);
    discoveredMask_ = discMask;
    bestTimeTrial_ = std::max(0.0f, bestTT);
    bestCheckpoint_ = std::max(0.0f, bestCP);
}

int GameplayManager::discoveredCount() const {
    int n = 0;
    for (int i = 0; i < 16; ++i) {
        if (discoveredMask_ & (1u << i)) ++n;
    }
    return n;
}

float GameplayManager::bestTimeForMode(GameMode m) const {
    if (m == GameMode::TIME_TRIAL) return bestTimeTrial_;
    if (m == GameMode::CHECKPOINTS) return bestCheckpoint_;
    return 0.0f;
}

void GameplayManager::startMode(GameMode mode, VehicleState& vs, const CityWorld&) {
    mode_ = mode;
    missionActive_ = false;
    missionCompleted_ = false;
    cpIndex_ = 0;
    missionTimer_ = 0.0f;
    parkingAccuracy_ = 0.0f;
    lastReward_ = 0;
    checkpoints_.clear();

    if (mode == GameMode::MENU || mode == GameMode::GARAGE) {
        // Showcase spot framing the NH44 Flyover and Cyber IT Towers!
        vs.pos = {13.0f, 0.0f, -120.0f};
        vs.yaw = 0.0f;
        vs.vel = {0, 0, 0};
        return;
    }

    if (mode == GameMode::FREE_ROAM) {
        vs.pos = {13.0f, 0.0f, -205.0f};
        vs.yaw = 0.0f;
        vs.vel = {0, 0, 0};
        return;
    }

    if (mode == GameMode::TIME_TRIAL) {
        // NH44 Ring Expressway & Flyover Sprint!
        vs.pos = {0.0f, 0.0f, -240.0f};
        vs.yaw = 0.0f;
        vs.vel = {0, 0, 0};
        checkpoints_ = {
            {0.0f, CityWorld::FLYOVER_HEIGHT, 0.0f},     // Over NH44 flyover
            {0.0f, 0.0f, 220.0f},
            {200.0f, 0.0f, 200.0f},
            {400.0f, 0.0f, 0.0f},
            {400.0f, 0.0f, -380.0f},
            {0.0f, 0.0f, -400.0f}
        };
        currentTarget_ = checkpoints_[0];
        missionActive_ = true;
    } else if (mode == GameMode::CHECKPOINTS) {
        // Old City Bazaar + IT Park + Underpass Tour!
        vs.pos = {-196.0f, 0.0f, -160.0f};
        vs.yaw = PI * 0.5f;
        vs.vel = {0, 0, 0};
        checkpoints_ = {
            {-112.0f, 0.0f, -196.0f},
            {100.0f, 0.0f, -196.0f},
            {196.0f, 0.0f, -90.0f},
            {196.0f, 0.0f, 90.0f},
            {196.0f, 0.0f, 200.0f},
            {0.0f, CityWorld::UNDERPASS_DEPTH, 200.0f}, // Through underpass!
            {-196.0f, 0.0f, 200.0f}
        };
        currentTarget_ = checkpoints_[0];
        missionActive_ = true;
    } else if (mode == GameMode::PARKING) {
        // South Plaza Grand Mall Parking Lot bay mission
        vs.pos = {82.0f, 0.0f, 108.0f};
        vs.yaw = PI * 0.12f;
        vs.vel = {0, 0, 0};
        parkingBayPos_ = {82.0f, 0.0f, 62.0f}; // empty bay right between parked cars (70 and 94)!
        parkingBayYaw_ = 0.0f;
        checkpoints_ = {parkingBayPos_};
        currentTarget_ = parkingBayPos_;
        missionActive_ = true;
    }
}

void GameplayManager::update(float dt, const VehicleState& vs, const CityWorld& world) {
    // Landmark discovery in any driving mode
    if (mode_ >= GameMode::FREE_ROAM) {
        int nearId = world.findNearbyPoi(vs.pos, 38.0f);
        if (nearId >= 0 && nearId < 16) {
            uint32_t bit = 1u << nearId;
            if (!(discoveredMask_ & bit)) {
                discoveredMask_ |= bit;
                credits_ += 250;
                lastReward_ = 250;
            }
        }
    }

    if (!missionActive_ || missionCompleted_) {
        distToTarget_ = 0.0f;
        return;
    }

    missionTimer_ += dt;
    float dx = vs.pos.x - currentTarget_.x;
    float dz = vs.pos.z - currentTarget_.z;
    distToTarget_ = std::sqrt(dx * dx + dz * dz);

    if (mode_ == GameMode::PARKING) {
        float angDiff = std::fabs(wrapAngle(vs.yaw - parkingBayYaw_));
        float alignScore = 1.0f - clampf(std::min(angDiff, std::fabs(angDiff - PI)) / 0.55f, 0.0f, 1.0f);
        float posScore = 1.0f - clampf(distToTarget_ / 4.2f, 0.0f, 1.0f);
        parkingAccuracy_ = (alignScore * 0.45f + posScore * 0.55f) * 100.0f;
        if (distToTarget_ < 2.3f && vs.speedKmh < 3.5f && alignScore > 0.65f) {
            missionCompleted_ = true;
            missionActive_ = false;
            lastReward_ = int(300 + parkingAccuracy_ * 4.0f);
            credits_ += lastReward_;
        }
    } else if (distToTarget_ < 12.5f && std::fabs(vs.pos.y - currentTarget_.y) < 4.5f) {
        cpIndex_++;
        if (cpIndex_ >= int(checkpoints_.size())) {
            missionCompleted_ = true;
            missionActive_ = false;
            lastReward_ = (mode_ == GameMode::TIME_TRIAL) ? 900 : 750;
            credits_ += lastReward_;
            if (mode_ == GameMode::TIME_TRIAL && (bestTimeTrial_ == 0.0f || missionTimer_ < bestTimeTrial_)) {
                bestTimeTrial_ = missionTimer_;
            }
            if (mode_ == GameMode::CHECKPOINTS && (bestCheckpoint_ == 0.0f || missionTimer_ < bestCheckpoint_)) {
                bestCheckpoint_ = missionTimer_;
            }
        } else {
            currentTarget_ = checkpoints_[cpIndex_];
        }
    }
}

} // namespace isd
