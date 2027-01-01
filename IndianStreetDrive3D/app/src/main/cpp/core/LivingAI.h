#pragma once

#include "Types.h"
#include "CityWorld.h"
#include <vector>

namespace isd {

struct TrafficAgent {
    int id = 0;
    int vehicleCatalogId = 0; // Uses real Indian vehicle models (auto, hatch, sedan, SUV, scooter, bike, bus, truck)
    Vec3 pos{0, 0, 0};
    float yaw = 0.0f;
    float speed = 0.0f;
    float targetSpeed = 10.0f;
    float laneOffset = 0.0f;
    float desiredLaneOffset = 0.0f;
    int nodeIdx = 0;
    int nextNodeIdx = 0;
    Vec4 color{1, 1, 1, 1};
    bool braking = false;
    bool honkedReaction = false;
    float stuckTimer = 0.0f;
    float length = 4.2f;
    float width = 1.8f;
    float wheelSpin = 0.0f;
};

struct PedestrianAgent {
    int pathIdx = 0;
    float t = 0.0f;         // 0..1 along path segment
    float dir = 1.0f;       // +1 or -1
    float speed = 1.25f;
    float sideOffset = 0.0f;
    float walkPhase = 0.0f;
    Vec3 pos{0, 0, 0};
    float yaw = 0.0f;
    Vec4 shirtColor{1, 1, 1, 1};
    bool stopped = false;
};

class LivingAI {
public:
    void init(const CityWorld& world);
    void update(float dt,
                const CityWorld& world,
                const Vec3& playerPos,
                float playerRadius,
                bool playerHornOn,
                bool activeTraffic,
                Vec3& outPlayerPush,
                float& outPlayerImpactSpeed);

    const std::vector<TrafficAgent>& traffic() const { return traffic_; }
    const std::vector<PedestrianAgent>& pedestrians() const { return pedestrians_; }

private:
    void respawnTraffic(TrafficAgent& car, const CityWorld& world, int seedIdx);

    std::vector<TrafficAgent> traffic_;
    std::vector<PedestrianAgent> pedestrians_;
};

} // namespace isd
