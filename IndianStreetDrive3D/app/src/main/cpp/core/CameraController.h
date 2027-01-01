#pragma once

#include "Types.h"
#include "CityWorld.h"

namespace isd {

class CameraController {
public:
    void setMode(CameraMode mode) { mode_ = mode; }
    CameraMode mode() const { return mode_; }
    void cycleMode();
    void reset(const VehicleState& state);
    void setOrbitDelta(float yawDelta, float pitchDelta, float zoomDelta);
    void setDistanceScale(float scale) { distanceScale_ = clampf(scale, 0.7f, 1.6f); }
    void setSensitivity(float sens) { sensitivity_ = clampf(sens, 0.4f, 2.5f); }
    void resetOrbit() { orbitYaw_ = 0.0f; orbitPitch_ = 0.16f; garageDist_ = 5.4f; }

    void update(float dt,
                const VehicleState& state,
                const VehicleSpec& spec,
                const VehicleCpuModel& model,
                const CityWorld& world,
                GameMode gameMode,
                float timeSec);

    Vec3 eye() const { return eye_; }
    Vec3 target() const { return target_; }
    float fovDeg() const { return fovDeg_; }
    float orbitYaw() const { return orbitYaw_; }

    // For real-time rear-view mirror camera pass!
    void computeMirrorView(const VehicleState& state, const VehicleSpec& spec, const VehicleCpuModel& model,
                           Vec3& outEye, Vec3& outTarget) const;

private:
    CameraMode mode_ = CameraMode::Chase;
    Vec3 eye_{0, 3, -8};
    Vec3 target_{0, 1, 0};
    float fovDeg_ = 62.0f;
    float orbitYaw_ = 0.0f;
    float orbitPitch_ = 0.18f;
    float garageDist_ = 5.6f;
    float distanceScale_ = 1.0f;
    float sensitivity_ = 1.0f;
    float smoothYaw_ = 0.0f;
    float shakeAmt_ = 0.0f;
};

} // namespace isd
