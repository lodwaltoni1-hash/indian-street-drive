package com.indianstreetdrive.game;

import android.content.Context;
import org.json.JSONArray;
import org.json.JSONObject;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.nio.charset.StandardCharsets;

public final class SaveStore {
    private static final String FILE_NAME = "isd_save.json";

    // Progression & Economy (preserves original fields + adds v2 economy!)
    public int coins = 0;
    public int unlockedVehiclesMask = 0x3; // Kite Hatch + Chakri Auto starter unlocked
    public int[] upgradesFlat = new int[60]; // 12 vehicles x 5 slots
    public int vehicleId = 0;
    public int paintIndex = 2; // Ruby Red
    public int wheelIndex = 0;
    public int discoveredMask = 0;
    public float bestTimeTrial = 0f;
    public float bestCheckpoint = 0f;
    public float bestDrift = 0f;
    public int raceDifficulty = 1; // Normal

    // Graphics Settings
    public int graphicsPreset = 2; // High
    public int shadowQuality = 2;
    public int reflectionQuality = 2;
    public int textureQuality = 2;
    public int particleQuality = 2;
    public float drawDistance = 420f;
    public boolean antiAliasing = true;
    public float resolutionScale = 1.0f;
    public int targetFps = 60;
    public boolean enableBloom = true;
    public boolean enableAO = true;
    public boolean enableRTX = true;
    public int preferredBackend = 0; // 0=Auto(Vulkan->GLES), 1=Vulkan, 2=GLES

    // Audio Settings (independent channels + mute)
    public float volMaster = 0.85f;
    public float volEngine = 0.85f;
    public float volEnvironment = 0.60f;
    public float volTraffic = 0.55f;
    public float volMusic = 0.35f;
    public float volEffects = 0.80f;
    public boolean audioMuted = false;

    // Control Settings (3 layouts + size + positions + sensitivities + tilt cal)
    public int controlLayout = 0; // 0=Wheel, 1=Buttons, 2=Tilt
    public boolean arcadeHandling = true;
    public boolean manualGearMode = false;
    public float buttonScale = 1.0f;
    public float steerSensitivity = 1.0f;
    public float cameraSensitivity = 1.0f;
    public float cameraDistance = 1.0f;
    public float tiltOffset = 0.0f;

    // Customizable HUD positions (normalized fractions of screen width/height)
    public float steerXFrac = 0.14f, steerYFrac = 0.74f;
    public float gasXFrac = 0.90f, gasYFrac = 0.74f;
    public float brakeXFrac = 0.77f, brakeYFrac = 0.78f;

    public void applyPresetDefaults(int preset) {
        graphicsPreset = Math.max(0, Math.min(3, preset));
        switch (graphicsPreset) {
            case 0: // Low
                shadowQuality = 0; reflectionQuality = 0; textureQuality = 0; particleQuality = 0;
                drawDistance = 240f; antiAliasing = false; resolutionScale = 0.75f; targetFps = 30;
                enableBloom = false; enableAO = false; enableRTX = false;
                break;
            case 1: // Medium
                shadowQuality = 1; reflectionQuality = 1; textureQuality = 1; particleQuality = 1;
                drawDistance = 320f; antiAliasing = false; resolutionScale = 0.88f; targetFps = 60;
                enableBloom = false; enableAO = true; enableRTX = false;
                break;
            case 2: // High
                shadowQuality = 2; reflectionQuality = 2; textureQuality = 2; particleQuality = 2;
                drawDistance = 420f; antiAliasing = true; resolutionScale = 1.0f; targetFps = 60;
                enableBloom = true; enableAO = true; enableRTX = true;
                break;
            case 3: // Ultra
                shadowQuality = 3; reflectionQuality = 3; textureQuality = 2; particleQuality = 3;
                drawDistance = 540f; antiAliasing = true; resolutionScale = 1.0f; targetFps = 60;
                enableBloom = true; enableAO = true; enableRTX = true;
                break;
        }
    }

    public static SaveStore load(Context ctx) {
        SaveStore s = new SaveStore();
        File f = new File(ctx.getFilesDir(), FILE_NAME);
        if (!f.exists()) return s;
        try (FileInputStream fis = new FileInputStream(f)) {
            byte[] buf = new byte[(int) Math.min(f.length(), 65536)];
            int n = fis.read(buf);
            if (n <= 0) return s;
            JSONObject j = new JSONObject(new String(buf, 0, n, StandardCharsets.UTF_8));
            s.coins = j.optInt("coins", s.coins);
            s.unlockedVehiclesMask = j.optInt("unlockedVehiclesMask", 0x3) | 0x3;
            JSONArray up = j.optJSONArray("upgradesFlat");
            if (up != null) {
                for (int i = 0; i < Math.min(60, up.length()); i++) s.upgradesFlat[i] = up.optInt(i, 0);
            }
            s.vehicleId = j.optInt("vehicleId", 0);
            s.paintIndex = j.optInt("paintIndex", 2);
            s.wheelIndex = j.optInt("wheelIndex", 0);
            s.discoveredMask = j.optInt("discoveredMask", 0);
            s.bestTimeTrial = (float) j.optDouble("bestTimeTrial", 0.0);
            s.bestCheckpoint = (float) j.optDouble("bestCheckpoint", 0.0);
            s.bestDrift = (float) j.optDouble("bestDrift", 0.0);
            s.raceDifficulty = j.optInt("raceDifficulty", 1);
            s.graphicsPreset = j.optInt("graphicsPreset", 2);
            s.shadowQuality = j.optInt("shadowQuality", 2);
            s.reflectionQuality = j.optInt("reflectionQuality", 2);
            s.textureQuality = j.optInt("textureQuality", 2);
            s.particleQuality = j.optInt("particleQuality", 2);
            s.drawDistance = (float) j.optDouble("drawDistance", 420.0);
            s.antiAliasing = j.optBoolean("antiAliasing", true);
            s.resolutionScale = (float) j.optDouble("resolutionScale", 1.0);
            s.targetFps = j.optInt("targetFps", 60);
            s.enableBloom = j.optBoolean("enableBloom", true);
            s.enableAO = j.optBoolean("enableAO", true);
            s.enableRTX = j.optBoolean("enableRTX", true);
            s.preferredBackend = j.optInt("preferredBackend", 0);
            s.volMaster = (float) j.optDouble("volMaster", 0.85);
            s.volEngine = (float) j.optDouble("volEngine", 0.85);
            s.volEnvironment = (float) j.optDouble("volEnvironment", 0.60);
            s.volTraffic = (float) j.optDouble("volTraffic", 0.55);
            s.volMusic = (float) j.optDouble("volMusic", 0.35);
            s.volEffects = (float) j.optDouble("volEffects", 0.80);
            s.audioMuted = j.optBoolean("audioMuted", false);
            s.controlLayout = j.optInt("controlLayout", 0);
            s.arcadeHandling = j.optBoolean("arcadeHandling", true);
            s.manualGearMode = j.optBoolean("manualGearMode", false);
            s.buttonScale = (float) j.optDouble("buttonScale", 1.0);
            s.steerSensitivity = (float) j.optDouble("steerSensitivity", 1.0);
            s.cameraSensitivity = (float) j.optDouble("cameraSensitivity", 1.0);
            s.cameraDistance = (float) j.optDouble("cameraDistance", 1.0);
            s.tiltOffset = (float) j.optDouble("tiltOffset", 0.0);
            s.steerXFrac = (float) j.optDouble("steerXFrac", 0.14);
            s.steerYFrac = (float) j.optDouble("steerYFrac", 0.74);
            s.gasXFrac = (float) j.optDouble("gasXFrac", 0.90);
            s.gasYFrac = (float) j.optDouble("gasYFrac", 0.74);
            s.brakeXFrac = (float) j.optDouble("brakeXFrac", 0.77);
            s.brakeYFrac = (float) j.optDouble("brakeYFrac", 0.78);
        } catch (Throwable ignored) {}
        return s;
    }

    public void save(Context ctx) {
        try {
            JSONObject j = new JSONObject();
            j.put("coins", coins);
            j.put("unlockedVehiclesMask", unlockedVehiclesMask);
            JSONArray up = new JSONArray();
            for (int v : upgradesFlat) up.put(v);
            j.put("upgradesFlat", up);
            j.put("vehicleId", vehicleId);
            j.put("paintIndex", paintIndex);
            j.put("wheelIndex", wheelIndex);
            j.put("discoveredMask", discoveredMask);
            j.put("bestTimeTrial", bestTimeTrial);
            j.put("bestCheckpoint", bestCheckpoint);
            j.put("bestDrift", bestDrift);
            j.put("raceDifficulty", raceDifficulty);
            j.put("graphicsPreset", graphicsPreset);
            j.put("shadowQuality", shadowQuality);
            j.put("reflectionQuality", reflectionQuality);
            j.put("textureQuality", textureQuality);
            j.put("particleQuality", particleQuality);
            j.put("drawDistance", drawDistance);
            j.put("antiAliasing", antiAliasing);
            j.put("resolutionScale", resolutionScale);
            j.put("targetFps", targetFps);
            j.put("enableBloom", enableBloom);
            j.put("enableAO", enableAO);
            j.put("enableRTX", enableRTX);
            j.put("preferredBackend", preferredBackend);
            j.put("volMaster", volMaster);
            j.put("volEngine", volEngine);
            j.put("volEnvironment", volEnvironment);
            j.put("volTraffic", volTraffic);
            j.put("volMusic", volMusic);
            j.put("volEffects", volEffects);
            j.put("audioMuted", audioMuted);
            j.put("controlLayout", controlLayout);
            j.put("arcadeHandling", arcadeHandling);
            j.put("manualGearMode", manualGearMode);
            j.put("buttonScale", buttonScale);
            j.put("steerSensitivity", steerSensitivity);
            j.put("cameraSensitivity", cameraSensitivity);
            j.put("cameraDistance", cameraDistance);
            j.put("tiltOffset", tiltOffset);
            j.put("steerXFrac", steerXFrac);
            j.put("steerYFrac", steerYFrac);
            j.put("gasXFrac", gasXFrac);
            j.put("gasYFrac", gasYFrac);
            j.put("brakeXFrac", brakeXFrac);
            j.put("brakeYFrac", brakeYFrac);

            File tmp = new File(ctx.getFilesDir(), FILE_NAME + ".tmp");
            File dst = new File(ctx.getFilesDir(), FILE_NAME);
            try (FileOutputStream fos = new FileOutputStream(tmp)) {
                fos.write(j.toString().getBytes(StandardCharsets.UTF_8));
                fos.flush();
            }
            if (!tmp.renameTo(dst)) {
                try (FileOutputStream fos = new FileOutputStream(dst)) {
                    fos.write(j.toString().getBytes(StandardCharsets.UTF_8));
                }
            }
        } catch (Throwable ignored) {}
    }

    public static int detectRecommendedPreset() {
        int cores = Runtime.getRuntime().availableProcessors();
        long memMb = Runtime.getRuntime().maxMemory() / (1024 * 1024);
        if (cores >= 8 && memMb >= 256) return 2; // High
        if (cores >= 4 && memMb >= 128) return 1; // Medium
        return 0; // Low
    }
}
