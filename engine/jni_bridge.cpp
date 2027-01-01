#include <jni.h>
#include <android/log.h>
#include <vector>
#include "game_engine.hpp"
#include "vehicle/vehicle_catalog.hpp"

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "IndianStreetDrive", __VA_ARGS__)

static isd::GameEngine gEngine;
static bool gReady = false;
static std::vector<int16_t> gAudioScratch;

extern "C" {

JNIEXPORT jboolean JNICALL
Java_com_indianstreetdrive_game_NativeBridge_nativeInit(JNIEnv*, jclass, jint width, jint height, jint preset) {
    LOGI("nativeInit %dx%d preset=%d", width, height, preset);
    gReady = gEngine.init(width, height, static_cast<isd::GraphicsPreset>(preset));
    return gReady ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT void JNICALL
Java_com_indianstreetdrive_game_NativeBridge_nativeResize(JNIEnv*, jclass, jint width, jint height) {
    if (gReady) gEngine.resize(width, height);
}

JNIEXPORT void JNICALL
Java_com_indianstreetdrive_game_NativeBridge_nativeShutdown(JNIEnv*, jclass) {
    gEngine.shutdown();
    gReady = false;
}

JNIEXPORT void JNICALL
Java_com_indianstreetdrive_game_NativeBridge_nativeStepAndRender(JNIEnv*, jclass, jfloat dt) {
    if (gReady) gEngine.stepAndRender(dt);
}

JNIEXPORT void JNICALL
Java_com_indianstreetdrive_game_NativeBridge_nativeSetInput(JNIEnv*, jclass,
        jfloat steer, jfloat throttle, jfloat brake,
        jboolean reverse, jboolean handbrake, jboolean horn, jboolean headlights) {
    isd::InputState in;
    in.steer = steer;
    in.throttle = throttle;
    in.brake = brake;
    in.reverse = (reverse == JNI_TRUE);
    in.handbrake = (handbrake == JNI_TRUE);
    in.horn = (horn == JNI_TRUE);
    in.headlightsOn = (headlights == JNI_TRUE);
    gEngine.setInput(in);
}

JNIEXPORT void JNICALL
Java_com_indianstreetdrive_game_NativeBridge_nativeCycleCamera(JNIEnv*, jclass) {
    gEngine.cycleCamera();
}

JNIEXPORT void JNICALL
Java_com_indianstreetdrive_game_NativeBridge_nativeSetCameraMode(JNIEnv*, jclass, jint mode) {
    gEngine.setCameraMode(static_cast<isd::CameraMode>(mode));
}

JNIEXPORT void JNICALL
Java_com_indianstreetdrive_game_NativeBridge_nativeSetGameMode(JNIEnv*, jclass, jint mode) {
    gEngine.setGameMode(static_cast<isd::GameMode>(mode));
}

JNIEXPORT void JNICALL
Java_com_indianstreetdrive_game_NativeBridge_nativeSetVehicle(JNIEnv*, jclass, jint id) {
    gEngine.setVehicle(id);
}

JNIEXPORT void JNICALL
Java_com_indianstreetdrive_game_NativeBridge_nativeSetPaint(JNIEnv*, jclass, jint idx) {
    gEngine.setPaintIndex(idx);
}

JNIEXPORT void JNICALL
Java_com_indianstreetdrive_game_NativeBridge_nativeSetWheel(JNIEnv*, jclass, jint idx) {
    gEngine.setWheelIndex(idx);
}

JNIEXPORT void JNICALL
Java_com_indianstreetdrive_game_NativeBridge_nativeSetWeather(JNIEnv*, jclass, jint weather) {
    gEngine.setWeather(static_cast<isd::WeatherType>(weather));
}

JNIEXPORT void JNICALL
Java_com_indianstreetdrive_game_NativeBridge_nativeSetTimeOfDay(JNIEnv*, jclass, jfloat hours) {
    gEngine.setTimeOfDay(hours);
}

JNIEXPORT void JNICALL
Java_com_indianstreetdrive_game_NativeBridge_nativeSetAutoTimeCycle(JNIEnv*, jclass, jboolean enabled) {
    gEngine.setAutoTimeCycle(enabled == JNI_TRUE);
}

JNIEXPORT void JNICALL
Java_com_indianstreetdrive_game_NativeBridge_nativeSetGraphicsPreset(JNIEnv*, jclass, jint preset) {
    gEngine.setGraphicsPreset(static_cast<isd::GraphicsPreset>(preset));
}

JNIEXPORT void JNICALL
Java_com_indianstreetdrive_game_NativeBridge_nativeSetTargetFps(JNIEnv*, jclass, jint fps) {
    gEngine.setTargetFps(fps);
}

JNIEXPORT void JNICALL
Java_com_indianstreetdrive_game_NativeBridge_nativeSetArcadeHandling(JNIEnv*, jclass, jboolean arcade) {
    gEngine.setArcadeHandling(arcade == JNI_TRUE);
}

JNIEXPORT void JNICALL
Java_com_indianstreetdrive_game_NativeBridge_nativeSetOrbitYaw(JNIEnv*, jclass, jfloat yaw) {
    gEngine.setOrbitYawOffset(yaw);
}

JNIEXPORT void JNICALL
Java_com_indianstreetdrive_game_NativeBridge_nativeSetPaused(JNIEnv*, jclass, jboolean paused) {
    gEngine.setPaused(paused == JNI_TRUE);
}

JNIEXPORT void JNICALL
Java_com_indianstreetdrive_game_NativeBridge_nativeRefuelAndRepair(JNIEnv*, jclass) {
    gEngine.refuelAndRepair();
}

JNIEXPORT void JNICALL
Java_com_indianstreetdrive_game_NativeBridge_nativeToggleHeadlights(JNIEnv*, jclass) {
    gEngine.toggleHeadlights();
}

JNIEXPORT void JNICALL
Java_com_indianstreetdrive_game_NativeBridge_nativeRespawn(JNIEnv*, jclass) {
    gEngine.respawnOnRoad();
}

JNIEXPORT void JNICALL
Java_com_indianstreetdrive_game_NativeBridge_nativeSetAudioVolumes(JNIEnv*, jclass,
        jfloat master, jfloat engine, jfloat sfx, jfloat ambience) {
    gEngine.setAudioVolumes(master, engine, sfx, ambience);
}

JNIEXPORT void JNICALL
Java_com_indianstreetdrive_game_NativeBridge_nativeRenderAudio(JNIEnv* env, jclass, jshortArray out, jint count, jint sampleRate) {
    if (!out || count <= 0) return;
    if (int(gAudioScratch.size()) < count) gAudioScratch.resize(count);
    gEngine.renderAudio(gAudioScratch.data(), count, sampleRate);
    env->SetShortArrayRegion(out, 0, count, gAudioScratch.data());
}

JNIEXPORT void JNICALL
Java_com_indianstreetdrive_game_NativeBridge_nativeApplySave(JNIEnv*, jclass,
        jint credits, jint discoveredMask, jfloat bestTT, jfloat bestCP,
        jint vehicleId, jint paintIdx, jint wheelIdx) {
    gEngine.applySavedProgress(credits, uint32_t(discoveredMask), bestTT, bestCP, vehicleId, paintIdx, wheelIdx);
}

JNIEXPORT jfloatArray JNICALL
Java_com_indianstreetdrive_game_NativeBridge_nativeGetHudSnapshot(JNIEnv* env, jclass) {
    const auto& h = gEngine.hud();
    float buf[36] = {
        h.speedKmh, h.rpm, h.redlineRpm, float(h.gear),
        h.fuelPct, h.damagePct, h.gripFactor, h.steerAngle,
        h.isDrifting ? 1.0f : 0.0f, h.headlightsOn ? 1.0f : 0.0f, h.atPetrolStation ? 1.0f : 0.0f, h.timeOfDayHours,
        float(h.weather), float(h.cameraMode), float(h.gameMode), float(h.graphicsPreset),
        float(h.targetFps), h.arcadeHandling ? 1.0f : 0.0f, float(h.currentVehicleId), float(h.paintIndex),
        float(h.wheelIndex), float(h.credits), float(h.discoveredCount), float(h.totalLandmarks),
        h.playerX, h.playerY, h.playerZ, h.playerYaw,
        h.missionActive ? 1.0f : 0.0f, h.missionCompleted ? 1.0f : 0.0f,
        float(h.missionCheckpoint), float(h.missionTotalCheckpoints),
        h.missionTimerSec, h.missionDistanceM, h.parkingAccuracyPct,
        h.fps
    };
    jfloatArray arr = env->NewFloatArray(36);
    env->SetFloatArrayRegion(arr, 0, 36, buf);
    return arr;
}

JNIEXPORT jfloatArray JNICALL
Java_com_indianstreetdrive_game_NativeBridge_nativeGetPerfStats(JNIEnv* env, jclass) {
    const auto& s = gEngine.stats();
    const auto& h = gEngine.hud();
    float buf[10] = {
        s.fps, s.frameMs, s.physicsMs, float(s.drawCalls),
        float(s.triangles), float(s.visibleBuildings), float(s.activeTraffic),
        s.renderScale, float(gEngine.discoveredMask()), float(h.lastReward)
    };
    jfloatArray arr = env->NewFloatArray(10);
    env->SetFloatArrayRegion(arr, 0, 10, buf);
    return arr;
}

JNIEXPORT jfloatArray JNICALL
Java_com_indianstreetdrive_game_NativeBridge_nativeGetBestTimes(JNIEnv* env, jclass) {
    float buf[2] = { gEngine.bestTimeTrial(), gEngine.bestCheckpoint() };
    jfloatArray arr = env->NewFloatArray(2);
    env->SetFloatArrayRegion(arr, 0, 2, buf);
    return arr;
}

} // extern "C"
