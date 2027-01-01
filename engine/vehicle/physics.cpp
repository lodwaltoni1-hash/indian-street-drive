#include "physics.hpp"
#include "../world/city.hpp"
#include <cmath>

namespace isd {

float VehiclePhysics::getWeatherGripMultiplier(WeatherType weather) {
    switch (weather) {
        case WeatherType::CLEAR:      return 1.00f;
        case WeatherType::CLOUDY:     return 0.96f;
        case WeatherType::FOG:        return 0.91f;
        case WeatherType::LIGHT_RAIN: return 0.78f;
        case WeatherType::HEAVY_RAIN: return 0.62f;
    }
    return 1.0f;
}

void VehiclePhysics::reset(VehicleState& s, const VehicleSpec& spec, const Vec3& pos, float yaw) {
    s = VehicleState{};
    s.pos = pos;
    s.yaw = yaw;
    s.rpm = 850.0f;
    s.gear = 1;
    s.fuelL = spec.fuelCapacityL;
    s.headlightsOn = true;
}

void VehiclePhysics::step(VehicleState& s, const VehicleSpec& spec, const InputState& input,
                          const CityWorld& world, WeatherType weather, bool arcadeMode, float dt) {
    s.impactPulse = std::max(0.0f, s.impactPulse - dt * 3.5f);
    s.gearJustShifted = false;

    const float subSteps = 2.0f;
    const float h = clampf(dt, 0.0005f, 0.05f) / subSteps;

    float weatherGrip = getWeatherGripMultiplier(weather);
    float modeGrip = arcadeMode ? 1.25f : 1.0f;
    s.gripFactor = weatherGrip * modeGrip;

    static const float gearRatios[7] = {0.0f, 3.65f, 2.28f, 1.56f, 1.15f, 0.90f, 0.74f};
    float finalDrive = 3.55f;

    for (int stepIdx = 0; stepIdx < int(subSteps); ++stepIdx) {
        Vec3 fwd = s.forward();
        Vec3 rgt = s.right();

        float vLong = s.vel.dot(fwd);   // forward m/s
        float vLat = s.vel.dot(rgt);    // sideways m/s
        float speedMs = std::hypot(vLong, vLat);
        float absLong = std::fabs(vLong);

        // Smooth speed-sensitive steering angle
        float maxSteer = spec.isThreeWheeler ? 0.62f : 0.56f;
        float speedSteerFade = arcadeMode
            ? clampf(1.0f - absLong / 95.0f, 0.36f, 1.0f)
            : clampf(1.0f - absLong / 62.0f, 0.24f, 1.0f);
        float targetSteer = input.steer * maxSteer * speedSteerFade;
        float steerRate = arcadeMode ? 8.5f : 5.4f;
        s.steerAngle = lerpf(s.steerAngle, targetSteer, clampf(steerRate * h, 0.0f, 1.0f));

        // Automatic 6-speed gearbox with rev matching
        if (s.shiftCooldown > 0.0f) s.shiftCooldown -= h;
        bool wantReverse = input.reverse || (input.brake > 0.1f && vLong < 0.8f && input.throttle < 0.05f);
        if (wantReverse && absLong < 3.2f) {
            s.gear = -1;
        } else if (input.throttle > 0.05f && s.gear <= 0 && vLong > -1.0f) {
            s.gear = 1;
        }

        if (s.gear >= 1) {
            float wheelRpm = (absLong / (TAU * spec.wheelRadius)) * 60.0f;
            float computedRpm = wheelRpm * gearRatios[s.gear] * finalDrive;
            float idleRpm = 850.0f + input.throttle * 1400.0f;
            s.rpm = clampf(lerpf(s.rpm, std::max(idleRpm, computedRpm), clampf(14.0f * h, 0.0f, 1.0f)), 800.0f, spec.redlineRpm);

            if (s.shiftCooldown <= 0.0f) {
                if (s.rpm > spec.redlineRpm * 0.90f && s.gear < 6 && input.throttle > 0.25f) {
                    s.gear++;
                    s.shiftCooldown = 0.32f;
                    s.gearJustShifted = true;
                } else if (s.rpm < spec.redlineRpm * 0.36f && s.gear > 1) {
                    s.gear--;
                    s.shiftCooldown = 0.28f;
                }
            }
        } else {
            float targetRpm = 850.0f + (absLong / 12.0f) * (spec.redlineRpm * 0.45f) + input.brake * 800.0f;
            s.rpm = clampf(lerpf(s.rpm, targetRpm, clampf(12.0f * h, 0.0f, 1.0f)), 800.0f, spec.redlineRpm * 0.65f);
        }

        // Engine torque curve (peaks around 62% of redline)
        float rpmNorm = clampf(s.rpm / spec.redlineRpm, 0.1f, 1.0f);
        float torqueCurve = 0.68f + 0.38f * std::sin(rpmNorm * PI * 0.88f);
        float driveForce = 0.0f;
        float topMs = spec.maxSpeedKmh / 3.6f;

        if (s.fuelL > 0.0f) {
            if (s.gear >= 1 && input.throttle > 0.0f) {
                float wheelForce = (spec.maxTorqueNm * torqueCurve * gearRatios[s.gear] * finalDrive * 0.72f)
                                 / spec.wheelRadius;
                float powerCap = (spec.maxPowerKw * 1000.0f) / std::max(absLong, 8.0f);
                driveForce = std::min(wheelForce, powerCap * 1.35f) * input.throttle;
                if (vLong > topMs) driveForce *= clampf(1.0f - (vLong - topMs) * 0.2f, 0.0f, 1.0f);
                s.fuelL = std::max(0.0f, s.fuelL - (0.0045f + input.throttle * 0.012f) * h);
            } else if (s.gear == -1) {
                float revThrottle = input.reverse ? std::max(input.throttle, 0.65f) : input.brake;
                if (vLong > -16.0f) {
                    driveForce = -spec.maxTorqueNm * 2.2f * revThrottle / spec.wheelRadius * 0.45f;
                }
            }
        }

        // Braking force
        float brakeInput = (s.gear == -1 && !input.reverse) ? 0.0f : input.brake;
        s.brakeActive = (brakeInput > 0.08f) || input.handbrake || input.reverse;
        float brakeForce = 0.0f;
        if (brakeInput > 0.01f && vLong > 0.15f) {
            brakeForce = -spec.brakeForceN * brakeInput;
        } else if (brakeInput > 0.01f && vLong < -0.15f && !input.reverse) {
            brakeForce = spec.brakeForceN * brakeInput;
        }
        if (input.handbrake) {
            if (absLong > 0.4f) brakeForce += (vLong > 0 ? -1.0f : 1.0f) * spec.brakeForceN * 0.58f;
            else s.vel = s.vel * clampf(1.0f - 10.0f * h, 0.0f, 1.0f);
        }

        // Aerodynamic drag + rolling resistance + downforce
        float airDensity = 1.225f;
        float drag = 0.5f * airDensity * spec.dragCoeff * 2.15f * vLong * absLong;
        float rolling = 180.0f * (vLong > 0 ? 1.0f : (vLong < 0 ? -1.0f : 0.0f)) + 16.0f * vLong;
        float downforce = 0.5f * airDensity * spec.downforceCoeff * speedMs * speedMs;
        float normalLoad = spec.massKg * 9.81f + downforce;

        // Grade force from flyover ramps!
        float gSin = std::sin(s.groundPitch);
        float gradeForce = -spec.massKg * 9.81f * gSin;

        // Combine longitudinal forces
        float maxTraction = normalLoad * spec.tireGrip * s.gripFactor;
        float fLong = clampf(driveForce + brakeForce, -maxTraction * 1.15f, maxTraction) - drag - rolling + gradeForce;
        float aLong = fLong / spec.massKg;

        // Pacejka-lite lateral grip & yaw dynamics
        float cornerStiff = (spec.isThreeWheeler ? 7.0f : 9.4f) * spec.tireGrip * s.gripFactor;
        if (arcadeMode) cornerStiff *= 1.35f;

        float targetYawRate = 0.0f;
        if (absLong > 0.35f) {
            targetYawRate = (vLong / spec.wheelbase) * std::tan(s.steerAngle);
        }
        float driftBoost = input.handbrake ? (1.42f * spec.driftFactor) : 1.0f;
        if (input.handbrake && absLong > 6.0f) {
            targetYawRate *= driftBoost;
        }

        float yawResponse = input.handbrake ? 4.8f : (arcadeMode ? 10.5f : 7.2f);
        s.yawRate = lerpf(s.yawRate, targetYawRate, clampf(yawResponse * h, 0.0f, 1.0f));
        if (absLong < 0.25f) s.yawRate *= clampf(1.0f - 12.0f * h, 0.0f, 1.0f);

        // Apply lateral friction (reduced during handbrake or high speed on wet roads!)
        float latGripMult = input.handbrake ? (0.34f / std::max(spec.driftFactor, 0.6f)) : 1.0f;
        float latAccel = -vLat * cornerStiff * latGripMult;
        float maxLatAccel = 9.81f * spec.tireGrip * s.gripFactor * latGripMult * 1.25f;
        latAccel = clampf(latAccel, -maxLatAccel, maxLatAccel);

        vLong += aLong * h;
        vLat += latAccel * h;

        // Snap tiny velocity to rest
        if (speedMs < 0.25f && input.throttle < 0.02f && !input.reverse) {
            vLong *= clampf(1.0f - 8.0f * h, 0.0f, 1.0f);
            vLat *= clampf(1.0f - 8.0f * h, 0.0f, 1.0f);
        }

        s.yaw = wrapAngle(s.yaw + s.yawRate * h);
        fwd = s.forward();
        rgt = s.right();
        s.vel = fwd * vLong + rgt * vLat;

        // Integrate XZ position
        Vec3 prevPos = s.pos;
        s.pos.x += s.vel.x * h;
        s.pos.z += s.vel.z * h;

        // City bounds containment (-590..+590)
        float bound = 580.0f;
        if (std::fabs(s.pos.x) > bound) {
            s.pos.x = (s.pos.x > 0 ? bound : -bound);
            s.vel.x *= -0.35f;
        }
        if (std::fabs(s.pos.z) > bound) {
            s.pos.z = (s.pos.z > 0 ? bound : -bound);
            s.vel.z *= -0.35f;
        }

        // Solid building / divider / barrier collision resolution
        Vec3 push{0, 0, 0};
        float radius = spec.width * 0.56f;
        if (world.resolveCircleCollision(s.pos.x, s.pos.y, s.pos.z, radius, push)) {
            s.pos.x += push.x;
            s.pos.z += push.z;
            Vec3 n = push.normalized();
            float vn = s.vel.dot(n);
            if (vn < 0.0f) {
                float impactSpeed = -vn;
                s.vel -= n * (1.32f * vn);
                s.vel *= 0.78f;
                if (impactSpeed > 2.2f) {
                    s.impactPulse = std::max(s.impactPulse, clampf(impactSpeed / 22.0f, 0.15f, 1.0f));
                    s.damage = clampf(s.damage + impactSpeed * 0.0045f, 0.0f, 1.0f);
                }
            }
        }

        // Ground height query (supports roads, elevated flyover + ramps, and underpass!)
        float gY = world.getGroundHeight(s.pos.x, s.pos.z, prevPos.y);
        float gAhead = world.getGroundHeight(s.pos.x + fwd.x * 1.5f, s.pos.z + fwd.z * 1.5f, prevPos.y);
        float gBehind = world.getGroundHeight(s.pos.x - fwd.x * 1.5f, s.pos.z - fwd.z * 1.5f, prevPos.y);
        s.groundPitch = lerpf(s.groundPitch, std::atan2(gAhead - gBehind, 3.0f), clampf(16.0f * h, 0.0f, 1.0f));

        if (s.pos.y <= gY + 0.08f && s.vertVel <= 0.1f) {
            s.pos.y = gY;
            s.vertVel = 0.0f;
            s.grounded = true;
        } else {
            s.vertVel -= 19.6f * h;
            s.pos.y += s.vertVel * h;
            if (s.pos.y < gY) {
                s.pos.y = gY;
                s.vertVel = 0.0f;
                s.grounded = true;
            } else {
                s.grounded = false;
            }
        }

        // Wheel spin visual
        s.wheelSpin += (vLong / spec.wheelRadius) * h;

        // Spring-damper visual body pitch (dive/squat) & roll
        float pitchScale = 1.0f / (spec.suspensionStiffness * 0.000045f);
        float targetPitch = clampf(-aLong * 0.0052f * pitchScale, -0.075f, 0.075f);
        float latG = vLong * s.yawRate;
        float rollScale = spec.isSUV ? 1.45f : (spec.isThreeWheeler ? 1.55f : 0.85f);
        float targetRoll = clampf(latG * 0.0046f * rollScale, -0.095f, 0.095f);

        float springK = 48.0f, dampC = 9.0f;
        s.pitchVel += ((targetPitch - s.bodyPitch) * springK - s.pitchVel * dampC) * h;
        s.rollVel += ((targetRoll - s.bodyRoll) * springK - s.rollVel * dampC) * h;
        s.bodyPitch += s.pitchVel * h;
        s.bodyRoll += s.rollVel * h;

        // 4-wheel visual compression
        float pComp = s.bodyPitch * spec.wheelbase * 0.35f;
        float rComp = s.bodyRoll * spec.width * 0.35f;
        s.suspCompression[0] = clampf(pComp - rComp, -0.08f, 0.08f);
        s.suspCompression[1] = clampf(pComp + rComp, -0.08f, 0.08f);
        s.suspCompression[2] = clampf(-pComp - rComp, -0.08f, 0.08f);
        s.suspCompression[3] = clampf(-pComp + rComp, -0.08f, 0.08f);

        // Slip & drift telemetry for tire screech & smoke particles
        float slip = clampf((std::fabs(vLat) - 1.6f) / 8.5f, 0.0f, 1.0f);
        if (input.handbrake && absLong > 5.0f) slip = std::max(slip, 0.72f);
        s.tireSlip = lerpf(s.tireSlip, slip, clampf(10.0f * h, 0.0f, 1.0f));
        s.isDrifting = s.tireSlip > 0.32f && speedMs > 5.0f;
        s.speedKmh = speedMs * 3.6f;
    }
}

} // namespace isd
