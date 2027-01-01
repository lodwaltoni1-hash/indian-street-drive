#include "../app/src/main/cpp/core/GameEngine.h"
#include "../app/src/main/cpp/core/TextureGen.h"
#include "../app/src/main/cpp/render/GLRenderer.h"

#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <memory>
#include <cstring>
#include <algorithm>

using namespace isd;

static void writePPM(const char* path, int w, int h, const std::vector<uint8_t>& rgba) {
    FILE* f = std::fopen(path, "wb");
    if (!f) return;
    std::fprintf(f, "P6\n%d %d\n255\n", w, h);
    // Flip vertically since GL origin is bottom-left
    std::vector<uint8_t> row(size_t(w) * 3);
    for (int y = h - 1; y >= 0; --y) {
        const uint8_t* src = &rgba[size_t(y * w) * 4];
        for (int x = 0; x < w; ++x) {
            row[x * 3 + 0] = src[x * 4 + 0];
            row[x * 3 + 1] = src[x * 4 + 1];
            row[x * 3 + 2] = src[x * 4 + 2];
        }
        std::fwrite(row.data(), 1, row.size(), f);
    }
    std::fclose(f);
}

int main() {
    const int W = 960, H = 540;
    EGLDisplay dpy = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (dpy == EGL_NO_DISPLAY) { std::fprintf(stderr, "No EGL display\n"); return 1; }
    EGLint maj = 0, min = 0;
    if (!eglInitialize(dpy, &maj, &min)) { std::fprintf(stderr, "eglInitialize failed\n"); return 1; }
    const EGLint cfgAttribs[] = {
        EGL_SURFACE_TYPE, EGL_PBUFFER_BIT,
        EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT,
        EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8,
        EGL_DEPTH_SIZE, 24, EGL_NONE
    };
    EGLConfig cfg; EGLint nCfg = 0;
    if (!eglChooseConfig(dpy, cfgAttribs, &cfg, 1, &nCfg) || nCfg == 0) {
        std::fprintf(stderr, "eglChooseConfig failed\n"); return 1;
    }
    const EGLint pbAttribs[] = { EGL_WIDTH, W, EGL_HEIGHT, H, EGL_NONE };
    EGLSurface surf = eglCreatePbufferSurface(dpy, cfg, pbAttribs);
    const EGLint ctxAttribs[] = { EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE };
    EGLContext ctx = eglCreateContext(dpy, cfg, EGL_NO_CONTEXT, ctxAttribs);
    if (ctx == EGL_NO_CONTEXT || surf == EGL_NO_SURFACE) {
        std::fprintf(stderr, "EGL context/surface failed\n"); return 1;
    }
    eglMakeCurrent(dpy, surf, surf, ctx);

    std::printf("EGL %d.%d | GL: %s | Renderer: %s\n", maj, min,
                glGetString(GL_VERSION), glGetString(GL_RENDERER));

    setTextureAssetRoot("/home/antigravity/IndianStreetDrive3D/app/src/main/assets");

    GraphicsSettings gs;
    gs.preset = GraphicsPreset::Ultra;
    gs.shadowQuality = 2;
    gs.reflectionQuality = 3;
    gs.textureQuality = 2; // REAL 1024x1024 Horizon PBR pack!
    gs.particleQuality = 3;
    gs.drawDistance = 680.0f;
    gs.antiAliasing = true;
    gs.enableBloom = true;
    gs.enableAO = true;
    gs.enableRTX = true;
    gs.dynamicScaling = false;

    GameEngine engine;
    if (!engine.init(W, H, gs, std::make_unique<GLRenderer>())) {
        std::fprintf(stderr, "Engine GL init failed\n"); return 1;
    }
    engine.setMenuActive(false);

    std::vector<uint8_t> pixels(size_t(W * H) * 4);
    auto snap = [&](const char* name, int warmFrames = 8) {
        for (int i = 0; i < warmFrames; ++i) engine.stepAndRender(1.0f / 60.0f);
        glFinish();
        glReadPixels(0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
        char path[256];
        std::snprintf(path, sizeof(path), "/home/antigravity/IndianStreetDrive3D/tests/preview_%s.ppm", name);
        writePPM(path, W, H, pixels);
        const auto& st = engine.renderStats();
        std::printf("Saved %s | draws=%d tris=%d traffic=%d peds=%d mirror=%d cubemap=%d vramEst=%lluMB ms=%.1f\n",
                    name, st.drawCalls, st.triangles, st.visibleTraffic, st.visiblePedestrians,
                    st.mirrorRendered ? 1 : 0, st.cubemapUpdates,
                    (unsigned long long)engine.gpuInfo().deviceMemoryMB, st.frameTimeMs);
    };

    // Shot 1: Hero Forza-Horizon golden sunset Ghat GT facing Flyover, Skyscrapers & Mountain Ring
    engine.setVehicle(7); engine.setPaintIndex(2); engine.setWheelIndex(2);
    engine.setTimeOfDay(17.6f); engine.setWeather(WeatherType::Clear);
    engine.setGameMode(GameMode::FreeRoam); engine.setCameraMode(CameraMode::Chase);
    snap("01_hero_golden_hour", 8);

    // Shot 2: Garage 3D rotating showcase (Agni V12 Saffron Flame)
    engine.setVehicle(8); engine.setPaintIndex(4); engine.setWheelIndex(5);
    engine.setGameMode(GameMode::Garage);
    engine.setCameraOrbitDelta(0.5f, 0.0f, 0.0f);
    snap("02_garage_agni_v12", 8);

    // Shot 3: Heavy Rain at Night with wet reflective puddles & headlights!
    engine.setVehicle(6); engine.setPaintIndex(7); engine.setWheelIndex(1);
    engine.setGameMode(GameMode::FreeRoam); engine.setCameraMode(CameraMode::Chase);
    engine.setTimeOfDay(22.0f); engine.setWeather(WeatherType::HeavyRain);
    snap("03_rain_night", 12);

    // Shot 4: Buddh City Circuit AI Race pack (5 AI opponents + kerbs + grandstand!)
    engine.setVehicle(7); engine.setPaintIndex(2);
    engine.setTimeOfDay(14.5f); engine.setWeather(WeatherType::Clear);
    engine.setGameMode(GameMode::CircuitRace); engine.setCameraMode(CameraMode::Chase);
    snap("04_circuit_ai_race", 10);

    // Shot 5: Skyline Stunt & Parkour Arena (ramps + sky decks!)
    engine.setVehicle(8); engine.setPaintIndex(4);
    engine.setGameMode(GameMode::StuntParkour); engine.setCameraMode(CameraMode::Chase);
    InputState gas{}; gas.throttle = 1.0f; gas.nitro = true;
    engine.setInput(gas);
    snap("05_stunt_parkour", 24);

    // Shot 6: Cockpit camera with live rear-view mirror reflection!
    engine.setVehicle(2); engine.setPaintIndex(3);
    engine.setGameMode(GameMode::FreeRoam); engine.setCameraMode(CameraMode::Cockpit);
    InputState idle{}; engine.setInput(idle);
    snap("06_cockpit_mirror", 6);

    engine.shutdown();
    eglDestroyContext(dpy, ctx);
    eglDestroySurface(dpy, surf);
    eglTerminate(dpy);
    return 0;
}
