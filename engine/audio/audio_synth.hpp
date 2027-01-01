#pragma once

#include <cstdint>
#include <atomic>

namespace isd {

// Lock-free real-time PCM audio synthesizer pulled by Android AudioTrack (44.1 kHz, 16-bit mono)
class AudioSynth {
public:
    void updateState(float engineFreq, float throttle, float tireSlip, float impact,
                     bool horn, float rainIntensity, int cylinders, float turboLevel, bool gearShift);

    void setVolumes(float master, float engine, float sfx, float ambience);
    void setPaused(bool p) { paused_.store(p); }

    // Called from Android AudioTrack thread — zero heap allocations!
    void renderSamples(int16_t* outBuffer, int sampleCount, int sampleRate = 44100);

private:
    std::atomic<float> engineFreq_{55.0f};
    std::atomic<float> throttle_{0.0f};
    std::atomic<float> tireSlip_{0.0f};
    std::atomic<float> impactTrigger_{0.0f};
    std::atomic<bool> horn_{false};
    std::atomic<float> rainIntensity_{0.0f};
    std::atomic<int> cylinders_{4};
    std::atomic<float> turbo_{0.0f};
    std::atomic<float> shiftBlip_{0.0f};
    std::atomic<bool> paused_{false};

    std::atomic<float> volMaster_{0.85f};
    std::atomic<float> volEngine_{0.75f};
    std::atomic<float> volSfx_{0.80f};
    std::atomic<float> volAmb_{0.55f};

    double phaseEngine_ = 0.0;
    double phaseTurbo_ = 0.0;
    double phaseHorn1_ = 0.0;
    double phaseHorn2_ = 0.0;
    float smoothFreq_ = 55.0f;
    float impactEnv_ = 0.0f;
    float shiftEnv_ = 0.0f;
    float rainLp_ = 0.0f;
    float screechBp_ = 0.0f;
    uint32_t rng_ = 0xCAFEBABEu;
};

} // namespace isd
