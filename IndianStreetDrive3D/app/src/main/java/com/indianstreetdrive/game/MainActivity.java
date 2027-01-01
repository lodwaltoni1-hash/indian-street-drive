package com.indianstreetdrive.game;

import android.app.Activity;
import android.content.Context;
import android.hardware.Sensor;
import android.hardware.SensorEvent;
import android.hardware.SensorEventListener;
import android.hardware.SensorManager;
import android.os.Build;
import android.os.Bundle;
import android.view.View;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import android.view.WindowManager;
import android.widget.FrameLayout;

public final class MainActivity extends Activity implements SensorEventListener {
    private FrameLayout root;
    private SaveStore save;
    private GameVulkanSurfaceView vulkanView;
    private GameGLSurfaceView glView;
    private HudOverlayView hudView;
    private GameAudioEngine audio;
    private SensorManager sensorMgr;
    private Sensor accelSensor;
    private boolean usingVulkan = false;
    private float rawTiltY = 0f;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.P) {
            WindowManager.LayoutParams lp = getWindow().getAttributes();
            lp.layoutInDisplayCutoutMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES;
            getWindow().setAttributes(lp);
        }

        save = SaveStore.load(this);
        root = new FrameLayout(this);
        audio = new GameAudioEngine();
        hudView = new HudOverlayView(this, save, () -> rawTiltY, this::switchBackendIfRequested);

        sensorMgr = (SensorManager) getSystemService(Context.SENSOR_SERVICE);
        if (sensorMgr != null) accelSensor = sensorMgr.getDefaultSensor(Sensor.TYPE_ACCELEROMETER);

        // PRIMARY: Probe Vulkan 1.1+ first unless user forced OpenGL ES
        boolean tryVulkan = (save.preferredBackend != 2) && safeProbeVulkan();
        if (tryVulkan) {
            attachVulkanView();
        } else {
            attachGlView();
        }
        root.addView(hudView, new FrameLayout.LayoutParams(
                FrameLayout.LayoutParams.MATCH_PARENT, FrameLayout.LayoutParams.MATCH_PARENT));
        setContentView(root);
        applyImmersiveFullscreen();
    }

    private boolean safeProbeVulkan() {
        try {
            return NativeBridge.nativeProbeVulkan();
        } catch (Throwable ignored) {
            return false;
        }
    }

    private void attachVulkanView() {
        removeRenderView();
        usingVulkan = true;
        vulkanView = new GameVulkanSurfaceView(this, save, reason -> {
            // Seamless automatic fallback to OpenGL ES 3.1/3.0!
            attachGlView();
            if (hudView != null) hudView.showToast(reason);
        });
        vulkanView.setFrameListener((hud, perf, mini, gpu) ->
                hudView.post(() -> hudView.updateTelemetry(hud, perf, mini, gpu)));
        root.addView(vulkanView, 0, new FrameLayout.LayoutParams(
                FrameLayout.LayoutParams.MATCH_PARENT, FrameLayout.LayoutParams.MATCH_PARENT));
    }

    private void attachGlView() {
        removeRenderView();
        usingVulkan = false;
        glView = new GameGLSurfaceView(this, save);
        glView.setFrameListener((hud, perf, mini, gpu) ->
                hudView.post(() -> hudView.updateTelemetry(hud, perf, mini, gpu)));
        root.addView(glView, 0, new FrameLayout.LayoutParams(
                FrameLayout.LayoutParams.MATCH_PARENT, FrameLayout.LayoutParams.MATCH_PARENT));
    }

    private void removeRenderView() {
        if (vulkanView != null) {
            vulkanView.stopThread();
            root.removeView(vulkanView);
            vulkanView = null;
        }
        if (glView != null) {
            glView.shutdownNative();
            root.removeView(glView);
            glView = null;
        }
    }

    private void switchBackendIfRequested(int prefBackend) {
        save.preferredBackend = prefBackend;
        save.save(this);
        if (prefBackend == 2 && usingVulkan) {
            attachGlView();
            hudView.showToast("Switched to OpenGL ES 3.x");
        } else if (prefBackend != 2 && !usingVulkan && safeProbeVulkan()) {
            attachVulkanView();
            hudView.showToast("Switched to Vulkan 1.1");
        }
        if (glView != null) glView.setTargetFps(save.targetFps);
        if (vulkanView != null) vulkanView.setTargetFps(save.targetFps);
    }

    private void applyImmersiveFullscreen() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            WindowInsetsController ctrl = getWindow().getInsetsController();
            if (ctrl != null) {
                ctrl.hide(WindowInsets.Type.statusBars() | WindowInsets.Type.navigationBars());
                ctrl.setSystemBarsBehavior(WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
            }
        } else {
            getWindow().getDecorView().setSystemUiVisibility(
                    View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY |
                    View.SYSTEM_UI_FLAG_FULLSCREEN |
                    View.SYSTEM_UI_FLAG_HIDE_NAVIGATION |
                    View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN |
                    View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION |
                    View.SYSTEM_UI_FLAG_LAYOUT_STABLE);
        }
    }

    @Override
    protected void onResume() {
        super.onResume();
        applyImmersiveFullscreen();
        if (glView != null) glView.onResume();
        if (sensorMgr != null && accelSensor != null) {
            sensorMgr.registerListener(this, accelSensor, SensorManager.SENSOR_DELAY_GAME);
        }
        audio.start();
    }

    @Override
    protected void onPause() {
        super.onPause();
        audio.stop();
        if (sensorMgr != null) sensorMgr.unregisterListener(this);
        if (glView != null) glView.onPause();
        if (hudView != null) hudView.syncSaveFromNative();
        save.save(this);
    }

    @Override
    protected void onDestroy() {
        super.onDestroy();
        audio.stop();
        removeRenderView();
    }

    @Override
    public void onSensorChanged(SensorEvent event) {
        if (event.sensor.getType() == Sensor.TYPE_ACCELEROMETER) {
            // Landscape steering axis
            rawTiltY = event.values[1] / 5.5f;
        }
    }

    @Override
    public void onAccuracyChanged(Sensor sensor, int accuracy) {}
}
