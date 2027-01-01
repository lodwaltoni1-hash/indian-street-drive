#pragma once

#include "../core/types.hpp"
#include "../math/math.hpp"

namespace isd {

class CityWorld;

struct VehicleState {
    Vec3 pos{0, 0, 0};
    Vec3 vel{0, 0, 0};        // world m/s
    float yaw = 0.0f;         // radians, 0 faces +Z
    float yawRate = 0.0f;     // rad/s
    float steerAngle = 0.0f;  // current front wheel angle (rad)
    float wheelSpin = 0.0f;   // cumulative spin (rad)
    float bodyPitch = 0.0f;   // squat/dive (rad)
    float bodyRoll = 0.0f;    // cornering roll (rad)
    float suspCompression[4] = {0, 0, 0, 0}; // FL, FR, RL, RR visuals
    float rpm = 900.0f;
    int gear = 1;             // -1 R, 0 N, 1..6
    float shiftCooldown = 0.0f;
    float fuelL = 40.0f;
    float damage = 0.0f;      // 0..1
    float tireSlip = 0.0f;    // 0..1 for screech/smoke
    bool isDrifting = false;
    bool brakeActive = false;
    bool headlightsOn = true;
    float speedKmh = 0.0f;
    float gripFactor = 1.0f;
    float impactPulse = 0.0f;
    bool gearJustShifted = false;
    bool grounded = true;
    float vertVel = 0.0f;
    // Cached prev pitch/roll velocities for damped spring visuals
    float pitchVel = 0.0f;
    float rollVel = 0.0f;
    // Slope pitch aligned to flyover ramps
    float groundPitch = 0.0f;

    Vec3 forward() const { return {std::sin(yaw), 0.0f, std::cos(yaw)}; }
    Vec3 right() const { return {std::cos(yaw), 0.0f, -std::sin(yaw)}; }
};

class VehiclePhysics {
public:
    void reset(VehicleState& s, const VehicleSpec& spec, const Vec3& pos, float yaw);

    // Fixed-timestep sub-stepped physics update
    void step(VehicleState& s, const VehicleSpec& spec, const InputState& input,
              const CityWorld& world, WeatherType weather, bool arcadeMode, float dt);

    static float getWeatherGripMultiplier(WeatherType weather);
};

} // namespace isd
