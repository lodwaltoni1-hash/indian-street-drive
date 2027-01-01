#include "camera.hpp"
#include "../vehicle/physics.hpp"
#include "../vehicle/vehicle_mesh.hpp"
#include "../world/city.hpp"
#include <cmath>

namespace isd {

void CameraController::reset(const VehicleState& vs) {
    smoothYaw_ = vs.yaw;
    Vec3 fwd = vs.forward();
    eye_ = vs.pos - fwd * 7.2f + Vec3{0, 3.0f, 0};
    target_ = vs.pos + fwd * 3.0f + Vec3{0, 1.35f, 0};
    fovDeg_ = 60.0f;
}

void CameraController::update(float dt, const VehicleState& vs, const VehicleSpec& spec,
                              const VehicleModel& model, const CityWorld& world,
                              GameMode gameMode, float aspect, float orbitYawOffset) {
    cinematicAngle_ += dt * (gameMode == GameMode::GARAGE ? 0.55f : 0.32f);

    float yawDiff = wrapAngle(vs.yaw - smoothYaw_);
    smoothYaw_ = wrapAngle(smoothYaw_ + yawDiff * clampf(6.5f * dt, 0.0f, 1.0f));

    Vec3 desiredEye = eye_;
    Vec3 desiredTarget = target_;
    float desiredFov = 60.0f;

    // Matrix from car chassis local -> world
    Mat4 carMat = Mat4::trs(vs.pos, vs.yaw, -vs.groundPitch + vs.bodyPitch, vs.bodyRoll);

    if (gameMode == GameMode::MENU) {
        float ang = cinematicAngle_ * 0.48f + 0.55f;
        float dist = spec.length * 1.95f + 2.2f;
        desiredTarget = vs.pos + Vec3{0.0f, spec.height * 0.55f, 0.4f};
        desiredEye = desiredTarget + Vec3{std::sin(ang) * dist, 1.95f + std::sin(ang * 0.7f) * 0.35f, std::cos(ang) * dist};
        desiredFov = 50.0f;
    } else if (gameMode == GameMode::GARAGE) {
        float ang = cinematicAngle_ * 0.35f + orbitYawOffset;
        float dist = spec.length * 1.55f + 1.4f;
        desiredTarget = vs.pos + Vec3{0.0f, spec.height * 0.50f, 0.0f};
        desiredEye = desiredTarget + Vec3{std::sin(ang) * dist, 1.25f, std::cos(ang) * dist};
        desiredFov = 46.0f;
    } else {
        switch (mode_) {
            case CameraMode::CHASE: {
                Vec3 backDir{-std::sin(smoothYaw_), 0.0f, -std::cos(smoothYaw_)};
                float speedBoost = clampf(vs.speedKmh / 240.0f, 0.0f, 1.0f);
                float dist = spec.length * 1.42f + 1.6f + speedBoost * 1.35f;
                float height = spec.height * 1.28f + 0.95f;
                desiredTarget = vs.pos + Vec3{std::sin(vs.yaw) * 2.8f, spec.height * 0.78f, std::cos(vs.yaw) * 2.8f};
                desiredEye = vs.pos + backDir * dist + Vec3{0.0f, height, 0.0f};
                desiredFov = 58.0f + speedBoost * 14.0f;
                break;
            }
            case CameraMode::COCKPIT: {
                Vec3 localEye = model.cockpitEyePos;
                Vec3 localTgt = localEye + Vec3{0.0f, -0.04f, 12.0f};
                desiredEye = carMat.transformPoint(localEye);
                desiredTarget = carMat.transformPoint(localTgt);
                desiredFov = 68.0f;
                break;
            }
            case CameraMode::HOOD: {
                Vec3 localEye = model.hoodEyePos;
                Vec3 localTgt = localEye + Vec3{0.0f, -0.08f, 18.0f};
                desiredEye = carMat.transformPoint(localEye);
                desiredTarget = carMat.transformPoint(localTgt);
                desiredFov = 66.0f + clampf(vs.speedKmh / 260.0f, 0.0f, 1.0f) * 10.0f;
                break;
            }
            case CameraMode::CINEMATIC: {
                float ang = vs.yaw + cinematicAngle_ * 0.9f + orbitYawOffset;
                float dist = spec.length * 2.1f + 2.4f;
                desiredTarget = vs.pos + Vec3{0.0f, spec.height * 0.55f, 0.0f};
                desiredEye = desiredTarget + Vec3{std::sin(ang) * dist, 2.4f + std::sin(cinematicAngle_ * 0.5f) * 0.8f, std::cos(ang) * dist};
                desiredFov = 52.0f;
                break;
            }
        }
    }

    // Camera collision handling against buildings & ground (for exterior views!)
    if (mode_ == CameraMode::CHASE || mode_ == CameraMode::CINEMATIC || gameMode == GameMode::MENU) {
        Vec3 ray = desiredEye - desiredTarget;
        float fullLen = ray.length();
        if (fullLen > 0.5f) {
            Vec3 step = ray / 8.0f;
            Vec3 probe = desiredTarget;
            Vec3 dummyPush;
            for (int i = 1; i <= 8; ++i) {
                probe += step;
                if (world.resolveCircleCollision(probe.x, probe.y, probe.z, 0.45f, dummyPush)) {
                    desiredEye = desiredTarget + step * float(std::max(1, i - 1));
                    break;
                }
            }
        }
        float minY = world.getGroundHeight(desiredEye.x, desiredEye.z, vs.pos.y) + 0.65f;
        if (desiredEye.y < minY) desiredEye.y = minY;
    }

    float blend = (mode_ == CameraMode::COCKPIT || mode_ == CameraMode::HOOD) && gameMode >= GameMode::FREE_ROAM
                  ? clampf(26.0f * dt, 0.0f, 1.0f)
                  : clampf(8.5f * dt, 0.0f, 1.0f);

    eye_ = Vec3::lerp(eye_, desiredEye, blend);
    target_ = Vec3::lerp(target_, desiredTarget, clampf(14.0f * dt, 0.0f, 1.0f));
    fovDeg_ = lerpf(fovDeg_, desiredFov, clampf(6.0f * dt, 0.0f, 1.0f));

    view_ = Mat4::lookAt(eye_, target_, up_);
    proj_ = Mat4::perspective(fovDeg_ * DEG2RAD, std::max(0.5f, aspect), 0.15f, 750.0f);
    viewProj_ = proj_ * view_;
    frustum_.setFromVP(viewProj_);
}

} // namespace isd
