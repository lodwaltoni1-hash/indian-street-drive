package com.indianstreetdrive.game;

import android.content.Context;
import android.os.SystemClock;
import android.view.SurfaceHolder;
import android.view.SurfaceView;

public final class GameVulkanSurfaceView extends SurfaceView implements SurfaceHolder.Callback {
    public interface FallbackCallback {
        void onVulkanUnavailable(String reason);
    }

    private final SaveStore save;
    private final FallbackCallback fallback;
    private GameGLSurfaceView.FrameListener listener;
    private volatile boolean running = false;
    private volatile int surfaceW = 1280, surfaceH = 720;
    private volatile boolean sizeDirty = false;
    private volatile int targetFps = 60;
    private Thread renderThread;

    public GameVulkanSurfaceView(Context ctx, SaveStore save, FallbackCallback fallback) {
        super(ctx);
        this.save = save;
        this.fallback = fallback;
        this.targetFps = Math.max(30, save.targetFps);
        getHolder().addCallback(this);
    }

    public void setFrameListener(GameGLSurfaceView.FrameListener l) { this.listener = l; }
    public void setTargetFps(int fps) { this.targetFps = Math.max(30, fps); }

    @Override
    public void surfaceCreated(SurfaceHolder holder) {
        surfaceW = Math.max(1, getWidth());
        surfaceH = Math.max(1, getHeight());
        startThread(holder);
    }

    @Override
    public void surfaceChanged(SurfaceHolder holder, int format, int width, int height) {
        surfaceW = Math.max(1, width);
        surfaceH = Math.max(1, height);
        sizeDirty = true;
    }

    @Override
    public void surfaceDestroyed(SurfaceHolder holder) {
        stopThread();
    }

    private synchronized void startThread(SurfaceHolder holder) {
        if (running) return;
        running = true;
        renderThread = new Thread(() -> {
            boolean ok = false;
            try {
                ok = NativeBridge.nativeInitVulkan(
                        holder.getSurface(),
                        getContext().getAssets(),
                        surfaceW, surfaceH,
                        save.graphicsPreset);
            } catch (Throwable ignored) {
                ok = false;
            }
            if (!ok) {
                running = false;
                if (fallback != null) {
                    post(() -> fallback.onVulkanUnavailable("Vulkan 1.1 surface initialization failed; switching to OpenGL ES 3.x"));
                }
                return;
            }
            GameGLSurfaceView.applyFullSaveToNative(save);
            long lastNs = SystemClock.elapsedRealtimeNanos();
            long lastHudMs = 0L;
            while (running) {
                if (sizeDirty) {
                    sizeDirty = false;
                    NativeBridge.nativeResize(surfaceW, surfaceH);
                }
                long now = SystemClock.elapsedRealtimeNanos();
                float dt = Math.min(0.05f, Math.max(0.001f, (now - lastNs) * 1e-9f));
                lastNs = now;
                NativeBridge.nativeStepAndRender(dt);

                long ms = SystemClock.uptimeMillis();
                if (listener != null && ms - lastHudMs >= 50) {
                    lastHudMs = ms;
                    listener.onHudSnapshot(
                            NativeBridge.nativeGetHudSnapshot(),
                            NativeBridge.nativeGetPerfStats(),
                            NativeBridge.nativeGetMinimapEntities(),
                            NativeBridge.nativeGetGpuSummary());
                }
                if (targetFps <= 35) {
                    long frameMs = (SystemClock.elapsedRealtimeNanos() - now) / 1_000_000L;
                    long sleepMs = 33L - frameMs;
                    if (sleepMs > 2L) {
                        try { Thread.sleep(sleepMs); } catch (InterruptedException ignored) {}
                    }
                }
            }
            NativeBridge.nativeShutdown();
        }, "ISD-VulkanThread");
        renderThread.start();
    }

    public synchronized void stopThread() {
        running = false;
        if (renderThread != null) {
            try { renderThread.join(600); } catch (InterruptedException ignored) {}
            renderThread = null;
        }
    }
}
