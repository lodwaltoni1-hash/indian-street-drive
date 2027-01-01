#include "AIRacing.h"
#include "Catalog.h"
#include "Math3D.h"
#include <cmath>
#include <algorithm>

namespace isd {

namespace {
const char* kRacerNames[5] = {"Aarav R.", "Priya K.", "Vikram S.", "Zoya M.", "Kabir D."};
const int kRacerPaints[5]  = {2, 3, 4, 7, 5}; // Red, Blue, Saffron, Cyan, Emerald

// Approximate difficulty tuning targets (Easy ~1:2, Normal ~1:5, Hard ~1:10, Expert elite)
// These tune AI pace, braking precision & cornering skill honestly — never forcing outcomes!
float difficultyBaseSkill(RaceDifficulty d) {
    switch (d) {
        case RaceDifficulty::Easy:   return 0.72f;
        case RaceDifficulty::Normal: return 0.86f;
        case RaceDifficulty::Hard:   return 0.96f;
        case RaceDifficulty::Expert: return 1.03f;
        default:                     return 0.86f;
    }
}
} // namespace

void AIRacingSystem::clear() {
    racers_.clear();
    waypoints_.clear();
    playerWpIdx_ = 0;
    playerLap_ = 1;
    playerProgress_ = 0.0f;
}

void AIRacingSystem::setupRace(const std::vector<Vec3>& waypoints,
                               bool closedLoop,
                               int totalLaps,
                               RaceDifficulty difficulty,
                               int playerVehicleCatalogId,
                               int numOpponents) {
    clear();
    if (waypoints.size() < 3) return;
    waypoints_ = waypoints;
    closedLoop_ = closedLoop;
    totalLaps_ = std::max(1, totalLaps);
    difficulty_ = difficulty;

    // Pick competitive vehicles matched near player's class so races are fair & thrilling!
    int baseId = std::clamp(playerVehicleCatalogId, 0, int(getVehicleCatalog().size()) - 1);
    const VehicleSpec& pSpec = getVehicleSpec(baseId);
    std::vector<int> rivals;
    for (const auto& vs : getVehicleCatalog()) {
        if (vs.vClass == VehicleClass::Bus || vs.vClass == VehicleClass::Truck) {
            if (pSpec.vClass == VehicleClass::Bus || pSpec.vClass == VehicleClass::Truck) rivals.push_back(vs.id);
            continue;
        }
        if (std::fabs(vs.maxSpeedKmh - pSpec.maxSpeedKmh) < 65.0f || rivals.size() < 5) {
            rivals.push_back(vs.id);
        }
    }
    if (rivals.empty()) rivals = {2, 3, 6, 7, 8};

    float baseSkill = difficultyBaseSkill(difficulty);
    AIPersonality personalities[5] = {
        AIPersonality::Beginner,
        AIPersonality::Balanced,
        AIPersonality::Aggressive,
        AIPersonality::Professional,
        AIPersonality::Expert
    };

    Vec3 startPos = waypoints[0];
    Vec3 dir = norm3(waypoints[1] - waypoints[0]);
    Vec3 rgt = cross3(dir, {0, 1, 0});
    float startYaw = std::atan2(dir.x, dir.z);

    racers_.reserve(numOpponents);
    for (int i = 0; i < numOpponents; ++i) {
        AIRacer ai;
        ai.id = i;
        ai.name = kRacerNames[i % 5];
        ai.paintIndex = kRacerPaints[i % 5];
        ai.personality = personalities[i % 5];
        ai.vehicleCatalogId = rivals[i % rivals.size()];
        ai.spec = getVehicleSpec(ai.vehicleCatalogId);

        // Personality traits directly influence racing intelligence!
        switch (ai.personality) {
            case AIPersonality::Beginner:
                ai.skillFactor = baseSkill * 0.90f; ai.aggression = 0.25f; ai.cornerBrakingSkill = 0.72f; break;
            case AIPersonality::Balanced:
                ai.skillFactor = baseSkill * 0.98f; ai.aggression = 0.50f; ai.cornerBrakingSkill = 0.85f; break;
            case AIPersonality::Aggressive:
                ai.skillFactor = baseSkill * 1.02f; ai.aggression = 0.88f; ai.cornerBrakingSkill = 0.82f; break;
            case AIPersonality::Professional:
                ai.skillFactor = baseSkill * 1.06f; ai.aggression = 0.65f; ai.cornerBrakingSkill = 0.94f; break;
            case AIPersonality::Expert:
                ai.skillFactor = baseSkill * 1.11f; ai.aggression = 0.78f; ai.cornerBrakingSkill = 0.98f; break;
        }
        ai.skillFactor = clampf(ai.skillFactor, 0.58f, 1.14f);

        // Grid slots staggered behind/beside start line
        int row = (i + 1) / 2;
        float side = ((i % 2) == 0) ? -2.2f : 2.2f;
        Vec3 gridPos = startPos - dir * (float(row) * 6.5f) + rgt * side;
        VehiclePhysics::reset(ai.state, ai.spec, gridPos, startYaw);
        ai.lateralOffset = side * 0.5f;
        ai.desiredOffset = ai.lateralOffset;
        ai.waypointIdx = 1;
        ai.lap = 1;
        racers_.push_back(ai);
    }
}

InputState AIRacingSystem::computeAIInput(AIRacer& ai, const CityWorld& /*world*/, const VehicleState& playerState, float dt) {
    InputState in{};
    int n = static_cast<int>(waypoints_.size());
    if (n < 3) return in;

    // Look ahead along racing line
    int currIdx = ai.waypointIdx % n;
    int nextIdx = (currIdx + 1) % n;
    int lookIdx = (currIdx + 2) % n;

    Vec3 wpCurr = waypoints_[currIdx];
    Vec3 wpNext = waypoints_[nextIdx];
    Vec3 wpLook = waypoints_[lookIdx];

    if (distXZ(ai.state.pos, wpCurr) < 16.0f) {
        if (closedLoop_) {
            ai.waypointIdx = (ai.waypointIdx + 1) % n;
            if (ai.waypointIdx == 0) {
                ai.lap++;
                if (ai.lap > totalLaps_) ai.finished = true;
            }
        } else if (ai.waypointIdx < n - 1) {
            ai.waypointIdx++;
        } else {
            ai.finished = true;
        }
        currIdx = ai.waypointIdx % n;
        nextIdx = (currIdx + 1) % n;
        lookIdx = (currIdx + 2) % n;
        wpCurr = waypoints_[currIdx];
        wpNext = waypoints_[nextIdx];
        wpLook = waypoints_[lookIdx];
    }

    // Corner curvature detection -> compute braking point & safe target corner speed!
    Vec3 d1 = norm3(wpNext - wpCurr);
    Vec3 d2 = norm3(wpLook - wpNext);
    float turnCos = clampf(dot3(d1, d2), -1.0f, 1.0f);
    float cornerSeverity = (1.0f - turnCos) * 0.5f; // 0=straight, 1=hairpin
    float distToCorner = distXZ(ai.state.pos, wpCurr);
    float maxStraightSpeed = (ai.spec.maxSpeedKmh / 3.6f) * ai.skillFactor;
    float cornerSpeed = maxStraightSpeed * lerpf(1.0f, 0.34f + 0.14f * ai.cornerBrakingSkill, cornerSeverity);
    // Start braking smoothly before high-curvature corners
    float desiredSpeed = (distToCorner < 42.0f) ? lerpf(maxStraightSpeed, cornerSpeed, 1.0f - distToCorner / 42.0f) : maxStraightSpeed;

    // Safe overtaking & defending against BOTH other AI racers AND the player!
    ai.overtakeTimer = std::max(0.0f, ai.overtakeTimer - dt);
    Vec3 myFwd = forwardFromYaw(ai.state.yaw);
    Vec3 myRight = rightFromYaw(ai.state.yaw);
    bool blockedAhead = false;
    float blockDir = 1.0f;

    auto evaluateBlocker = [&](const Vec3& oPos, float oSpeed) {
        Vec3 diff = oPos - ai.state.pos;
        float fwdD = dot3({diff.x, 0, diff.z}, myFwd);
        float latD = dot3({diff.x, 0, diff.z}, myRight);
        if (fwdD > 1.0f && fwdD < 22.0f && std::fabs(latD) < 3.4f) {
            if (oSpeed < ai.state.speedMs * 1.05f || fwdD < 10.0f) {
                blockedAhead = true;
                blockDir = (latD >= 0.0f) ? -1.0f : 1.0f;
            }
            if (fwdD < 7.0f && std::fabs(latD) < 2.2f) {
                desiredSpeed = std::min(desiredSpeed, oSpeed * (0.85f + 0.15f * ai.aggression));
            }
        }
    };

    evaluateBlocker(playerState.pos, playerState.speedMs);
    for (const auto& other : racers_) {
        if (other.id == ai.id) continue;
        evaluateBlocker(other.state.pos, other.state.speedMs);
    }

    if (blockedAhead && ai.overtakeTimer <= 0.0f) {
        ai.desiredOffset = clampf(ai.lateralOffset + blockDir * 4.2f, -4.8f, 4.8f);
        ai.overtakeTimer = 1.1f;
    } else if (!blockedAhead && ai.overtakeTimer <= 0.0f) {
        // Gentle return to apex / racing line
        float apex = (cornerSeverity > 0.2f) ? (cross3(d1, d2).y > 0 ? 2.4f : -2.4f) : 0.0f;
        ai.desiredOffset = apex * ai.cornerBrakingSkill;
    }
    ai.lateralOffset = expLerp(ai.lateralOffset, ai.desiredOffset, 2.8f + ai.aggression, dt);

    // Steering toward offset waypoint
    Vec3 segRight = cross3(norm3(wpCurr - ai.state.pos), {0, 1, 0});
    Vec3 aimTarget = wpCurr + segRight * ai.lateralOffset;
    Vec3 toTarget = aimTarget - ai.state.pos;
    float desiredYaw = std::atan2(toTarget.x, toTarget.z);
    float yawErr = wrapAngle(desiredYaw - ai.state.yaw);
    in.steer = clampf(-yawErr * 2.15f, -1.0f, 1.0f);

    // Throttle & braking management
    float spdErr = desiredSpeed - ai.state.speedMs;
    if (ai.finished) {
        in.throttle = 0.0f;
        in.brake = 0.6f;
    } else if (spdErr > 0.8f) {
        in.throttle = clampf(0.55f + spdErr * 0.12f, 0.2f, 1.0f);
        in.brake = 0.0f;
        if (ai.personality >= AIPersonality::Aggressive && spdErr > 10.0f && cornerSeverity < 0.15f && ai.state.nitro > 45.0f) {
            in.nitro = true;
        }
    } else if (spdErr < -3.5f) {
        in.throttle = 0.0f;
        in.brake = clampf((-spdErr) * 0.16f, 0.15f, 0.95f);
    } else {
        in.throttle = 0.45f;
        in.brake = 0.0f;
    }

    // Recovery if stuck against barrier / spun around
    if (ai.state.speedMs < 1.2f && !ai.finished) {
        ai.stuckTimer += dt;
        if (ai.stuckTimer > 1.8f) {
            in.reverse = true;
            in.throttle = 0.8f;
            in.steer = -in.steer;
        }
        if (ai.stuckTimer > 3.6f) {
            // Reset safely onto racing line facing next waypoint
            Vec3 rDir = norm3(wpNext - wpCurr);
            ai.state.pos = wpCurr;
            ai.state.yaw = std::atan2(rDir.x, rDir.z);
            ai.state.vel = rDir * 5.0f;
            ai.stuckTimer = 0.0f;
        }
    } else {
        ai.stuckTimer = 0.0f;
    }

    return in;
}

void AIRacingSystem::update(float dt,
                            const CityWorld& world,
                            WeatherType weather,
                            float raceTime,
                            bool raceStarted,
                            VehicleState& playerState,
                            const VehicleSpec& playerSpec,
                            int& outPlayerPosition) {
    if (!isActive()) { outPlayerPosition = 1; return; }
    int n = static_cast<int>(waypoints_.size());

    // Update player lap / waypoint progress
    Vec3 pWp = waypoints_[playerWpIdx_ % n];
    if (distXZ(playerState.pos, pWp) < 22.0f) {
        if (closedLoop_) {
            playerWpIdx_ = (playerWpIdx_ + 1) % n;
            if (playerWpIdx_ == 0 && raceTime > 5.0f) {
                playerLap_++;
            }
        } else if (playerWpIdx_ < n - 1) {
            playerWpIdx_++;
        }
    }
    Vec3 pNext = waypoints_[playerWpIdx_ % n];
    float pSegDist = distXZ(playerState.pos, pNext);
    playerProgress_ = float(playerLap_ * 1000) + float(playerWpIdx_) * 50.0f - clampf(pSegDist * 0.25f, 0.0f, 49.0f);

    // Update each AI racer using the real 4-wheel VehiclePhysics!
    int aheadCount = 0;
    for (auto& ai : racers_) {
        InputState aiIn{};
        if (raceStarted) {
            aiIn = computeAIInput(ai, world, playerState, dt);
        } else {
            aiIn.brake = 1.0f; // Hold on grid during countdown
        }
        bool wasFin = ai.finished;
        VehiclePhysics::step(ai.state, ai.spec, aiIn, world, weather, true, dt);
        if (ai.finished && !wasFin) ai.finishTime = raceTime;

        // Player <-> AI solid bumper collision
        float combR = (ai.spec.width + playerSpec.width) * 0.50f;
        float dx = playerState.pos.x - ai.state.pos.x;
        float dz = playerState.pos.z - ai.state.pos.z;
        float dist = std::sqrt(dx * dx + dz * dz);
        if (dist < combR && dist > 1e-4f && std::fabs(playerState.pos.y - ai.state.pos.y) < 2.0f) {
            float pen = combR - dist;
            Vec3 normal{dx / dist, 0, dz / dist};
            playerState.pos += normal * (pen * 0.52f);
            ai.state.pos -= normal * (pen * 0.48f);
            float relV = std::fabs(dot3(playerState.vel - ai.state.vel, normal));
            if (relV > 1.0f) {
                playerState.vel += normal * (relV * 0.40f);
                ai.state.vel -= normal * (relV * 0.40f);
                playerState.lastImpactStrength = std::max(playerState.lastImpactStrength, clampf(relV / 22.0f, 0.0f, 1.0f));
            }
        }

        // AI <-> AI solid separation
        for (auto& other : racers_) {
            if (other.id <= ai.id) continue;
            float cr = (ai.spec.width + other.spec.width) * 0.48f;
            float ox = ai.state.pos.x - other.state.pos.x;
            float oz = ai.state.pos.z - other.state.pos.z;
            float od = std::sqrt(ox * ox + oz * oz);
            if (od < cr && od > 1e-4f) {
                Vec3 on{ox / od, 0, oz / od};
                float p = (cr - od) * 0.5f;
                ai.state.pos += on * p;
                other.state.pos -= on * p;
            }
        }

        Vec3 aiNext = waypoints_[ai.waypointIdx % n];
        float aiDist = distXZ(ai.state.pos, aiNext);
        ai.progress = float(ai.lap * 1000) + float(ai.waypointIdx) * 50.0f - clampf(aiDist * 0.25f, 0.0f, 49.0f);
        if (ai.progress > playerProgress_) aheadCount++;
    }

    outPlayerPosition = aheadCount + 1;
}

} // namespace isd
