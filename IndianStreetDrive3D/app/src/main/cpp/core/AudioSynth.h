#pragma once

#include "Types.h"
#include <cstdint>

namespace isd {

class AudioSynth {
public:
    void setVolumes(float master, float engine, float environment, float traffic, float music, float effects, bool muted);
    void updateState(float rpm, float redlineRpm, float speedMs, float throttle, bool engineOn,
                     bool braking, bool drifting, bool nitroActive, bool hornOn,
                     int gear, float impactStrength, float trafficProximity,
                     bool rainActive, bool isMenuSilent, VehicleClass vClass);
    void renderSamples(int16_t* outStereo, int frames, int sampleRate);

private:
    // Independent volume channels
    float volMaster_ = 0.85f;
    float volEngine_ = 0.85f;
    float volEnv_ = 0.60f;
    float volTraffic_ = 0.55f;
    float volMusic_ = 0.40f;
    float volEffects_ = 0.80f;
    bool muted_ = false;

    // Live vehicle/world state
    float rpm_ = 850.0f;
    float redline_ = 6500.0f;
    float speedMs_ = 0.0f;
    float throttle_ = 0.0f;
    bool engineOn_ = true;
    bool braking_ = false;
    bool drifting_ = false;
    bool nitro_ = false;
    bool horn_ = false;
    int lastGear_ = 1;
    float shiftPopEnv_ = 0.0f;
    float impactEnv_ = 0.0f;
    float trafficProx_ = 0.0f;
    bool rain_ = false;
    bool menuSilent_ = true; // Never play sudden audio before game starts!
    VehicleClass vClass_ = VehicleClass::Hatchback;

    // Phase accumulators & PRNG
    float engPhase_ = 0.0f;
    float engPhase2_ = 0.0f;
    float hornPhase1_ = 0.0f;
    float hornPhase2_ = 0.0f;
    float musicPhase_ = 0.0f;
    float musicStep_ = 0.0f;
    float noiseLP_ = 0.0f;
    float tireBP_ = 0.0f;
    uint32_t rng_ = 0x12345678u;
};

} // namespace isd
