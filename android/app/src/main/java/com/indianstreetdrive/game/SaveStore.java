package com.indianstreetdrive.game;

import android.app.ActivityManager;
import android.content.Context;
import org.json.JSONObject;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.nio.charset.StandardCharsets;

public final class SaveStore {
    private static final String FILE_NAME = "isd_save.json";

    public int credits = 2500;
    public int discoveredMask = 0;
    public float bestTimeTrial = 0f;
    public float bestCheckpoint = 0f;
    public int vehicleId = 4;
    public int paintIndex = 1;
    public int wheelIndex = 3;
    public int graphicsPreset = 2; // HIGH
    public int targetFps = 60;
    public int controlScheme = 0; // 0=wheel, 1=buttons
    public boolean arcadeHandling = false;
    public float controlScale = 1.0f;
    public float steerXFrac = 0.14f, steerYFrac = 0.72f;
    public float gasXFrac = 0.90f, gasYFrac = 0.76f;
    public float brakeXFrac = 0.76f, brakeYFrac = 0.80f;
    public float volMaster = 0.85f, volEngine = 0.78f, volSfx = 0.82f, volAmbience = 0.55f;

    public static int detectRecommendedPreset(Context ctx) {
        ActivityManager am = (ActivityManager) ctx.getSystemService(Context.ACTIVITY_SERVICE);
        if (am == null) return 1;
        ActivityManager.MemoryInfo mi = new ActivityManager.MemoryInfo();
        am.getMemoryInfo(mi);
        long ramGb = mi.totalMem / (1024L * 1024L * 1024L);
        int cores = Runtime.getRuntime().availableProcessors();
        if (ramGb >= 7 && cores >= 8) return 3; // ULTRA
        if (ramGb >= 5 && cores >= 6) return 2; // HIGH
        if (ramGb >= 3) return 1;               // MEDIUM
        return 0;                               // LOW
    }

    public void load(Context ctx) {
        File f = new File(ctx.getFilesDir(), FILE_NAME);
        if (!f.exists()) {
            graphicsPreset = detectRecommendedPreset(ctx);
            return;
        }
        try (FileInputStream fis = new FileInputStream(f)) {
            byte[] data = new byte[(int) f.length()];
            int n = fis.read(data);
            if (n <= 0) return;
            JSONObject j = new JSONObject(new String(data, 0, n, StandardCharsets.UTF_8));
            credits = j.optInt("credits", credits);
            discoveredMask = j.optInt("discoveredMask", 0);
            bestTimeTrial = (float) j.optDouble("bestTT", 0.0);
            bestCheckpoint = (float) j.optDouble("bestCP", 0.0);
            vehicleId = j.optInt("vehicleId", 4);
            paintIndex = j.optInt("paintIndex", 1);
            wheelIndex = j.optInt("wheelIndex", 3);
            graphicsPreset = j.optInt("graphicsPreset", detectRecommendedPreset(ctx));
            targetFps = j.optInt("targetFps", 60);
            controlScheme = j.optInt("controlScheme", 0);
            arcadeHandling = j.optBoolean("arcadeHandling", false);
            controlScale = (float) j.optDouble("controlScale", 1.0);
            steerXFrac = (float) j.optDouble("steerXFrac", steerXFrac);
            steerYFrac = (float) j.optDouble("steerYFrac", steerYFrac);
            gasXFrac = (float) j.optDouble("gasXFrac", gasXFrac);
            gasYFrac = (float) j.optDouble("gasYFrac", gasYFrac);
            brakeXFrac = (float) j.optDouble("brakeXFrac", brakeXFrac);
            brakeYFrac = (float) j.optDouble("brakeYFrac", brakeYFrac);
            volMaster = (float) j.optDouble("volMaster", volMaster);
            volEngine = (float) j.optDouble("volEngine", volEngine);
            volSfx = (float) j.optDouble("volSfx", volSfx);
            volAmbience = (float) j.optDouble("volAmbience", volAmbience);
        } catch (Exception ignored) {
            graphicsPreset = detectRecommendedPreset(ctx);
        }
    }

    public void save(Context ctx) {
        try {
            JSONObject j = new JSONObject();
            j.put("credits", credits);
            j.put("discoveredMask", discoveredMask);
            j.put("bestTT", bestTimeTrial);
            j.put("bestCP", bestCheckpoint);
            j.put("vehicleId", vehicleId);
            j.put("paintIndex", paintIndex);
            j.put("wheelIndex", wheelIndex);
            j.put("graphicsPreset", graphicsPreset);
            j.put("targetFps", targetFps);
            j.put("controlScheme", controlScheme);
            j.put("arcadeHandling", arcadeHandling);
            j.put("controlScale", controlScale);
            j.put("steerXFrac", steerXFrac);
            j.put("steerYFrac", steerYFrac);
            j.put("gasXFrac", gasXFrac);
            j.put("gasYFrac", gasYFrac);
            j.put("brakeXFrac", brakeXFrac);
            j.put("brakeYFrac", brakeYFrac);
            j.put("volMaster", volMaster);
            j.put("volEngine", volEngine);
            j.put("volSfx", volSfx);
            j.put("volAmbience", volAmbience);
            File f = new File(ctx.getFilesDir(), FILE_NAME);
            try (FileOutputStream fos = new FileOutputStream(f)) {
                fos.write(j.toString().getBytes(StandardCharsets.UTF_8));
            }
        } catch (Exception ignored) {}
    }
}
