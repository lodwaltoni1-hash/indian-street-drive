#pragma once

#include "Types.h"
#include "CityWorld.h"
#include "VehiclePhysics.h"
#include <vector>
#include <string>

namespace isd {

struct AIRacer {
    int id = 0;
    std::string name;
    int vehicleCatalogId = 2;
    int paintIndex = 0;
    AIPersonality personality = AIPersonality::Balanced;
    VehicleSpec spec;
    VehicleState state;
    int waypointIdx = 0;
    int lap = 1;
    float progress = 0.0f;      // lap * 1000 + waypoint progress for standings
    float lateralOffset = 0.0f;
    float desiredOffset = 0.0f;
    float skillFactor = 0.85f;
    float aggression = 0.5f;
    float cornerBrakingSkill = 0.85f;
    float overtakeTimer = 0.0f;
    float stuckTimer = 0.0f;
    bool finished = false;
    float finishTime = 0.0f;
};

class AIRacingSystem {
public:
    void setupRace(const std::vector<Vec3>& waypoints,
                   bool closedLoop,
                   int totalLaps,
                   RaceDifficulty difficulty,
                   int playerVehicleClassHint,
                   int numOpponents = 5);
    void clear();
    void update(float dt,
                const CityWorld& world,
                WeatherType weather,
                float raceTime,
                bool raceStarted,
                VehicleState& playerState,
                const VehicleSpec& playerSpec,
                int& outPlayerPosition);

    const std::vector<AIRacer>& racers() const { return racers_; }
    const std::vector<Vec3>& waypoints() const { return waypoints_; }
    bool isActive() const { return !racers_.empty() && !waypoints_.empty(); }
    int totalLaps() const { return totalLaps_; }
    int playerLap() const { return playerLap_; }
    int playerWaypointIdx() const { return playerWpIdx_; }
    float playerProgress() const { return playerProgress_; }

private:
    InputState computeAIInput(AIRacer& ai, const CityWorld& world, const VehicleState& playerState, float dt);

    std::vector<AIRacer> racers_;
    std::vector<Vec3> waypoints_;
    bool closedLoop_ = true;
    int totalLaps_ = 2;
    int playerWpIdx_ = 0;
    int playerLap_ = 1;
    float playerProgress_ = 0.0f;
    RaceDifficulty difficulty_ = RaceDifficulty::Normal;
};

} // namespace isd
