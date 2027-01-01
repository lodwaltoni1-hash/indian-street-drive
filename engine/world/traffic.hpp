#pragma once

#include <vector>
#include "../math/math.hpp"
#include "../core/types.hpp"

namespace isd {

class CityWorld;

struct TrafficCar {
    bool active = false;
    int vehicleSpecId = 0;
    Vec3 pos{0, 0, 0};
    float yaw = 0.0f;
    float speed = 0.0f;
    float targetSpeed = 12.0f;
    float wheelSpin = 0.0f;
    bool brakeOn = false;
    int laneIndex = 0;
    float laneDist = 0.0f;
    Color3 paint{0.8f, 0.8f, 0.8f};
    float groundPitch = 0.0f;
};

struct TrafficLane {
    Vec3 start;
    Vec3 end;
    bool axisZ;      // direction of travel
    float speedLimit;
    bool onFlyover = false;
    bool inUnderpass = false;
};

class TrafficSystem {
public:
    void init(const CityWorld& world);
    void update(float dt, int maxActive, const CityWorld& world,
                const Vec3& playerPos, float playerRadius, Vec3& outPlayerPush, float& outImpact);

    const std::vector<TrafficCar>& cars() const { return cars_; }

private:
    std::vector<TrafficLane> lanes_;
    std::vector<TrafficCar> cars_;
    uint32_t seed_ = 133742u;
    void respawnCar(TrafficCar& c, int idx);
};

} // namespace isd
