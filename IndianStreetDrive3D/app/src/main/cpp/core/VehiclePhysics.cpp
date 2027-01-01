#include "VehiclePhysics.h"
#include "CityWorld.h"
#include "Math3D.h"
#include <cmath>
#include <algorithm>

namespace isd {

namespace {
constexpr float kGravity = 9.81f;
constexpr float kAirDensity = 1.225f;

float engineTorqueCurve(float rpmNorm) {
    // Realistic peaking curve: solid low-end, peak around 0.72..0.85, slight falloff at redline
    if (rpmNorm < 0.0f) rpmNorm = 0.0f;
    if (rpmNorm > 1.1f) rpmNorm = 1.1f;
    float curve = 0.42f + 1.08f * std::sin(clampf(rpmNorm, 0.0f, 1.0f) * kPi * 0.72f);
    if (rpmNorm > 0.90f) {
        curve *= lerpf(1.0f, 0.72f, clampf((rpmNorm - 0.90f) / 0.20f, 0.0f, 1.0f));
    }
    return clampf(curve, 0.25f, 1.05f);
}

// Pacejka-lite lateral force curve
float tireLateralMu(float slipAngleRad, float baseGrip) {
    float B = 7.2f;
    float C = 1.38f;
    float s = std::fabs(slipAngleRad);
    float val = baseGrip * std::sin(C * std::atan(B * s));
    return (slipAngleRad >= 0.0f) ? val : -val;
}
} // namespace

float VehiclePhysics::getWeatherGripMultiplier(WeatherType weather) {
    switch (weather) {
        case WeatherType::Clear:     return 1.00f;
        case WeatherType::Cloudy:    return 0.96f;
        case WeatherType::LightRain: return 0.80f;
        case WeatherType::HeavyRain: return 0.66f;
        default:                     return 1.00f;
    }
}

void VehiclePhysics::reset(VehicleState& s, const VehicleSpec& spec, const Vec3& pos, float yaw) {
    s = VehicleState{};
    s.pos = pos;
    s.vel = {0, 0, 0};
    s.yaw = yaw;
    s.gear = 1;
    s.rpm = spec.idleRpm;
    s.engineOn = true;
    s.nitro = spec.nitroCapacity;
    s.fuel = 100.0f;
    s.health = 100.0f;
    s.headlightsOn = true;
    s.groundY = pos.y;
    for (int i = 0; i < 4; ++i) {
        s.wheels[i] = WheelState{};
        s.wheels[i].compression = 0.35f;
        s.wheels[i].restCompression = 0.35f;
        s.wheels[i].grounded = true;
        s.wheels[i].loadN = spec.massKg * kGravity * 0.25f;
    }
}

void VehiclePhysics::applyExternalCollision(VehicleState& s, const VehicleSpec& spec, const Vec3& push, float impactSpeed) {
    s.pos += push;
    Vec3 n = norm3({push.x, 0.0f, push.z});
    float vn = dot3(s.vel, n);
    if (vn < 0.0f) {
        s.vel -= n * (vn * 1.32f);
        s.vel.x *= 0.82f;
        s.vel.z *= 0.82f;
    }
    float dmg = clampf((impactSpeed - 4.0f) * 0.9f, 0.0f, 18.0f);
    if (dmg > 0.2f) {
        s.health = clampf(s.health - dmg * (1400.0f / std::max(600.0f, spec.massKg)), 5.0f, 100.0f);
        s.lastImpactStrength = std::max(s.lastImpactStrength, clampf(impactSpeed / 25.0f, 0.0f, 1.0f));
        s.pitchVel += (std::fabs(vn) * 0.04f);
    }
}

void VehiclePhysics::step(VehicleState& s,
                          const VehicleSpec& spec,
                          const InputState& input,
                          const CityWorld& world,
                          WeatherType weather,
                          bool arcadeAssist,
                          float dt) {
    dt = clampf(dt, 0.0005f, 0.05f);
    s.lastImpactStrength = std::max(0.0f, s.lastImpactStrength - dt * 2.5f);

    // Edge-triggered toggles are normally resolved once per frame before substeps,
    // handle them cleanly here if invoked directly (e.g., tests)
    if (input.toggleHeadlights) s.headlightsOn = !s.headlightsOn;
    if (input.toggleEngine) {
        s.engineOn = !s.engineOn;
        if (!s.engineOn) {
            s.nitroActive = false;
            s.rpm = lerpf(s.rpm, 0.0f, 0.5f);
        } else {
            s.rpm = spec.idleRpm;
        }
    }
    if (input.indicatorToggle == 1)
        s.indicators = (s.indicators == IndicatorState::Left) ? IndicatorState::Off : IndicatorState::Left;
    else if (input.indicatorToggle == 2)
        s.indicators = (s.indicators == IndicatorState::Right) ? IndicatorState::Off : IndicatorState::Right;
    else if (input.indicatorToggle == 3)
        s.indicators = (s.indicators == IndicatorState::Hazard) ? IndicatorState::Off : IndicatorState::Hazard;

    s.hornOn = input.horn;
    if (s.indicators != IndicatorState::Off) {
        s.indicatorBlinkTimer += dt;
        if (s.indicatorBlinkTimer >= 0.42f) {
            s.indicatorBlinkTimer = 0.0f;
            s.indicatorLit = !s.indicatorLit;
        }
    } else {
        s.indicatorLit = false;
        s.indicatorBlinkTimer = 0.0f;
    }

    // Basis vectors
    Vec3 fwd = forwardFromYaw(s.yaw);
    Vec3 rgt = rightFromYaw(s.yaw);
    s.forwardSpeed = dot3(s.vel, fwd);
    s.lateralSpeed = dot3(s.vel, rgt);
    s.speedMs = std::sqrt(s.vel.x * s.vel.x + s.vel.z * s.vel.z);
    s.speedKmh = s.speedMs * 3.6f;

    // Speed-sensitive steering
    float speedFactor = clampf(1.0f - (s.speedKmh / (spec.maxSpeedKmh * 1.45f)) * 0.58f, 0.34f, 1.0f);
    float targetSteer = clampf(input.steer, -1.0f, 1.0f) * spec.steerMaxRad * speedFactor;
    s.steerAngle = expLerp(s.steerAngle, targetSteer, spec.steerSpeed * (arcadeAssist ? 3.0f : 2.1f), dt);

    // Sample 4 wheel ground heights + surface properties
    float halfW = std::max(0.2f, spec.trackWidth * 0.5f);
    float halfL = spec.wheelbase * 0.5f;
    Vec3 wheelLocal[4] = {
        { halfW, 0.0f,  halfL}, // FL (+X left, +Z front)
        {-halfW, 0.0f,  halfL}, // FR (-X right, +Z front)
        { halfW, 0.0f, -halfL}, // RL
        {-halfW, 0.0f, -halfL}  // RR
    };

    float maxGroundY = -1000.0f;
    int groundedCount = 0;
    float weatherGrip = getWeatherGripMultiplier(weather);
    float surfGrip = 1.0f;
    float surfRough = 0.0f;
    float wheelHeights[4];

    for (int i = 0; i < 4; ++i) {
        Vec3 wp = s.pos + rgt * wheelLocal[i].x + fwd * wheelLocal[i].z;
        float gy = world.getGroundHeight(wp.x, wp.z, s.pos.y, &surfGrip, &surfRough);
        wheelHeights[i] = gy;
        float pen = (gy + spec.suspensionRest) - s.pos.y;
        float comp = clampf(pen / std::max(0.08f, spec.suspensionRest), 0.0f, 1.0f);
        s.wheels[i].compression = expLerp(s.wheels[i].compression, comp, 20.0f, dt);
        s.wheels[i].contactPoint = {wp.x, gy, wp.z};
        s.wheels[i].grounded = (s.pos.y <= gy + spec.suspensionRest + 0.14f);
        if (s.wheels[i].grounded) groundedCount++;
        if (gy > maxGroundY) maxGroundY = gy;
    }

    float centerGroundY = world.getGroundHeight(s.pos.x, s.pos.z, s.pos.y, &surfGrip, &surfRough);
    s.groundY = centerGroundY;
    s.surfaceGrip = surfGrip;
    s.surfaceRoughness = surfRough;
    s.distId = static_cast<int>(world.getDistrictAt(s.pos.x, s.pos.z));

    // Vertical suspension & airborne jump physics
    bool wasAirborne = s.airborne;
    float targetRideY = centerGroundY;
    if (s.pos.y > targetRideY + 0.35f || (s.vel.y > 1.5f && s.pos.y > targetRideY + 0.05f)) {
        s.airborne = true;
        s.airTime += dt;
        s.vel.y -= kGravity * dt;
        s.pos.y += s.vel.y * dt;
        // Slight nose dip in air
        s.pitchVel += (0.14f - s.pitch) * 1.4f * dt;
        if (s.pos.y <= targetRideY) {
            float impactV = -s.vel.y;
            s.pos.y = targetRideY;
            s.vel.y = 0.0f;
            s.airborne = false;
            if (wasAirborne && s.airTime > 0.35f) {
                float pts = clampf(s.airTime * 180.0f + s.speedKmh * 2.0f, 50.0f, 1800.0f);
                s.stuntScore += pts;
                s.lastJumpDistM = s.airTime * s.speedMs;
                s.lastImpactStrength = std::max(s.lastImpactStrength, clampf(impactV / 16.0f, 0.1f, 0.8f));
                for (int i = 0; i < 4; ++i) s.wheels[i].compression = 0.92f;
            }
            s.airTime = 0.0f;
        }
    } else {
        // Compute slope normal from sampled wheel heights
        float frontY = 0.5f * (wheelHeights[0] + wheelHeights[1]);
        float rearY  = 0.5f * (wheelHeights[2] + wheelHeights[3]);
        float leftY  = 0.5f * (wheelHeights[0] + wheelHeights[2]);
        float rightY = 0.5f * (wheelHeights[1] + wheelHeights[3]);
        // Only treat continuous ramps (ignore giant step cliffs > 1.8m)
        float slopePitch = 0.0f;
        if (std::fabs(frontY - rearY) < 2.0f) {
            slopePitch = -std::atan2(frontY - rearY, spec.wheelbase);
        }
        float slopeRoll = 0.0f;
        if (std::fabs(leftY - rightY) < 1.5f) {
            slopeRoll = std::atan2(leftY - rightY, std::max(0.8f, spec.trackWidth));
        }

        // Launch off ramp crest if slope drops abruptly while moving fast
        float lookAheadDist = std::max(0.8f, s.speedMs * 0.09f);
        float aheadY = world.getGroundHeight(s.pos.x + fwd.x * lookAheadDist, s.pos.z + fwd.z * lookAheadDist, s.pos.y);
        float prevSlopeY = (centerGroundY - s.pos.y);
        if (s.forwardSpeed > 14.0f && slopePitch < -0.10f && (aheadY < centerGroundY - 0.18f)) {
            float launchVy = std::sin(-slopePitch) * s.forwardSpeed * 0.95f;
            s.vel.y = std::max(s.vel.y, launchVy);
            s.airborne = true;
        } else if (std::fabs(prevSlopeY) < 1.2f) {
            float prevY = s.pos.y;
            s.pos.y = expLerp(s.pos.y, targetRideY, 22.0f, dt);
            s.vel.y = (s.pos.y - prevY) / dt;
            s.airborne = false;
            s.airTime = 0.0f;
        } else if (targetRideY < s.pos.y) {
            s.airborne = true;
            s.vel.y -= kGravity * dt;
            s.pos.y += s.vel.y * dt;
        } else {
            s.pos.y = targetRideY;
            s.vel.y = 0.0f;
            s.airborne = false;
        }

        // Base target pitch/roll from terrain slope (weight transfer added below)
        s.pitch = expLerp(s.pitch, slopePitch, 10.0f, dt);
        s.roll  = expLerp(s.roll, slopeRoll, 10.0f, dt);
    }

    // Gear shifting & RPM
    if (s.shiftTimer > 0.0f) s.shiftTimer -= dt;
    bool wantsReverse = input.reverse || (input.brake > 0.1f && s.forwardSpeed < 0.15f && input.throttle < 0.1f && !input.manualGearMode && s.gear == -1);
    if (input.manualGearMode && input.gearShiftRequest != 0) {
        int nextG = std::clamp(s.gear + input.gearShiftRequest, -1, spec.numGears);
        if (nextG != s.gear) {
            s.gear = nextG;
            s.shiftTimer = 0.14f;
        }
    } else if (!input.manualGearMode) {
        if (input.reverse && s.forwardSpeed < 1.2f) {
            s.gear = -1;
        } else if (input.throttle > 0.05f && s.gear <= 0 && !input.reverse) {
            s.gear = 1;
        } else if (s.gear >= 1) {
            float ratioNow = spec.gearRatios[s.gear];
            float wheelRpm = (std::fabs(s.forwardSpeed) / (kTwoPi * spec.wheelRadius)) * 60.0f;
            float estRpm = wheelRpm * ratioNow * spec.finalDrive;
            if (estRpm > spec.redlineRpm * 0.90f && s.gear < spec.numGears && s.shiftTimer <= 0.0f) {
                s.gear++;
                s.shiftTimer = 0.12f;
            } else if (estRpm < spec.peakRpm * 0.45f && s.gear > 1 && s.shiftTimer <= 0.0f) {
                s.gear--;
                s.shiftTimer = 0.10f;
            }
        }
    }

    float gearRatio = 0.0f;
    if (s.gear == -1) gearRatio = spec.gearRatios[0];
    else if (s.gear >= 1 && s.gear <= spec.numGears) gearRatio = spec.gearRatios[s.gear];

    float wheelRpm = (s.forwardSpeed / (kTwoPi * spec.wheelRadius)) * 60.0f;
    float coupledRpm = std::fabs(wheelRpm * gearRatio * spec.finalDrive);
    if (!s.engineOn) {
        s.rpm = expLerp(s.rpm, 0.0f, 6.0f, dt);
    } else {
        float targetRpm = std::max(spec.idleRpm + input.throttle * (spec.redlineRpm * 0.35f), coupledRpm);
        if (s.gear == 0) targetRpm = spec.idleRpm + input.throttle * (spec.redlineRpm - spec.idleRpm) * 0.92f;
        targetRpm = clampf(targetRpm, spec.idleRpm, spec.redlineRpm * 1.03f);
        s.rpm = expLerp(s.rpm, targetRpm, 14.0f, dt);
    }

    // Nitro boost
    bool canNitro = s.engineOn && input.nitro && s.nitro > 1.0f && input.throttle > 0.1f && s.gear >= 1;
    s.nitroActive = canNitro;
    if (canNitro) {
        s.nitro = std::max(0.0f, s.nitro - spec.nitroDrainRate * dt);
    } else {
        float driftRecharge = s.drifting ? 1.8f : 1.0f;
        s.nitro = std::min(spec.nitroCapacity, s.nitro + spec.nitroRechargeRate * driftRecharge * dt);
    }

    // Fuel consumption (gentle so player enjoys driving!)
    if (s.engineOn && s.fuel > 0.0f) {
        float rate = 0.015f + input.throttle * 0.06f + (s.nitroActive ? 0.04f : 0.0f);
        s.fuel = std::max(0.0f, s.fuel - rate * dt);
    }

    // Compute longitudinal & lateral forces if grounded (at least 1 wheel)
    float totalGrip = spec.tireGrip * surfGrip * weatherGrip;
    float longForce = 0.0f;
    float latForce = 0.0f;
    float accelInput = (s.engineOn && s.fuel > 0.1f) ? clampf(input.throttle, 0.0f, 1.0f) : 0.0f;
    float brakeInput = clampf(input.brake, 0.0f, 1.0f);
    s.braking = false;
    s.reversing = (s.gear == -1 && (input.reverse || s.forwardSpeed < -0.5f));
    s.handbrakeOn = input.handbrake;

    float maxSpeedMs = (spec.maxSpeedKmh / 3.6f) * (s.nitroActive ? 1.18f : 1.0f);
    if (groundedCount > 0 && !s.airborne) {
        // Drive force from RPM torque curve * gear ratio * final drive * drivetrain eff / wheel radius
        if (s.shiftTimer <= 0.0f && gearRatio != 0.0f) {
            float rpmNorm = (s.rpm - spec.idleRpm) / std::max(100.0f, spec.redlineRpm - spec.idleRpm);
            float tCurve = engineTorqueCurve(rpmNorm);
            if (s.gear == -1) {
                float revThrottle = input.reverse ? std::max(accelInput, 0.65f) : (wantsReverse ? brakeInput : accelInput);
                if (s.engineOn && s.fuel > 0.1f) {
                    longForce -= spec.maxTorqueNm * 0.62f * tCurve * std::fabs(gearRatio) * spec.finalDrive * revThrottle / spec.wheelRadius * 0.52f;
                }
                if (s.forwardSpeed < -12.5f) longForce = std::max(longForce, 0.0f);
            } else if (s.gear >= 1) {
                float driveEff = (spec.driveType == DriveType::AWD) ? 0.92f : 0.84f;
                float rawForce = spec.maxTorqueNm * tCurve * gearRatio * spec.finalDrive * accelInput / spec.wheelRadius * driveEff;
                if (s.nitroActive) rawForce *= spec.nitroPower;
                // Smooth top speed limiter
                if (s.forwardSpeed > maxSpeedMs * 0.90f) {
                    rawForce *= clampf(1.0f - (s.forwardSpeed - maxSpeedMs * 0.90f) / (maxSpeedMs * 0.12f), 0.0f, 1.0f);
                }
                longForce += rawForce;
            }
        }

        // Brakes (when not acting as reverse pedal)
        if (brakeInput > 0.02f && !(s.gear == -1 && wantsReverse && !input.manualGearMode)) {
            if (s.forwardSpeed > 0.25f) {
                longForce -= spec.brakeForceN * brakeInput;
                s.braking = true;
            } else if (s.forwardSpeed < -0.25f) {
                longForce += spec.brakeForceN * brakeInput;
                s.braking = true;
            } else {
                s.vel.x *= 0.6f; s.vel.z *= 0.6f;
                s.braking = true;
            }
        }

        // Handbrake slows & breaks rear traction
        if (input.handbrake) {
            if (std::fabs(s.forwardSpeed) > 0.4f) {
                longForce -= (s.forwardSpeed > 0 ? 1.0f : -1.0f) * spec.brakeForceN * 0.68f;
            }
            s.braking = true;
        }

        // Rolling resistance & aero drag
        float drag = 0.5f * kAirDensity * spec.dragCoeff * spec.frontalArea * s.forwardSpeed * std::fabs(s.forwardSpeed);
        float rolling = 0.014f * spec.massKg * kGravity * (s.forwardSpeed > 0.0f ? 1.0f : (s.forwardSpeed < 0.0f ? -1.0f : 0.0f));
        longForce -= (drag + rolling);

        // Lateral tire grip (Pacejka-lite) + yaw dynamics
        float slipAngle = std::atan2(s.lateralSpeed, std::fabs(s.forwardSpeed) + 1.5f);
        float effLatGrip = spec.lateralGrip * surfGrip * weatherGrip;
        if (input.handbrake) effLatGrip *= 0.46f;
        if (arcadeAssist) effLatGrip *= 1.18f;

        float latMu = tireLateralMu(-slipAngle, effLatGrip);
        latForce = latMu * spec.massKg * kGravity * 0.92f;
        // Clamp lateral force to prevent overshoot instability at low speeds
        float maxLatF = std::fabs(s.lateralSpeed) * spec.massKg / std::max(dt, 0.008f);
        latForce = clampf(latForce, -maxLatF, maxLatF);

        // Clamp total traction circle slightly so accel+turn feels authentic
        float maxTraction = spec.massKg * kGravity * totalGrip * (s.nitroActive ? 1.35f : 1.05f);
        longForce = clampf(longForce, -maxTraction * 1.4f, maxTraction * 1.15f);

        // Integrate linear velocity
        Vec3 totalForce = fwd * longForce + rgt * latForce;
        s.vel.x += (totalForce.x / spec.massKg) * dt;
        s.vel.z += (totalForce.z / spec.massKg) * dt;

        // Angular yaw velocity from bicycle turning model + drift oversteer
        float moveSign = (s.forwardSpeed >= -0.2f) ? 1.0f : -1.0f;
        float steerNorm = s.steerAngle / std::max(0.1f, spec.steerMaxRad);
        float minTurnSpeed = clampf(std::fabs(s.forwardSpeed) / 3.2f, 0.0f, 1.0f);
        float baseYawRate = -steerNorm * moveSign * (std::fabs(s.forwardSpeed) / std::max(1.2f, spec.wheelbase)) * std::tan(spec.steerMaxRad) * 0.86f;
        // Handbrake / RWD throttle kick-out for satisfying drifting!
        float oversteerBoost = 1.0f;
        if (input.handbrake && std::fabs(s.forwardSpeed) > 6.0f) {
            oversteerBoost = 1.55f;
        } else if (spec.driveType == DriveType::RWD && accelInput > 0.7f && std::fabs(steerNorm) > 0.35f && s.forwardSpeed > 9.0f) {
            oversteerBoost = arcadeAssist ? 1.15f : 1.30f;
        }
        float desiredYawVel = clampf(baseYawRate * oversteerBoost, -2.85f, 2.85f) * minTurnSpeed;
        s.yawVel = expLerp(s.yawVel, desiredYawVel, (input.handbrake ? 7.5f : 9.5f) * (0.7f + 0.5f * spec.driftStability), dt);
        s.yaw = wrapAngle(s.yaw + s.yawVel * dt);

        // Apply subtle drift stability assist
        float slipDeg = std::fabs(slipAngle * kRadToDeg);
        s.driftAngleDeg = slipDeg;
        s.drifting = (s.speedKmh > 26.0f && (slipDeg > 13.5f || (input.handbrake && std::fabs(steerNorm) > 0.2f && s.speedKmh > 22.0f)));
        if (s.drifting) {
            float pts = (slipDeg * 0.9f + s.speedKmh * 0.45f) * dt * s.driftCombo;
            s.driftScore += pts;
            s.driftCombo = std::min(5.0f, s.driftCombo + dt * 0.22f);
            s.driftBankTimer = 2.0f;
            if (s.driftScore > s.bestDrift) s.bestDrift = s.driftScore;
            if (arcadeAssist && slipDeg > 48.0f) {
                // Keep arcade drifts controllable
                s.vel -= rgt * (s.lateralSpeed * dt * 2.5f);
            }
        } else {
            if (s.driftBankTimer > 0.0f) {
                s.driftBankTimer -= dt;
                if (s.driftBankTimer <= 0.0f) s.driftCombo = 1.0f;
            }
        }

        // Dynamic weight transfer (pitch on accel/brake, roll on cornering)
        float longAccelG = (longForce / spec.massKg) / kGravity;
        float latAccelG = (s.forwardSpeed * s.yawVel) / kGravity;
        float suspScale = 1.0f / std::max(0.55f, spec.suspensionStiffness / 42000.0f);
        float targetPitchDelta = clampf(-longAccelG * 0.055f * suspScale, -0.09f, 0.09f);
        float targetRollDelta  = clampf(latAccelG * 0.068f * (spec.cogHeight / 0.50f) * suspScale, -0.14f, 0.14f);
        s.pitch += (targetPitchDelta) * clampf(dt * 8.0f, 0.0f, 0.25f);
        s.roll  += (targetRollDelta)  * clampf(dt * 8.0f, 0.0f, 0.25f);
        s.pitch = clampf(s.pitch, -0.35f, 0.35f);
        s.roll  = clampf(s.roll, -0.24f, 0.24f);

        // Per-wheel loads, spin, slip
        float baseLoad = spec.massKg * kGravity * 0.25f;
        float longTransfer = clampf(longAccelG * baseLoad * 0.42f, -baseLoad * 0.6f, baseLoad * 0.6f);
        float latTransfer  = clampf(latAccelG  * baseLoad * 0.48f, -baseLoad * 0.6f, baseLoad * 0.6f);
        s.wheels[0].loadN = std::max(100.0f, baseLoad - longTransfer + latTransfer);
        s.wheels[1].loadN = std::max(100.0f, baseLoad - longTransfer - latTransfer);
        s.wheels[2].loadN = std::max(100.0f, baseLoad + longTransfer + latTransfer);
        s.wheels[3].loadN = std::max(100.0f, baseLoad + longTransfer - latTransfer);

        for (int i = 0; i < 4; ++i) {
            bool isFront = (i < 2);
            s.wheels[i].steerAngle = isFront ? s.steerAngle : 0.0f;
            float targetAngVel = s.forwardSpeed / std::max(0.15f, spec.wheelRadius);
            if (!isFront && input.handbrake) targetAngVel = 0.0f;
            if (!isFront && s.drifting && accelInput > 0.4f) targetAngVel *= 1.45f;
            s.wheels[i].angularVel = targetAngVel;
            s.wheels[i].spinAngle += targetAngVel * dt;
            s.wheels[i].slipRatio = (!isFront && (input.handbrake || s.drifting)) ? clampf(0.4f + accelInput * 0.6f, 0.0f, 1.0f) : clampf(std::fabs(longAccelG) * 0.25f, 0.0f, 0.8f);
            s.wheels[i].slipAngle = slipAngle;
        }

        // Complete stop hysteresis so parked cars don't creep
        if (accelInput < 0.02f && !input.reverse && s.speedMs < 0.16f && (brakeInput > 0.05f || input.handbrake || std::fabs(s.pitch) < 0.04f)) {
            s.vel.x *= 0.85f;
            s.vel.z *= 0.85f;
            if (s.speedMs < 0.06f) { s.vel.x = 0.0f; s.vel.z = 0.0f; }
        }
    } else {
        // Still spin wheels slowly by inertia while airborne
        for (int i = 0; i < 4; ++i) {
            s.wheels[i].steerAngle = (i < 2) ? s.steerAngle : 0.0f;
            s.wheels[i].spinAngle += s.wheels[i].angularVel * dt;
            s.wheels[i].angularVel *= 0.992f;
            s.wheels[i].compression = expLerp(s.wheels[i].compression, 0.05f, 8.0f, dt);
        }
    }

    // Integrate position
    Vec3 prevPos = s.pos;
    s.pos.x += s.vel.x * dt;
    s.pos.z += s.vel.z * dt;

    // Resolve static world collisions (buildings, pillars, arena walls, map bounds)
    float radius = spec.width * 0.52f;
    Vec3 push{0, 0, 0};
    if (world.resolveCircleCollision(s.pos.x, s.pos.z, s.pos.y, radius, push)) {
        float impact = std::fabs(dot3(s.vel, norm3({push.x, 0, push.z})));
        applyExternalCollision(s, spec, push, impact);
    }

    s.totalDistanceM += distXZ(prevPos, s.pos);
}

} // namespace isd
