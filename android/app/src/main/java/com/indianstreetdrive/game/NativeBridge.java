package com.indianstreetdrive.game;

public final class NativeBridge {
    static {
        System.loadLibrary("indianstreetdrive");
    }

    private NativeBridge() {}

    public static native boolean nativeInit(int width, int height, int preset);
    public static native void nativeResize(int width, int height);
    public static native void nativeShutdown();
    public static native void nativeStepAndRender(float dt);

    public static native void nativeSetInput(
            float steer, float throttle, float brake,
            boolean reverse, boolean handbrake, boolean horn, boolean headlights);

    public static native void nativeCycleCamera();
    public static native void nativeSetCameraMode(int mode);
    public static native void nativeSetGameMode(int mode);
    public static native void nativeSetVehicle(int id);
    public static native void nativeSetPaint(int idx);
    public static native void nativeSetWheel(int idx);
    public static native void nativeSetWeather(int weather);
    public static native void nativeSetTimeOfDay(float hours);
    public static native void nativeSetAutoTimeCycle(boolean enabled);
    public static native void nativeSetGraphicsPreset(int preset);
    public static native void nativeSetTargetFps(int fps);
    public static native void nativeSetArcadeHandling(boolean arcade);
    public static native void nativeSetOrbitYaw(float yaw);
    public static native void nativeSetPaused(boolean paused);
    public static native void nativeRefuelAndRepair();
    public static native void nativeToggleHeadlights();
    public static native void nativeRespawn();

    public static native void nativeSetAudioVolumes(float master, float engine, float sfx, float ambience);
    public static native void nativeRenderAudio(short[] outBuffer, int sampleCount, int sampleRate);

    public static native void nativeApplySave(
            int credits, int discoveredMask, float bestTT, float bestCP,
            int vehicleId, int paintIdx, int wheelIdx);

    public static native float[] nativeGetHudSnapshot();
    public static native float[] nativeGetPerfStats();
    public static native float[] nativeGetBestTimes();
}
