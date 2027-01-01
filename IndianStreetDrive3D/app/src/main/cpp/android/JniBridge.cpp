#include <jni.h>
#include <android/native_window_jni.h>
#include <android/asset_manager_jni.h>
#include <android/log.h>
#include <memory>
#include <mutex>
#include <string>

#include "../core/GameEngine.h"
#include "../core/TextureGen.h"
#include "../render/GLRenderer.h"
#include "../render/VulkanRenderer.h"

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "ISD_JNI", __VA_ARGS__)

namespace {
std::mutex gMutex;
std::unique_ptr<isd::GameEngine> gEngine;
ANativeWindow* gWindow = nullptr;
bool gUsingVulkan = false;

isd::GameEngine& engine() {
    if (!gEngine) gEngine = std::make_unique<isd::GameEngine>();
    return *gEngine;
}

std::string jstrToStd(JNIEnv* env, jstring s) {
    if (!s) return "";
    const char* c = env->GetStringUTFChars(s, nullptr);
    std::string out(c ? c : "");
    if (c) env->ReleaseStringUTFChars(s, c);
    return out;
}

jfloatArray vecToJFloat(JNIEnv* env, const std::vector<float>& v) {
    jfloatArray arr = env->NewFloatArray(static_cast<jsize>(v.size()));
    if (!v.empty()) env->SetFloatArrayRegion(arr, 0, static_cast<jsize>(v.size()), v.data());
    return arr;
}
} // namespace

extern "C" {

JNIEXPORT void JNICALL
Java_com_indianstreetdrive_game_NativeBridge_nativeSetAssetManager(JNIEnv* env, jclass, jobject assetMgr) {
    std::lock_guard<std::mutex> lock(gMutex);
    isd::setTextureAssetManager(assetMgr ? AAssetManager_fromJava(env, assetMgr) : nullptr);
}

JNIEXPORT jboolean JNICALL
Java_com_indianstreetdrive_game_NativeBridge_nativeProbeVulkan(JNIEnv* env, jclass) {
    isd::GpuInfo info;
    bool ok = isd::VulkanRenderer::probeVulkanSupport(info);
    LOGI("Vulkan probe: %s (%s) rtHW=%d reason=%s", ok ? "SUPPORTED" : "UNAVAILABLE", info.deviceName.c_str(), info.rtHwSupported ? 1 : 0, info.fallbackReason.c_str());
    return ok ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jboolean JNICALL
Java_com_indianstreetdrive_game_NativeBridge_nativeInitVulkan(
        JNIEnv* env, jclass, jobject surface, jobject assetMgr, jint w, jint h, jint preset) {
    std::lock_guard<std::mutex> lock(gMutex);
    if (gWindow) { ANativeWindow_release(gWindow); gWindow = nullptr; }
    gWindow = ANativeWindow_fromSurface(env, surface);
    if (!gWindow) return JNI_FALSE;
    AAssetManager* am = AAssetManager_fromJava(env, assetMgr);
    isd::setTextureAssetManager(am);
    auto vk = std::make_unique<isd::VulkanRenderer>();
    vk->setAndroidContext(gWindow, am);
    isd::GraphicsSettings gs;
    gs.preset = static_cast<isd::GraphicsPreset>(std::clamp(int(preset), 0, 3));
    gs.enableRTX = (preset >= 2);
    bool ok = engine().init(w, h, gs, std::move(vk));
    if (!ok) {
        LOGI("Vulkan init declined -> falling back to OpenGL ES: %s", engine().gpuInfo().fallbackReason.c_str());
        ANativeWindow_release(gWindow);
        gWindow = nullptr;
        gUsingVulkan = false;
        return JNI_FALSE;
    }
    gUsingVulkan = true;
    return JNI_TRUE;
}

JNIEXPORT jboolean JNICALL
Java_com_indianstreetdrive_game_NativeBridge_nativeInit(JNIEnv*, jclass, jint w, jint h, jint preset) {
    std::lock_guard<std::mutex> lock(gMutex);
    gUsingVulkan = false;
    isd::GraphicsSettings gs;
    gs.preset = static_cast<isd::GraphicsPreset>(std::clamp(int(preset), 0, 3));
    gs.enableRTX = (preset >= 2);
    auto gl = std::make_unique<isd::GLRenderer>();
    return engine().init(w, h, gs, std::move(gl)) ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT void JNICALL
Java_com_indianstreetdrive_game_NativeBridge_nativeResize(JNIEnv*, jclass, jint w, jint h) {
    std::lock_guard<std::mutex> lock(gMutex);
    if (gEngine) gEngine->resize(w, h);
}

JNIEXPORT void JNICALL
Java_com_indianstreetdrive_game_NativeBridge_nativeShutdown(JNIEnv*, jclass) {
    std::lock_guard<std::mutex> lock(gMutex);
    if (gEngine) gEngine->shutdown();
    if (gWindow) { ANativeWindow_release(gWindow); gWindow = nullptr; }
    gUsingVulkan = false;
}

JNIEXPORT void JNICALL
Java_com_indianstreetdrive_game_NativeBridge_nativeStepAndRender(JNIEnv*, jclass, jfloat dt) {
    std::lock_guard<std::mutex> lock(gMutex);
    if (gEngine) gEngine->stepAndRender(dt);
}

JNIEXPORT void JNICALL
Java_com_indianstreetdrive_game_NativeBridge_nativeSetInput(
        JNIEnv*, jclass,
        jfloat throttle, jfloat brake, jfloat steer,
        jboolean handbrake, jboolean reverse, jboolean nitro, jboolean horn,
        jboolean manualGear, jint gearShiftReq,
        jboolean toggleHL, jint indicatorToggle, jboolean toggleEngine) {
    std::lock_guard<std::mutex> lock(gMutex);
    isd::InputState in;
    in.throttle = throttle; in.brake = brake; in.steer = steer;
    in.handbrake = handbrake; in.reverse = reverse; in.nitro = nitro; in.horn = horn;
    in.manualGearMode = manualGear; in.gearShiftRequest = gearShiftReq;
    in.toggleHeadlights = toggleHL; in.indicatorToggle = indicatorToggle; in.toggleEngine = toggleEngine;
    engine().setInput(in);
}

JNIEXPORT void JNICALL Java_com_indianstreetdrive_game_NativeBridge_nativeCycleCamera(JNIEnv*, jclass) {
    std::lock_guard<std::mutex> lock(gMutex); engine().cycleCamera();
}
JNIEXPORT void JNICALL Java_com_indianstreetdrive_game_NativeBridge_nativeSetCameraMode(JNIEnv*, jclass, jint m) {
    std::lock_guard<std::mutex> lock(gMutex); engine().setCameraMode(static_cast<isd::CameraMode>(m));
}
JNIEXPORT void JNICALL Java_com_indianstreetdrive_game_NativeBridge_nativeOrbitCamera(JNIEnv*, jclass, jfloat dy, jfloat dp, jfloat dz) {
    std::lock_guard<std::mutex> lock(gMutex); engine().setCameraOrbitDelta(dy, dp, dz);
}
JNIEXPORT void JNICALL Java_com_indianstreetdrive_game_NativeBridge_nativeResetCameraOrbit(JNIEnv*, jclass) {
    std::lock_guard<std::mutex> lock(gMutex); engine().resetCameraOrbit();
}
JNIEXPORT void JNICALL Java_com_indianstreetdrive_game_NativeBridge_nativeSetCameraPrefs(JNIEnv*, jclass, jfloat sens, jfloat dist) {
    std::lock_guard<std::mutex> lock(gMutex);
    engine().setCameraSensitivity(sens);
    engine().setCameraDistance(dist);
}
JNIEXPORT void JNICALL Java_com_indianstreetdrive_game_NativeBridge_nativeSetGameMode(JNIEnv*, jclass, jint mode) {
    std::lock_guard<std::mutex> lock(gMutex); engine().setGameMode(static_cast<isd::GameMode>(mode));
}
JNIEXPORT void JNICALL Java_com_indianstreetdrive_game_NativeBridge_nativeSetDifficulty(JNIEnv*, jclass, jint diff) {
    std::lock_guard<std::mutex> lock(gMutex); engine().setDifficulty(static_cast<isd::RaceDifficulty>(diff));
}
JNIEXPORT void JNICALL Java_com_indianstreetdrive_game_NativeBridge_nativeSetVehicle(JNIEnv*, jclass, jint id) {
    std::lock_guard<std::mutex> lock(gMutex); engine().setVehicle(id);
}
JNIEXPORT jboolean JNICALL Java_com_indianstreetdrive_game_NativeBridge_nativePurchaseVehicle(JNIEnv*, jclass, jint id) {
    std::lock_guard<std::mutex> lock(gMutex); return engine().purchaseVehicle(id) ? JNI_TRUE : JNI_FALSE;
}
JNIEXPORT jboolean JNICALL Java_com_indianstreetdrive_game_NativeBridge_nativeUpgradeVehicle(JNIEnv*, jclass, jint id, jint slot) {
    std::lock_guard<std::mutex> lock(gMutex); return engine().upgradeVehicle(id, slot) ? JNI_TRUE : JNI_FALSE;
}
JNIEXPORT void JNICALL Java_com_indianstreetdrive_game_NativeBridge_nativeSetPaint(JNIEnv*, jclass, jint idx) {
    std::lock_guard<std::mutex> lock(gMutex); engine().setPaintIndex(idx);
}
JNIEXPORT void JNICALL Java_com_indianstreetdrive_game_NativeBridge_nativeSetWheel(JNIEnv*, jclass, jint idx) {
    std::lock_guard<std::mutex> lock(gMutex); engine().setWheelIndex(idx);
}
JNIEXPORT void JNICALL Java_com_indianstreetdrive_game_NativeBridge_nativeSetWeather(JNIEnv*, jclass, jint w) {
    std::lock_guard<std::mutex> lock(gMutex); engine().setWeather(static_cast<isd::WeatherType>(w));
}
JNIEXPORT void JNICALL Java_com_indianstreetdrive_game_NativeBridge_nativeSetTimeOfDay(JNIEnv*, jclass, jfloat h) {
    std::lock_guard<std::mutex> lock(gMutex); engine().setTimeOfDay(h);
}
JNIEXPORT void JNICALL Java_com_indianstreetdrive_game_NativeBridge_nativeSetAutoTimeCycle(JNIEnv*, jclass, jboolean en) {
    std::lock_guard<std::mutex> lock(gMutex); engine().setAutoTimeCycle(en);
}
JNIEXPORT void JNICALL Java_com_indianstreetdrive_game_NativeBridge_nativeSetGraphicsSettings(
        JNIEnv*, jclass, jint preset, jint shadowQ, jint reflQ, jint texQ, jint partQ,
        jfloat drawDist, jboolean aa, jfloat resScale, jint targetFps, jboolean bloom, jboolean ao, jboolean rtx) {
    std::lock_guard<std::mutex> lock(gMutex);
    isd::GraphicsSettings gs;
    gs.preset = static_cast<isd::GraphicsPreset>(std::clamp(int(preset), 0, 3));
    gs.shadowQuality = shadowQ; gs.reflectionQuality = reflQ; gs.textureQuality = texQ; gs.particleQuality = partQ;
    gs.drawDistance = drawDist; gs.antiAliasing = aa; gs.resolutionScale = resScale; gs.targetFps = targetFps;
    gs.enableBloom = bloom; gs.enableAO = ao; gs.enableRTX = rtx;
    engine().setGraphicsSettings(gs);
}
JNIEXPORT void JNICALL Java_com_indianstreetdrive_game_NativeBridge_nativeSetArcadeHandling(JNIEnv*, jclass, jboolean a) {
    std::lock_guard<std::mutex> lock(gMutex); engine().setArcadeHandling(a);
}
JNIEXPORT void JNICALL Java_com_indianstreetdrive_game_NativeBridge_nativeSetPaused(JNIEnv*, jclass, jboolean p) {
    std::lock_guard<std::mutex> lock(gMutex); engine().setPaused(p);
}
JNIEXPORT void JNICALL Java_com_indianstreetdrive_game_NativeBridge_nativeSetMenuActive(JNIEnv*, jclass, jboolean m) {
    std::lock_guard<std::mutex> lock(gMutex); engine().setMenuActive(m);
}
JNIEXPORT void JNICALL Java_com_indianstreetdrive_game_NativeBridge_nativeRefuelAndRepair(JNIEnv*, jclass) {
    std::lock_guard<std::mutex> lock(gMutex); engine().refuelAndRepair();
}
JNIEXPORT void JNICALL Java_com_indianstreetdrive_game_NativeBridge_nativeRespawn(JNIEnv*, jclass) {
    std::lock_guard<std::mutex> lock(gMutex); engine().respawnOnRoad();
}
JNIEXPORT void JNICALL Java_com_indianstreetdrive_game_NativeBridge_nativeSetGpsTarget(JNIEnv* env, jclass, jfloat x, jfloat z, jstring label) {
    std::lock_guard<std::mutex> lock(gMutex); engine().setGpsTarget(x, z, jstrToStd(env, label));
}
JNIEXPORT void JNICALL Java_com_indianstreetdrive_game_NativeBridge_nativeClearGps(JNIEnv*, jclass) {
    std::lock_guard<std::mutex> lock(gMutex); engine().clearGpsTarget();
}
JNIEXPORT void JNICALL Java_com_indianstreetdrive_game_NativeBridge_nativeDismissResult(JNIEnv*, jclass) {
    std::lock_guard<std::mutex> lock(gMutex); engine().dismissRaceResult();
}
JNIEXPORT void JNICALL Java_com_indianstreetdrive_game_NativeBridge_nativeSetAudioVolumes(
        JNIEnv*, jclass, jfloat master, jfloat eng, jfloat envVol, jfloat traffic, jfloat music, jfloat fx, jboolean muted) {
    std::lock_guard<std::mutex> lock(gMutex);
    engine().setAudioVolumes(master, eng, envVol, traffic, music, fx, muted);
}
JNIEXPORT void JNICALL Java_com_indianstreetdrive_game_NativeBridge_nativeRenderAudio(
        JNIEnv* env, jclass, jshortArray buf, jint frames, jint sampleRate) {
    std::lock_guard<std::mutex> lock(gMutex);
    if (!gEngine) return;
    jshort* ptr = env->GetShortArrayElements(buf, nullptr);
    if (ptr) {
        gEngine->renderAudio(reinterpret_cast<int16_t*>(ptr), frames, sampleRate);
        env->ReleaseShortArrayElements(buf, ptr, 0);
    }
}
JNIEXPORT void JNICALL Java_com_indianstreetdrive_game_NativeBridge_nativeApplySave(
        JNIEnv* env, jclass, jint coins, jint unlockedMask, jintArray upgradesFlat,
        jint vehicleId, jint paintIdx, jint wheelIdx,
        jint discoveredMask, jfloat bestTT, jfloat bestCP, jfloat bestDrift) {
    std::lock_guard<std::mutex> lock(gMutex);
    isd::VehicleUpgrades upgs[12]{};
    if (upgradesFlat) {
        jsize len = env->GetArrayLength(upgradesFlat);
        if (len >= 60) {
            jint tmp[60];
            env->GetIntArrayRegion(upgradesFlat, 0, 60, tmp);
            for (int i = 0; i < 12; ++i) {
                upgs[i].engine = tmp[i * 5 + 0];
                upgs[i].brakes = tmp[i * 5 + 1];
                upgs[i].suspension = tmp[i * 5 + 2];
                upgs[i].handling = tmp[i * 5 + 3];
                upgs[i].nitro = tmp[i * 5 + 4];
            }
        }
    }
    engine().applySaveState(coins, uint32_t(unlockedMask), upgs, vehicleId, paintIdx, wheelIdx,
                            uint32_t(discoveredMask), bestTT, bestCP, bestDrift);
}
JNIEXPORT jfloatArray JNICALL Java_com_indianstreetdrive_game_NativeBridge_nativeGetHudSnapshot(JNIEnv* env, jclass) {
    std::lock_guard<std::mutex> lock(gMutex); return vecToJFloat(env, engine().getHudSnapshot());
}
JNIEXPORT jfloatArray JNICALL Java_com_indianstreetdrive_game_NativeBridge_nativeGetPerfStats(JNIEnv* env, jclass) {
    std::lock_guard<std::mutex> lock(gMutex); return vecToJFloat(env, engine().getPerfStats());
}
JNIEXPORT jfloatArray JNICALL Java_com_indianstreetdrive_game_NativeBridge_nativeGetBestTimes(JNIEnv* env, jclass) {
    std::lock_guard<std::mutex> lock(gMutex); return vecToJFloat(env, engine().getBestTimes());
}
JNIEXPORT jfloatArray JNICALL Java_com_indianstreetdrive_game_NativeBridge_nativeGetMinimapEntities(JNIEnv* env, jclass) {
    std::lock_guard<std::mutex> lock(gMutex); return vecToJFloat(env, engine().getMinimapEntities());
}
JNIEXPORT jint JNICALL Java_com_indianstreetdrive_game_NativeBridge_nativeGetUnlockedMask(JNIEnv*, jclass) {
    std::lock_guard<std::mutex> lock(gMutex); return static_cast<jint>(engine().getUnlockedMask());
}
JNIEXPORT jintArray JNICALL Java_com_indianstreetdrive_game_NativeBridge_nativeGetUpgrades(JNIEnv* env, jclass, jint vehId) {
    std::lock_guard<std::mutex> lock(gMutex);
    auto v = engine().getUpgradesArray(vehId);
    jintArray arr = env->NewIntArray(static_cast<jsize>(v.size()));
    env->SetIntArrayRegion(arr, 0, static_cast<jsize>(v.size()), v.data());
    return arr;
}
JNIEXPORT jstring JNICALL Java_com_indianstreetdrive_game_NativeBridge_nativeGetGpuSummary(JNIEnv* env, jclass) {
    std::lock_guard<std::mutex> lock(gMutex);
    const auto& g = engine().gpuInfo();
    std::string s = g.apiName + " • " + g.deviceName;
    if (g.rtHwSupported) {
        s += " [RT-HW]";
    }
    if (!g.fallbackReason.empty() && g.activeBackend != isd::ActiveBackend::Vulkan11) {
        s += " (Fallback)";
    }
    return env->NewStringUTF(s.c_str());
}

} // extern "C"
