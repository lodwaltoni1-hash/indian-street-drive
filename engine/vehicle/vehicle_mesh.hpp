#pragma once

#include "../graphics/mesh.hpp"
#include "../core/types.hpp"

namespace isd {

// Multi-part GPU vehicle mesh so paint, glass, headlights, brake lights, wheels,
// steering wheel, and interior render with true PBR properties and dynamic animation.
struct VehicleModel {
    GpuMesh bodyPaint;        // Painted chassis (hood, roof, doors, fenders, bumper trim, spoiler)
    GpuMesh trimDark;         // Grille, diffuser, pillars, wipers, underbody, tires, wheel wells
    GpuMesh glass;            // Reflective windshield, side windows, rear glass
    GpuMesh interior;         // Dashboard, seats, center console, instrument cluster housing
    GpuMesh steeringWheel;    // Rotates with player steering angle in cockpit/chase views!
    GpuMesh headlights;       // Emissive headlight lenses + DRL bars
    GpuMesh brakeLights;      // Emissive tail/brake light bars
    GpuMesh mirrorsAndChrome; // Wing mirrors, badges, exhaust tips, door handles
    GpuMesh roofAccent;       // Auto-rickshaw green/yellow canopy or SUV roof rails

    // Customizable wheel meshes (tire + spoke rim + brake caliper)
    GpuMesh wheelTire;
    GpuMesh wheelRim;
    GpuMesh wheelCaliper;

    // Simplified LOD1/LOD2 body for distant AI traffic
    GpuMesh lodBody;

    // Wheel mounting offsets in local car space (+Z forward, +Y up, +X right)
    Vec3 wheelOffsets[4]; // 0=FL, 1=FR, 2=RL, 3=RR
    int wheelCount = 4;
    Vec3 steeringWheelPos{0.36f, 0.90f, 0.48f}; // Right-hand drive (Indian roads!)
    Vec3 cockpitEyePos{0.36f, 1.15f, 0.08f};
    Vec3 hoodEyePos{0.0f, 0.96f, 0.85f};
    Vec3 headlightPosL{-0.65f, 0.65f, 1.8f};
    Vec3 headlightPosR{0.65f, 0.65f, 1.8f};

    void destroy();
};

void buildVehicleModel(VehicleModel& out, const VehicleSpec& spec, int wheelStyleIndex);
void buildWheelStyleMeshes(VehicleModel& out, const VehicleSpec& spec, int wheelStyleIndex);

} // namespace isd
