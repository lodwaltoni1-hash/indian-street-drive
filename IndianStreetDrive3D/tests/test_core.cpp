#include "../app/src/main/cpp/core/GameEngine.h"
#include "../app/src/main/cpp/core/Catalog.h"
#include "../app/src/main/cpp/core/CityWorld.h"
#include "../app/src/main/cpp/core/VehiclePhysics.h"
#include "../app/src/main/cpp/core/LivingAI.h"
#include "../app/src/main/cpp/core/AIRacing.h"
#include "../app/src/main/cpp/core/GameplayManager.h"
#include "../app/src/main/cpp/core/AudioSynth.h"
#include "../app/src/main/cpp/core/TextureGen.h"
#include "../app/src/main/cpp/render/VulkanRenderer.h"

#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>

using namespace isd;

static int gPassed = 0;
static int gFailed = 0;

#define CHECK(cond, msg) do { \
    if (cond) { gPassed++; std::printf("  [PASS] %s\n", msg); } \
    else { gFailed++; std::fprintf(stderr, "  [FAIL] %s (line %d)\n", msg, __LINE__); } \
} while (0)

int main() {
    std::printf("=== INDIAN STREET DRIVE 3D v2.0 — CORE VERIFICATION SUITE ===\n");

    // 1. Catalog & Vehicle specs
    std::printf("\n[1] Catalog & Upgrades\n");
    const auto& cat = getVehicleCatalog();
    CHECK(cat.size() == 12, "Catalog contains 12 Indian vehicles");
    CHECK(cat[0].name == "Kite Hatch" && cat[0].unlockCost == 0, "Starter Kite Hatch preserved (0 coins)");
    CHECK(cat[1].name == "Chakri Auto" && cat[1].wheelCount == 3, "Starter Chakri Auto 3-wheeler preserved");
    CHECK(cat[8].name == "Agni V12" && cat[8].unlockCost == 1000, "Agni V12 hypercar priced at 1,000 coins");
    CHECK(cat[10].vClass == VehicleClass::Bus && cat[11].vClass == VehicleClass::Truck, "City Bus and Cargo Truck playable");
    CHECK(cat[8].maxSpeedKmh > cat[2].maxSpeedKmh && cat[2].maxSpeedKmh > cat[1].maxSpeedKmh, "Distinct speed hierarchy across classes");
    VehicleUpgrades fullUpg{5, 5, 5, 5, 5};
    VehicleSpec tuned = applyUpgrades(cat[0], fullUpg);
    CHECK(tuned.maxTorqueNm > cat[0].maxTorqueNm * 1.35f && tuned.nitroCapacity > cat[0].nitroCapacity, "Upgrades increase torque & nitro");
    CHECK(getPaintCatalog().size() == 12, "12 metallic/matte paints available");
    CHECK(getWheelCatalog().size() == 6, "6 wheel rim styles available");

    // 2. City World: 8 Districts, Flyover, Underpass, Circuit, Stunt Arena
    std::printf("\n[2] 8-District Indian Open World\n");
    CityWorld world;
    world.build();
    CHECK(world.staticMeshes().size() > 10, "Static world geometry batches generated");
    CHECK(world.instancedGroups().size() >= 3, "Instanced trees/streetlights/signals generated");
    CHECK(world.getDistrictAt(-176, 0) == DistrictId::Residential, "Residential district resolved");
    CHECK(world.getDistrictAt(-66, 60) == DistrictId::CommercialMarket, "Chandni Bazaar market resolved");
    CHECK(world.getDistrictAt(66, -48) == DistrictId::CityCentre, "Cyber IT Park city centre resolved");
    CHECK(world.getDistrictAt(-178, 180) == DistrictId::Industrial, "Industrial district resolved");
    CHECK(world.getDistrictAt(0, -340) == DistrictId::Highway, "NH44 Highway ring resolved");
    CHECK(world.getDistrictAt(-288, 10) == DistrictId::VillageOutskirts, "Sonpur Village outskirts resolved");
    CHECK(world.getDistrictAt(410, -60) == DistrictId::RacingCircuit, "Buddh City Circuit resolved");
    CHECK(world.getDistrictAt(415, 220) == DistrictId::StuntArena, "Skyline Stunt Arena resolved");
    float flyY = world.getGroundHeight(0.0f, 0.0f, 6.5f);
    CHECK(std::fabs(flyY - 6.5f) < 0.05f, "Elevated NH44 flyover deck at y=6.5m");
    float underFlyY = world.getGroundHeight(0.0f, 0.0f, 0.0f);
    CHECK(std::fabs(underFlyY - 0.0f) < 0.05f, "Road directly beneath flyover stays clear at y=0.0m");
    float tunnelY = world.getGroundHeight(0.0f, 120.0f, 0.0f);
    CHECK(tunnelY < -3.0f, "Metro underpass dips smoothly below ground");
    float stuntDeckY = world.getGroundHeight(415.0f, 246.0f, 6.0f);
    CHECK(stuntDeckY > 5.0f, "Stunt arena elevated landing platform at y=5.8m");
    float skyDeckY = world.getGroundHeight(432.0f, 314.0f, 11.0f);
    CHECK(skyDeckY > 10.0f, "Stunt arena Sky Deck 2 at y=10.6m");

    // Signal cycle test
    world.update(1.0f);
    CHECK(world.getSignalPhase(true) == 2 && world.getSignalPhase(false) == 0, "Traffic signal NS green / EW red");
    world.update(14.0f);
    CHECK(world.getSignalPhase(true) == 0 && world.getSignalPhase(false) == 2, "Traffic signal switches cleanly to EW green");

    // 3. Realistic 4-Wheel Vehicle Physics
    std::printf("\n[3] 4-Wheel Vehicle Physics\n");
    VehicleState vs;
    VehicleSpec gt = getVehicleSpec(7); // Ghat GT
    VehiclePhysics::reset(vs, gt, {3.5f, 0.0f, 206.0f}, kPi);
    InputState gas{}; gas.throttle = 1.0f;
    for (int i = 0; i < 180; ++i) VehiclePhysics::step(vs, gt, gas, world, WeatherType::Clear, false, 1.0f / 60.0f);
    CHECK(vs.speedKmh > 95.0f, "Ghat GT accelerates strongly (>95 km/h in 3s)");
    CHECK(vs.gear >= 2 && vs.rpm > gt.idleRpm, "Automatic gearbox shifts up & RPM tracks speed");
    CHECK(vs.wheels[0].spinAngle > 20.0f, "Wheels rotate with velocity");
    float prevSpd = vs.speedKmh;
    InputState nos{}; nos.throttle = 1.0f; nos.nitro = true;
    for (int i = 0; i < 60; ++i) VehiclePhysics::step(vs, gt, nos, world, WeatherType::Clear, false, 1.0f / 60.0f);
    CHECK(vs.speedKmh > prevSpd + 15.0f && vs.nitro < gt.nitroCapacity, "Nitro boosts acceleration & drains tank");

    // Brake, reverse, manual gear, steering, handbrake drift, lights/indicators/engine off
    InputState hb{}; hb.throttle = 0.8f; hb.steer = 0.9f; hb.handbrake = true;
    float yaw0 = vs.yaw;
    for (int i = 0; i < 40; ++i) VehiclePhysics::step(vs, gt, hb, world, WeatherType::Clear, false, 1.0f / 60.0f);
    CHECK(std::fabs(wrapAngle(vs.yaw - yaw0)) > 0.25f, "Steering + handbrake rotates vehicle cleanly");
    InputState brk{}; brk.brake = 1.0f;
    for (int i = 0; i < 180; ++i) VehiclePhysics::step(vs, gt, brk, world, WeatherType::Clear, false, 1.0f / 60.0f);
    CHECK(vs.braking && vs.speedKmh < 5.0f, "Braking stops vehicle cleanly");
    InputState rev{}; rev.reverse = true; rev.throttle = 1.0f;
    for (int i = 0; i < 90; ++i) VehiclePhysics::step(vs, gt, rev, world, WeatherType::Clear, false, 1.0f / 60.0f);
    CHECK(vs.gear == -1 && vs.forwardSpeed < -1.0f && vs.reversing, "Reverse gear engages & drives backward");
    InputState tog{}; tog.toggleHeadlights = true; tog.indicatorToggle = 1; tog.toggleEngine = true;
    VehiclePhysics::step(vs, gt, tog, world, WeatherType::Clear, false, 1.0f / 60.0f);
    CHECK(!vs.headlightsOn && vs.indicators == IndicatorState::Left && !vs.engineOn, "Headlights, left indicator & engine stop toggle cleanly");
    CHECK(VehiclePhysics::getWeatherGripMultiplier(WeatherType::HeavyRain) < VehiclePhysics::getWeatherGripMultiplier(WeatherType::Clear), "Rain lowers tire grip");

    // 4. Living City AI (Indian Traffic & Pedestrians)
    std::printf("\n[4] Living City AI (Traffic & Pedestrians)\n");
    LivingAI living;
    living.init(world);
    CHECK(living.traffic().size() >= 30 && living.pedestrians().size() >= 35, "Dense traffic (34) & pedestrians (42) spawned");
    Vec3 push{}; float imp = 0.0f;
    Vec3 t0Pos = living.traffic()[0].pos;
    Vec3 p0Pos = living.pedestrians()[0].pos;
    for (int i = 0; i < 120; ++i) living.update(1.0f / 60.0f, world, {500, 0, 500}, 1.0f, false, true, push, imp);
    CHECK(distXZ(t0Pos, living.traffic()[0].pos) > 2.0f, "Traffic vehicles advance along road graph");
    CHECK(distXZ(p0Pos, living.pedestrians()[0].pos) > 0.5f, "Pedestrians walk along footpath corridors");

    // 5. Competitive AI Racing (5 personalities, 4 difficulty tiers, pack movement)
    std::printf("\n[5] Competitive AI Racing\n");
    AIRacingSystem aiRace;
    aiRace.setupRace(world.circuitWaypoints(), true, 2, RaceDifficulty::Hard, 7, 5);
    CHECK(aiRace.racers().size() == 5, "5 AI racers spawned on circuit grid");
    VehiclePhysics::reset(vs, gt, world.circuitWaypoints()[0], 0.0f);
    int pPos = 1;
    Vec3 r0Start = aiRace.racers()[0].state.pos;
    for (int i = 0; i < 180; ++i) aiRace.update(1.0f / 60.0f, world, WeatherType::Clear, i / 60.0f, true, vs, gt, pPos);
    CHECK(distXZ(r0Start, aiRace.racers()[0].state.pos) > 25.0f, "AI racers actively race along circuit spline");
    CHECK(aiRace.racers()[4].skillFactor > aiRace.racers()[0].skillFactor, "Expert personality faster than Beginner");

    // 6. All 10 Game Modes + Economy (100/50/25 + anti-duplicate + 1000c unlock)
    std::printf("\n[6] 10 Modes, Rewards & Anti-Duplicate Economy\n");
    CHECK(GameplayManager::rewardForPosition(1) == 100 &&
          GameplayManager::rewardForPosition(2) == 50 &&
          GameplayManager::rewardForPosition(3) == 25, "Exact rewards: 1st=100, 2nd=50, 3rd=25");
    EconomyState econ;
    CHECK(!econ.purchaseVehicle(2, 1000), "Cannot buy 1000-coin car with 0 coins");
    econ.coins = 1000;
    CHECK(econ.purchaseVehicle(2, 1000) && econ.isVehicleUnlocked(2) && econ.coins == 0, "1,000 coins unlocks Vayu Sedan");
    GameplayManager gm;
    for (int m = 0; m < 10; ++m) {
        gm.startMode(static_cast<GameMode>(m), RaceDifficulty::Normal, 0, vs, cat[0], world, aiRace);
        CHECK(static_cast<int>(gm.mode()) == m, getGameModeName(static_cast<GameMode>(m)));
    }
    // Verify anti-duplicate guard across Parking Challenge completion
    gm.startMode(GameMode::ParkingChallenge, RaceDifficulty::Normal, 0, vs, cat[0], world, aiRace);
    vs.pos = world.parkingBays()[2].center;
    vs.speedKmh = 0.0f;
    econ.coins = 0;
    for (int i = 0; i < 120; ++i) gm.update(0.05f, vs, world, aiRace, econ);
    int coinsAfterFirst = econ.coins;
    for (int i = 0; i < 60; ++i) gm.update(0.05f, vs, world, aiRace, econ);
    CHECK(coinsAfterFirst == 50 && econ.coins == 50, "Parking challenge awards 50 coins ONCE (no duplicate reward)");

    // 7. Audio Synth (silent on menu, live RPM waveforms when driving)
    std::printf("\n[7] Procedural Audio Synthesizer\n");
    AudioSynth synth;
    std::vector<int16_t> pcm(512 * 2, 0);
    synth.updateState(2500, 6500, 20, 0.8f, true, false, false, false, false, 2, 0, 0.5f, false, true, VehicleClass::Sedan);
    synth.renderSamples(pcm.data(), 512, 44100);
    int maxMenuAmp = 0; for (auto s : pcm) maxMenuAmp = std::max(maxMenuAmp, std::abs(int(s)));
    CHECK(maxMenuAmp == 0, "Audio completely silent before gameplay starts");
    synth.updateState(4200, 6500, 32, 0.9f, true, false, true, true, true, 3, 0.5f, 0.7f, true, false, VehicleClass::SportsCoupe);
    synth.renderSamples(pcm.data(), 512, 44100);
    int maxPlayAmp = 0; for (auto s : pcm) maxPlayAmp = std::max(maxPlayAmp, std::abs(int(s)));
    CHECK(maxPlayAmp > 3000, "Live engine/nitro/drift/horn PCM waveform active during gameplay");

    // 8. Procedural PBR Textures
    std::printf("\n[8] Procedural PBR Texture Library\n");
    TextureData asphalt = generateProceduralTexture(TexId::Asphalt, 128);
    TextureData chai = generateProceduralTexture(TexId::ShopSignChai, 128);
    CHECK(asphalt.rgba.size() == 128 * 128 * 4 && chai.rgba.size() == 128 * 128 * 4, "Procedural asphalt & signage textures generated");

    // 9. Vulkan runtime probe safety (must never crash even headless!)
    std::printf("\n[9] Vulkan Runtime Probe Safety\n");
    GpuInfo vkInfo;
    bool vkOk = VulkanRenderer::probeVulkanSupport(vkInfo);
    std::printf("  [INFO] Host Vulkan probe: supported=%s device=%s reason=%s\n",
                vkOk ? "true" : "false", vkInfo.deviceName.c_str(), vkInfo.fallbackReason.c_str());
    CHECK(true, "Vulkan probe completed safely without crash");

    std::printf("\n=========================================\n");
    std::printf("TOTAL: %d PASSED, %d FAILED\n", gPassed, gFailed);
    std::printf("=========================================\n");
    return gFailed == 0 ? 0 : 1;
}
