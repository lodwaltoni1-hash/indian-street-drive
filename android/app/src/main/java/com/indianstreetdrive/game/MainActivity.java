package com.indianstreetdrive.game;

import android.app.Activity;
import android.graphics.Color;
import android.os.Build;
import android.os.Bundle;
import android.view.Gravity;
import android.view.View;
import android.view.Window;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import android.view.WindowManager;
import android.widget.FrameLayout;

public class MainActivity extends Activity {
    private SaveStore saveStore;
    private GameGLSurfaceView glView;
    private HudOverlayView hudView;
    private GameAudioEngine audioEngine;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);

        // Switch from splash theme to crisp dark fullscreen theme once created
        setTheme(R.style.AppTheme);

        Window window = getWindow();
        window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        window.setStatusBarColor(Color.parseColor("#050914"));
        window.setNavigationBarColor(Color.parseColor("#050914"));
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.P) {
            WindowManager.LayoutParams lp = window.getAttributes();
            lp.layoutInDisplayCutoutMode =
                    WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES;
            window.setAttributes(lp);
        }

        saveStore = new SaveStore();
        saveStore.load(this);

        audioEngine = new GameAudioEngine();
        glView = new GameGLSurfaceView(this, saveStore);
        hudView = new HudOverlayView(this, saveStore, glView);

        glView.setFrameListener((hud, perf) -> {
            if (hudView != null) {
                hudView.postHudUpdate(hud, perf);
            }
        });

        FrameLayout root = new FrameLayout(this);
        root.setBackgroundColor(Color.parseColor("#050914"));
        root.addView(glView, new FrameLayout.LayoutParams(
                FrameLayout.LayoutParams.MATCH_PARENT, FrameLayout.LayoutParams.MATCH_PARENT));
        root.addView(hudView, new FrameLayout.LayoutParams(
                FrameLayout.LayoutParams.MATCH_PARENT, FrameLayout.LayoutParams.MATCH_PARENT, Gravity.FILL));

        setContentView(root);
        hideSystemUI();
    }

    private void hideSystemUI() {
        Window window = getWindow();
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            window.setDecorFitsSystemWindows(false);
            WindowInsetsController controller = window.getInsetsController();
            if (controller != null) {
                controller.hide(WindowInsets.Type.statusBars() | WindowInsets.Type.navigationBars());
                controller.setSystemBarsBehavior(
                        WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
            }
        } else {
            @SuppressWarnings("deprecation")
            int flags = View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY
                    | View.SYSTEM_UI_FLAG_FULLSCREEN
                    | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION
                    | View.SYSTEM_UI_FLAG_LAYOUT_STABLE
                    | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN
                    | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION;
            window.getDecorView().setSystemUiVisibility(flags);
        }
    }

    @Override
    public void onWindowFocusChanged(boolean hasFocus) {
        super.onWindowFocusChanged(hasFocus);
        if (hasFocus) hideSystemUI();
    }

    @Override
    @SuppressWarnings("deprecation")
    public void onBackPressed() {
        if (hudView != null && hudView.handleBackPressed()) {
            return;
        }
        super.onBackPressed();
    }

    @Override
    protected void onPause() {
        saveStore.save(this);
        if (audioEngine != null) audioEngine.stop();
        if (glView != null) {
            glView.queueEvent(() -> NativeBridge.nativeSetPaused(true));
            glView.onPause();
        }
        super.onPause();
    }

    @Override
    protected void onResume() {
        super.onResume();
        hideSystemUI();
        if (glView != null) {
            glView.onResume();
            if (hudView != null && !hudView.isPausedMenuOpen()) {
                glView.queueEvent(() -> NativeBridge.nativeSetPaused(false));
            }
        }
        if (audioEngine != null) audioEngine.start();
    }

    @Override
    protected void onDestroy() {
        saveStore.save(this);
        if (audioEngine != null) audioEngine.stop();
        if (glView != null) glView.shutdownNative();
        super.onDestroy();
    }
}
