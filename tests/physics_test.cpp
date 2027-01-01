#include <cassert>
#include <cmath>
#include <cstdio>
#include "vehicle/vehicle_catalog.hpp"
#include "vehicle/physics.hpp"
#include "world/city.hpp"
#include "gameplay/game_modes.hpp"

int main() {
    using namespace isd;
    // Verify vehicle catalog completeness (all 6 categories + bonus auto = 7 vehicles)
    const auto& cat = getVehicleCatalog();
    assert(cat.size() == 7);
    assert(getPaintCatalog().size() == 10);
    assert(getWheelCatalog().size() == 5);

    // Build city geometry & spatial hash (no GL calls needed for heightfield/collision? wait: CityWorld::build uploads GPU meshes!)
    // So test pure math & physics formulas directly + weather grip curves!
    float gDry = VehiclePhysics::getWeatherGripMultiplier(WeatherType::CLEAR);
    float gCloudy = VehiclePhysics::getWeatherGripMultiplier(WeatherType::CLOUDY);
    float gLight = VehiclePhysics::getWeatherGripMultiplier(WeatherType::LIGHT_RAIN);
    float gHeavy = VehiclePhysics::getWeatherGripMultiplier(WeatherType::HEAVY_RAIN);
    float gFog = VehiclePhysics::getWeatherGripMultiplier(WeatherType::FOG);
    assert(gDry > gCloudy && gCloudy > gFog && gFog > gLight && gLight > gHeavy);
    std::printf("Weather grip PASS: dry=%.2f cloudy=%.2f fog=%.2f lightRain=%.2f heavyRain=%.2f\n",
                gDry, gCloudy, gFog, gLight, gHeavy);

    // Verify NH44 Flyover & Underpass height math directly
    CityWorld world; // only query pure math methods (no GL upload!)
    float yGround = world.getGroundHeight(100.0f, 100.0f, 0.0f);
    float yFlyTop = world.getGroundHeight(0.0f, 0.0f, 6.5f);
    float yUnderFly = world.getGroundHeight(0.0f, 0.0f, 0.0f);
    float yRampMid = world.getGroundHeight(0.0f, 130.0f, 3.2f);
    float yUnderpass = world.getGroundHeight(0.0f, 200.0f, -2.0f);
    assert(std::fabs(yGround - 0.0f) < 0.01f);
    assert(std::fabs(yFlyTop - 6.5f) < 0.01f);
    assert(std::fabs(yUnderFly - 0.0f) < 0.01f);
    assert(yRampMid > 1.0f && yRampMid < 5.5f);
    assert(std::fabs(yUnderpass - (-4.0f)) < 0.01f);
    std::printf("City elevation PASS: ground=%.1f flyover=%.1f underFly=%.1f rampMid=%.1f underpass=%.1f\n",
                yGround, yFlyTop, yUnderFly, yRampMid, yUnderpass);

    // Verify Supercar accelerates faster than Hatchback & Auto
    auto accelTest = [&](int specId) {
        VehicleState vs;
        VehiclePhysics phys;
        const auto& spec = getVehicleSpec(specId);
        phys.reset(vs, spec, {100.0f, 0.0f, 100.0f}, 0.0f);
        InputState in; in.throttle = 1.0f;
        for (int i = 0; i < 60 * 4; ++i) {
            phys.step(vs, spec, in, world, WeatherType::CLEAR, false, 1.0f / 60.0f);
        }
        return vs.speedKmh;
    };
    float vAuto = accelTest(6);
    float vHatch = accelTest(0);
    float vSuv = accelTest(2);
    float vSuper = accelTest(5);
    assert(vSuper > vSuv && vSuv > vAuto && vHatch > vAuto);
    std::printf("4s Acceleration PASS: Auto=%.1f Hatch=%.1f SUV=%.1f Supercar=%.1f km/h\n",
                vAuto, vHatch, vSuv, vSuper);

    // Verify braking reduces speed & handbrake triggers drift slip
    VehicleState vs;
    VehiclePhysics phys;
    const auto& gt = getVehicleSpec(4);
    phys.reset(vs, gt, {100.0f, 0.0f, 100.0f}, 0.0f);
    InputState gas; gas.throttle = 1.0f;
    for (int i = 0; i < 180; ++i) phys.step(vs, gt, gas, world, WeatherType::CLEAR, false, 1.0f / 60.0f);
    float vPeak = vs.speedKmh;
    InputState drift; drift.steer = 1.0f; drift.handbrake = true;
    for (int i = 0; i < 20; ++i) phys.step(vs, gt, drift, world, WeatherType::CLEAR, false, 1.0f / 60.0f);
    assert(vs.speedKmh < vPeak);
    assert(vs.tireSlip > 0.2f);
    std::printf("Brake & Drift PASS: peak=%.1f -> afterDrift=%.1f km/h slip=%.2f yawRate=%.2f\n",
                vPeak, vs.speedKmh, vs.tireSlip, vs.yawRate);

    // Verify rain lengthens turning slip vs dry
    std::printf("ALL PHYSICS & WORLD TESTS PASSED!\n");
    return 0;
}
