package com.indianstreetdrive.game;

import android.content.Context;
import android.opengl.GLSurfaceView;
import android.os.SystemClock;
import javax.microedition.khronos.egl.EGLConfig;
import javax.microedition.khronos.opengles.GL10;

public final class GameGLSurfaceView extends GLSurfaceView implements GLSurfaceView.Renderer {
    public interface FrameListener {
        void onHudSnapshot(float[] hud, float[] perf, float[] minimap, String gpuSummary);
    }

    private final SaveStore save;
    private FrameListener listener;
    private boolean initialized = false;
    private long lastNs = 0L;
    private long lastHudPushMs = 0L;
    private volatile int targetFps = 60;

    public GameGLSurfaceView(Context ctx, SaveStore save) {
        super(ctx);
        this.save = save;
        this.targetFps = Math.max(30, save.targetFps);
        setEGLContextClientVersion(3);
        setEGLConfigChooser(8, 8, 8, 8, 24, 0);
        setPreserveEGLContextOnPause(true);
        setRenderer(this);
        setRenderMode(RENDERMODE_CONTINUOUSLY);
    }

    public void setFrameListener(FrameListener l) { this.listener = l; }
    public void setTargetFps(int fps) { this.targetFps = Math.max(30, fps); }

    @Override
    public void onSurfaceCreated(GL10 gl, EGLConfig config) {
        initialized = false;
    }

    @Override
    public void onSurfaceChanged(GL10 gl, int width, int height) {
        if (!initialized) {
            NativeBridge.nativeSetAssetManager(getContext().getAssets());
            NativeBridge.nativeInit(width, height, save.graphicsPreset);
            applyFullSaveToNative(save);
            initialized = true;
            lastNs = SystemClock.elapsedRealtimeNanos();
        } else {
            NativeBridge.nativeResize(width, height);
        }
    }

    @Override
    public void onDrawFrame(GL10 gl) {
        if (!initialized) return;
        long now = SystemClock.elapsedRealtimeNanos();
        float dt = Math.min(0.05f, Math.max(0.001f, (now - lastNs) * 1e-9f));
        lastNs = now;

        NativeBridge.nativeStepAndRender(dt);

        long ms = SystemClock.uptimeMillis();
        if (listener != null && ms - lastHudPushMs >= 50) {
            lastHudPushMs = ms;
            float[] hud = NativeBridge.nativeGetHudSnapshot();
            float[] perf = NativeBridge.nativeGetPerfStats();
            float[] mini = NativeBridge.nativeGetMinimapEntities();
            String gpu = NativeBridge.nativeGetGpuSummary();
            listener.onHudSnapshot(hud, perf, mini, gpu);
        }

        // Gentle frame pacing if target FPS is 30
        if (targetFps <= 35) {
            long frameMs = (SystemClock.elapsedRealtimeNanos() - now) / 1_000_000L;
            long sleepMs = 33L - frameMs;
            if (sleepMs > 2L) {
                try { Thread.sleep(sleepMs); } catch (InterruptedException ignored) {}
            }
        }
    }

    public void shutdownNative() {
        queueEvent(() -> {
            NativeBridge.nativeShutdown();
            initialized = false;
        });
    }

    public static void applyFullSaveToNative(SaveStore s) {
        NativeBridge.nativeApplySave(
                s.coins, s.unlockedVehiclesMask, s.upgradesFlat,
                s.vehicleId, s.paintIndex, s.wheelIndex,
                s.discoveredMask, s.bestTimeTrial, s.bestCheckpoint, s.bestDrift);
        NativeBridge.nativeSetGraphicsSettings(
                s.graphicsPreset, s.shadowQuality, s.reflectionQuality, s.textureQuality, s.particleQuality,
                s.drawDistance, s.antiAliasing, s.resolutionScale, s.targetFps, s.enableBloom, s.enableAO, s.enableRTX);
        NativeBridge.nativeSetAudioVolumes(
                s.volMaster, s.volEngine, s.volEnvironment, s.volTraffic, s.volMusic, s.volEffects, s.audioMuted);
        NativeBridge.nativeSetArcadeHandling(s.arcadeHandling);
        NativeBridge.nativeSetCameraPrefs(s.cameraSensitivity, s.cameraDistance);
        NativeBridge.nativeSetDifficulty(s.raceDifficulty);
    }
}
