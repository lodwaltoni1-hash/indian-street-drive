#pragma once

#include "Types.h"

namespace isd {

class CityWorld;

class VehiclePhysics {
public:
    static float getWeatherGripMultiplier(WeatherType weather);
    static void reset(VehicleState& state, const VehicleSpec& spec, const Vec3& pos, float yaw);
    static void step(VehicleState& state,
                     const VehicleSpec& spec,
                     const InputState& input,
                     const CityWorld& world,
                     WeatherType weather,
                     bool arcadeAssist,
                     float dt);
    static void applyExternalCollision(VehicleState& state, const VehicleSpec& spec, const Vec3& push, float impactSpeed);
};

} // namespace isd
