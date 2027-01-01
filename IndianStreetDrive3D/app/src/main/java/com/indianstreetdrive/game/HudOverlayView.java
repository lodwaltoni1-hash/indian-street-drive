package com.indianstreetdrive.game;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.RectF;
import android.graphics.Typeface;
import android.os.SystemClock;
import android.view.MotionEvent;
import android.view.View;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.List;
import java.util.Locale;
import java.util.Map;

public final class HudOverlayView extends View {
    public interface TiltProvider { float getRawTilt(); }
    public interface BackendSwitcher { void requestBackend(int backendPref); }

    private enum Screen {
        MAIN_MENU, PLAYING, PAUSED, RACE_SELECT, GARAGE, DEALERSHIP, MAP, SETTINGS, LAYOUT_EDIT, RESULTS
    }

    private static final class HitBtn {
        final RectF rect;
        final String id;
        final Runnable onClick;
        HitBtn(RectF r, String id, Runnable c) { this.rect = r; this.id = id; this.onClick = c; }
    }

    private static final String[] MODE_NAMES = {
            "Free Roam", "Quick Race", "Street Race", "Circuit Race", "Time Trial",
            "Checkpoint", "AI Champ.", "Drift Chall.", "Parking", "Stunt Park"
    };
    private static final String[] DIFF_NAMES = {"EASY 1:2", "NORMAL 1:5", "HARD 1:10", "EXPERT"};
    private static final String[] CAM_NAMES = {"CHASE", "COCKPIT", "HOOD", "BUMPER", "CINE", "GARAGE"};
    private static final String[] DISTRICT_NAMES = {
            "West Residency", "Chandni Bazaar", "Cyber IT Park", "Peenya Industrial",
            "NH44 Expressway", "Sonpur Village", "NH44 Flyover", "Buddh Circuit", "Stunt Arena"
    };
    private static final String[] CAR_NAMES = {
            "Kite Hatch", "Chakri Auto", "Vayu Sedan", "Aravali 4x4", "Chetak EV", "Deccan 350",
            "Monarch S8", "Ghat GT", "Agni V12", "Vajra RS", "Mahanagar Bus", "Bharat Hauler"
    };
    private static final String[] CAR_CATS = {
            "Hatchback", "3-Wheeler", "City Sedan", "Indian SUV", "EV Scooter", "Motorcycle",
            "Luxury Sedan", "Sports Coupe", "Supercar", "Track GT", "City Bus", "Cargo Truck"
    };
    private static final int[] CAR_COSTS = {0, 0, 1000, 1000, 1000, 1000, 1000, 1000, 1000, 1000, 1000, 1000};
    private static final int[] PAINT_COLORS = {
            0xFFEDECE8, 0xFF141619, 0xFFC7141A, 0xFF143DB8, 0xFFF06612, 0xFF0F7A47,
            0xFFD1AD66, 0xFF0FB8E0, 0xFF3B4047, 0xFFF5C214, 0xFF08738A, 0xFF701224
    };
    private static final String[] WHEEL_NAMES = {"5-Spoke", "Sport 8", "Aero Chr", "Bronze", "Gunmetal", "Gold Trk"};
    private static final String[] UPG_NAMES = {"ENGINE", "BRAKES", "SUSP.", "HANDL.", "NITRO"};
    private static final int[] UPG_COSTS = {150, 250, 400, 600, 850};
    private static final String[] PRESET_NAMES = {"LOW", "MEDIUM", "HIGH", "ULTRA"};
    private static final String[] WEATHER_NAMES = {"CLEAR", "CLOUDY", "L-RAIN", "H-RAIN"};
    private static final String[] TIME_LABELS = {"DAWN", "NOON", "SUNSET", "NIGHT"};
    private static final float[] TIME_HOURS = {6.5f, 12.5f, 17.8f, 22.0f};
    private static final String[] BACKEND_NAMES = {"AUTO", "VULKAN", "GLES"};

    private static final class Poi {
        final String name; final float x, z;
        Poi(String n, float x, float z) { this.name = n; this.x = x; this.z = z; }
    }
    private static final Poi[] POIS = {
            new Poi("West Residency", -176, 0),
            new Poi("Chandni Bazaar", -66, 60),
            new Poi("Cyber IT Park", 66, -48),
            new Poi("Peenya Industrial", -178, 180),
            new Poi("NH44 Expressway", 0, -340),
            new Poi("Sonpur Village", -288, 10),
            new Poi("NH44 Flyover", 0, 0),
            new Poi("Buddh Circuit", 410, -60),
            new Poi("Stunt Arena", 415, 175),
            new Poi("Grand Mall Lot", 64, 162),
            new Poi("Express Petrol", 148, 266),
            new Poi("NH44 Fuel & EV", -206, -268)
    };

    private final SaveStore save;
    private final TiltProvider tiltProvider;
    private final BackendSwitcher backendSwitcher;

    private Screen screen = Screen.MAIN_MENU;
    private int settingsTab = 0; // 0=Graphics, 1=Audio, 2=Controls
    private int weatherIdx = 0;
    private int timeIdx = 2; // Golden afternoon default
    private int garagePreviewCar = 0;
    private int dealerSelected = 2;
    private boolean autoTime = false;
    private int lastSelectedRaceMode = 1;

    private float[] hud = new float[50];
    private float[] perf = new float[12];
    private float[] minimap = new float[0];
    private String gpuSummary = "Detecting GPU...";
    private String toastMsg = "";
    private long toastUntilMs = 0L;

    // Multi-touch control states
    private final Map<Integer, String> activePointers = new HashMap<>();
    private final List<HitBtn> buttons = new ArrayList<>();
    private float wheelSteerValue = 0f;
    private int wheelPointerId = -1;
    private float orbitLastX = 0f, orbitLastY = 0f;
    private int orbitPointerId = -1;
    private String layoutDragTarget = null;
    private int pendingGearShift = 0;
    private boolean pendingToggleHL = false;
    private boolean pendingToggleEng = false;
    private int pendingInd = 0;
    private float lastPushSteer = 0f;
    private boolean resultsShownForFinish = false;

    private final Paint pFill = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint pStroke = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint pText = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final RectF tmpR = new RectF();

    public HudOverlayView(Context ctx, SaveStore save, TiltProvider tp, BackendSwitcher bs) {
        super(ctx);
        this.save = save;
        this.tiltProvider = tp;
        this.backendSwitcher = bs;
        this.garagePreviewCar = save.vehicleId;
        pStroke.setStyle(Paint.Style.STROKE);
        pText.setTypeface(Typeface.create(Typeface.SANS_SERIF, Typeface.BOLD));
        setFocusable(true);
        NativeBridge.nativeSetMenuActive(true);
    }

    public void showToast(String msg) {
        toastMsg = msg;
        toastUntilMs = SystemClock.uptimeMillis() + 2600L;
        invalidate();
    }

    public void syncSaveFromNative() {
        if (hud != null && hud.length >= 25) {
            save.coins = (int) hud[24];
        }
        try {
            save.unlockedVehiclesMask = NativeBridge.nativeGetUnlockedMask();
            float[] bests = NativeBridge.nativeGetBestTimes();
            if (bests != null && bests.length >= 3) {
                save.bestTimeTrial = bests[0];
                save.bestCheckpoint = bests[1];
                save.bestDrift = bests[2];
            }
            for (int i = 0; i < 12; i++) {
                int[] u = NativeBridge.nativeGetUpgrades(i);
                if (u != null && u.length == 5) {
                    System.arraycopy(u, 0, save.upgradesFlat, i * 5, 5);
                }
            }
        } catch (Throwable ignored) {}
    }

    public void updateTelemetry(float[] h, float[] pf, float[] mm, String gpu) {
        if (h != null && h.length >= 49) hud = h;
        if (pf != null && pf.length >= 12) perf = pf;
        if (mm != null) minimap = mm;
        if (gpu != null && !gpu.isEmpty()) gpuSummary = gpu;

        if (screen == Screen.PLAYING && hud[34] > 0.5f && !resultsShownForFinish) {
            resultsShownForFinish = true;
            syncSaveFromNative();
            save.save(getContext());
            screen = Screen.RESULTS;
        }
        pushInputToNative();
        invalidate();
    }

    private void pushInputToNative() {
        float thr = 0f, brk = 0f, str = 0f;
        boolean hb = false, rev = false, nitro = false, horn = false;

        if (screen == Screen.PLAYING) {
            for (String act : activePointers.values()) {
                switch (act) {
                    case "GAS": thr = 1f; break;
                    case "BRAKE": brk = 1f; break;
                    case "REV": rev = true; break;
                    case "LEFT": str -= 1f; break;
                    case "RIGHT": str += 1f; break;
                    case "HB": hb = true; break;
                    case "NITRO": nitro = true; break;
                    case "HORN": horn = true; break;
                }
            }
            if (save.controlLayout == 0) { // Interactive Steering Wheel
                str = wheelSteerValue;
            } else if (save.controlLayout == 2) { // Accelerometer Tilt
                float t = (tiltProvider.getRawTilt() - save.tiltOffset) * save.steerSensitivity;
                str = Math.max(-1f, Math.min(1f, t));
            } else {
                str *= save.steerSensitivity;
            }
        }
        lastPushSteer = Math.max(-1f, Math.min(1f, str));
        NativeBridge.nativeSetInput(
                thr, brk, lastPushSteer, hb, rev, nitro, horn,
                save.manualGearMode, pendingGearShift,
                pendingToggleHL, pendingInd, pendingToggleEng);
        pendingGearShift = 0;
        pendingToggleHL = false;
        pendingToggleEng = false;
        pendingInd = 0;
    }

    private void startMode(int mode) {
        resultsShownForFinish = false;
        NativeBridge.nativeDismissResult();
        NativeBridge.nativeSetDifficulty(save.raceDifficulty);
        NativeBridge.nativeSetGameMode(mode);
        NativeBridge.nativeSetMenuActive(mode == 10);
        NativeBridge.nativeSetPaused(false);
        if (mode == 10) {
            screen = Screen.GARAGE;
            garagePreviewCar = save.vehicleId;
        } else {
            screen = Screen.PLAYING;
        }
        invalidate();
    }

    @Override
    protected void onDraw(Canvas c) {
        buttons.clear();
        int W = getWidth(), H = getHeight();
        if (W < 100 || H < 100) return;
        float u = Math.min(W / 1280f, H / 720f);

        switch (screen) {
            case MAIN_MENU:   drawMainMenu(c, W, H, u); break;
            case RACE_SELECT: drawRaceSelect(c, W, H, u); break;
            case GARAGE:      drawGarage(c, W, H, u); break;
            case DEALERSHIP:  drawDealership(c, W, H, u); break;
            case MAP:         drawMap(c, W, H, u); break;
            case SETTINGS:    drawSettings(c, W, H, u); break;
            case LAYOUT_EDIT: drawLayoutEditor(c, W, H, u); break;
            case PAUSED:      drawDrivingHud(c, W, H, u, false); drawPauseOverlay(c, W, H, u); break;
            case RESULTS:     drawDrivingHud(c, W, H, u, false); drawResultsOverlay(c, W, H, u); break;
            case PLAYING:     drawDrivingHud(c, W, H, u, true); break;
        }

        if (SystemClock.uptimeMillis() < toastUntilMs && !toastMsg.isEmpty()) {
            drawPill(c, W * 0.5f - 230 * u, 16 * u, 460 * u, 42 * u, 0xE60B1220, 0xFFF06D19, toastMsg, 16 * u, 0xFFFFFFFF);
        }
    }

    private void drawGlassPanel(Canvas c, float x, float y, float w, float h, int bg, int border, float r) {
        tmpR.set(x, y, x + w, y + h);
        pFill.setColor(bg);
        c.drawRoundRect(tmpR, r, r, pFill);
        pStroke.setColor(border);
        pStroke.setStrokeWidth(Math.max(1.5f, r * 0.12f));
        c.drawRoundRect(tmpR, r, r, pStroke);
    }

    private void drawPill(Canvas c, float x, float y, float w, float h, int bg, int border, String txt, float ts, int fg) {
        drawGlassPanel(c, x, y, w, h, bg, border, h * 0.28f);
        pText.setColor(fg);
        pText.setTextSize(ts);
        pText.setTextAlign(Paint.Align.CENTER);
        Paint.FontMetrics fm = pText.getFontMetrics();
        c.drawText(txt, x + w * 0.5f, y + h * 0.5f - (fm.ascent + fm.descent) * 0.5f, pText);
    }

    private void addBtn(Canvas c, String id, float x, float y, float w, float h, int bg, int border, String txt, float ts, int fg, Runnable onClick) {
        drawPill(c, x, y, w, h, bg, border, txt, ts, fg);
        if (onClick != null) buttons.add(new HitBtn(new RectF(x, y, x + w, y + h), id, onClick));
    }

    private void drawMainMenu(Canvas c, int W, int H, float u) {
        // Subtle left-side scrim so the LIVE 3D Indian city & car remain stunningly visible!
        pFill.setColor(0x9A070C18);
        c.drawRect(0, 0, W * 0.42f, H, pFill);

        float lx = 44 * u;
        pText.setTextAlign(Paint.Align.LEFT);
        pText.setColor(0xFFF06D19);
        pText.setTextSize(15 * u);
        c.drawText("HORIZON RTX OPEN-WORLD EDITION  •  v3.0", lx, 68 * u, pText);
        pText.setColor(0xFFFFFFFF);
        pText.setTextSize(42 * u);
        c.drawText("INDIAN STREET", lx, 114 * u, pText);
        pText.setColor(0xFF22C3FF);
        c.drawText("DRIVE 3D", lx, 158 * u, pText);

        // Top right status badges (Coins + GPU API)
        drawPill(c, W - 210 * u, 26 * u, 180 * u, 42 * u, 0xCC0D1628, 0xFFF5B727, "COINS: " + (int) hud[24], 16 * u, 0xFFFFD866);
        drawPill(c, W - 510 * u, 26 * u, 286 * u, 42 * u, 0xB80D1628, 0xFF22C3FF, gpuSummary.length() > 26 ? gpuSummary.substring(0, 26) : gpuSummary, 13 * u, 0xFFBFE9FF);

        // Primary menu buttons
        float bw = 320 * u, bh = 54 * u, gap = 12 * u, y = 196 * u;
        addBtn(c, "PLAY", lx, y, bw, bh, 0xEEF06D19, 0xFFFFB074, "PLAY  •  QUICK RACE", 19 * u, 0xFFFFFFFF, () -> startMode(1));
        y += bh + gap;
        addBtn(c, "ROAM", lx, y, bw, bh, 0xD811203A, 0xFF22C3FF, "FREE ROAM", 18 * u, 0xFFFFFFFF, () -> startMode(0));
        y += bh + gap;
        addBtn(c, "RACES", lx, y, bw, bh, 0xD811203A, 0xFF4F6C99, "RACES & MODES (10)", 18 * u, 0xFFFFFFFF, () -> screen = Screen.RACE_SELECT);
        y += bh + gap;
        addBtn(c, "GARAGE", lx, y, (bw - gap) * 0.5f, bh, 0xD811203A, 0xFF4F6C99, "GARAGE", 17 * u, 0xFFFFFFFF, () -> startMode(10));
        addBtn(c, "DEALER", lx + (bw + gap) * 0.5f, y, (bw - gap) * 0.5f, bh, 0xD811203A, 0xFFF5B727, "DEALERSHIP", 16 * u, 0xFFFFDC7A, () -> {
            NativeBridge.nativeSetGameMode(10);
            NativeBridge.nativeSetMenuActive(true);
            screen = Screen.DEALERSHIP;
            NativeBridge.nativeSetVehicle(dealerSelected);
        });
        y += bh + gap;
        addBtn(c, "MAP", lx, y, (bw - gap) * 0.5f, bh, 0xD811203A, 0xFF18B872, "CITY MAP", 17 * u, 0xFFFFFFFF, () -> screen = Screen.MAP);
        addBtn(c, "SETTINGS", lx + (bw + gap) * 0.5f, y, (bw - gap) * 0.5f, bh, 0xD811203A, 0xFF4F6C99, "SETTINGS", 17 * u, 0xFFFFFFFF, () -> screen = Screen.SETTINGS);

        // Quick weather & time chips bottom-right
        float qx = W - 430 * u, qy = H - 72 * u;
        addBtn(c, "WEATHER", qx, qy, 195 * u, 44 * u, 0xC80D1628, 0xFF4F6C99, "SKY: " + WEATHER_NAMES[weatherIdx], 15 * u, 0xFFDCEBFF, () -> {
            weatherIdx = (weatherIdx + 1) % 4;
            NativeBridge.nativeSetWeather(weatherIdx);
        });
        addBtn(c, "TIME", qx + 208 * u, qy, 195 * u, 44 * u, 0xC80D1628, 0xFF4F6C99, "TIME: " + TIME_LABELS[timeIdx], 15 * u, 0xFFDCEBFF, () -> {
            timeIdx = (timeIdx + 1) % 4;
            NativeBridge.nativeSetTimeOfDay(TIME_HOURS[timeIdx]);
        });
    }

    private void drawRaceSelect(Canvas c, int W, int H, float u) {
        drawGlassPanel(c, 50 * u, 36 * u, W - 100 * u, H - 72 * u, 0xEB0A1120, 0xFF2B4166, 20 * u);
        pText.setTextAlign(Paint.Align.LEFT);
        pText.setColor(0xFFFFFFFF);
        pText.setTextSize(28 * u);
        c.drawText("SELECT MODE & AI DIFFICULTY", 82 * u, 88 * u, pText);
        addBtn(c, "BACK", W - 190 * u, 54 * u, 110 * u, 42 * u, 0xD8202D44, 0xFF5D769E, "BACK", 16 * u, 0xFFFFFFFF, () -> screen = Screen.MAIN_MENU);

        // AI Difficulty selector row
        float dx = 82 * u, dy = 114 * u, dw = 200 * u;
        for (int i = 0; i < 4; i++) {
            final int di = i;
            boolean sel = save.raceDifficulty == i;
            addBtn(c, "DIFF" + i, dx + i * (dw + 14 * u), dy, dw, 44 * u,
                    sel ? 0xEEF06D19 : 0xCC162338, sel ? 0xFFFFBA82 : 0xFF3A5278,
                    DIFF_NAMES[i], 15 * u, 0xFFFFFFFF, () -> {
                        save.raceDifficulty = di;
                        save.save(getContext());
                        NativeBridge.nativeSetDifficulty(di);
                    });
        }

        // 10 Mode cards in 5x2 grid
        float gx = 82 * u, gy = 186 * u, gw = (W - 164 * u - 56 * u) / 5f, gh = 148 * u;
        for (int i = 0; i < 10; i++) {
            final int mi = i;
            int col = i % 5, row = i / 5;
            float cx = gx + col * (gw + 14 * u), cy = gy + row * (gh + 18 * u);
            boolean isRace = (i == 1 || i == 2 || i == 3 || i == 6);
            String rewardHint = isRace ? "1st:+100  2nd:+50" : (i == 0 ? "Open World" : "+50-100 Coins");
            drawGlassPanel(c, cx, cy, gw, gh, 0xDD132036, isRace ? 0xFFF06D19 : 0xFF22C3FF, 16 * u);
            pText.setTextAlign(Paint.Align.CENTER);
            pText.setColor(0xFFFFFFFF); pText.setTextSize(18 * u);
            c.drawText(MODE_NAMES[i], cx + gw * 0.5f, cy + 62 * u, pText);
            pText.setColor(0xFFFFD866); pText.setTextSize(13 * u);
            c.drawText(rewardHint, cx + gw * 0.5f, cy + 94 * u, pText);
            addBtn(c, "MODE" + i, cx + 18 * u, cy + 106 * u, gw - 36 * u, 30 * u,
                    isRace ? 0xEEF06D19 : 0xCC18B872, 0xFFFFFFFF, "START", 13 * u, 0xFFFFFFFF, () -> {
                        lastSelectedRaceMode = mi;
                        startMode(mi);
                    });
        }

        // Championship progress footer
        pText.setTextAlign(Paint.Align.LEFT);
        pText.setColor(0xFFBFE9FF); pText.setTextSize(15 * u);
        c.drawText(String.format(Locale.US, "Championship: Round %d/3  •  Points: %.0f  •  Best TT: %.1fs  •  Best Drift: %.0f",
                Math.max(1, (int) hud[48]), hud[47], save.bestTimeTrial, save.bestDrift), 82 * u, H - 64 * u, pText);
    }

    private void drawGarage(Canvas c, int W, int H, float u) {
        // Transparent center lets player orbit/zoom the live 3D car!
        drawPill(c, 28 * u, 22 * u, 260 * u, 42 * u, 0xCC0D1628, 0xFFF06D19, "GARAGE  •  " + CAR_NAMES[garagePreviewCar], 16 * u, 0xFFFFFFFF);
        drawPill(c, W - 210 * u, 22 * u, 182 * u, 42 * u, 0xCC0D1628, 0xFFF5B727, "COINS: " + (int) hud[24], 16 * u, 0xFFFFD866);

        // Left customization drawer: Car Switch, Paint (12), Wheels (6)
        drawGlassPanel(c, 28 * u, 78 * u, 300 * u, H - 150 * u, 0xCC0A1120, 0xFF334B72, 16 * u);
        addBtn(c, "PREV_C", 46 * u, 94 * u, 54 * u, 38 * u, 0xD81A2C48, 0xFF4F6C99, "<", 18 * u, 0xFFFFFFFF, () -> cycleOwnedCar(-1));
        drawPill(c, 108 * u, 94 * u, 140 * u, 38 * u, 0xCC111B2E, 0xFF2B4166, CAR_CATS[garagePreviewCar], 13 * u, 0xFFBFE9FF);
        addBtn(c, "NEXT_C", 256 * u, 94 * u, 54 * u, 38 * u, 0xD81A2C48, 0xFF4F6C99, ">", 18 * u, 0xFFFFFFFF, () -> cycleOwnedCar(1));

        pText.setTextAlign(Paint.Align.LEFT); pText.setColor(0xFFBFD4F5); pText.setTextSize(13 * u);
        c.drawText("PAINT COLOUR", 46 * u, 160 * u, pText);
        for (int i = 0; i < PAINT_COLORS.length; i++) {
            final int pi = i;
            int col = i % 4, row = i / 4;
            float sx = 46 * u + col * 67 * u, sy = 172 * u + row * 48 * u;
            boolean sel = save.paintIndex == i;
            addBtn(c, "PNT" + i, sx, sy, 58 * u, 38 * u, PAINT_COLORS[i], sel ? 0xFFFFFFFF : 0xFF202A3B, sel ? "✓" : "", 16 * u, 0xFF111111, () -> {
                save.paintIndex = pi;
                NativeBridge.nativeSetPaint(pi);
                save.save(getContext());
            });
        }

        pText.setColor(0xFFBFD4F5); pText.setTextSize(13 * u);
        c.drawText("WHEEL RIMS", 46 * u, 344 * u, pText);
        for (int i = 0; i < WHEEL_NAMES.length; i++) {
            final int wi = i;
            int col = i % 2, row = i / 2;
            float wx = 46 * u + col * 134 * u, wy = 356 * u + row * 46 * u;
            boolean sel = save.wheelIndex == i;
            addBtn(c, "WHL" + i, wx, wy, 126 * u, 38 * u, sel ? 0xEEF06D19 : 0xCC162338, sel ? 0xFFFFFFFF : 0xFF3E567C, WHEEL_NAMES[i], 13 * u, 0xFFFFFFFF, () -> {
                save.wheelIndex = wi;
                NativeBridge.nativeSetWheel(wi);
                save.save(getContext());
            });
        }

        // Right Drawer: Upgrades + Live Spec Bars
        float rx = W - 328 * u;
        drawGlassPanel(c, rx, 78 * u, 300 * u, H - 150 * u, 0xCC0A1120, 0xFF334B72, 16 * u);
        pText.setTextAlign(Paint.Align.LEFT); pText.setColor(0xFFFFFFFF); pText.setTextSize(14 * u);
        c.drawText("PERFORMANCE SPECS", rx + 18 * u, 108 * u, pText);
        String[] sNames = {"Top Speed", "Accel", "Handling", "Braking", "Grip"};
        for (int i = 0; i < 5; i++) {
            float val = hud[40 + i];
            float sy = 122 * u + i * 28 * u;
            pText.setColor(0xFFBFD4F5); pText.setTextSize(12 * u);
            c.drawText(sNames[i], rx + 18 * u, sy + 13 * u, pText);
            pFill.setColor(0xFF1F2D45); c.drawRoundRect(rx + 104 * u, sy + 3 * u, rx + 244 * u, sy + 15 * u, 6 * u, 6 * u, pFill);
            pFill.setColor(i < 2 ? 0xFFF06D19 : 0xFF22C3FF);
            c.drawRoundRect(rx + 104 * u, sy + 3 * u, rx + 104 * u + 140 * u * Math.min(1f, val / 100f), sy + 15 * u, 6 * u, 6 * u, pFill);
            pText.setTextAlign(Paint.Align.RIGHT); pText.setColor(0xFFFFFFFF);
            c.drawText(String.valueOf((int) val), rx + 280 * u, sy + 13 * u, pText);
            pText.setTextAlign(Paint.Align.LEFT);
        }

        pText.setColor(0xFFFFFFFF); pText.setTextSize(14 * u);
        c.drawText("FUNCTIONAL UPGRADES", rx + 18 * u, 286 * u, pText);
        for (int s = 0; s < 5; s++) {
            final int slot = s;
            int lvl = save.upgradesFlat[garagePreviewCar * 5 + s];
            float uy = 300 * u + s * 46 * u;
            String lbl = (lvl >= 5) ? UPG_NAMES[s] + "  MAX" : UPG_NAMES[s] + "  L" + lvl + "  (" + UPG_COSTS[lvl] + "c)";
            addBtn(c, "UPG" + s, rx + 18 * u, uy, 264 * u, 38 * u,
                    lvl >= 5 ? 0xCC18B872 : 0xCC162338, 0xFFF5B727, lbl, 13 * u, 0xFFFFFFFF, () -> {
                        if (NativeBridge.nativeUpgradeVehicle(garagePreviewCar, slot)) {
                            syncSaveFromNative();
                            save.save(getContext());
                            showToast(UPG_NAMES[slot] + " upgraded!");
                        } else {
                            showToast("Need " + (lvl < 5 ? UPG_COSTS[lvl] : 0) + " coins!");
                        }
                    });
        }

        // Bottom actions
        pText.setTextAlign(Paint.Align.CENTER); pText.setColor(0xB8DCEBFF); pText.setTextSize(13 * u);
        c.drawText("Drag center screen to rotate 3D car", W * 0.5f, H - 82 * u, pText);
        addBtn(c, "GBACK", 28 * u, H - 62 * u, 160 * u, 44 * u, 0xCC1E2C42, 0xFF5D769E, "MAIN MENU", 15 * u, 0xFFFFFFFF, () -> {
            NativeBridge.nativeSetGameMode(0);
            NativeBridge.nativeSetMenuActive(true);
            screen = Screen.MAIN_MENU;
        });
        addBtn(c, "DRIVE_G", W - 260 * u, H - 62 * u, 232 * u, 44 * u, 0xEEF06D19, 0xFFFFBA82, "DRIVE THIS CAR", 16 * u, 0xFFFFFFFF, () -> startMode(0));
    }

    private void cycleOwnedCar(int dir) {
        int mask = save.unlockedVehiclesMask;
        for (int k = 1; k <= 12; k++) {
            int next = (garagePreviewCar + dir * k + 12) % 12;
            if ((mask & (1 << next)) != 0) {
                garagePreviewCar = next;
                save.vehicleId = next;
                NativeBridge.nativeSetVehicle(next);
                save.save(getContext());
                break;
            }
        }
    }

    private void drawDealership(Canvas c, int W, int H, float u) {
        drawPill(c, 28 * u, 22 * u, 300 * u, 42 * u, 0xCC0D1628, 0xFFF5B727, "DEALERSHIP  •  1,000c / CAR", 16 * u, 0xFFFFD866);
        drawPill(c, W - 210 * u, 22 * u, 182 * u, 42 * u, 0xCC0D1628, 0xFFF5B727, "COINS: " + (int) hud[24], 16 * u, 0xFFFFD866);

        // Left list of all 12 vehicles
        drawGlassPanel(c, 28 * u, 78 * u, 330 * u, H - 150 * u, 0xDC0A1120, 0xFF334B72, 16 * u);
        for (int i = 0; i < 12; i++) {
            final int id = i;
            boolean owned = (save.unlockedVehiclesMask & (1 << i)) != 0;
            boolean sel = (dealerSelected == i);
            float iy = 88 * u + i * 40 * u;
            String tag = owned ? "OWNED" : CAR_COSTS[i] + "c";
            addBtn(c, "DCAR" + i, 40 * u, iy, 306 * u, 34 * u,
                    sel ? 0xEEF06D19 : (owned ? 0xCC123026 : 0xCC152236),
                    sel ? 0xFFFFFFFF : (owned ? 0xFF18B872 : 0xFF3D557A),
                    CAR_NAMES[i] + "  •  " + tag, 13 * u, 0xFFFFFFFF, () -> {
                        dealerSelected = id;
                        NativeBridge.nativeSetVehicle(id);
                    });
        }

        // Right selected vehicle card
        float rx = W - 310 * u;
        boolean selOwned = (save.unlockedVehiclesMask & (1 << dealerSelected)) != 0;
        drawGlassPanel(c, rx, 78 * u, 282 * u, 290 * u, 0xDC0A1120, 0xFFF5B727, 16 * u);
        pText.setTextAlign(Paint.Align.LEFT);
        pText.setColor(0xFFFFFFFF); pText.setTextSize(22 * u);
        c.drawText(CAR_NAMES[dealerSelected], rx + 20 * u, 118 * u, pText);
        pText.setColor(0xFF22C3FF); pText.setTextSize(14 * u);
        c.drawText(CAR_CATS[dealerSelected], rx + 20 * u, 144 * u, pText);
        pText.setColor(0xFFFFD866); pText.setTextSize(16 * u);
        c.drawText(selOwned ? "Status: OWNED" : "Price: " + CAR_COSTS[dealerSelected] + " Coins", rx + 20 * u, 180 * u, pText);
        pText.setColor(0xFFBFE9FF); pText.setTextSize(13 * u);
        c.drawText("Every 1,000 coins earned in", rx + 20 * u, 214 * u, pText);
        c.drawText("races unlocks a new car!", rx + 20 * u, 234 * u, pText);

        addBtn(c, "BUY_SEL", rx + 20 * u, 270 * u, 242 * u, 50 * u,
                selOwned ? 0xEE18B872 : ((int) hud[24] >= CAR_COSTS[dealerSelected] ? 0xEEF06D19 : 0xCC2A3346),
                0xFFFFFFFF, selOwned ? "SELECT & DRIVE" : "BUY FOR 1,000 COINS", 15 * u, 0xFFFFFFFF, () -> {
                    if (selOwned) {
                        save.vehicleId = dealerSelected;
                        save.save(getContext());
                        startMode(0);
                    } else if (NativeBridge.nativePurchaseVehicle(dealerSelected)) {
                        syncSaveFromNative();
                        save.vehicleId = dealerSelected;
                        save.save(getContext());
                        showToast("Unlocked " + CAR_NAMES[dealerSelected] + "!");
                    } else {
                        showToast("Race to earn 1,000 coins!");
                    }
                });

        addBtn(c, "DBACK", 28 * u, H - 62 * u, 160 * u, 44 * u, 0xCC1E2C42, 0xFF5D769E, "MAIN MENU", 15 * u, 0xFFFFFFFF, () -> {
            NativeBridge.nativeSetVehicle(save.vehicleId);
            NativeBridge.nativeSetGameMode(0);
            NativeBridge.nativeSetMenuActive(true);
            screen = Screen.MAIN_MENU;
        });
    }

    private void drawMap(Canvas c, int W, int H, float u) {
        drawGlassPanel(c, 48 * u, 34 * u, W - 96 * u, H - 68 * u, 0xEE09101E, 0xFF22C3FF, 20 * u);
        pText.setTextAlign(Paint.Align.LEFT); pText.setColor(0xFFFFFFFF); pText.setTextSize(26 * u);
        c.drawText("INDIAN CITY MAP & GPS NAVIGATION  (Tap landmark to route)", 78 * u, 82 * u, pText);
        addBtn(c, "MBACK", W - 190 * u, 48 * u, 110 * u, 42 * u, 0xD8202D44, 0xFF5D769E, "CLOSE", 16 * u, 0xFFFFFFFF, () -> {
            screen = (hud[45] == 10f) ? Screen.MAIN_MENU : Screen.PLAYING;
        });

        float mx = 80 * u, my = 104 * u, mw = W - 160 * u, mh = H - 168 * u;
        drawGlassPanel(c, mx, my, mw, mh, 0xFF0E1728, 0xFF2B4166, 14 * u);
        // Map coordinate projection: x in [-400..570], z in [-380..380]
        float sx = mw / 970f, sz = mh / 760f;
        pStroke.setColor(0xFF334A6B); pStroke.setStrokeWidth(4 * u);
        for (float cVal : new float[]{-340, -240, -120, 0, 120, 240, 340}) {
            float rx = mx + (cVal + 400f) * sx;
            float rz = my + (cVal + 380f) * sz;
            c.drawLine(rx, my + 40 * sz, rx, my + 720 * sz, pStroke);
            c.drawLine(mx + 60 * sx, rz, mx + 740 * sx, rz, pStroke);
        }
        // Highlight Buddh Circuit & Stunt Arena zones
        drawGlassPanel(c, mx + (388 + 400) * sx, my + (-250 + 380) * sz, 145 * sx, 340 * sz, 0x44F06D19, 0xFFF06D19, 10 * u);
        drawGlassPanel(c, mx + (378 + 400) * sx, my + (140 + 380) * sz, 165 * sx, 220 * sz, 0x4422C3FF, 0xFF22C3FF, 10 * u);

        // POI Pins
        for (int i = 0; i < POIS.length; i++) {
            final Poi p = POIS[i];
            float px = mx + (p.x + 400f) * sx;
            float pz = my + (p.z + 380f) * sz;
            addBtn(c, "POI" + i, px - 58 * u, pz - 16 * u, 116 * u, 30 * u,
                    0xCC122038, 0xFFF5B727, p.name.length() > 14 ? p.name.substring(0, 14) : p.name, 10 * u, 0xFFFFFFFF, () -> {
                        NativeBridge.nativeSetGpsTarget(p.x, p.z, p.name);
                        showToast("GPS set: " + p.name);
                        if (hud[45] != 10f) screen = Screen.PLAYING;
                    });
        }
        // Player marker
        float plx = mx + (hud[28] + 400f) * sx, plz = my + (hud[29] + 380f) * sz;
        pFill.setColor(0xFF18FF7A); c.drawCircle(plx, plz, 8 * u, pFill);
    }

    private void drawSettings(Canvas c, int W, int H, float u) {
        drawGlassPanel(c, 50 * u, 34 * u, W - 100 * u, H - 68 * u, 0xEE0A1120, 0xFF334B72, 20 * u);
        addBtn(c, "T_GFX", 80 * u, 52 * u, 170 * u, 42 * u, settingsTab == 0 ? 0xEEF06D19 : 0xCC152236, 0xFFFFFFFF, "GRAPHICS", 15 * u, 0xFFFFFFFF, () -> settingsTab = 0);
        addBtn(c, "T_AUD", 262 * u, 52 * u, 170 * u, 42 * u, settingsTab == 1 ? 0xEEF06D19 : 0xCC152236, 0xFFFFFFFF, "AUDIO", 15 * u, 0xFFFFFFFF, () -> settingsTab = 1);
        addBtn(c, "T_CTL", 444 * u, 52 * u, 170 * u, 42 * u, settingsTab == 2 ? 0xEEF06D19 : 0xCC152236, 0xFFFFFFFF, "CONTROLS", 15 * u, 0xFFFFFFFF, () -> settingsTab = 2);
        addBtn(c, "S_CLOSE", W - 190 * u, 52 * u, 110 * u, 42 * u, 0xD8202D44, 0xFF5D769E, "DONE", 15 * u, 0xFFFFFFFF, () -> {
            save.save(getContext());
            pushGraphicsToNative();
            pushAudioToNative();
            screen = (hud[45] == 10f) ? Screen.MAIN_MENU : Screen.PLAYING;
        });

        float x = 80 * u, y = 118 * u;
        if (settingsTab == 0) {
            pText.setTextAlign(Paint.Align.LEFT); pText.setColor(0xFFBFD4F5); pText.setTextSize(14 * u);
            c.drawText("GRAPHICS PRESET (Recommended: " + PRESET_NAMES[SaveStore.detectRecommendedPreset()] + ")", x, y + 14 * u, pText);
            for (int i = 0; i < 4; i++) {
                final int pi = i;
                addBtn(c, "GP" + i, x + i * 165 * u, y + 26 * u, 152 * u, 42 * u,
                        save.graphicsPreset == i ? 0xEEF06D19 : 0xCC162338, 0xFF4F6C99, PRESET_NAMES[i], 15 * u, 0xFFFFFFFF, () -> {
                            save.applyPresetDefaults(pi);
                            pushGraphicsToNative();
                        });
            }
            addBtn(c, "G_BK", x + 680 * u, y + 26 * u, 260 * u, 42 * u, 0xCC122844, 0xFF22C3FF, "API: " + BACKEND_NAMES[save.preferredBackend], 14 * u, 0xFFBFE9FF, () -> {
                save.preferredBackend = (save.preferredBackend + 1) % 3;
                backendSwitcher.requestBackend(save.preferredBackend);
            });

            // Granular graphics toggles
            float r2 = y + 92 * u;
            addBtn(c, "SQ", x, r2, 260 * u, 42 * u, 0xCC162338, 0xFF4F6C99, "SHADOWS: " + new String[]{"OFF", "LOW", "MED", "HIGH"}[save.shadowQuality], 14 * u, 0xFFFFFFFF, () -> { save.shadowQuality = (save.shadowQuality + 1) % 4; pushGraphicsToNative(); });
            addBtn(c, "RQ", x + 280 * u, r2, 280 * u, 42 * u, 0xCC162338, 0xFF4F6C99, "REFLECT: " + new String[]{"OFF", "CUBE", "MIRROR", "SSR+"}[save.reflectionQuality], 14 * u, 0xFFFFFFFF, () -> { save.reflectionQuality = (save.reflectionQuality + 1) % 4; pushGraphicsToNative(); });
            addBtn(c, "TQ", x + 580 * u, r2, 260 * u, 42 * u, 0xCC162338, 0xFF4F6C99, "TEXTURES: " + new String[]{"256", "512", "1024"}[save.textureQuality], 14 * u, 0xFFFFFFFF, () -> { save.textureQuality = (save.textureQuality + 1) % 3; pushGraphicsToNative(); });
            addBtn(c, "RTX", x + 860 * u, r2, 240 * u, 42 * u, save.enableRTX ? 0xEE18B872 : 0xCC162338, save.enableRTX ? 0xFF7DFFB8 : 0xFF4F6C99, "RTX FX: " + (save.enableRTX ? "ON" : "OFF"), 14 * u, 0xFFFFFFFF, () -> { save.enableRTX = !save.enableRTX; pushGraphicsToNative(); });
            float r3 = r2 + 58 * u;
            addBtn(c, "PQ", x, r3, 260 * u, 42 * u, 0xCC162338, 0xFF4F6C99, "PARTICLES: " + PRESET_NAMES[save.particleQuality], 14 * u, 0xFFFFFFFF, () -> { save.particleQuality = (save.particleQuality + 1) % 4; pushGraphicsToNative(); });
            addBtn(c, "DD", x + 280 * u, r3, 280 * u, 42 * u, 0xCC162338, 0xFF4F6C99, "DRAW DIST: " + (int) save.drawDistance + "m", 14 * u, 0xFFFFFFFF, () -> { save.drawDistance = save.drawDistance >= 520 ? 240 : save.drawDistance + 80; pushGraphicsToNative(); });
            addBtn(c, "AA", x + 580 * u, r3, 260 * u, 42 * u, save.antiAliasing ? 0xCC18B872 : 0xCC162338, 0xFF4F6C99, "FXAA: " + (save.antiAliasing ? "ON" : "OFF"), 14 * u, 0xFFFFFFFF, () -> { save.antiAliasing = !save.antiAliasing; pushGraphicsToNative(); });
            float r4 = r3 + 58 * u;
            addBtn(c, "RS", x, r4, 260 * u, 42 * u, 0xCC162338, 0xFF4F6C99, "RES SCALE: " + (int) (save.resolutionScale * 100) + "%", 14 * u, 0xFFFFFFFF, () -> { save.resolutionScale = save.resolutionScale >= 0.99f ? 0.7f : save.resolutionScale + 0.1f; pushGraphicsToNative(); });
            addBtn(c, "FPS", x + 280 * u, r4, 280 * u, 42 * u, 0xCC162338, 0xFF4F6C99, "TARGET FPS: " + save.targetFps, 14 * u, 0xFFFFFFFF, () -> { save.targetFps = (save.targetFps == 30) ? 60 : (save.targetFps == 60 ? 90 : 30); pushGraphicsToNative(); });
            addBtn(c, "BLM", x + 580 * u, r4, 125 * u, 42 * u, save.enableBloom ? 0xCC18B872 : 0xCC162338, 0xFF4F6C99, "BLOOM", 13 * u, 0xFFFFFFFF, () -> { save.enableBloom = !save.enableBloom; pushGraphicsToNative(); });
            addBtn(c, "AO", x + 715 * u, r4, 125 * u, 42 * u, save.enableAO ? 0xCC18B872 : 0xCC162338, 0xFF4F6C99, "AO", 13 * u, 0xFFFFFFFF, () -> { save.enableAO = !save.enableAO; pushGraphicsToNative(); });

            // Weather/time convenience
            float r5 = r4 + 74 * u;
            addBtn(c, "SW", x, r5, 260 * u, 42 * u, 0xCC122844, 0xFF22C3FF, "WEATHER: " + WEATHER_NAMES[weatherIdx], 14 * u, 0xFFFFFFFF, () -> { weatherIdx = (weatherIdx + 1) % 4; NativeBridge.nativeSetWeather(weatherIdx); });
            addBtn(c, "ST", x + 280 * u, r5, 280 * u, 42 * u, 0xCC122844, 0xFF22C3FF, "TIME: " + TIME_LABELS[timeIdx], 14 * u, 0xFFFFFFFF, () -> { timeIdx = (timeIdx + 1) % 4; NativeBridge.nativeSetTimeOfDay(TIME_HOURS[timeIdx]); });
            addBtn(c, "ATC", x + 580 * u, r5, 260 * u, 42 * u, autoTime ? 0xCC18B872 : 0xCC162338, 0xFF4F6C99, "AUTO CYCLE: " + (autoTime ? "ON" : "OFF"), 14 * u, 0xFFFFFFFF, () -> { autoTime = !autoTime; NativeBridge.nativeSetAutoTimeCycle(autoTime); });
        } else if (settingsTab == 1) {
            addBtn(c, "MUTE", x, y, 240 * u, 46 * u, save.audioMuted ? 0xEEC72E2E : 0xCC18B872, 0xFFFFFFFF, "MUTE: " + (save.audioMuted ? "ON" : "OFF"), 16 * u, 0xFFFFFFFF, () -> { save.audioMuted = !save.audioMuted; pushAudioToNative(); });
            String[] chNames = {"Master", "Engine", "Environment", "Traffic", "Music", "Effects"};
            float[] chVals = {save.volMaster, save.volEngine, save.volEnvironment, save.volTraffic, save.volMusic, save.volEffects};
            for (int i = 0; i < 6; i++) {
                final int ci = i;
                float cy = y + 68 * u + i * 62 * u;
                pText.setTextAlign(Paint.Align.LEFT); pText.setColor(0xFFFFFFFF); pText.setTextSize(16 * u);
                c.drawText(chNames[i] + ": " + (int) (chVals[i] * 100) + "%", x, cy + 28 * u, pText);
                addBtn(c, "VM" + i, x + 260 * u, cy, 70 * u, 42 * u, 0xCC162338, 0xFF4F6C99, "−", 22 * u, 0xFFFFFFFF, () -> adjustVol(ci, -0.1f));
                pFill.setColor(0xFF1F2D45); c.drawRoundRect(x + 345 * u, cy + 12 * u, x + 665 * u, cy + 30 * u, 9 * u, 9 * u, pFill);
                pFill.setColor(0xFF22C3FF); c.drawRoundRect(x + 345 * u, cy + 12 * u, x + 345 * u + 320 * u * chVals[i], cy + 30 * u, 9 * u, 9 * u, pFill);
                addBtn(c, "VP" + i, x + 680 * u, cy, 70 * u, 42 * u, 0xCC162338, 0xFF4F6C99, "+", 22 * u, 0xFFFFFFFF, () -> adjustVol(ci, 0.1f));
            }
        } else {
            String[] layouts = {"WHEEL", "BUTTONS", "TILT"};
            for (int i = 0; i < 3; i++) {
                final int li = i;
                addBtn(c, "CL" + i, x + i * 210 * u, y, 195 * u, 48 * u,
                        save.controlLayout == i ? 0xEEF06D19 : 0xCC162338, 0xFFFFFFFF,
                        "STEER: " + layouts[i], 15 * u, 0xFFFFFFFF, () -> { save.controlLayout = li; save.save(getContext()); });
            }
            addBtn(c, "PHYS", x, y + 72 * u, 300 * u, 46 * u, 0xCC162338, 0xFF22C3FF, "PHYSICS: " + (save.arcadeHandling ? "ARCADE" : "REALISTIC"), 15 * u, 0xFFFFFFFF, () -> { save.arcadeHandling = !save.arcadeHandling; NativeBridge.nativeSetArcadeHandling(save.arcadeHandling); });
            addBtn(c, "GEAR", x + 320 * u, y + 72 * u, 300 * u, 46 * u, 0xCC162338, 0xFF22C3FF, "GEARS: " + (save.manualGearMode ? "MANUAL" : "AUTO"), 15 * u, 0xFFFFFFFF, () -> { save.manualGearMode = !save.manualGearMode; });
            addBtn(c, "BSZ", x, y + 140 * u, 300 * u, 46 * u, 0xCC162338, 0xFF4F6C99, "BTN SIZE: " + (int) (save.buttonScale * 100) + "%", 15 * u, 0xFFFFFFFF, () -> { save.buttonScale = save.buttonScale >= 1.25f ? 0.8f : save.buttonScale + 0.15f; });
            addBtn(c, "SSEN", x + 320 * u, y + 140 * u, 300 * u, 46 * u, 0xCC162338, 0xFF4F6C99, "STEER SENS: " + String.format(Locale.US, "%.1f", save.steerSensitivity), 15 * u, 0xFFFFFFFF, () -> { save.steerSensitivity = save.steerSensitivity >= 1.6f ? 0.6f : save.steerSensitivity + 0.2f; });
            addBtn(c, "CSEN", x, y + 208 * u, 300 * u, 46 * u, 0xCC162338, 0xFF4F6C99, "CAM SENS: " + String.format(Locale.US, "%.1f", save.cameraSensitivity), 15 * u, 0xFFFFFFFF, () -> { save.cameraSensitivity = save.cameraSensitivity >= 1.8f ? 0.6f : save.cameraSensitivity + 0.2f; NativeBridge.nativeSetCameraPrefs(save.cameraSensitivity, save.cameraDistance); });
            addBtn(c, "CDST", x + 320 * u, y + 208 * u, 300 * u, 46 * u, 0xCC162338, 0xFF4F6C99, "CAM DIST: " + String.format(Locale.US, "%.1f", save.cameraDistance), 15 * u, 0xFFFFFFFF, () -> { save.cameraDistance = save.cameraDistance >= 1.4f ? 0.8f : save.cameraDistance + 0.2f; NativeBridge.nativeSetCameraPrefs(save.cameraSensitivity, save.cameraDistance); });
            addBtn(c, "TCAL", x, y + 286 * u, 300 * u, 48 * u, 0xCC123026, 0xFF18B872, "CALIBRATE TILT", 15 * u, 0xFFFFFFFF, () -> { save.tiltOffset = tiltProvider.getRawTilt(); showToast("Tilt zero calibrated!"); });
            addBtn(c, "EDITL", x + 320 * u, y + 286 * u, 300 * u, 48 * u, 0xEEF06D19, 0xFFFFFFFF, "CUSTOMIZE POSITIONS", 15 * u, 0xFFFFFFFF, () -> screen = Screen.LAYOUT_EDIT);
        }
    }

    private void adjustVol(int ch, float d) {
        switch (ch) {
            case 0: save.volMaster = clamp01(save.volMaster + d); break;
            case 1: save.volEngine = clamp01(save.volEngine + d); break;
            case 2: save.volEnvironment = clamp01(save.volEnvironment + d); break;
            case 3: save.volTraffic = clamp01(save.volTraffic + d); break;
            case 4: save.volMusic = clamp01(save.volMusic + d); break;
            case 5: save.volEffects = clamp01(save.volEffects + d); break;
        }
        pushAudioToNative();
    }

    private void pushGraphicsToNative() {
        NativeBridge.nativeSetGraphicsSettings(
                save.graphicsPreset, save.shadowQuality, save.reflectionQuality, save.textureQuality, save.particleQuality,
                save.drawDistance, save.antiAliasing, save.resolutionScale, save.targetFps, save.enableBloom, save.enableAO, save.enableRTX);
    }

    private void pushAudioToNative() {
        NativeBridge.nativeSetAudioVolumes(
                save.volMaster, save.volEngine, save.volEnvironment, save.volTraffic, save.volMusic, save.volEffects, save.audioMuted);
    }

    private float clamp01(float v) { return Math.max(0f, Math.min(1f, v)); }

    private void drawLayoutEditor(Canvas c, int W, int H, float u) {
        pFill.setColor(0x99070C18); c.drawRect(0, 0, W, H, pFill);
        drawPill(c, W * 0.5f - 260 * u, 22 * u, 520 * u, 42 * u, 0xEE0D1628, 0xFFF06D19, "DRAG CONTROLS TO REPOSITION", 17 * u, 0xFFFFFFFF);
        float sz = 110 * u * save.buttonScale;
        drawPill(c, save.steerXFrac * W - sz * 0.5f, save.steerYFrac * H - sz * 0.5f, sz, sz, 0xCC162338, 0xFF22C3FF, "STEER", 16 * u, 0xFFFFFFFF);
        drawPill(c, save.gasXFrac * W - sz * 0.45f, save.gasYFrac * H - sz * 0.55f, sz * 0.9f, sz * 1.1f, 0xCC18B872, 0xFFFFFFFF, "GAS", 16 * u, 0xFFFFFFFF);
        drawPill(c, save.brakeXFrac * W - sz * 0.45f, save.brakeYFrac * H - sz * 0.45f, sz * 0.9f, sz * 0.9f, 0xCCC72E2E, 0xFFFFFFFF, "BRAKE", 16 * u, 0xFFFFFFFF);
        addBtn(c, "LSAVE", W * 0.5f - 100 * u, H - 74 * u, 200 * u, 48 * u, 0xEEF06D19, 0xFFFFFFFF, "SAVE LAYOUT", 16 * u, 0xFFFFFFFF, () -> {
            save.save(getContext());
            screen = Screen.SETTINGS;
        });
    }

    private void drawDrivingHud(Canvas c, int W, int H, float u, boolean registerBtns) {
        int distId = Math.max(0, Math.min(8, (int) hud[27]));
        drawPill(c, 18 * u, 14 * u, 240 * u, 36 * u, 0xAA0A1120, 0xFF2E476E,
                DISTRICT_NAMES[distId] + String.format(Locale.US, "  •  %.0f FPS", perf[0]), 12 * u, 0xFFDCEBFF);

        int mode = (int) hud[45];
        if (mode == 1 || mode == 2 || mode == 3 || mode == 6) {
            drawPill(c, 270 * u, 14 * u, 185 * u, 36 * u, 0xCC0A1120, 0xFFF06D19,
                    String.format(Locale.US, "P%d/%d  LAP %d/%d", (int) hud[8], (int) hud[9], (int) hud[10], (int) hud[11]), 13 * u, 0xFFFFFFFF);
        } else if (hud[13] > 0) {
            drawPill(c, 270 * u, 14 * u, 185 * u, 36 * u, 0xCC0A1120, 0xFF22C3FF,
                    String.format(Locale.US, "CP %d/%d  %.1fs", (int) hud[12], (int) hud[13], hud[14]), 13 * u, 0xFFFFFFFF);
        } else {
            drawPill(c, 270 * u, 14 * u, 140 * u, 36 * u, 0xCC0A1120, 0xFFF5B727, "COINS: " + (int) hud[24], 13 * u, 0xFFFFD866);
        }

        // Countdown & Drift banners
        if (hud[15] > 0.05f) {
            pText.setTextAlign(Paint.Align.CENTER); pText.setColor(0xFFFFD866); pText.setTextSize(88 * u);
            c.drawText(String.valueOf((int) Math.ceil(hud[15])), W * 0.5f, H * 0.34f, pText);
        } else if (hud[19] > 0.5f) {
            drawPill(c, W * 0.5f - 115 * u, 66 * u, 230 * u, 38 * u, 0xCC0B1220, 0xFFF06D19,
                    String.format(Locale.US, "DRIFT! %.0f  x%.1f", hud[16], hud[17]), 15 * u, 0xFFFFD866);
        }

        // Live radar minimap top-right
        float mmS = 112 * u, mmX = W - mmS - 18 * u, mmY = 58 * u;
        drawGlassPanel(c, mmX, mmY, mmS, mmS, 0xB80A1120, 0xFF2E476E, 14 * u);
        float px = hud[28], pz = hud[29];
        float mcx = mmX + mmS * 0.5f, mcy = mmY + mmS * 0.5f;
        for (int i = 0; i + 2 < minimap.length; i += 3) {
            float dx = (minimap[i] - px) * 0.32f * u;
            float dz = (minimap[i + 1] - pz) * 0.32f * u;
            if (Math.abs(dx) > mmS * 0.45f || Math.abs(dz) > mmS * 0.45f) continue;
            int k = (int) minimap[i + 2];
            pFill.setColor(k == 1 ? 0xFFFF3A3A : (k == 2 ? 0xFFFFD028 : (k == 3 ? 0xFF22C3FF : 0xFF9EB0CC)));
            c.drawCircle(mcx + dx, mcy + dz, (k == 0 ? 2.5f : 4.2f) * u, pFill);
        }
        pFill.setColor(0xFF18FF7A); c.drawCircle(mcx, mcy, 4.5f * u, pFill);

        // Top right quick buttons
        if (registerBtns) {
            addBtn(c, "PAUSE", W - 82 * u, 14 * u, 64 * u, 36 * u, 0xCC132036, 0xFF5D769E, "||", 15 * u, 0xFFFFFFFF, () -> {
                NativeBridge.nativeSetPaused(true); screen = Screen.PAUSED;
            });
            addBtn(c, "CAM", W - 180 * u, 14 * u, 90 * u, 36 * u, 0xCC132036, 0xFF22C3FF, CAM_NAMES[Math.max(0, Math.min(5, (int) hud[37]))], 12 * u, 0xFFFFFFFF, NativeBridge::nativeCycleCamera);
            addBtn(c, "IMAP", W - 252 * u, 14 * u, 64 * u, 36 * u, 0xCC132036, 0xFF18B872, "MAP", 12 * u, 0xFFFFFFFF, () -> screen = Screen.MAP);
            addBtn(c, "RST", W - 332 * u, 14 * u, 72 * u, 36 * u, 0xCC132036, 0xFFF5B727, "FIX", 12 * u, 0xFFFFFFFF, NativeBridge::nativeRespawn);
        }

        // Bottom-center digital tachometer & telemetry cluster
        float cw = 268 * u, ch = 92 * u, cx = W * 0.5f - cw * 0.5f, cy = H - ch - 12 * u;
        drawGlassPanel(c, cx, cy, cw, ch, 0xCC0A1120, 0xFF2B4166, 16 * u);
        // RPM bar
        float rpmPct = Math.max(0f, Math.min(1f, hud[1] / Math.max(1000f, hud[2])));
        pFill.setColor(0xFF1D2940); c.drawRoundRect(cx + 16 * u, cy + 12 * u, cx + cw - 16 * u, cy + 24 * u, 6 * u, 6 * u, pFill);
        pFill.setColor(rpmPct > 0.85f ? 0xFFFF3A3A : 0xFFF06D19);
        c.drawRoundRect(cx + 16 * u, cy + 12 * u, cx + 16 * u + (cw - 32 * u) * rpmPct, cy + 24 * u, 6 * u, 6 * u, pFill);
        // Speed + Gear
        pText.setTextAlign(Paint.Align.LEFT); pText.setColor(0xFFFFFFFF); pText.setTextSize(38 * u);
        c.drawText(String.format(Locale.US, "%03.0f", hud[0]), cx + 22 * u, cy + 66 * u, pText);
        pText.setColor(0xFF8AA4CC); pText.setTextSize(12 * u); c.drawText("KM/H", cx + 102 * u, cy + 64 * u, pText);
        int g = (int) hud[3];
        String gs = g < 0 ? "R" : (g == 0 ? "N" : String.valueOf(g));
        drawPill(c, cx + cw - 66 * u, cy + 32 * u, 48 * u, 38 * u, 0xEEF06D19, 0xFFFFFFFF, gs, 20 * u, 0xFFFFFFFF);
        // Nitro & Fuel mini-bars
        float nit = Math.max(0f, Math.min(1f, hud[4] / Math.max(1f, hud[5])));
        float fue = Math.max(0f, Math.min(1f, hud[6] / 100f));
        pFill.setColor(0xFF1D2940); c.drawRect(cx + 16 * u, cy + 78 * u, cx + 130 * u, cy + 84 * u, pFill);
        pFill.setColor(0xFF22C3FF); c.drawRect(cx + 16 * u, cy + 78 * u, cx + 16 * u + 114 * u * nit, cy + 84 * u, pFill);
        pFill.setColor(0xFF1D2940); c.drawRect(cx + 144 * u, cy + 78 * u, cx + cw - 16 * u, cy + 84 * u, pFill);
        pFill.setColor(fue < 0.2f ? 0xFFFF3A3A : 0xFF18B872); c.drawRect(cx + 144 * u, cy + 78 * u, cx + 144 * u + (cw - 160 * u) * fue, cy + 84 * u, pFill);

        if (!registerBtns) return;

        // Utility buttons row (Lights, Indicators, Horn, Engine, Gear-/+)
        float ux = W * 0.5f - 232 * u, uy = cy - 42 * u, uw = 54 * u, uh = 34 * u, ug = 4 * u;
        addBtn(c, "HL", ux, uy, uw, uh, hud[20] > 0.5f ? 0xEEFFD84D : 0xCC132036, 0xFF5D769E, "HL", 12 * u, hud[20] > 0.5f ? 0xFF111111 : 0xFFFFFFFF, () -> pendingToggleHL = true);
        addBtn(c, "IL", ux + (uw + ug), uy, uw, uh, hud[22] == 1 ? 0xEEF0A019 : 0xCC132036, 0xFF5D769E, "◄", 14 * u, 0xFFFFFFFF, () -> pendingInd = 1);
        addBtn(c, "HZ", ux + 2 * (uw + ug), uy, uw, uh, hud[22] == 3 ? 0xEEC72E2E : 0xCC132036, 0xFF5D769E, "▲", 14 * u, 0xFFFFFFFF, () -> pendingInd = 3);
        addBtn(c, "IR", ux + 3 * (uw + ug), uy, uw, uh, hud[22] == 2 ? 0xEEF0A019 : 0xCC132036, 0xFF5D769E, "►", 14 * u, 0xFFFFFFFF, () -> pendingInd = 2);
        addBtn(c, "ENG", ux + 4 * (uw + ug), uy, uw, uh, hud[21] > 0.5f ? 0xCC18B872 : 0xCCC72E2E, 0xFFFFFFFF, "ENG", 11 * u, 0xFFFFFFFF, () -> pendingToggleEng = true);
        addBtn(c, "GD", ux + 5 * (uw + ug), uy, uw, uh, 0xCC132036, 0xFF22C3FF, "G−", 12 * u, 0xFFFFFFFF, () -> { save.manualGearMode = true; pendingGearShift = -1; });
        addBtn(c, "GU", ux + 6 * (uw + ug), uy, uw, uh, 0xCC132036, 0xFF22C3FF, "G+", 12 * u, 0xFFFFFFFF, () -> { save.manualGearMode = true; pendingGearShift = 1; });
        drawHoldBtn(c, "HORN", ux + 7 * (uw + ug), uy, uw + 14 * u, uh, 0xCC132036, 0xFFF5B727, "HORN", 11 * u);

        // Steering Control Layouts (Wheel / Buttons / Tilt)
        float sz = save.buttonScale;
        if (save.controlLayout == 0) {
            float wx = save.steerXFrac * W, wy = save.steerYFrac * H, wr = 76 * u * sz;
            c.save();
            c.translate(wx, wy);
            c.rotate(wheelSteerValue * 95f);
            pStroke.setColor(0xDDDCEBFF); pStroke.setStrokeWidth(14 * u * sz);
            c.drawCircle(0, 0, wr, pStroke);
            pStroke.setColor(0xEEF06D19); pStroke.setStrokeWidth(6 * u * sz);
            c.drawLine(-wr, 0, wr, 0, pStroke);
            c.drawLine(0, 0, 0, wr, pStroke);
            c.restore();
            pFill.setColor(0xEE0D1628); c.drawCircle(wx, wy, 20 * u * sz, pFill);
        } else if (save.controlLayout == 1) {
            float bx = save.steerXFrac * W, by = save.steerYFrac * H;
            drawHoldBtn(c, "LEFT", bx - 92 * u * sz, by - 40 * u * sz, 84 * u * sz, 82 * u * sz, 0xC8111E32, 0xFF22C3FF, "◀", 28 * u);
            drawHoldBtn(c, "RIGHT", bx + 8 * u * sz, by - 40 * u * sz, 84 * u * sz, 82 * u * sz, 0xC8111E32, 0xFF22C3FF, "▶", 28 * u);
        } else {
            drawPill(c, 24 * u, H - 72 * u, 160 * u, 42 * u, 0xAA0A1120, 0xFF22C3FF, "TILT ACTIVE", 14 * u, 0xFFBFE9FF);
        }

        // Right-hand Driving Pedals (Hold multi-touch!)
        float gx = save.gasXFrac * W, gy = save.gasYFrac * H;
        float bx = save.brakeXFrac * W, by = save.brakeYFrac * H;
        drawHoldBtn(c, "GAS", gx - 46 * u * sz, gy - 72 * u * sz, 92 * u * sz, 144 * u * sz, 0xD8147A4B, 0xFF2EE88E, "GAS", 19 * u);
        drawHoldBtn(c, "BRAKE", bx - 44 * u * sz, by - 44 * u * sz, 88 * u * sz, 96 * u * sz, 0xD8A82222, 0xFFFF6B6B, "BRK", 17 * u);
        drawHoldBtn(c, "REV", bx - 134 * u * sz, by - 14 * u * sz, 76 * u * sz, 66 * u * sz, 0xCC1E2C42, 0xFFFFC145, "REV", 14 * u);
        drawHoldBtn(c, "HB", gx - 46 * u * sz, gy - 144 * u * sz, 92 * u * sz, 56 * u * sz, 0xCC6E2218, 0xFFFF8844, "HB", 15 * u);
        drawHoldBtn(c, "NITRO", bx - 44 * u * sz, by - 118 * u * sz, 88 * u * sz, 56 * u * sz, 0xCC0D5A88, 0xFF22C3FF, "NOS", 16 * u);
    }

    private void drawHoldBtn(Canvas c, String action, float x, float y, float w, float h, int bg, int border, String txt, float ts) {
        boolean held = activePointers.containsValue(action);
        drawPill(c, x, y, w, h, held ? 0xFFF06D19 : bg, border, txt, ts, 0xFFFFFFFF);
        buttons.add(new HitBtn(new RectF(x, y, x + w, y + h), "HOLD:" + action, null));
    }

    private void drawPauseOverlay(Canvas c, int W, int H, float u) {
        pFill.setColor(0xAA050811); c.drawRect(0, 0, W, H, pFill);
        float px = W * 0.5f - 190 * u, py = H * 0.5f - 195 * u;
        drawGlassPanel(c, px, py, 380 * u, 390 * u, 0xF00B1222, 0xFFF06D19, 20 * u);
        pText.setTextAlign(Paint.Align.CENTER); pText.setColor(0xFFFFFFFF); pText.setTextSize(28 * u);
        c.drawText("PAUSED", W * 0.5f, py + 48 * u, pText);
        float bx = px + 40 * u, bw = 300 * u, bh = 46 * u, y = py + 72 * u;
        addBtn(c, "P_RES", bx, y, bw, bh, 0xEEF06D19, 0xFFFFFFFF, "RESUME", 17 * u, 0xFFFFFFFF, () -> { NativeBridge.nativeSetPaused(false); screen = Screen.PLAYING; });
        y += 56 * u;
        addBtn(c, "P_RST", bx, y, bw, bh, 0xCC162338, 0xFF22C3FF, "RESTART", 16 * u, 0xFFFFFFFF, () -> startMode((int) hud[45]));
        y += 56 * u;
        addBtn(c, "P_FIX", bx, y, bw, bh, 0xCC123026, 0xFF18B872, "REFUEL & REPAIR", 16 * u, 0xFFFFFFFF, () -> { NativeBridge.nativeRefuelAndRepair(); NativeBridge.nativeSetPaused(false); screen = Screen.PLAYING; showToast("Refueled & Repaired!"); });
        y += 56 * u;
        addBtn(c, "P_SET", bx, y, bw, bh, 0xCC162338, 0xFF4F6C99, "SETTINGS", 16 * u, 0xFFFFFFFF, () -> screen = Screen.SETTINGS);
        y += 56 * u;
        addBtn(c, "P_MNU", bx, y, bw, bh, 0xCC241C2B, 0xFF8C5570, "MAIN MENU", 16 * u, 0xFFFFFFFF, () -> {
            syncSaveFromNative(); save.save(getContext());
            NativeBridge.nativeSetGameMode(0); NativeBridge.nativeSetMenuActive(true); NativeBridge.nativeSetPaused(false);
            screen = Screen.MAIN_MENU;
        });
    }

    private void drawResultsOverlay(Canvas c, int W, int H, float u) {
        pFill.setColor(0xBA050811); c.drawRect(0, 0, W, H, pFill);
        float px = W * 0.5f - 230 * u, py = H * 0.5f - 175 * u;
        drawGlassPanel(c, px, py, 460 * u, 350 * u, 0xF20B1222, 0xFFF5B727, 22 * u);
        int pos = Math.max(1, (int) hud[36]);
        int award = (int) hud[35];
        pText.setTextAlign(Paint.Align.CENTER); pText.setColor(0xFFFFD866); pText.setTextSize(38 * u);
        c.drawText("FINISHED  P" + pos, W * 0.5f, py + 62 * u, pText);
        pText.setColor(0xFFFFFFFF); pText.setTextSize(20 * u);
        c.drawText(String.format(Locale.US, "Time: %.2fs   •   Balance: %d coins", hud[14], (int) hud[24]), W * 0.5f, py + 114 * u, pText);
        drawPill(c, W * 0.5f - 150 * u, py + 140 * u, 300 * u, 48 * u, 0xCC123824, 0xFF18B872,
                hud[46] > 0.5f ? "ALREADY CLAIMED" : "REWARD: +" + award + " COINS", 18 * u, 0xFFFFD866);
        addBtn(c, "R_RET", px + 36 * u, py + 224 * u, 184 * u, 48 * u, 0xEEF06D19, 0xFFFFFFFF, "RACE AGAIN", 16 * u, 0xFFFFFFFF, () -> startMode(lastSelectedRaceMode));
        addBtn(c, "R_GAR", px + 240 * u, py + 224 * u, 184 * u, 48 * u, 0xCC162338, 0xFF22C3FF, "GARAGE", 16 * u, 0xFFFFFFFF, () -> startMode(10));
        addBtn(c, "R_MNU", px + 110 * u, py + 286 * u, 240 * u, 44 * u, 0xCC1E2C42, 0xFF5D769E, "MAIN MENU", 15 * u, 0xFFFFFFFF, () -> {
            NativeBridge.nativeDismissResult();
            NativeBridge.nativeSetMenuActive(true);
            screen = Screen.MAIN_MENU;
        });
    }

    @Override
    public boolean onTouchEvent(MotionEvent e) {
        int action = e.getActionMasked();
        int idx = e.getActionIndex();
        int pid = e.getPointerId(idx);
        float x = e.getX(idx), y = e.getY(idx);
        int W = getWidth(), H = getHeight();
        float u = Math.min(W / 1280f, H / 720f);

        if (screen == Screen.LAYOUT_EDIT) {
            if (action == MotionEvent.ACTION_DOWN) {
                for (HitBtn b : buttons) if (b.rect.contains(x, y) && b.onClick != null) { b.onClick.run(); invalidate(); return true; }
                float dSteer = (float) Math.hypot(x - save.steerXFrac * W, y - save.steerYFrac * H);
                float dGas = (float) Math.hypot(x - save.gasXFrac * W, y - save.gasYFrac * H);
                float dBrk = (float) Math.hypot(x - save.brakeXFrac * W, y - save.brakeYFrac * H);
                layoutDragTarget = (dSteer <= dGas && dSteer <= dBrk) ? "STEER" : (dGas <= dBrk ? "GAS" : "BRAKE");
            } else if (action == MotionEvent.ACTION_MOVE && layoutDragTarget != null) {
                float fx = Math.max(0.08f, Math.min(0.92f, x / W)), fy = Math.max(0.18f, Math.min(0.90f, y / H));
                if (layoutDragTarget.equals("STEER")) { save.steerXFrac = fx; save.steerYFrac = fy; }
                else if (layoutDragTarget.equals("GAS")) { save.gasXFrac = fx; save.gasYFrac = fy; }
                else { save.brakeXFrac = fx; save.brakeYFrac = fy; }
                invalidate();
            } else if (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_CANCEL) {
                layoutDragTarget = null;
            }
            return true;
        }

        if (action == MotionEvent.ACTION_DOWN || action == MotionEvent.ACTION_POINTER_DOWN) {
            // Check clickable / holdable buttons first
            for (int i = buttons.size() - 1; i >= 0; i--) {
                HitBtn b = buttons.get(i);
                if (b.rect.contains(x, y)) {
                    if (b.id.startsWith("HOLD:")) {
                        activePointers.put(pid, b.id.substring(5));
                        pushInputToNative();
                        invalidate();
                        return true;
                    } else if (b.onClick != null) {
                        b.onClick.run();
                        invalidate();
                        return true;
                    }
                }
            }
            // Check interactive Steering Wheel grab
            if (screen == Screen.PLAYING && save.controlLayout == 0) {
                float wx = save.steerXFrac * W, wy = save.steerYFrac * H;
                if (Math.hypot(x - wx, y - wy) < 120 * u * save.buttonScale) {
                    wheelPointerId = pid;
                    updateWheelAngle(x, y, wx, wy);
                    pushInputToNative();
                    return true;
                }
            }
            // Otherwise camera orbit drag (Garage, Dealership, or upper driving viewport!)
            if (screen == Screen.GARAGE || screen == Screen.DEALERSHIP || (screen == Screen.PLAYING && y < H * 0.65f)) {
                orbitPointerId = pid;
                orbitLastX = x; orbitLastY = y;
                return true;
            }
        } else if (action == MotionEvent.ACTION_MOVE) {
            for (int p = 0; p < e.getPointerCount(); p++) {
                int id = e.getPointerId(p);
                float px = e.getX(p), py = e.getY(p);
                if (id == wheelPointerId) {
                    updateWheelAngle(px, py, save.steerXFrac * W, save.steerYFrac * H);
                } else if (id == orbitPointerId) {
                    float dx = px - orbitLastX, dy = py - orbitLastY;
                    orbitLastX = px; orbitLastY = py;
                    NativeBridge.nativeOrbitCamera(-dx * 0.008f, dy * 0.006f, 0f);
                }
            }
            pushInputToNative();
            invalidate();
        } else if (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_POINTER_UP || action == MotionEvent.ACTION_CANCEL) {
            activePointers.remove(pid);
            if (pid == wheelPointerId) { wheelPointerId = -1; wheelSteerValue = 0f; }
            if (pid == orbitPointerId) { orbitPointerId = -1; }
            pushInputToNative();
            invalidate();
        }
        return true;
    }

    private void updateWheelAngle(float x, float y, float wx, float wy) {
        float ang = (float) Math.atan2(x - wx, wy - y);
        wheelSteerValue = Math.max(-1f, Math.min(1f, ang / 1.45f));
    }
}
