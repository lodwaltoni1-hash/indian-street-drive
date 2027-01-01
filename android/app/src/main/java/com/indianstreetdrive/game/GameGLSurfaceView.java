package com.indianstreetdrive.game;

import android.content.Context;
import android.opengl.GLSurfaceView;
import android.os.SystemClock;
import javax.microedition.khronos.egl.EGLConfig;
import javax.microedition.khronos.opengles.GL10;

public final class GameGLSurfaceView extends GLSurfaceView implements GLSurfaceView.Renderer {
    public interface FrameListener {
        void onHudSnapshot(float[] hud, float[] perf);
    }

    private final SaveStore save;
    private FrameListener listener;
    private long lastNs = 0;
    private long lastHudPushMs = 0;
    private volatile int targetFps = 60;
    private volatile boolean initialized = false;

    public GameGLSurfaceView(Context ctx, SaveStore save) {
        super(ctx);
        this.save = save;
        this.targetFps = save.targetFps;
        setEGLContextClientVersion(3);
        setEGLConfigChooser(8, 8, 8, 8, 24, 0);
        setPreserveEGLContextOnPause(true);
        setRenderer(this);
        setRenderMode(RENDERMODE_CONTINUOUSLY);
    }

    public void setFrameListener(FrameListener l) {
        this.listener = l;
    }

    public void setTargetFps(int fps) {
        this.targetFps = Math.max(24, Math.min(120, fps));
        queueEvent(() -> NativeBridge.nativeSetTargetFps(this.targetFps));
    }

    @Override
    public void onSurfaceCreated(GL10 gl, EGLConfig config) {
        lastNs = SystemClock.elapsedRealtimeNanos();
        initialized = false;
    }

    @Override
    public void onSurfaceChanged(GL10 gl, int width, int height) {
        if (!initialized) {
            boolean ok = NativeBridge.nativeInit(width, height, save.graphicsPreset);
            initialized = ok;
            if (ok) {
                NativeBridge.nativeApplySave(
                        save.credits, save.discoveredMask, save.bestTimeTrial, save.bestCheckpoint,
                        save.vehicleId, save.paintIndex, save.wheelIndex);
                NativeBridge.nativeSetAudioVolumes(
                        save.volMaster, save.volEngine, save.volSfx, save.volAmbience);
                NativeBridge.nativeSetArcadeHandling(save.arcadeHandling);
                NativeBridge.nativeSetTargetFps(save.targetFps);
            }
        } else {
            NativeBridge.nativeResize(width, height);
        }
    }

    @Override
    public void onDrawFrame(GL10 gl) {
        if (!initialized) return;

        long frameStartNs = SystemClock.elapsedRealtimeNanos();
        float dt = (lastNs > 0) ? (frameStartNs - lastNs) / 1_000_000_000f : (1f / 60f);
        lastNs = frameStartNs;
        if (dt < 0.001f) dt = 0.001f;
        if (dt > 0.05f) dt = 0.05f;

        NativeBridge.nativeStepAndRender(dt);

        // Push HUD telemetry to UI thread (~30 Hz keeps zero GC pressure and crisp gauges)
        long nowMs = SystemClock.uptimeMillis();
        if (listener != null && (nowMs - lastHudPushMs >= 33)) {
            lastHudPushMs = nowMs;
            float[] hud = NativeBridge.nativeGetHudSnapshot();
            float[] perf = NativeBridge.nativeGetPerfStats();
            listener.onHudSnapshot(hud, perf);
        }

        // Software frame pacer for explicit 30 / 45 / 60 / 90 FPS cap
        long desiredNs = 1_000_000_000L / Math.max(24, targetFps);
        long elapsedNs = SystemClock.elapsedRealtimeNanos() - frameStartNs;
        long remainMs = (desiredNs - elapsedNs) / 1_000_000L;
        if (remainMs > 1) {
            try {
                Thread.sleep(remainMs);
            } catch (InterruptedException ignored) {}
        }
    }

    public void shutdownNative() {
        queueEvent(() -> {
            NativeBridge.nativeShutdown();
            initialized = false;
        });
    }
}
