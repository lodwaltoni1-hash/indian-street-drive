#include "LivingAI.h"
#include "Catalog.h"
#include "Math3D.h"
#include <cmath>
#include <algorithm>

namespace isd {

namespace {
const int kTrafficPoolTypes[12] = {
    0, // Kite Hatch
    1, // Chakri Auto
    2, // Vayu Sedan
    3, // Aravali 4x4
    4, // Chetak EV Scooter
    5, // Deccan 350 Motorcycle
    10,// Mahanagar City Bus
    11,// Bharat Hauler Truck
    1, // Extra Auto-rickshaw for authentic Indian feel!
    0, // Extra Hatchback
    2, // Extra Sedan
    4  // Extra Scooter
};

const Vec4 kTrafficPalette[8] = {
    {0.93f, 0.93f, 0.90f, 1.0f}, // white
    {0.82f, 0.14f, 0.14f, 1.0f}, // red
    {0.12f, 0.34f, 0.72f, 1.0f}, // blue
    {0.95f, 0.74f, 0.08f, 1.0f}, // auto yellow
    {0.90f, 0.42f, 0.10f, 1.0f}, // saffron
    {0.20f, 0.22f, 0.26f, 1.0f}, // charcoal
    {0.08f, 0.48f, 0.28f, 1.0f}, // emerald / bus green
    {0.72f, 0.74f, 0.78f, 1.0f}  // silver
};

const Vec4 kShirtPalette[7] = {
    {0.94f, 0.38f, 0.14f, 1.0f},
    {0.16f, 0.48f, 0.82f, 1.0f},
    {0.92f, 0.78f, 0.16f, 1.0f},
    {0.14f, 0.62f, 0.36f, 1.0f},
    {0.78f, 0.18f, 0.34f, 1.0f},
    {0.92f, 0.90f, 0.86f, 1.0f},
    {0.56f, 0.28f, 0.72f, 1.0f}
};
} // namespace

void LivingAI::init(const CityWorld& world) {
    traffic_.clear();
    pedestrians_.clear();

    const auto& nodes = world.trafficNodes();
    if (!nodes.empty()) {
        int count = 34; // Dense, lively Indian street traffic!
        traffic_.reserve(count);
        for (int i = 0; i < count; ++i) {
            TrafficAgent a;
            a.id = i;
            a.vehicleCatalogId = kTrafficPoolTypes[i % 12];
            const VehicleSpec& spec = getVehicleSpec(a.vehicleCatalogId);
            a.length = spec.length;
            a.width = spec.width;
            a.color = (spec.vClass == VehicleClass::AutoRickshaw)
                      ? Vec4{0.96f, 0.76f, 0.08f, 1.0f}
                      : (spec.vClass == VehicleClass::Bus)
                        ? Vec4{0.82f, 0.18f, 0.14f, 1.0f}
                        : kTrafficPalette[i % 8];
            respawnTraffic(a, world, i);
            traffic_.push_back(a);
        }
    }

    const auto& paths = world.pedestrianPaths();
    if (!paths.empty()) {
        int pedCount = 42;
        pedestrians_.reserve(pedCount);
        for (int i = 0; i < pedCount; ++i) {
            PedestrianAgent p;
            p.pathIdx = i % static_cast<int>(paths.size());
            p.t = hash01(uint32_t(i * 37 + 11));
            p.dir = (i % 2 == 0) ? 1.0f : -1.0f;
            p.speed = 1.05f + hash01(uint32_t(i * 19 + 3)) * 0.65f;
            p.sideOffset = (hash01(uint32_t(i * 53 + 7)) - 0.5f) * 1.4f;
            p.walkPhase = hash01(uint32_t(i * 71 + 5)) * kTwoPi;
            p.shirtColor = kShirtPalette[i % 7];
            const auto& path = paths[p.pathIdx];
            p.pos = lerp3(path.a, path.b, p.t);
            Vec3 d = norm3(path.b - path.a) * p.dir;
            p.yaw = std::atan2(d.x, d.z);
            pedestrians_.push_back(p);
        }
    }
}

void LivingAI::respawnTraffic(TrafficAgent& car, const CityWorld& world, int seedIdx) {
    const auto& nodes = world.trafficNodes();
    if (nodes.empty()) return;
    int idx = (seedIdx * 7 + 3) % static_cast<int>(nodes.size());
    car.nodeIdx = idx;
    car.nextNodeIdx = (nodes[idx].nextCount > 0) ? nodes[idx].nextIdx[0] : ((idx + 1) % int(nodes.size()));
    float jitter = hashRange(uint32_t(seedIdx * 97 + car.id * 13), 0.1f, 0.9f);
    car.pos = lerp3(nodes[car.nodeIdx].pos, nodes[car.nextNodeIdx].pos, jitter);
    car.pos.y = world.getGroundHeight(car.pos.x, car.pos.z, 0.0f);
    Vec3 dir = norm3(nodes[car.nextNodeIdx].pos - nodes[car.nodeIdx].pos);
    car.yaw = std::atan2(dir.x, dir.z);
    car.laneOffset = ((seedIdx % 2 == 0) ? 0.0f : 2.1f);
    car.desiredLaneOffset = car.laneOffset;
    car.speed = nodes[idx].speedLimitMs * 0.65f;
    car.targetSpeed = nodes[idx].speedLimitMs * (0.75f + 0.25f * hash01(uint32_t(car.id * 29 + 5)));
    car.braking = false;
    car.stuckTimer = 0.0f;
}

void LivingAI::update(float dt,
                      const CityWorld& world,
                      const Vec3& playerPos,
                      float playerRadius,
                      bool playerHornOn,
                      bool activeTraffic,
                      Vec3& outPlayerPush,
                      float& outPlayerImpactSpeed) {
    outPlayerPush = {0, 0, 0};
    outPlayerImpactSpeed = 0.0f;
    dt = clampf(dt, 0.001f, 0.05f);

    const auto& nodes = world.trafficNodes();
    if (activeTraffic && !nodes.empty()) {
        for (size_t i = 0; i < traffic_.size(); ++i) {
            TrafficAgent& c = traffic_[i];
            const TrafficLaneNode& curr = nodes[c.nodeIdx];
            const TrafficLaneNode& nxt = nodes[c.nextNodeIdx];

            Vec3 segDir = nxt.pos - curr.pos;
            float segLen = len3(segDir);
            Vec3 f = (segLen > 1e-4f) ? (segDir / segLen) : forwardFromYaw(c.yaw);
            Vec3 r = cross3(f, {0, 1, 0});
            Vec3 target = nxt.pos + r * c.laneOffset;

            // Reach waypoint -> advance
            if (distXZ(c.pos, target) < 6.5f) {
                c.nodeIdx = c.nextNodeIdx;
                const auto& nn = nodes[c.nodeIdx];
                if (nn.nextCount > 0) {
                    c.nextNodeIdx = nn.nextIdx[0];
                } else {
                    c.nextNodeIdx = (c.nodeIdx + 1) % static_cast<int>(nodes.size());
                }
                c.targetSpeed = nn.speedLimitMs * (0.72f + 0.28f * hash01(uint32_t(c.id * 31 + c.nodeIdx)));
            }

            // Desired heading
            Vec3 toT = target - c.pos;
            float targetYaw = std::atan2(toT.x, toT.z);
            float yawDiff = wrapAngle(targetYaw - c.yaw);
            c.yaw = wrapAngle(c.yaw + clampf(yawDiff, -2.4f * dt, 2.4f * dt));

            float cruise = c.targetSpeed * (std::fabs(yawDiff) > 0.45f ? 0.55f : 1.0f);
            bool mustStop = false;
            Vec3 myFwd = forwardFromYaw(c.yaw);

            // 1. Traffic signal obeying before intersection stop node
            if (nxt.isSignalStop) {
                float dStop = distXZ(c.pos, nxt.pos);
                int phase = world.getSignalPhase(curr.nsAxis);
                if (dStop > 4.0f && dStop < 20.0f && phase != 2) {
                    mustStop = true;
                }
            }

            // 2. React to player vehicle ahead or honking
            Vec3 toP = playerPos - c.pos;
            float dP = len3({toP.x, 0, toP.z});
            float aheadP = dot3({toP.x, 0, toP.z}, myFwd);
            float sideP = dot3({toP.x, 0, toP.z}, rightFromYaw(c.yaw));
            if (aheadP > 0.0f && aheadP < 16.0f && std::fabs(sideP) < (c.width * 0.65f + playerRadius + 0.8f)) {
                if (aheadP < 8.5f) mustStop = true;
                else cruise = std::min(cruise, 4.5f);
            }
            if (playerHornOn && dP < 22.0f && std::fabs(sideP) < 6.0f) {
                // Realistic Indian street horn reaction: yield slightly toward outer left lane!
                c.desiredLaneOffset = (c.laneOffset < 1.5f) ? 2.4f : 0.0f;
                c.honkedReaction = true;
            } else {
                c.honkedReaction = false;
            }
            c.laneOffset = expLerp(c.laneOffset, c.desiredLaneOffset, 2.2f, dt);

            // 3. Safe following distance & lane change around other traffic vehicles
            for (size_t j = 0; j < traffic_.size(); ++j) {
                if (i == j) continue;
                const TrafficAgent& o = traffic_[j];
                Vec3 diff = o.pos - c.pos;
                float d2 = diff.x * diff.x + diff.z * diff.z;
                if (d2 > 22.0f * 22.0f) continue;
                float fwdD = dot3({diff.x, 0, diff.z}, myFwd);
                float latD = dot3({diff.x, 0, diff.z}, rightFromYaw(c.yaw));
                float minSep = (c.length + o.length) * 0.5f + 4.5f;
                if (fwdD > 0.0f && fwdD < 18.0f && std::fabs(latD) < (c.width + o.width) * 0.55f) {
                    if (fwdD < minSep) {
                        mustStop = true;
                    } else {
                        cruise = std::min(cruise, o.speed * 0.9f);
                        // Attempt gentle overtake lane shift if slower vehicle ahead
                        if (o.speed < c.targetSpeed * 0.7f && std::fabs(latD) < 1.2f) {
                            c.desiredLaneOffset = (c.laneOffset > 1.0f) ? 0.0f : 2.3f;
                        }
                    }
                }
            }

            // Smooth accel / braking
            if (mustStop) {
                c.braking = true;
                c.speed = std::max(0.0f, c.speed - 11.5f * dt);
            } else if (c.speed > cruise) {
                c.braking = (c.speed - cruise > 2.5f);
                c.speed = std::max(cruise, c.speed - 6.5f * dt);
            } else {
                c.braking = false;
                c.speed = std::min(cruise, c.speed + 5.2f * dt);
            }

            c.pos += myFwd * (c.speed * dt);
            c.pos.y = world.getGroundHeight(c.pos.x, c.pos.z, c.pos.y);
            c.wheelSpin += (c.speed / 0.34f) * dt;

            // Player <-> Traffic collision response
            float combinedR = (c.width * 0.52f) + playerRadius;
            float dx = playerPos.x - c.pos.x;
            float dz = playerPos.z - c.pos.z;
            float dy = std::fabs(playerPos.y - c.pos.y);
            float dist = std::sqrt(dx * dx + dz * dz);
            if (dy < 2.0f && dist < combinedR && dist > 1e-4f) {
                float pen = combinedR - dist;
                Vec3 n{dx / dist, 0.0f, dz / dist};
                outPlayerPush += n * pen;
                outPlayerImpactSpeed = std::max(outPlayerImpactSpeed, std::max(3.5f, c.speed + 5.0f));
                c.speed *= 0.25f;
                c.braking = true;
            }

            // Anti-stuck safety
            if (c.speed < 0.2f && !mustStop) {
                c.stuckTimer += dt;
                if (c.stuckTimer > 8.0f) respawnTraffic(c, world, int(i) + 17);
            } else {
                c.stuckTimer = 0.0f;
            }
        }
    }

    // Pedestrian AI strictly on footpath corridors with player avoidance
    const auto& paths = world.pedestrianPaths();
    if (!paths.empty()) {
        for (auto& p : pedestrians_) {
            const auto& path = paths[p.pathIdx];
            Vec3 seg = path.b - path.a;
            float len = std::max(1.0f, len3(seg));
            Vec3 f = seg / len;
            Vec3 r = cross3(f, {0, 1, 0});

            float dPlayer = distXZ(p.pos, playerPos);
            p.stopped = (dPlayer < playerRadius + 3.2f);
            if (!p.stopped) {
                p.t += (p.dir * p.speed / len) * dt;
                if (p.t >= 1.0f) { p.t = 1.0f; p.dir = -1.0f; }
                if (p.t <= 0.0f) { p.t = 0.0f; p.dir = 1.0f; }
                p.walkPhase += p.speed * 5.6f * dt;
            }
            p.pos = lerp3(path.a, path.b, p.t) + r * p.sideOffset;
            p.pos.y = world.getGroundHeight(p.pos.x, p.pos.z, 0.0f);
            Vec3 moveDir = f * p.dir;
            p.yaw = std::atan2(moveDir.x, moveDir.z);
        }
    }
}

} // namespace isd
