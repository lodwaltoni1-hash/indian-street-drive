package com.indianstreetdrive.game;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.RectF;
import android.graphics.Typeface;
import android.view.MotionEvent;
import android.view.View;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.List;
import java.util.Map;

public final class HudOverlayView extends View {
    private static final int MODE_MENU = 0, MODE_GARAGE = 1, MODE_FREE = 2,
            MODE_TT = 3, MODE_PARK = 4, MODE_CP = 5;

    private static final String[] CAR_NAMES = {
            "Kite Hatch", "Vayu Sedan", "Aravali 4x4",
            "Monarch S8", "Ghat GT", "Agni V12", "Chakri Auto"
    };
    private static final String[] CAR_CATS = {
            "Hatchback • FWD • 72 kW", "City Sedan • FWD • 92 kW", "Indian SUV • AWD • 148 kW",
            "Luxury Sedan • AWD • 265 kW", "Sports Coupe • RWD • 355 kW", "Supercar • AWD • 580 kW",
            "3-Wheeler Auto • RWD • 12 kW"
    };
    private static final int[] PAINT_HEX = {
            0xFFE8ECEF, 0xFFE66418, 0xFF13478F, 0xFF0F6E4A, 0xFFB81D2A,
            0xFF383E46, 0xFFF2BE18, 0xFF14171D, 0xFFC8A45D, 0xFF00A6C4
    };
    private static final String[] WHEEL_NAMES = {
            "Classic 5", "Sport 8", "Aero Chrome", "Bronze 10", "Stealth 5"
    };
    private static final String[] WEATHER_NAMES = {"Clear", "Cloudy", "Light Rain", "Heavy Rain", "Fog"};
    private static final String[] CAM_NAMES = {"CHASE", "COCKPIT", "HOOD", "CINE"};
    private static final String[] PRESET_NAMES = {"LOW", "MED", "HIGH", "ULTRA"};
    private static final int[] FPS_OPTS = {30, 45, 60, 90};
    private static final String[] TIME_LABELS = {"Dawn", "Noon", "Sunset", "Eve", "Night"};
    private static final float[] TIME_HOURS = {7.5f, 13.0f, 18.25f, 19.6f, 22.0f};

    private static final class Poi {
        final String name;
        final float x, z;
        final int color;
        Poi(String n, float x, float z, int c) { this.name = n; this.x = x; this.z = z; this.color = c; }
    }
    private static final Poi[] POIS = {
            new Poi("NH44 Flyover", 0, 0, 0xFF00D9FF),
            new Poi("Bazaar Market", -108, -84, 0xFFFF9E00),
            new Poi("IT Park Plaza", 108, -92, 0xFF4CC9F0),
            new Poi("Underpass", 0, 200, 0xFFA855F7),
            new Poi("Fuel Pump SW", -96, 96, 0xFF22C55E),
            new Poi("Fuel Pump NE", 306, -306, 0xFF22C55E),
            new Poi("Parking Lot", 96, 108, 0xFFFACC15),
            new Poi("West Residency", -292, 92, 0xFFF472B6),
            new Poi("East Towers", 292, -92, 0xFF60A5FA),
            new Poi("Ring Hwy N", 0, -400, 0xFFE2E8F0)
    };

    private static final class HitBtn {
        final RectF rect;
        final Runnable action;
        HitBtn(RectF r, Runnable a) { this.rect = r; this.action = a; }
    }

    private final Context ctx;
    private final SaveStore save;
    private final GameGLSurfaceView gl;
    private final List<HitBtn> buttons = new ArrayList<>();

    private final Paint fillP = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint strokeP = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint textP = new Paint(Paint.ANTI_ALIAS_FLAG);

    // Live telemetry snapshot from C++ engine
    private volatile float[] hud = new float[36];
    private volatile float[] perf = new float[10];

    // Overlay states
    private boolean pausedOpen = false;
    private boolean mapOpen = false;
    private boolean layoutEditOpen = false;
    private int settingsTab = 0; // 0=Graphics, 1=World, 2=Controls, 3=Audio
    private float gpsTargetX = 0, gpsTargetZ = 0;
    private boolean hasGps = false;

    // Live touch controls state
    private final Map<Integer, String> pointerRole = new HashMap<>();
    private float steerInput = 0f;
    private float throttleInput = 0f;
    private float brakeInput = 0f;
    private boolean reverseInput = false;
    private boolean handbrakeInput = false;
    private boolean hornInput = false;
    private boolean headlightsOn = true;
    private float garageOrbitLastX = 0f;
    private float garageOrbitYaw = 0.55f;
    private int lastLayoutDragTarget = 0; // 1=steer, 2=gas, 3=brake

    public HudOverlayView(Context ctx, SaveStore save, GameGLSurfaceView gl) {
        super(ctx);
        this.ctx = ctx;
        this.save = save;
        this.gl = gl;
        strokeP.setStyle(Paint.Style.STROKE);
        textP.setTypeface(Typeface.create(Typeface.DEFAULT, Typeface.BOLD));
        setClickable(true);
    }

    public boolean isPausedMenuOpen() { return pausedOpen; }

    public void postHudUpdate(float[] snap, float[] p) {
        hud = snap;
        perf = p;
        // Periodically keep SaveStore synced with earned credits/best times
        if (snap != null && snap.length >= 24) {
            save.credits = Math.round(snap[21]);
        }
        if (p != null && p.length >= 9) {
            save.discoveredMask = Math.round(p[8]);
        }
        postInvalidateOnAnimation();
    }

    public boolean handleBackPressed() {
        if (layoutEditOpen) {
            layoutEditOpen = false;
            save.save(ctx);
            invalidate();
            return true;
        }
        if (mapOpen) {
            mapOpen = false;
            invalidate();
            return true;
        }
        int mode = Math.round(hud[14]);
        if (pausedOpen) {
            pausedOpen = false;
            gl.queueEvent(() -> NativeBridge.nativeSetPaused(false));
            invalidate();
            return true;
        }
        if (mode >= MODE_FREE) {
            pausedOpen = true;
            clearDrivingInputs();
            gl.queueEvent(() -> NativeBridge.nativeSetPaused(true));
            invalidate();
            return true;
        }
        if (mode == MODE_GARAGE) {
            gl.queueEvent(() -> NativeBridge.nativeSetGameMode(MODE_MENU));
            invalidate();
            return true;
        }
        return false;
    }

    private void clearDrivingInputs() {
        steerInput = 0; throttleInput = 0; brakeInput = 0;
        reverseInput = false; handbrakeInput = false; hornInput = false;
        pointerRole.clear();
        pushInputs();
    }

    private void pushInputs() {
        final float st = steerInput, th = throttleInput, br = brakeInput;
        final boolean rv = reverseInput, hb = handbrakeInput, hn = hornInput, hl = headlightsOn;
        gl.queueEvent(() -> NativeBridge.nativeSetInput(st, th, br, rv, hb, hn, hl));
    }

    private float dp(float v) { return v * getResources().getDisplayMetrics().density; }

    private void addBtn(Canvas c, RectF r, String label, int bg, int border, int txtCol, float txtSize, Runnable act) {
        fillP.setColor(bg);
        c.drawRoundRect(r, dp(10), dp(10), fillP);
        if (border != 0) {
            strokeP.setColor(border);
            strokeP.setStrokeWidth(dp(1.5f));
            c.drawRoundRect(r, dp(10), dp(10), strokeP);
        }
        if (label != null && !label.isEmpty()) {
            textP.setColor(txtCol);
            textP.setTextSize(txtSize);
            textP.setTextAlign(Paint.Align.CENTER);
            float ty = r.centerY() - (textP.descent() + textP.ascent()) * 0.5f;
            c.drawText(label, r.centerX(), ty, textP);
        }
        if (act != null) buttons.add(new HitBtn(new RectF(r), act));
    }

    @Override
    protected void onDraw(Canvas c) {
        super.onDraw(c);
        buttons.clear();
        int W = getWidth(), H = getHeight();
        if (W == 0 || H == 0) return;

        int mode = Math.round(hud[14]);

        if (layoutEditOpen) {
            drawLayoutEditor(c, W, H);
            return;
        }
        if (mapOpen) {
            drawFullMap(c, W, H);
            return;
        }
        if (mode == MODE_MENU) {
            drawMenuOverlay(c, W, H);
            return;
        }
        if (mode == MODE_GARAGE) {
            drawGarageOverlay(c, W, H);
            return;
        }

        drawDrivingHUD(c, W, H, mode);
        if (pausedOpen) drawPauseSettings(c, W, H);
    }

    private void drawMenuOverlay(Canvas c, int W, int H) {
        // Subtle gradient dark vignette on left side for crisp title readability
        fillP.setColor(0x8A050A18);
        c.drawRect(0, 0, W * 0.44f, H, fillP);

        float pad = dp(24);
        textP.setTextAlign(Paint.Align.LEFT);
        textP.setColor(0xFFFF9E2C);
        textP.setTextSize(dp(12));
        c.drawText("REALISTIC OPEN WORLD • NATIVE 3D", pad, dp(48), textP);

        textP.setColor(Color.WHITE);
        textP.setTextSize(dp(34));
        c.drawText("INDIAN STREET", pad, dp(88), textP);
        textP.setColor(0xFF00D9FF);
        c.drawText("DRIVE", pad, dp(126), textP);

        textP.setColor(0xFFB8C7DE);
        textP.setTextSize(dp(12));
        int credits = Math.round(hud[21]);
        int disc = Math.round(hud[22]), total = Math.max(10, Math.round(hud[23]));
        c.drawText("CREDITS ₹" + credits + "   •   PLACES " + disc + "/" + total, pad, dp(154), textP);

        float bw = dp(170), bh = dp(42), gap = dp(9), y = dp(176);
        addBtn(c, new RectF(pad, y, pad + bw, y + bh), "FREE ROAM", 0xEE00B4D8, 0xFF90F0FF, 0xFF040A16, dp(14),
                () -> startMode(MODE_FREE));
        y += bh + gap;
        addBtn(c, new RectF(pad, y, pad + bw, y + bh), "TIME TRIAL", 0xCC132347, 0xFF4CC9F0, Color.WHITE, dp(13),
                () -> startMode(MODE_TT));
        y += bh + gap;
        addBtn(c, new RectF(pad, y, pad + bw, y + bh), "CHECKPOINTS", 0xCC132347, 0xFF4CC9F0, Color.WHITE, dp(13),
                () -> startMode(MODE_CP));
        y += bh + gap;
        addBtn(c, new RectF(pad, y, pad + bw, y + bh), "PARKING", 0xCC132347, 0xFF22C55E, Color.WHITE, dp(13),
                () -> startMode(MODE_PARK));

        // Bottom-right quick buttons: GARAGE & SETTINGS
        float rx = W - dp(154);
        addBtn(c, new RectF(rx, H - dp(112), W - dp(18), H - dp(66)), "GARAGE", 0xEEE66418, 0xFFFFD166, Color.WHITE, dp(14),
                () -> gl.queueEvent(() -> NativeBridge.nativeSetGameMode(MODE_GARAGE)));
        addBtn(c, new RectF(rx, H - dp(58), W - dp(18), H - dp(16)), "SETTINGS", 0xCC0D1730, 0xFF64748B, Color.WHITE, dp(12),
                () -> { pausedOpen = true; invalidate(); });

        // Top-right real FPS & quality pill
        textP.setTextAlign(Paint.Align.RIGHT);
        textP.setColor(0xFFD0E4FF);
        textP.setTextSize(dp(11));
        c.drawText(String.format("%.0f FPS • %s • OFFLINE", hud[35], PRESET_NAMES[clampIdx(Math.round(hud[15]), 4)]),
                W - dp(18), dp(28), textP);

        if (pausedOpen) drawPauseSettings(c, W, H);
    }

    private void drawGarageOverlay(Canvas c, int W, int H) {
        int vid = clampIdx(Math.round(hud[18]), CAR_NAMES.length);
        int pid = clampIdx(Math.round(hud[19]), PAINT_HEX.length);
        int wid = clampIdx(Math.round(hud[20]), WHEEL_NAMES.length);

        // Top header bar
        fillP.setColor(0xAA060B18);
        c.drawRect(0, 0, W, dp(56), fillP);
        addBtn(c, new RectF(dp(14), dp(10), dp(90), dp(46)), "‹ BACK", 0xCC1E293B, 0xFF475569, Color.WHITE, dp(12),
                () -> { save.save(ctx); gl.queueEvent(() -> NativeBridge.nativeSetGameMode(MODE_MENU)); });

        textP.setTextAlign(Paint.Align.CENTER);
        textP.setColor(Color.WHITE);
        textP.setTextSize(dp(18));
        c.drawText(CAR_NAMES[vid], W * 0.5f, dp(26), textP);
        textP.setColor(0xFF93C5FD);
        textP.setTextSize(dp(11));
        c.drawText(CAR_CATS[vid], W * 0.5f, dp(43), textP);

        addBtn(c, new RectF(W - dp(126), dp(10), W - dp(14), dp(46)), "DRIVE NOW", 0xEE00B4D8, 0xFFA8FFFF, 0xFF030A18, dp(13),
                () -> { save.save(ctx); startMode(MODE_FREE); });

        // Left/Right vehicle arrows
        addBtn(c, new RectF(dp(16), H * 0.42f, dp(62), H * 0.56f), "‹", 0xBB0D1730, 0xFF4CC9F0, Color.WHITE, dp(26), () -> {
            int next = (vid + CAR_NAMES.length - 1) % CAR_NAMES.length;
            save.vehicleId = next;
            gl.queueEvent(() -> NativeBridge.nativeSetVehicle(next));
        });
        addBtn(c, new RectF(W - dp(62), H * 0.42f, W - dp(16), H * 0.56f), "›", 0xBB0D1730, 0xFF4CC9F0, Color.WHITE, dp(26), () -> {
            int next = (vid + 1) % CAR_NAMES.length;
            save.vehicleId = next;
            gl.queueEvent(() -> NativeBridge.nativeSetVehicle(next));
        });

        // Bottom customization dock (Paint swatches + Wheels)
        fillP.setColor(0xC8070D1E);
        c.drawRoundRect(new RectF(dp(18), H - dp(102), W - dp(18), H - dp(12)), dp(14), dp(14), fillP);

        textP.setTextAlign(Paint.Align.LEFT);
        textP.setColor(0xFFCBD5E1);
        textP.setTextSize(dp(11));
        c.drawText("PAINT COLOUR", dp(34), H - dp(82), textP);

        float sx = dp(34);
        for (int i = 0; i < PAINT_HEX.length; ++i) {
            final int idx = i;
            RectF sw = new RectF(sx, H - dp(72), sx + dp(28), H - dp(44));
            fillP.setColor(PAINT_HEX[i]);
            c.drawRoundRect(sw, dp(6), dp(6), fillP);
            if (i == pid) {
                strokeP.setColor(0xFFFFFFFF);
                strokeP.setStrokeWidth(dp(2.5f));
                c.drawRoundRect(sw, dp(6), dp(6), strokeP);
            }
            buttons.add(new HitBtn(new RectF(sw), () -> {
                save.paintIndex = idx;
                gl.queueEvent(() -> NativeBridge.nativeSetPaint(idx));
            }));
            sx += dp(33);
        }

        textP.setTextAlign(Paint.Align.LEFT);
        textP.setColor(0xFFCBD5E1);
        textP.setTextSize(dp(11));
        c.drawText("WHEELS", W * 0.54f, H - dp(82), textP);
        float wx = W * 0.54f;
        float ww = (W - dp(34) - wx) / WHEEL_NAMES.length - dp(4);
        for (int i = 0; i < WHEEL_NAMES.length; ++i) {
            final int idx = i;
            addBtn(c, new RectF(wx, H - dp(72), wx + ww, H - dp(40)), WHEEL_NAMES[i],
                    i == wid ? 0xEE00B4D8 : 0xCC1E293B, i == wid ? 0xFFFFFFFF : 0xFF475569,
                    i == wid ? 0xFF040A16 : Color.WHITE, dp(10), () -> {
                        save.wheelIndex = idx;
                        gl.queueEvent(() -> NativeBridge.nativeSetWheel(idx));
                    });
            wx += ww + dp(4);
        }

        textP.setTextAlign(Paint.Align.CENTER);
        textP.setColor(0xFF94A3B8);
        textP.setTextSize(dp(10));
        c.drawText("Drag screen to orbit camera", W * 0.5f, H - dp(21), textP);
    }

    private void drawDrivingHUD(Canvas c, int W, int H, int mode) {
        float px = hud[24], pz = hud[26], pyaw = hud[27];
        float speed = hud[0], rpm = hud[1], redline = Math.max(1000, hud[2]);
        int gear = Math.round(hud[3]);
        float fuel = hud[4], grip = hud[6];
        boolean drifting = hud[8] > 0.5f;
        boolean atPump = hud[10] > 0.5f;
        int weather = clampIdx(Math.round(hud[12]), 5);
        int camMode = clampIdx(Math.round(hud[13]), 4);
        boolean missionAct = hud[28] > 0.5f, missionDone = hud[29] > 0.5f;

        // Top-left interactive MINIMAP
        float mm = dp(92);
        RectF mmRect = new RectF(dp(12), dp(12), dp(12) + mm, dp(12) + mm);
        drawMinimap(c, mmRect, px, pz, pyaw, missionAct, hud[33], hud[34]);
        buttons.add(new HitBtn(new RectF(mmRect), () -> { mapOpen = true; invalidate(); }));

        // Real FPS pill beneath minimap
        textP.setTextAlign(Paint.Align.LEFT);
        textP.setColor(0xFFE2E8F0);
        textP.setTextSize(dp(10));
        c.drawText(String.format("%.0f FPS  •  %.1f ms  •  RS %.0f%%", hud[35], perf[1], perf[7] * 100f),
                dp(14), dp(12) + mm + dp(14), textP);

        // Top-right quick buttons: CAM, LIGHTS, WEATHER, TIME, PAUSE
        float bx = W - dp(12), by = dp(12), bw = dp(52), bh = dp(34), gap = dp(6);
        addBtn(c, new RectF(bx - bw, by, bx, by + bh), "II", 0xCC0D1730, 0xFF4CC9F0, Color.WHITE, dp(14), () -> {
            pausedOpen = true; clearDrivingInputs();
            gl.queueEvent(() -> NativeBridge.nativeSetPaused(true)); invalidate();
        });
        bx -= bw + gap;
        addBtn(c, new RectF(bx - dp(58), by, bx, by + bh), String.format("%02d:00", Math.round(hud[11]) % 24),
                0xCC0D1730, 0xFFFFB703, Color.WHITE, dp(10.5f), () -> {
                    float next = (hud[11] + 4.5f) % 24f;
                    gl.queueEvent(() -> NativeBridge.nativeSetTimeOfDay(next));
                });
        bx -= dp(58) + gap;
        addBtn(c, new RectF(bx - dp(72), by, bx, by + bh), WEATHER_NAMES[weather],
                0xCC0D1730, 0xFF60A5FA, Color.WHITE, dp(10f), () -> {
                    int nw = (weather + 1) % 5;
                    gl.queueEvent(() -> NativeBridge.nativeSetWeather(nw));
                });
        bx -= dp(72) + gap;
        addBtn(c, new RectF(bx - dp(56), by, bx, by + bh), headlightsOn ? "HL ON" : "HL OFF",
                headlightsOn ? 0xCCCA8A04 : 0xCC1E293B, 0xFFFDE047, Color.WHITE, dp(10f), () -> {
                    headlightsOn = !headlightsOn; pushInputs();
                    gl.queueEvent(NativeBridge::nativeToggleHeadlights);
                });
        bx -= dp(56) + gap;
        addBtn(c, new RectF(bx - dp(66), by, bx, by + bh), CAM_NAMES[camMode],
                0xCC0D1730, 0xFF38BDF8, Color.WHITE, dp(10f), () -> gl.queueEvent(NativeBridge::nativeCycleCamera));

        // Top-center Mission Banner / Petrol Refuel Prompt
        if (missionAct) {
            RectF mb = new RectF(W * 0.5f - dp(125), dp(12), W * 0.5f + dp(125), dp(54));
            fillP.setColor(0xCC091224);
            c.drawRoundRect(mb, dp(10), dp(10), fillP);
            strokeP.setColor(mode == MODE_PARK ? 0xFF22C55E : 0xFF00D9FF);
            strokeP.setStrokeWidth(dp(1.5f));
            c.drawRoundRect(mb, dp(10), dp(10), strokeP);
            textP.setTextAlign(Paint.Align.CENTER);
            textP.setColor(Color.WHITE);
            textP.setTextSize(dp(12));
            if (mode == MODE_PARK) {
                c.drawText(String.format("PARK IN BAY  •  %.0f%% ALIGNED", hud[34]), mb.centerX(), dp(29), textP);
            } else {
                c.drawText(String.format("CP %d/%d   •   %.1fs", Math.round(hud[30]) + 1, Math.round(hud[31]), hud[32]),
                        mb.centerX(), dp(29), textP);
            }
            textP.setColor(0xFF7DD3FC);
            textP.setTextSize(dp(10.5f));
            c.drawText(String.format("DISTANCE: %.0f m", hud[33]), mb.centerX(), dp(45), textP);
        } else if (missionDone) {
            RectF cb = new RectF(W * 0.5f - dp(130), dp(16), W * 0.5f + dp(130), dp(80));
            addBtn(c, cb, String.format("COMPLETE! %.1fs  (TAP MENU)", hud[32]), 0xEE0F6E4A, 0xFF4ADE80, Color.WHITE, dp(12),
                    () -> { save.save(ctx); gl.queueEvent(() -> NativeBridge.nativeSetGameMode(MODE_MENU)); });
        } else if (atPump) {
            addBtn(c, new RectF(W * 0.5f - dp(95), dp(14), W * 0.5f + dp(95), dp(50)),
                    "⛽ REFUEL & REPAIR", 0xEE0F766E, 0xFF5EEAD4, Color.WHITE, dp(12),
                    () -> gl.queueEvent(NativeBridge::nativeRefuelAndRepair));
        }

        // Bottom-center digital Speedometer & RPM Arc
        float scx = W * 0.5f, scy = H - dp(42), sr = dp(46);
        fillP.setColor(0xBA060C1A);
        c.drawCircle(scx, scy, sr + dp(6), fillP);
        strokeP.setColor(0xFF1E3A5F);
        strokeP.setStrokeWidth(dp(6));
        RectF arc = new RectF(scx - sr, scy - sr, scx + sr, scy + sr);
        c.drawArc(arc, 150, 240, false, strokeP);
        float rpmFrac = Math.max(0f, Math.min(1f, rpm / redline));
        strokeP.setColor(rpmFrac > 0.85f ? 0xFFEF4444 : 0xFF00D9FF);
        c.drawArc(arc, 150, 240 * rpmFrac, false, strokeP);

        textP.setTextAlign(Paint.Align.CENTER);
        textP.setColor(Color.WHITE);
        textP.setTextSize(dp(22));
        c.drawText(String.valueOf(Math.round(speed)), scx, scy + dp(4), textP);
        textP.setColor(0xFF94A3B8);
        textP.setTextSize(dp(9));
        c.drawText("KM/H", scx, scy + dp(16), textP);

        textP.setColor(0xFFFFB703);
        textP.setTextSize(dp(12));
        String gStr = gear < 0 ? "R" : (gear == 0 ? "N" : String.valueOf(gear));
        c.drawText("G" + gStr, scx, scy - dp(19), textP);

        // Fuel & Grip mini-bars
        textP.setTextSize(dp(9));
        textP.setColor(fuel < 0.2f ? 0xFFEF4444 : 0xFF4ADE80);
        c.drawText(String.format("FUEL %.0f%%  •  GRIP %.0f%%", fuel * 100f, Math.min(125f, grip * 100f)),
                scx, H - dp(4), textP);
        if (drifting) {
            textP.setColor(0xFFFF9E00);
            textP.setTextSize(dp(13));
            c.drawText("DRIFT!", scx, scy - sr - dp(12), textP);
        }

        // Left Steering Controls (customizable position & size!)
        float sc = save.controlScale;
        float sx = W * save.steerXFrac, sy = H * save.steerYFrac;
        if (save.controlScheme == 0) {
            float wr = dp(52) * sc;
            c.save();
            c.translate(sx, sy);
            c.rotate(steerInput * 115f);
            fillP.setColor(0x880B132B);
            c.drawCircle(0, 0, wr, fillP);
            strokeP.setColor(0xEE00D9FF);
            strokeP.setStrokeWidth(dp(8) * sc);
            c.drawCircle(0, 0, wr - dp(6) * sc, strokeP);
            strokeP.setColor(0xFF94A3B8);
            strokeP.setStrokeWidth(dp(7) * sc);
            c.drawLine(-wr + dp(10) * sc, 0, wr - dp(10) * sc, 0, strokeP);
            c.drawLine(0, 0, 0, wr - dp(10) * sc, strokeP);
            fillP.setColor(0xFFEF4444);
            c.drawRect(-dp(5) * sc, -wr + dp(1), dp(5) * sc, -wr + dp(12) * sc, fillP);
            c.restore();
        } else {
            float btnS = dp(58) * sc;
            fillP.setColor(steerInput < -0.1f ? 0xDD00B4D8 : 0xAA0D1730);
            c.drawRoundRect(new RectF(sx - btnS - dp(6), sy - btnS * 0.5f, sx - dp(6), sy + btnS * 0.5f), dp(12), dp(12), fillP);
            fillP.setColor(steerInput > 0.1f ? 0xDD00B4D8 : 0xAA0D1730);
            c.drawRoundRect(new RectF(sx + dp(6), sy - btnS * 0.5f, sx + btnS + dp(6), sy + btnS * 0.5f), dp(12), dp(12), fillP);
            textP.setColor(Color.WHITE); textP.setTextSize(dp(24) * sc); textP.setTextAlign(Paint.Align.CENTER);
            c.drawText("‹", sx - btnS * 0.5f - dp(6), sy + dp(8) * sc, textP);
            c.drawText("›", sx + btnS * 0.5f + dp(6), sy + dp(8) * sc, textP);
        }

        // Right Pedals: Gas, Brake, Reverse, Handbrake, Horn (customizable!)
        float gx = W * save.gasXFrac, gy = H * save.gasYFrac;
        float brx = W * save.brakeXFrac, bry = H * save.brakeYFrac;
        float pw = dp(54) * sc, ph = dp(86) * sc;
        RectF gasR = new RectF(gx - pw * 0.5f, gy - ph * 0.5f, gx + pw * 0.5f, gy + ph * 0.5f);
        RectF brkR = new RectF(brx - pw * 0.5f, bry - ph * 0.42f, brx + pw * 0.5f, bry + ph * 0.42f);

        fillP.setColor(throttleInput > 0.1f ? 0xEE22C55E : 0xB00F3D2A);
        c.drawRoundRect(gasR, dp(10), dp(10), fillP);
        strokeP.setColor(0xFF4ADE80); strokeP.setStrokeWidth(dp(2)); c.drawRoundRect(gasR, dp(10), dp(10), strokeP);
        textP.setColor(Color.WHITE); textP.setTextSize(dp(11) * sc); textP.setTextAlign(Paint.Align.CENTER);
        c.drawText("GAS", gasR.centerX(), gasR.centerY() + dp(4), textP);

        fillP.setColor(brakeInput > 0.1f ? 0xEEEF4444 : 0xB04A1418);
        c.drawRoundRect(brkR, dp(10), dp(10), fillP);
        strokeP.setColor(0xFFF87171); strokeP.setStrokeWidth(dp(2)); c.drawRoundRect(brkR, dp(10), dp(10), strokeP);
        c.drawText("BRAKE", brkR.centerX(), brkR.centerY() + dp(4), textP);

        // Compact secondary buttons above pedals: HB, REV, HORN
        float hy = bry - ph * 0.42f - dp(44);
        fillP.setColor(handbrakeInput ? 0xEEF59E0B : 0xAA1E293B);
        RectF hbR = new RectF(brx - dp(26), hy, brx + dp(26), hy + dp(34));
        c.drawRoundRect(hbR, dp(8), dp(8), fillP);
        textP.setTextSize(dp(9.5f)); c.drawText("HB", hbR.centerX(), hbR.centerY() + dp(3), textP);

        fillP.setColor(reverseInput ? 0xEE38BDF8 : 0xAA1E293B);
        RectF rvR = new RectF(gx - dp(26), hy, gx + dp(26), hy + dp(34));
        c.drawRoundRect(rvR, dp(8), dp(8), fillP);
        c.drawText("REV", rvR.centerX(), rvR.centerY() + dp(3), textP);

        fillP.setColor(hornInput ? 0xEEEAB308 : 0xAA1E293B);
        RectF hnR = new RectF(brx - dp(86), bry, brx - dp(38), bry + dp(36));
        c.drawRoundRect(hnR, dp(8), dp(8), fillP);
        c.drawText("HORN", hnR.centerX(), hnR.centerY() + dp(3), textP);
    }

    private void drawMinimap(Canvas c, RectF r, float px, float pz, float pyaw,
                             boolean hasTarget, float tx, float tz) {
        c.save();
        fillP.setColor(0xD0081022);
        c.drawRoundRect(r, dp(12), dp(12), fillP);
        strokeP.setColor(0xFF38BDF8); strokeP.setStrokeWidth(dp(1.8f));
        c.drawRoundRect(r, dp(12), dp(12), strokeP);
        c.clipRect(r);

        float cx = r.centerX(), cy = r.centerY();
        float sc = r.width() / 900f;
        strokeP.setColor(0xFF475569); strokeP.setStrokeWidth(dp(3));
        for (float v : new float[]{-400, -200, 0, 200, 400}) {
            c.drawLine(cx + v * sc, cy - 410 * sc, cx + v * sc, cy + 410 * sc, strokeP);
            c.drawLine(cx - 410 * sc, cy + v * sc, cx + 410 * sc, cy + v * sc, strokeP);
        }
        // Highlight NH44 Flyover
        strokeP.setColor(0xFF00D9FF); strokeP.setStrokeWidth(dp(2.5f));
        c.drawLine(cx, cy - 185 * sc, cx, cy + 185 * sc, strokeP);

        // POIs
        for (Poi p : POIS) {
            fillP.setColor(p.color);
            c.drawCircle(cx + p.x * sc, cy + p.z * sc, dp(2.3f), fillP);
        }
        // GPS route line
        if (hasGps && !hasTarget) {
            strokeP.setColor(0xFF22C55E); strokeP.setStrokeWidth(dp(2));
            c.drawLine(cx + px * sc, cy + pz * sc, cx + gpsTargetX * sc, cy + gpsTargetZ * sc, strokeP);
            fillP.setColor(0xFF22C55E);
            c.drawCircle(cx + gpsTargetX * sc, cy + gpsTargetZ * sc, dp(4), fillP);
        }
        // Player arrow
        fillP.setColor(0xFFFF6B35);
        c.drawCircle(cx + px * sc, cy + pz * sc, dp(4.2f), fillP);
        c.restore();
    }

    private void drawFullMap(Canvas c, int W, int H) {
        fillP.setColor(0xEE060B18);
        c.drawRect(0, 0, W, H, fillP);
        textP.setTextAlign(Paint.Align.LEFT);
        textP.setColor(Color.WHITE); textP.setTextSize(dp(18));
        c.drawText("CITY MAP & GPS NAVIGATION", dp(22), dp(34), textP);
        addBtn(c, new RectF(W - dp(104), dp(12), W - dp(18), dp(46)), "CLOSE", 0xCCEF4444, 0xFFFCA5A5, Color.WHITE, dp(12),
                () -> { mapOpen = false; invalidate(); });

        float mapSz = Math.min(W * 0.56f, H - dp(80));
        RectF mr = new RectF(dp(24), dp(58), dp(24) + mapSz, dp(58) + mapSz);
        drawMinimap(c, mr, hud[24], hud[26], hud[27], hud[28] > 0.5f, 0, 0);

        float lx = mr.right + dp(20), ly = dp(60);
        textP.setTextAlign(Paint.Align.LEFT); textP.setColor(0xFF93C5FD); textP.setTextSize(dp(11));
        c.drawText("TAP LANDMARK TO SET GPS ROUTE", lx, ly, textP);
        ly += dp(10);
        float bw = (W - lx - dp(24) - dp(8)) * 0.5f, bh = dp(34);
        for (int i = 0; i < POIS.length; ++i) {
            Poi p = POIS[i];
            float rx = lx + (i % 2) * (bw + dp(8));
            float ry = ly + (i / 2) * (bh + dp(7));
            addBtn(c, new RectF(rx, ry, rx + bw, ry + bh), p.name, 0xCC132347, p.color, Color.WHITE, dp(10.5f), () -> {
                gpsTargetX = p.x; gpsTargetZ = p.z; hasGps = true; mapOpen = false; invalidate();
            });
        }
    }

    private void drawPauseSettings(Canvas c, int W, int H) {
        fillP.setColor(0xC8040814);
        c.drawRect(0, 0, W, H, fillP);

        float cw = Math.min(dp(560), W - dp(40)), ch = Math.min(dp(320), H - dp(30));
        RectF card = new RectF((W - cw) * 0.5f, (H - ch) * 0.5f, (W + cw) * 0.5f, (H + ch) * 0.5f);
        fillP.setColor(0xF00E172E); c.drawRoundRect(card, dp(16), dp(16), fillP);
        strokeP.setColor(0xFF00D9FF); strokeP.setStrokeWidth(dp(2)); c.drawRoundRect(card, dp(16), dp(16), strokeP);

        // Tabs
        String[] tabs = {"GRAPHICS", "WORLD", "CONTROLS", "AUDIO"};
        float tx = card.left + dp(14), tw = (cw - dp(140)) / 4f;
        for (int i = 0; i < 4; ++i) {
            final int ti = i;
            addBtn(c, new RectF(tx, card.top + dp(12), tx + tw - dp(6), card.top + dp(46)), tabs[i],
                    settingsTab == i ? 0xEE00B4D8 : 0xCC1E293B, 0xFF475569,
                    settingsTab == i ? 0xFF040A16 : Color.WHITE, dp(11), () -> { settingsTab = ti; invalidate(); });
            tx += tw;
        }
        addBtn(c, new RectF(card.right - dp(110), card.top + dp(12), card.right - dp(14), card.top + dp(46)), "RESUME",
                0xEE22C55E, 0xFF86EFAC, 0xFF04140A, dp(12), () -> {
                    pausedOpen = false; save.save(ctx);
                    gl.queueEvent(() -> NativeBridge.nativeSetPaused(false)); invalidate();
                });

        float x = card.left + dp(20), y = card.top + dp(66);
        if (settingsTab == 0) {
            textP.setTextAlign(Paint.Align.LEFT); textP.setColor(0xFFCBD5E1); textP.setTextSize(dp(12));
            c.drawText("GRAPHICS PRESET (Recommended: " + PRESET_NAMES[SaveStore.detectRecommendedPreset(ctx)] + ")", x, y, textP);
            y += dp(10);
            for (int i = 0; i < 4; ++i) {
                final int p = i;
                addBtn(c, new RectF(x + i * dp(96), y, x + i * dp(96) + dp(88), y + dp(38)), PRESET_NAMES[i],
                        save.graphicsPreset == i ? 0xEE00B4D8 : 0xCC1E293B, 0xFF64748B, Color.WHITE, dp(12), () -> {
                            save.graphicsPreset = p; save.save(ctx);
                            gl.queueEvent(() -> NativeBridge.nativeSetGraphicsPreset(p)); invalidate();
                        });
            }
            addBtn(c, new RectF(x + 4 * dp(96), y, card.right - dp(20), y + dp(38)), "AUTO",
                    0xEEE66418, 0xFFFFD166, Color.WHITE, dp(11), () -> {
                        int rec = SaveStore.detectRecommendedPreset(ctx);
                        save.graphicsPreset = rec; save.save(ctx);
                        gl.queueEvent(() -> NativeBridge.nativeSetGraphicsPreset(rec)); invalidate();
                    });
            y += dp(64);
            textP.setTextAlign(Paint.Align.LEFT); textP.setColor(0xFFCBD5E1); textP.setTextSize(dp(12));
            c.drawText("TARGET FRAME RATE (FPS)", x, y, textP);
            y += dp(10);
            for (int i = 0; i < FPS_OPTS.length; ++i) {
                final int fps = FPS_OPTS[i];
                addBtn(c, new RectF(x + i * dp(110), y, x + i * dp(110) + dp(100), y + dp(38)), fps + " FPS",
                        save.targetFps == fps ? 0xEE00B4D8 : 0xCC1E293B, 0xFF64748B, Color.WHITE, dp(12), () -> {
                            save.targetFps = fps; save.save(ctx); gl.setTargetFps(fps); invalidate();
                        });
            }
        } else if (settingsTab == 1) {
            textP.setTextAlign(Paint.Align.LEFT); textP.setColor(0xFFCBD5E1); textP.setTextSize(dp(12));
            c.drawText("WEATHER CONDITION", x, y, textP);
            y += dp(10);
            float ww = (cw - dp(40) - dp(24)) / 5f;
            for (int i = 0; i < 5; ++i) {
                final int wi = i;
                addBtn(c, new RectF(x + i * (ww + dp(6)), y, x + i * (ww + dp(6)) + ww, y + dp(38)), WEATHER_NAMES[i],
                        Math.round(hud[12]) == i ? 0xEE38BDF8 : 0xCC1E293B, 0xFF64748B, Color.WHITE, dp(10.5f),
                        () -> gl.queueEvent(() -> NativeBridge.nativeSetWeather(wi)));
            }
            y += dp(64);
            textP.setTextAlign(Paint.Align.LEFT); textP.setColor(0xFFCBD5E1); textP.setTextSize(dp(12));
            c.drawText("TIME OF DAY", x, y, textP);
            y += dp(10);
            for (int i = 0; i < 5; ++i) {
                final float hr = TIME_HOURS[i];
                addBtn(c, new RectF(x + i * (ww + dp(6)), y, x + i * (ww + dp(6)) + ww, y + dp(38)), TIME_LABELS[i],
                        0xCC1E293B, 0xFFFFB703, Color.WHITE, dp(11),
                        () -> gl.queueEvent(() -> NativeBridge.nativeSetTimeOfDay(hr)));
            }
        } else if (settingsTab == 2) {
            addBtn(c, new RectF(x, y, x + dp(170), y + dp(40)), save.controlScheme == 0 ? "STEER: WHEEL" : "STEER: BUTTONS",
                    0xEE00B4D8, 0xFF90F0FF, 0xFF040A16, dp(12), () -> {
                        save.controlScheme = 1 - save.controlScheme; save.save(ctx); invalidate();
                    });
            addBtn(c, new RectF(x + dp(184), y, x + dp(364), y + dp(40)), save.arcadeHandling ? "PHYSICS: ARCADE" : "PHYSICS: REALISTIC",
                    0xCC1E293B, 0xFF4ADE80, Color.WHITE, dp(11.5f), () -> {
                        save.arcadeHandling = !save.arcadeHandling; save.save(ctx);
                        gl.queueEvent(() -> NativeBridge.nativeSetArcadeHandling(save.arcadeHandling)); invalidate();
                    });
            y += dp(58);
            textP.setTextAlign(Paint.Align.LEFT); textP.setColor(0xFFCBD5E1); textP.setTextSize(dp(12));
            c.drawText(String.format("CONTROL SIZE: %.0f%%", save.controlScale * 100f), x, y + dp(20), textP);
            addBtn(c, new RectF(x + dp(170), y, x + dp(224), y + dp(36)), "−", 0xCC1E293B, 0xFF64748B, Color.WHITE, dp(18), () -> {
                save.controlScale = Math.max(0.75f, save.controlScale - 0.1f); save.save(ctx); invalidate();
            });
            addBtn(c, new RectF(x + dp(234), y, x + dp(288), y + dp(36)), "+", 0xCC1E293B, 0xFF64748B, Color.WHITE, dp(18), () -> {
                save.controlScale = Math.min(1.35f, save.controlScale + 0.1f); save.save(ctx); invalidate();
            });
            addBtn(c, new RectF(x + dp(304), y, card.right - dp(20), y + dp(36)), "CUSTOMIZE POSITIONS",
                    0xEEE66418, 0xFFFFD166, Color.WHITE, dp(11), () -> {
                        pausedOpen = false; layoutEditOpen = true; invalidate();
                    });
        } else {
            String[] names = {"Master", "Engine", "SFX", "Ambience"};
            float[] vals = {save.volMaster, save.volEngine, save.volSfx, save.volAmbience};
            for (int i = 0; i < 4; ++i) {
                final int idx = i;
                float ry = y + i * dp(40);
                textP.setTextAlign(Paint.Align.LEFT); textP.setColor(Color.WHITE); textP.setTextSize(dp(12));
                c.drawText(names[i] + ": " + Math.round(vals[i] * 100) + "%", x, ry + dp(22), textP);
                addBtn(c, new RectF(x + dp(180), ry, x + dp(230), ry + dp(32)), "−", 0xCC1E293B, 0xFF64748B, Color.WHITE, dp(16),
                        () -> adjustAudio(idx, -0.1f));
                addBtn(c, new RectF(x + dp(240), ry, x + dp(290), ry + dp(32)), "+", 0xCC1E293B, 0xFF64748B, Color.WHITE, dp(16),
                        () -> adjustAudio(idx, 0.1f));
            }
        }

        // Bottom utility actions
        float by = card.bottom - dp(50);
        addBtn(c, new RectF(card.left + dp(20), by, card.left + dp(156), by + dp(36)), "RESPAWN",
                0xCC1E293B, 0xFF38BDF8, Color.WHITE, dp(11), () -> {
                    pausedOpen = false;
                    gl.queueEvent(() -> { NativeBridge.nativeRespawn(); NativeBridge.nativeSetPaused(false); });
                });
        addBtn(c, new RectF(card.left + dp(168), by, card.left + dp(304), by + dp(36)), "GARAGE",
                0xCC1E293B, 0xFFFF9E00, Color.WHITE, dp(11), () -> {
                    pausedOpen = false; save.save(ctx);
                    gl.queueEvent(() -> { NativeBridge.nativeSetPaused(false); NativeBridge.nativeSetGameMode(MODE_GARAGE); });
                });
        addBtn(c, new RectF(card.left + dp(316), by, card.left + dp(452), by + dp(36)), "MAIN MENU",
                0xCC7F1D1D, 0xFFF87171, Color.WHITE, dp(11), () -> {
                    pausedOpen = false; save.save(ctx);
                    gl.queueEvent(() -> { NativeBridge.nativeSetPaused(false); NativeBridge.nativeSetGameMode(MODE_MENU); });
                });
    }

    private void drawLayoutEditor(Canvas c, int W, int H) {
        fillP.setColor(0x99040814); c.drawRect(0, 0, W, H, fillP);
        textP.setTextAlign(Paint.Align.CENTER); textP.setColor(Color.WHITE); textP.setTextSize(dp(16));
        c.drawText("DRAG CONTROLS TO REPOSITION", W * 0.5f, dp(36), textP);
        addBtn(c, new RectF(W * 0.5f - dp(70), dp(50), W * 0.5f + dp(70), dp(86)), "SAVE LAYOUT",
                0xEE22C55E, 0xFF86EFAC, 0xFF04140A, dp(12), () -> {
                    layoutEditOpen = false; save.save(ctx);
                    gl.queueEvent(() -> NativeBridge.nativeSetPaused(false)); invalidate();
                });

        drawEditHandle(c, W * save.steerXFrac, H * save.steerYFrac, dp(52) * save.controlScale, "STEER");
        drawEditHandle(c, W * save.gasXFrac, H * save.gasYFrac, dp(42) * save.controlScale, "GAS");
        drawEditHandle(c, W * save.brakeXFrac, H * save.brakeYFrac, dp(38) * save.controlScale, "BRAKE");
    }

    private void drawEditHandle(Canvas c, float x, float y, float r, String label) {
        fillP.setColor(0x8800B4D8); c.drawCircle(x, y, r, fillP);
        strokeP.setColor(Color.WHITE); strokeP.setStrokeWidth(dp(2)); c.drawCircle(x, y, r, strokeP);
        textP.setTextAlign(Paint.Align.CENTER); textP.setColor(Color.WHITE); textP.setTextSize(dp(11));
        c.drawText(label, x, y + dp(4), textP);
    }

    private void adjustAudio(int idx, float delta) {
        if (idx == 0) save.volMaster = clamp01(save.volMaster + delta);
        else if (idx == 1) save.volEngine = clamp01(save.volEngine + delta);
        else if (idx == 2) save.volSfx = clamp01(save.volSfx + delta);
        else save.volAmbience = clamp01(save.volAmbience + delta);
        save.save(ctx);
        gl.queueEvent(() -> NativeBridge.nativeSetAudioVolumes(
                save.volMaster, save.volEngine, save.volSfx, save.volAmbience));
        invalidate();
    }

    private void startMode(int m) {
        pausedOpen = false; mapOpen = false;
        gl.queueEvent(() -> { NativeBridge.nativeSetPaused(false); NativeBridge.nativeSetGameMode(m); });
        invalidate();
    }

    private static float clamp01(float v) { return Math.max(0f, Math.min(1f, v)); }
    private static int clampIdx(int i, int len) { return Math.max(0, Math.min(len - 1, i)); }

    @Override
    public boolean onTouchEvent(MotionEvent e) {
        int W = getWidth(), H = getHeight();
        int action = e.getActionMasked();
        int idx = e.getActionIndex();
        int pid = e.getPointerId(idx);
        float x = e.getX(idx), y = e.getY(idx);

        if (layoutEditOpen) {
            if (action == MotionEvent.ACTION_DOWN) {
                if (handleButtonTap(x, y)) return true;
                float dSteer = (float) Math.hypot(x - W * save.steerXFrac, y - H * save.steerYFrac);
                float dGas = (float) Math.hypot(x - W * save.gasXFrac, y - H * save.gasYFrac);
                float dBrk = (float) Math.hypot(x - W * save.brakeXFrac, y - H * save.brakeYFrac);
                if (dSteer < dGas && dSteer < dBrk) lastLayoutDragTarget = 1;
                else if (dGas < dBrk) lastLayoutDragTarget = 2;
                else lastLayoutDragTarget = 3;
            } else if (action == MotionEvent.ACTION_MOVE && lastLayoutDragTarget > 0) {
                float fx = Math.max(0.08f, Math.min(0.92f, x / W));
                float fy = Math.max(0.22f, Math.min(0.88f, y / H));
                if (lastLayoutDragTarget == 1) { save.steerXFrac = fx; save.steerYFrac = fy; }
                else if (lastLayoutDragTarget == 2) { save.gasXFrac = fx; save.gasYFrac = fy; }
                else { save.brakeXFrac = fx; save.brakeYFrac = fy; }
                invalidate();
            } else if (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_CANCEL) {
                lastLayoutDragTarget = 0;
            }
            return true;
        }

        int mode = Math.round(hud[14]);
        // Menu / Garage / Pause / Map tap handling
        if (mode <= MODE_GARAGE || pausedOpen || mapOpen) {
            if (action == MotionEvent.ACTION_UP) {
                handleButtonTap(x, y);
            } else if (mode == MODE_GARAGE && action == MotionEvent.ACTION_DOWN) {
                garageOrbitLastX = x;
            } else if (mode == MODE_GARAGE && action == MotionEvent.ACTION_MOVE) {
                garageOrbitYaw += (x - garageOrbitLastX) * 0.008f;
                garageOrbitLastX = x;
                final float oy = garageOrbitYaw;
                gl.queueEvent(() -> NativeBridge.nativeSetOrbitYaw(oy));
            }
            return true;
        }

        // Active driving multi-touch controls!
        if (action == MotionEvent.ACTION_DOWN || action == MotionEvent.ACTION_POINTER_DOWN) {
            if (handleButtonTap(x, y)) return true;
            float sc = save.controlScale;
            float sx = W * save.steerXFrac, sy = H * save.steerYFrac;
            float gx = W * save.gasXFrac, gy = H * save.gasYFrac;
            float brx = W * save.brakeXFrac, bry = H * save.brakeYFrac;
            float pw = dp(54) * sc, ph = dp(86) * sc;
            float hy = bry - ph * 0.42f - dp(44);

            if (Math.hypot(x - sx, y - sy) < dp(78) * sc) pointerRole.put(pid, "steer");
            else if (Math.abs(x - gx) < pw * 0.8f && Math.abs(y - gy) < ph * 0.65f) pointerRole.put(pid, "gas");
            else if (Math.abs(x - brx) < pw * 0.8f && Math.abs(y - bry) < ph * 0.60f) pointerRole.put(pid, "brake");
            else if (Math.abs(x - brx) < dp(34) && y >= hy - dp(8) && y <= hy + dp(42)) pointerRole.put(pid, "hb");
            else if (Math.abs(x - gx) < dp(34) && y >= hy - dp(8) && y <= hy + dp(42)) pointerRole.put(pid, "rev");
            else if (x >= brx - dp(92) && x <= brx - dp(32) && y >= bry - dp(8) && y <= bry + dp(44)) pointerRole.put(pid, "horn");
        } else if (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_POINTER_UP || action == MotionEvent.ACTION_CANCEL) {
            if (action == MotionEvent.ACTION_CANCEL) pointerRole.clear();
            else pointerRole.remove(pid);
        }

        // Recompute combined input from all active pointers
        steerInput = 0; throttleInput = 0; brakeInput = 0;
        reverseInput = false; handbrakeInput = false; hornInput = false;
        float sx = W * save.steerXFrac, sc = save.controlScale;
        for (int i = 0; i < e.getPointerCount(); ++i) {
            int p = e.getPointerId(i);
            String role = pointerRole.get(p);
            if (role == null) continue;
            float px = e.getX(i);
            switch (role) {
                case "steer":
                    if (save.controlScheme == 0) {
                        steerInput = Math.max(-1f, Math.min(1f, (px - sx) / (dp(56) * sc)));
                    } else {
                        steerInput = (px < sx) ? -1f : 1f;
                    }
                    break;
                case "gas": throttleInput = 1f; break;
                case "brake": brakeInput = 1f; break;
                case "hb": handbrakeInput = true; break;
                case "rev": reverseInput = true; break;
                case "horn": hornInput = true; break;
            }
        }
        pushInputs();
        invalidate();
        return true;
    }

    private boolean handleButtonTap(float x, float y) {
        for (int i = buttons.size() - 1; i >= 0; --i) {
            HitBtn b = buttons.get(i);
            if (b.rect.contains(x, y)) {
                b.action.run();
                return true;
            }
        }
        return false;
    }
}
