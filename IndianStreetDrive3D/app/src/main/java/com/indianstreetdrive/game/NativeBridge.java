package com.indianstreetdrive.game;

import android.content.res.AssetManager;
import android.view.Surface;

public final class NativeBridge {
    static {
        System.loadLibrary("indianstreetdrive");
    }

    private NativeBridge() {}

    public static native void nativeSetAssetManager(AssetManager assetManager);
    public static native boolean nativeProbeVulkan();
    public static native boolean nativeInitVulkan(Surface surface, AssetManager assetManager, int w, int h, int preset);
    public static native boolean nativeInit(int w, int h, int preset);
    public static native void nativeResize(int w, int h);
    public static native void nativeShutdown();
    public static native void nativeStepAndRender(float dt);

    public static native void nativeSetInput(
            float throttle, float brake, float steer,
            boolean handbrake, boolean reverse, boolean nitro, boolean horn,
            boolean manualGear, int gearShiftReq,
            boolean toggleHL, int indicatorToggle, boolean toggleEngine);

    public static native void nativeCycleCamera();
    public static native void nativeSetCameraMode(int mode);
    public static native void nativeOrbitCamera(float dyaw, float dpitch, float dzoom);
    public static native void nativeResetCameraOrbit();
    public static native void nativeSetCameraPrefs(float sensitivity, float distanceScale);

    public static native void nativeSetGameMode(int mode);
    public static native void nativeSetDifficulty(int difficulty);
    public static native void nativeSetVehicle(int id);
    public static native boolean nativePurchaseVehicle(int id);
    public static native boolean nativeUpgradeVehicle(int id, int slot);
    public static native void nativeSetPaint(int idx);
    public static native void nativeSetWheel(int idx);
    public static native void nativeSetWeather(int weather);
    public static native void nativeSetTimeOfDay(float hours);
    public static native void nativeSetAutoTimeCycle(boolean enable);

    public static native void nativeSetGraphicsSettings(
            int preset, int shadowQ, int reflQ, int texQ, int partQ,
            float drawDist, boolean aa, float resScale, int targetFps,
            boolean bloom, boolean ao, boolean rtx);

    public static native void nativeSetArcadeHandling(boolean arcade);
    public static native void nativeSetPaused(boolean paused);
    public static native void nativeSetMenuActive(boolean menuActive);
    public static native void nativeRefuelAndRepair();
    public static native void nativeRespawn();
    public static native void nativeSetGpsTarget(float x, float z, String label);
    public static native void nativeClearGps();
    public static native void nativeDismissResult();

    public static native void nativeSetAudioVolumes(
            float master, float engine, float env, float traffic, float music, float effects, boolean muted);
    public static native void nativeRenderAudio(short[] pcmStereo, int frames, int sampleRate);

    public static native void nativeApplySave(
            int coins, int unlockedMask, int[] upgradesFlat60,
            int vehicleId, int paintIdx, int wheelIdx,
            int discoveredMask, float bestTT, float bestCP, float bestDrift);

    public static native float[] nativeGetHudSnapshot();
    public static native float[] nativeGetPerfStats();
    public static native float[] nativeGetBestTimes();
    public static native float[] nativeGetMinimapEntities();
    public static native int nativeGetUnlockedMask();
    public static native int[] nativeGetUpgrades(int vehicleId);
    public static native String nativeGetGpuSummary();
}
