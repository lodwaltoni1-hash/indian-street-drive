#include "CameraController.h"
#include "Math3D.h"
#include <cmath>

namespace isd {

void CameraController::cycleMode() {
    switch (mode_) {
        case CameraMode::Chase:     mode_ = CameraMode::Cockpit; break;
        case CameraMode::Cockpit:   mode_ = CameraMode::Hood; break;
        case CameraMode::Hood:      mode_ = CameraMode::Bumper; break;
        case CameraMode::Bumper:    mode_ = CameraMode::Cinematic; break;
        case CameraMode::Cinematic: mode_ = CameraMode::Chase; break;
        case CameraMode::Garage:    break;
    }
}

void CameraController::reset(const VehicleState& s) {
    smoothYaw_ = s.yaw;
    Vec3 fwd = forwardFromYaw(s.yaw);
    eye_ = s.pos - fwd * 6.5f + Vec3{0, 2.7f, 0};
    target_ = s.pos + fwd * 4.0f + Vec3{0, 1.1f, 0};
}

void CameraController::setOrbitDelta(float yawDelta, float pitchDelta, float zoomDelta) {
    orbitYaw_ = wrapAngle(orbitYaw_ + yawDelta * sensitivity_);
    orbitPitch_ = clampf(orbitPitch_ + pitchDelta * sensitivity_, 0.04f, 0.95f);
    garageDist_ = clampf(garageDist_ + zoomDelta, 3.2f, 11.5f);
}

void CameraController::update(float dt,
                              const VehicleState& s,
                              const VehicleSpec& spec,
                              const VehicleCpuModel& model,
                              const CityWorld& world,
                              GameMode gameMode,
                              float timeSec) {
    dt = clampf(dt, 0.001f, 0.05f);
    float yawDiff = wrapAngle(s.yaw - smoothYaw_);
    smoothYaw_ = wrapAngle(smoothYaw_ + yawDiff * (1.0f - std::exp(-7.5f * dt)));
    shakeAmt_ = expLerp(shakeAmt_, s.lastImpactStrength * 0.25f, 10.0f, dt);

    Vec3 carFwd = forwardFromYaw(s.yaw);
    Vec3 carRgt = rightFromYaw(s.yaw);
    Vec3 chaseFwd = forwardFromYaw(smoothYaw_ + orbitYaw_);

    CameraMode active = (gameMode == GameMode::Garage) ? CameraMode::Garage : mode_;
    Vec3 desiredEye = eye_;
    Vec3 desiredTarget = target_;
    float desiredFov = 62.0f;

    if (active == CameraMode::Garage) {
        float ang = orbitYaw_ + timeSec * 0.14f;
        float dist = garageDist_ * (spec.length / 4.2f);
        float h = std::sin(orbitPitch_) * dist + 0.9f;
        float horiz = std::cos(orbitPitch_) * dist;
        desiredEye = s.pos + Vec3{std::sin(ang) * horiz, h, std::cos(ang) * horiz};
        desiredTarget = s.pos + Vec3{0, spec.height * 0.55f, 0};
        desiredFov = 46.0f;
    } else if (active == CameraMode::Cockpit) {
        Vec3 localEye = model.cockpitEye;
        desiredEye = s.pos + carRgt * localEye.x + Vec3{0, localEye.y, 0} + carFwd * localEye.z;
        Vec3 lookDir = forwardFromYaw(s.yaw + orbitYaw_ * 0.45f);
        desiredTarget = desiredEye + lookDir * 24.0f + Vec3{0, -0.8f - std::sin(orbitPitch_ - 0.18f) * 3.0f, 0};
        desiredFov = 70.0f + clampf(s.speedKmh * 0.04f, 0.0f, 10.0f);
    } else if (active == CameraMode::Hood) {
        desiredEye = s.pos + Vec3{0, spec.height * 0.72f + 0.18f, 0} + carFwd * (spec.length * 0.28f);
        desiredTarget = desiredEye + carFwd * 28.0f + Vec3{0, -0.6f, 0};
        desiredFov = 68.0f + clampf(s.speedKmh * 0.04f, 0.0f, 12.0f);
    } else if (active == CameraMode::Bumper) {
        desiredEye = s.pos + Vec3{0, spec.groundClearance + 0.42f, 0} + carFwd * (spec.length * 0.52f);
        desiredTarget = desiredEye + carFwd * 30.0f + Vec3{0, 0.15f, 0};
        desiredFov = 74.0f + clampf(s.speedKmh * 0.05f, 0.0f, 14.0f);
    } else if (active == CameraMode::Cinematic) {
        float ang = s.yaw + 0.75f + std::sin(timeSec * 0.35f) * 1.1f;
        float dist = (spec.length * 1.95f) * distanceScale_;
        desiredEye = s.pos + Vec3{std::sin(ang) * dist, spec.height + 1.8f + std::sin(timeSec * 0.5f) * 0.6f, std::cos(ang) * dist};
        desiredTarget = s.pos + Vec3{0, spec.height * 0.5f, 0} + carFwd * 1.5f;
        desiredFov = 50.0f;
    } else {
        // Dynamic third-person Chase camera
        float speedBoost = clampf(s.speedKmh / 240.0f, 0.0f, 1.0f);
        float backDist = (spec.length * 1.48f + 0.9f + speedBoost * 1.4f + (s.nitroActive ? 0.9f : 0.0f)) * distanceScale_;
        float camH = spec.height * 1.15f + 1.15f + speedBoost * 0.25f;
        desiredEye = s.pos - chaseFwd * backDist + Vec3{0, camH, 0};
        desiredTarget = s.pos + carFwd * 5.2f + Vec3{0, spec.height * 0.62f, 0};
        desiredFov = 60.0f + speedBoost * 14.0f + (s.nitroActive ? 8.0f : 0.0f);
    }

    // Smooth camera damping (snappy cockpit, buttery chase/garage)
    float rate = (active == CameraMode::Cockpit || active == CameraMode::Hood || active == CameraMode::Bumper) ? 35.0f : 11.5f;
    eye_ = lerp3(eye_, desiredEye, 1.0f - std::exp(-rate * dt));
    target_ = lerp3(target_, desiredTarget, 1.0f - std::exp(-rate * 1.2f * dt));
    fovDeg_ = expLerp(fovDeg_, desiredFov, 7.5f, dt);

    // Keep camera above ground surface!
    float gY = world.getGroundHeight(eye_.x, eye_.z, s.pos.y);
    if (eye_.y < gY + 0.45f) eye_.y = gY + 0.45f;

    // Impact shake
    if (shakeAmt_ > 0.01f) {
        eye_.x += std::sin(timeSec * 58.0f) * shakeAmt_;
        eye_.y += std::cos(timeSec * 71.0f) * shakeAmt_ * 0.6f;
    }
}

void CameraController::computeMirrorView(const VehicleState& s, const VehicleSpec& /*spec*/, const VehicleCpuModel& model,
                                         Vec3& outEye, Vec3& outTarget) const {
    Vec3 fwd = forwardFromYaw(s.yaw);
    Vec3 rgt = rightFromYaw(s.yaw);
    outEye = s.pos + rgt * model.mirrorPos.x + Vec3{0, model.mirrorPos.y, 0} + fwd * (model.mirrorPos.z - 0.6f);
    outTarget = outEye - fwd * 40.0f + Vec3{0, -0.5f, 0};
}

} // namespace isd
