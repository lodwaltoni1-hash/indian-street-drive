#include "AudioSynth.h"
#include "Math3D.h"
#include <cmath>
#include <algorithm>

namespace isd {

void AudioSynth::setVolumes(float master, float engine, float environment, float traffic, float music, float effects, bool muted) {
    volMaster_ = clampf(master, 0.0f, 1.0f);
    volEngine_ = clampf(engine, 0.0f, 1.0f);
    volEnv_ = clampf(environment, 0.0f, 1.0f);
    volTraffic_ = clampf(traffic, 0.0f, 1.0f);
    volMusic_ = clampf(music, 0.0f, 1.0f);
    volEffects_ = clampf(effects, 0.0f, 1.0f);
    muted_ = muted;
}

void AudioSynth::updateState(float rpm, float redlineRpm, float speedMs, float throttle, bool engineOn,
                             bool braking, bool drifting, bool nitroActive, bool hornOn,
                             int gear, float impactStrength, float trafficProximity,
                             bool rainActive, bool isMenuSilent, VehicleClass vClass) {
    rpm_ = rpm;
    redline_ = std::max(2500.0f, redlineRpm);
    speedMs_ = speedMs;
    throttle_ = clampf(throttle, 0.0f, 1.0f);
    engineOn_ = engineOn;
    braking_ = braking;
    drifting_ = drifting;
    nitro_ = nitroActive;
    horn_ = hornOn;
    if (gear != lastGear_ && engineOn) {
        shiftPopEnv_ = 1.0f;
        lastGear_ = gear;
    }
    if (impactStrength > impactEnv_) impactEnv_ = clampf(impactStrength, 0.0f, 1.0f);
    trafficProx_ = clampf(trafficProximity, 0.0f, 1.0f);
    rain_ = rainActive;
    menuSilent_ = isMenuSilent;
    vClass_ = vClass;
}

void AudioSynth::renderSamples(int16_t* outStereo, int frames, int sampleRate) {
    if (!outStereo || frames <= 0 || sampleRate <= 0) return;
    if (muted_ || volMaster_ <= 0.001f || menuSilent_) {
        std::fill_n(outStereo, frames * 2, int16_t(0));
        return;
    }

    float dt = 1.0f / float(sampleRate);
    // Vehicle-class harmonic character (3-wheeler buzz vs V12 shriek vs diesel rumble!)
    float cylFactor = 2.0f;
    if (vClass_ == VehicleClass::AutoRickshaw) cylFactor = 1.5f;
    else if (vClass_ == VehicleClass::Motorcycle || vClass_ == VehicleClass::Scooter) cylFactor = 2.6f;
    else if (vClass_ == VehicleClass::Bus || vClass_ == VehicleClass::Truck) cylFactor = 1.1f;
    else if (vClass_ == VehicleClass::Hypercar || vClass_ == VehicleClass::SportsCoupe) cylFactor = 3.2f;

    float baseFreq = clampf((rpm_ / 60.0f) * cylFactor, 26.0f, 520.0f);
    // Music chord notes (warm lo-fi Indian pentatonic driving synth pulse)
    static const float kNotes[8] = {146.83f, 164.81f, 196.00f, 220.00f, 261.63f, 220.00f, 196.00f, 164.81f};

    for (int i = 0; i < frames; ++i) {
        // Fast xorshift noise [-1, 1]
        rng_ ^= rng_ << 13; rng_ ^= rng_ >> 17; rng_ ^= rng_ << 5;
        float white = (float(rng_ & 0xFFFFu) / 32768.0f) - 1.0f;
        noiseLP_ += (white - noiseLP_) * 0.08f;

        // 1. Engine (idle, accel, decel harmonics + exhaust burble + gear-shift pop)
        float engSample = 0.0f;
        if (engineOn_) {
            engPhase_ += baseFreq * dt;
            if (engPhase_ >= 1.0f) engPhase_ -= 1.0f;
            engPhase2_ += baseFreq * 2.01f * dt;
            if (engPhase2_ >= 1.0f) engPhase2_ -= 1.0f;
            float h1 = std::sin(engPhase_ * kTwoPi);
            float h2 = std::sin(engPhase2_ * kTwoPi) * (0.35f + 0.35f * throttle_);
            float saw = (engPhase_ * 2.0f - 1.0f) * (0.18f + 0.25f * throttle_);
            float load = 0.35f + 0.65f * throttle_;
            engSample = (h1 * 0.55f + h2 * 0.30f + saw + noiseLP_ * 0.14f) * load * 0.46f;
            // Gear-shift exhaust pop / turbo flutter
            if (shiftPopEnv_ > 0.005f) {
                engSample += white * shiftPopEnv_ * 0.22f;
                shiftPopEnv_ *= 0.9985f;
            }
        }

        // 2. Effects: Tire screech (drift/hard brake), Horn (dual-tone Indian klaxon!), Nitro jet, Collision crunch
        float fx = 0.0f;
        if (drifting_ || (braking_ && speedMs_ > 6.5f)) {
            float screechFreq = 1050.0f + clampf(speedMs_ * 12.0f, 0.0f, 450.0f);
            float mod = std::sin(musicStep_ * screechFreq * 0.01f);
            tireBP_ += (white - tireBP_) * 0.22f;
            float screech = (tireBP_ * 0.6f + mod * white * 0.4f) * (drifting_ ? 0.36f : 0.22f);
            fx += screech;
        }
        if (nitro_) {
            fx += (white * 0.28f + noiseLP_ * 0.45f) * 0.48f;
        }
        if (horn_) {
            hornPhase1_ += 415.0f * dt; if (hornPhase1_ >= 1.0f) hornPhase1_ -= 1.0f;
            hornPhase2_ += 520.0f * dt; if (hornPhase2_ >= 1.0f) hornPhase2_ -= 1.0f;
            float h = std::tanh((std::sin(hornPhase1_ * kTwoPi) + std::sin(hornPhase2_ * kTwoPi)) * 1.4f);
            fx += h * 0.32f;
        }
        if (impactEnv_ > 0.005f) {
            fx += (white * 0.65f + noiseLP_ * 0.55f) * impactEnv_ * 0.62f;
            impactEnv_ *= 0.9988f;
        }

        // 3. Traffic hum & city ambience
        float traffic = noiseLP_ * (0.06f + 0.16f * trafficProx_);
        float env = noiseLP_ * (rain_ ? 0.26f : 0.07f) + (speedMs_ > 5.0f ? noiseLP_ * clampf(speedMs_ / 70.0f, 0.0f, 0.25f) : 0.0f);

        // 4. Driving music bed (subtle rhythmic pad)
        musicStep_ += dt;
        int noteIdx = int(musicStep_ * 1.6f) & 7;
        float noteEnv = 1.0f - std::fmod(musicStep_ * 1.6f, 1.0f);
        musicPhase_ += kNotes[noteIdx] * dt;
        if (musicPhase_ >= 1.0f) musicPhase_ -= 1.0f;
        float mus = (std::sin(musicPhase_ * kTwoPi) * 0.6f + std::sin(musicPhase_ * kTwoPi * 0.5f) * 0.4f) * (0.35f + 0.65f * noteEnv) * 0.14f;

        float mix = (engSample * volEngine_ + fx * volEffects_ + traffic * volTraffic_ + env * volEnv_ + mus * volMusic_) * volMaster_;
        float soft = std::tanh(mix);
        int16_t s = static_cast<int16_t>(clampf(soft * 28000.0f, -32760.0f, 32760.0f));
        // Slight stereo width for road/music ambience
        int16_t sR = static_cast<int16_t>(clampf((std::tanh(mix + mus * volMusic_ * volMaster_ * 0.2f)) * 28000.0f, -32760.0f, 32760.0f));
        outStereo[i * 2 + 0] = s;
        outStereo[i * 2 + 1] = sR;
    }
}

} // namespace isd
