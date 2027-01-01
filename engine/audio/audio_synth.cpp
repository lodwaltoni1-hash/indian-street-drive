#include "audio_synth.hpp"
#include "../math/math.hpp"
#include <cmath>

namespace isd {

void AudioSynth::updateState(float engineFreq, float throttle, float tireSlip, float impact,
                             bool horn, float rainIntensity, int cylinders, float turboLevel, bool gearShift) {
    engineFreq_.store(clampf(engineFreq, 28.0f, 340.0f));
    throttle_.store(clampf(throttle, 0.0f, 1.0f));
    tireSlip_.store(clampf(tireSlip, 0.0f, 1.0f));
    if (impact > 0.08f) impactTrigger_.store(std::max(impactTrigger_.load(), impact));
    horn_.store(horn);
    rainIntensity_.store(clampf(rainIntensity, 0.0f, 1.0f));
    cylinders_.store(std::max(2, cylinders));
    turbo_.store(clampf(turboLevel, 0.0f, 1.0f));
    if (gearShift) shiftBlip_.store(1.0f);
}

void AudioSynth::setVolumes(float master, float engine, float sfx, float ambience) {
    volMaster_.store(clampf(master, 0.0f, 1.0f));
    volEngine_.store(clampf(engine, 0.0f, 1.0f));
    volSfx_.store(clampf(sfx, 0.0f, 1.0f));
    volAmb_.store(clampf(ambience, 0.0f, 1.0f));
}

void AudioSynth::renderSamples(int16_t* outBuffer, int sampleCount, int sampleRate) {
    if (!outBuffer || sampleCount <= 0) return;
    if (paused_.load()) {
        for (int i = 0; i < sampleCount; ++i) outBuffer[i] = 0;
        return;
    }

    float targetFreq = engineFreq_.load();
    float thr = throttle_.load();
    float slip = tireSlip_.load();
    float imp = impactTrigger_.exchange(0.0f);
    if (imp > impactEnv_) impactEnv_ = imp;
    float sh = shiftBlip_.exchange(0.0f);
    if (sh > shiftEnv_) shiftEnv_ = sh;
    bool hornOn = horn_.load();
    float rain = rainIntensity_.load();
    int cyl = cylinders_.load();
    float turboLvl = turbo_.load();

    float vMaster = volMaster_.load();
    float vEng = volEngine_.load();
    float vSfx = volSfx_.load();
    float vAmb = volAmb_.load();

    double invSr = 1.0 / double(sampleRate);
    float cylBuzz = (cyl == 3) ? 1.35f : (cyl == 12 ? 0.55f : 0.85f);

    for (int i = 0; i < sampleCount; ++i) {
        smoothFreq_ += (targetFreq - smoothFreq_) * 0.0022f;
        phaseEngine_ += smoothFreq_ * invSr;
        if (phaseEngine_ >= 1.0) phaseEngine_ -= 1.0;

        // Harmonic engine voice (tailored by cylinder count!)
        float e1 = std::sin(float(phaseEngine_ * TAU));
        float e2 = std::sin(float(phaseEngine_ * TAU * 2.0)) * (0.45f + thr * 0.3f);
        float e3 = std::sin(float(phaseEngine_ * TAU * (cyl == 3 ? 1.5 : 3.0))) * 0.25f * cylBuzz;
        float e4 = std::sin(float(phaseEngine_ * TAU * (cyl >= 6 ? 6.0 : 4.0))) * (0.12f + thr * 0.16f);
        // Subtle exhaust rasp
        float rasp = (phaseEngine_ < 0.5 ? 0.14f : -0.14f) * (0.3f + thr * 0.7f);
        float eng = (e1 * 0.55f + e2 + e3 + e4 + rasp) * (0.22f + thr * 0.32f + shiftEnv_ * 0.18f);

        // Turbo whine on Sports / Supercar / SUV
        float turboSig = 0.0f;
        if (turboLvl > 0.05f && thr > 0.2f) {
            phaseTurbo_ += (900.0 + smoothFreq_ * 14.0) * invSr;
            if (phaseTurbo_ >= 1.0) phaseTurbo_ -= 1.0;
            turboSig = std::sin(float(phaseTurbo_ * TAU)) * turboLvl * thr * 0.055f;
        }
        shiftEnv_ *= 0.99935f;

        // White noise source for rain, city air, screech, impact
        rng_ = rng_ * 1664525u + 1013904223u;
        float noise = (float(rng_ & 0xFFFFu) / 32768.0f) - 1.0f;

        // Rain ambience + gentle urban background drone
        rainLp_ += (noise - rainLp_) * (0.04f + rain * 0.18f);
        float amb = rainLp_ * (0.025f + rain * 0.26f);

        // Tire screech (high-frequency modulated noise on drift/slip)
        float screech = 0.0f;
        if (slip > 0.12f) {
            screechBp_ = screechBp_ * 0.85f + noise * 0.15f;
            float squeal = std::sin(float(i * 0.26f + smoothFreq_ * 0.05f));
            screech = (noise - screechBp_) * slip * 0.16f + squeal * slip * 0.06f;
        }

        // Collision crunch / low thud
        float crunch = 0.0f;
        if (impactEnv_ > 0.005f) {
            crunch = (noise * 0.7f + std::sin(float(impactEnv_ * 42.0f)) * 0.5f) * impactEnv_ * 0.65f;
            impactEnv_ *= 0.9992f;
        }

        // Classic Indian dual-tone car/auto horn (370 Hz + 455 Hz!)
        float hornSig = 0.0f;
        if (hornOn) {
            float f1 = (cyl == 3) ? 440.0 : 370.0;
            float f2 = (cyl == 3) ? 554.0 : 455.0;
            phaseHorn1_ += f1 * invSr;
            phaseHorn2_ += f2 * invSr;
            if (phaseHorn1_ >= 1.0) phaseHorn1_ -= 1.0;
            if (phaseHorn2_ >= 1.0) phaseHorn2_ -= 1.0;
            float h1 = (phaseHorn1_ < 0.5 ? 0.5f : -0.5f) * 0.3f + std::sin(float(phaseHorn1_ * TAU)) * 0.7f;
            float h2 = (phaseHorn2_ < 0.5 ? 0.5f : -0.5f) * 0.3f + std::sin(float(phaseHorn2_ * TAU)) * 0.7f;
            hornSig = (h1 + h2) * 0.18f;
        }

        float mix = (eng + turboSig) * vEng + (screech + crunch + hornSig) * vSfx + amb * vAmb;
        mix *= vMaster;
        mix = std::tanh(mix * 1.15f); // warm soft-clip limiter
        outBuffer[i] = static_cast<int16_t>(clampf(mix, -1.0f, 1.0f) * 32000.0f);
    }
}

} // namespace isd
