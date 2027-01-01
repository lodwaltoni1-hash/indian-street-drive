#include "traffic.hpp"
#include "city.hpp"
#include "../vehicle/vehicle_catalog.hpp"
#include <cmath>

namespace isd {

void TrafficSystem::init(const CityWorld&) {
    lanes_.clear();
    // Indian roads keep LEFT!
    // Ring Highway outer loop (24m wide, 6 lanes)
    lanes_.push_back({{-406, 0, -390}, {-406, 0,  390}, true,  22.0f});
    lanes_.push_back({{-394, 0,  390}, {-394, 0, -390}, true,  22.0f});
    lanes_.push_back({{ 394, 0, -390}, { 394, 0,  390}, true,  22.0f});
    lanes_.push_back({{ 406, 0,  390}, { 406, 0, -390}, true,  22.0f});
    lanes_.push_back({{-390, 0, -406}, { 390, 0, -406}, false, 22.0f});
    lanes_.push_back({{ 390, 0, -394}, {-390, 0, -394}, false, 22.0f});
    lanes_.push_back({{-390, 0,  394}, { 390, 0,  394}, false, 22.0f});
    lanes_.push_back({{ 390, 0,  406}, {-390, 0,  406}, false, 22.0f});

    // Main Avenues
    lanes_.push_back({{-203.8f, 0, -380}, {-203.8f, 0,  380}, true,  14.5f});
    lanes_.push_back({{-196.2f, 0,  380}, {-196.2f, 0, -380}, true,  14.5f});
    lanes_.push_back({{ 196.2f, 0, -380}, { 196.2f, 0,  380}, true,  14.5f});
    lanes_.push_back({{ 203.8f, 0,  380}, { 203.8f, 0, -380}, true,  14.5f});
    lanes_.push_back({{-380, 0, -203.8f}, { 380, 0, -203.8f}, false, 14.5f});
    lanes_.push_back({{ 380, 0, -196.2f}, {-380, 0, -196.2f}, false, 14.5f});
    lanes_.push_back({{-380, 0,   -4.2f}, { 380, 0,   -4.2f}, false, 13.5f});
    lanes_.push_back({{ 380, 0,    4.2f}, {-380, 0,    4.2f}, false, 13.5f});

    // NH44 Elevated Flyover!
    lanes_.push_back({{-3.4f, 0, -340}, {-3.4f, 0,  340}, true,  19.0f, true});
    lanes_.push_back({{ 3.4f, 0,  340}, { 3.4f, 0, -340}, true,  19.0f, true});

    // East-West Underpass!
    lanes_.push_back({{-340, 0, 196.5f}, { 340, 0, 196.5f}, false, 16.0f, false, true});
    lanes_.push_back({{ 340, 0, 203.5f}, {-340, 0, 203.5f}, false, 16.0f, false, true});

    // Pool of 40 traffic vehicles (active count scaled by GraphicsPreset!)
    cars_.resize(40);
    for (int i = 0; i < 40; ++i) {
        respawnCar(cars_[i], i);
    }
}

void TrafficSystem::respawnCar(TrafficCar& c, int idx) {
    static const int poolSpecs[] = {0, 1, 6, 0, 2, 1, 3, 6, 4, 0, 1, 2};
    static const uint32_t poolColors[] = {
        0xE8ECEF, 0x13478F, 0xF2BE18, 0xB81D2A, 0x0F6E4A, 0xE66418,
        0x383E46, 0xC8A45D, 0xD8E2EC, 0x204060
    };
    c.active = true;
    c.laneIndex = idx % int(lanes_.size());
    const TrafficLane& lane = lanes_[c.laneIndex];
    float len = (lane.end - lane.start).length();
    c.laneDist = randFloat(seed_) * len;
    c.vehicleSpecId = poolSpecs[int(randFloat(seed_) * 12) % 12];
    if (c.vehicleSpecId == 6) {
        c.paint = Color3::hex(0xF2BE18); // Classic yellow/green Indian auto
        c.targetSpeed = std::min(lane.speedLimit, 11.5f);
    } else {
        c.paint = Color3::hex(poolColors[int(randFloat(seed_) * 10) % 10]);
        c.targetSpeed = lane.speedLimit * (0.78f + randFloat(seed_) * 0.34f);
    }
    c.speed = c.targetSpeed;
    Vec3 dir = (lane.end - lane.start).normalized();
    c.yaw = std::atan2(dir.x, dir.z);
    c.pos = lane.start + dir * c.laneDist;
    c.brakeOn = false;
}

void TrafficSystem::update(float dt, int maxActive, const CityWorld& world,
                           const Vec3& playerPos, float playerRadius,
                           Vec3& outPlayerPush, float& outImpact) {
    outPlayerPush = {0, 0, 0};
    outImpact = 0.0f;

    int limit = std::min(maxActive, int(cars_.size()));
    for (int i = 0; i < int(cars_.size()); ++i) {
        TrafficCar& c = cars_[i];
        c.active = (i < limit);
        if (!c.active) continue;

        const TrafficLane& lane = lanes_[c.laneIndex];
        Vec3 delta = lane.end - lane.start;
        float len = delta.length();
        Vec3 dir = delta / std::max(len, 1.0f);

        float desired = c.targetSpeed;
        c.brakeOn = false;

        // Traffic signal obedience (skip for elevated flyover & underpass through-lanes!)
        if (!lane.onFlyover && !lane.inUnderpass) {
            const float stops[] = {-200.0f, 0.0f, 200.0f};
            int sig = world.getSignalState(lane.axisZ);
            if (sig != 0) {
                for (float sp : stops) {
                    float coord = lane.axisZ ? c.pos.z : c.pos.x;
                    float travelSign = lane.axisZ ? dir.z : dir.x;
                    float toStop = (sp - coord) * travelSign;
                    if (toStop > 10.5f && toStop < 24.0f) {
                        desired = 0.0f;
                        c.brakeOn = true;
                        break;
                    }
                }
            }
        }

        // Keep safe distance from other traffic cars in the same lane
        for (int j = 0; j < limit; ++j) {
            if (i == j || !cars_[j].active) continue;
            Vec3 diff = cars_[j].pos - c.pos;
            if (std::fabs(diff.y) > 2.5f) continue;
            float along = diff.dot(dir);
            float perp = std::fabs(diff.x * dir.z - diff.z * dir.x);
            if (along > 0.0f && along < 11.5f && perp < 2.2f) {
                desired = std::min(desired, std::max(0.0f, (along - 6.8f) * 2.2f));
                if (along < 9.0f) c.brakeOn = true;
            }
        }

        // Slow down cleanly if player is right in front
        {
            Vec3 diff = playerPos - c.pos;
            if (std::fabs(diff.y) < 2.5f) {
                float along = diff.dot(dir);
                float perp = std::fabs(diff.x * dir.z - diff.z * dir.x);
                if (along > 0.0f && along < 12.0f && perp < 2.6f) {
                    desired = 0.0f;
                    c.brakeOn = true;
                }
            }
        }

        float rate = (desired < c.speed) ? 9.5f : 3.2f;
        c.speed = lerpf(c.speed, desired, clampf(rate * dt, 0.0f, 1.0f));
        c.laneDist += c.speed * dt;
        if (c.laneDist >= len) c.laneDist -= len;

        c.pos = lane.start + dir * c.laneDist;
        float refY = lane.onFlyover ? 7.0f : (lane.inUnderpass ? -3.0f : 0.0f);
        c.pos.y = world.getGroundHeight(c.pos.x, c.pos.z, refY);
        float yAhead = world.getGroundHeight(c.pos.x + dir.x * 2.0f, c.pos.z + dir.z * 2.0f, refY);
        c.groundPitch = std::atan2(yAhead - c.pos.y, 2.0f);
        c.wheelSpin += (c.speed / 0.34f) * dt;

        // Player <-> traffic car collision
        float dx = playerPos.x - c.pos.x;
        float dz = playerPos.z - c.pos.z;
        float dy = std::fabs(playerPos.y - c.pos.y);
        float minD = playerRadius + 1.45f;
        float d2 = dx * dx + dz * dz;
        if (dy < 2.2f && d2 < minD * minD) {
            float d = std::sqrt(std::max(d2, 0.001f));
            float push = minD - d;
            outPlayerPush.x += (dx / d) * push;
            outPlayerPush.z += (dz / d) * push;
            outImpact = std::max(outImpact, 0.45f);
            c.speed *= 0.25f;
            c.brakeOn = true;
        }
    }
}

} // namespace isd
