#pragma once

#include "../math/math.hpp"
#include "../core/types.hpp"

namespace isd {

class CityWorld;
struct VehicleState;
struct VehicleModel;

class CameraController {
public:
    void setMode(CameraMode mode) { mode_ = mode; }
    CameraMode mode() const { return mode_; }
    void cycleMode() {
        mode_ = static_cast<CameraMode>((int(mode_) + 1) % 4);
    }

    void reset(const VehicleState& vs);
    void update(float dt, const VehicleState& vs, const VehicleSpec& spec,
                const VehicleModel& model, const CityWorld& world,
                GameMode gameMode, float aspect, float orbitYawOffset);

    const Vec3& eye() const { return eye_; }
    const Vec3& target() const { return target_; }
    const Vec3& up() const { return up_; }
    float fovDeg() const { return fovDeg_; }
    const Mat4& view() const { return view_; }
    const Mat4& proj() const { return proj_; }
    const Mat4& viewProj() const { return viewProj_; }
    const Frustum& frustum() const { return frustum_; }

private:
    CameraMode mode_ = CameraMode::CHASE;
    Vec3 eye_{0, 4, -10};
    Vec3 target_{0, 1, 0};
    Vec3 up_{0, 1, 0};
    float fovDeg_ = 60.0f;
    float cinematicAngle_ = 0.45f;
    float smoothYaw_ = 0.0f;
    Mat4 view_ = Mat4::identity();
    Mat4 proj_ = Mat4::identity();
    Mat4 viewProj_ = Mat4::identity();
    Frustum frustum_;
};

} // namespace isd
