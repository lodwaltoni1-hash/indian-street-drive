#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <string>
#include <cassert>
#include <cmath>
#include <zlib.h>
#include "game_engine.hpp"
#include "vehicle/vehicle_catalog.hpp"
#include "vehicle/physics.hpp"
#include "world/city.hpp"

// Simple uncompressed-filter PNG writer using system zlib (no external headers!)
static void writeBe32(std::vector<uint8_t>& out, uint32_t v) {
    out.push_back((v >> 24) & 0xFF);
    out.push_back((v >> 16) & 0xFF);
    out.push_back((v >> 8) & 0xFF);
    out.push_back(v & 0xFF);
}

static void writeChunk(std::vector<uint8_t>& out, const char tag[4], const uint8_t* data, size_t len) {
    writeBe32(out, uint32_t(len));
    size_t start = out.size();
    out.insert(out.end(), tag, tag + 4);
    if (len > 0) out.insert(out.end(), data, data + len);
    uLong crc = crc32(0L, Z_NULL, 0);
    crc = crc32(crc, out.data() + start, uInt(4 + len));
    writeBe32(out, uint32_t(crc));
}

static bool savePng(const char* path, int w, int h, const uint8_t* rgbaBottomUp) {
    std::vector<uint8_t> raw;
    raw.reserve(size_t(h) * (1 + size_t(w) * 4));
    for (int y = h - 1; y >= 0; --y) {
        raw.push_back(0);
        const uint8_t* row = rgbaBottomUp + size_t(y) * w * 4;
        raw.insert(raw.end(), row, row + size_t(w) * 4);
    }
    uLongf compSize = compressBound(raw.size());
    std::vector<uint8_t> comp(compSize);
    if (compress2(comp.data(), &compSize, raw.data(), raw.size(), 6) != Z_OK) return false;
    comp.resize(compSize);

    std::vector<uint8_t> png = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
    uint8_t ihdr[13] = {
        uint8_t((w >> 24) & 0xFF), uint8_t((w >> 16) & 0xFF), uint8_t((w >> 8) & 0xFF), uint8_t(w & 0xFF),
        uint8_t((h >> 24) & 0xFF), uint8_t((h >> 16) & 0xFF), uint8_t((h >> 8) & 0xFF), uint8_t(h & 0xFF),
        8, 6, 0, 0, 0
    };
    writeChunk(png, "IHDR", ihdr, 13);
    writeChunk(png, "IDAT", comp.data(), comp.size());
    writeChunk(png, "IEND", nullptr, 0);

    FILE* f = std::fopen(path, "wb");
    if (!f) return false;
    std::fwrite(png.data(), 1, png.size(), f);
    std::fclose(f);
    return true;
}

static bool capture(const char* path, int w, int h) {
    std::vector<uint8_t> px(size_t(w) * h * 4);
    glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
    return savePng(path, w, h, px.data());
}

int main(int argc, char** argv) {
    std::string outDir = (argc > 1) ? argv[1] : ".";
    const int W = 960, H = 540;

    // Headless EGL pbuffer context with OpenGL ES 3.0 on Linux Mesa!
    EGLDisplay dpy = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (dpy == EGL_NO_DISPLAY || !eglInitialize(dpy, nullptr, nullptr)) {
        std::fprintf(stderr, "EGL init failed\n");
        return 1;
    }
    EGLint cfgAttr[] = {
        EGL_SURFACE_TYPE, EGL_PBUFFER_BIT,
        EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT,
        EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8,
        EGL_DEPTH_SIZE, 24,
        EGL_NONE
    };
    EGLConfig cfg;
    EGLint numCfg = 0;
    if (!eglChooseConfig(dpy, cfgAttr, &cfg, 1, &numCfg) || numCfg == 0) {
        std::fprintf(stderr, "No GLES3 EGL config found\n");
        return 1;
    }
    EGLint pbAttr[] = {EGL_WIDTH, W, EGL_HEIGHT, H, EGL_NONE};
    EGLSurface surf = eglCreatePbufferSurface(dpy, cfg, pbAttr);
    EGLint ctxAttr[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
    EGLContext ctx = eglCreateContext(dpy, cfg, EGL_NO_CONTEXT, ctxAttr);
    if (surf == EGL_NO_SURFACE || ctx == EGL_NO_CONTEXT || !eglMakeCurrent(dpy, surf, surf, ctx)) {
        std::fprintf(stderr, "EGL context creation failed\n");
        return 1;
    }
    std::printf("GL Renderer: %s\n", glGetString(GL_RENDERER));
    std::printf("GL Version:  %s\n", glGetString(GL_VERSION));

    isd::GameEngine engine;
    if (!engine.init(W, H, isd::GraphicsPreset::HIGH)) {
        std::fprintf(stderr, "GameEngine::init failed!\n");
        return 2;
    }

    auto runFrames = [&](int n) {
        for (int i = 0; i < n; ++i) engine.stepAndRender(1.0f / 60.0f);
    };

    // 1. Menu showcase — golden late afternoon facing NH44 flyover & glass towers
    engine.setTimeOfDay(16.8f);
    engine.setWeather(isd::WeatherType::CLEAR);
    runFrames(8);
    capture((outDir + "/01_menu_golden.png").c_str(), W, H);
    std::printf("Shot 1 (Menu Golden): calls=%d tris=%d bldgs=%d traffic=%d frameMs=%.1f\n",
                engine.stats().drawCalls, engine.stats().triangles,
                engine.stats().visibleBuildings, engine.stats().activeTraffic, engine.stats().frameMs);

    // 2. Chase camera — Free Roam acceleration on Indian avenue
    engine.setGameMode(isd::GameMode::FREE_ROAM);
    engine.setCameraMode(isd::CameraMode::CHASE);
    engine.setTimeOfDay(13.0f);
    isd::InputState accel; accel.throttle = 1.0f; accel.headlightsOn = true;
    engine.setInput(accel);
    runFrames(45);
    capture((outDir + "/02_chase_afternoon.png").c_str(), W, H);
    std::printf("Shot 2 (Chase Afternoon): speed=%.1f km/h gear=%d rpm=%.0f pos=(%.1f,%.1f,%.1f)\n",
                engine.hud().speedKmh, engine.hud().gear, engine.hud().rpm,
                engine.hud().playerX, engine.hud().playerY, engine.hud().playerZ);

    // 3. Night + Heavy Rain — headlights, volumetric cones, glowing windows/shops, wet road reflections, rain streaks!
    engine.setTimeOfDay(21.5f);
    engine.setWeather(isd::WeatherType::HEAVY_RAIN);
    engine.setGraphicsPreset(isd::GraphicsPreset::ULTRA);
    runFrames(15);
    capture((outDir + "/03_night_heavy_rain.png").c_str(), W, H);
    std::printf("Shot 3 (Night Rain Ultra): grip=%.2f particles=%d calls=%d\n",
                engine.hud().gripFactor, engine.stats().activeParticles, engine.stats().drawCalls);

    // 4. Sunset + clear on Time Trial (shows glowing checkpoint beacon & elevated NH44 flyover!)
    engine.setGraphicsPreset(isd::GraphicsPreset::HIGH);
    engine.setTimeOfDay(18.25f);
    engine.setWeather(isd::WeatherType::CLEAR);
    engine.setGameMode(isd::GameMode::TIME_TRIAL);
    engine.setCameraMode(isd::CameraMode::CHASE);
    engine.setInput(accel);
    runFrames(35);
    capture((outDir + "/04_sunset_flyover_trial.png").c_str(), W, H);
    std::printf("Shot 4 (Sunset Flyover Trial): speed=%.1f y=%.2f targetDist=%.1f\n",
                engine.hud().speedKmh, engine.hud().playerY, engine.hud().missionDistanceM);

    // 5. Cockpit RHD camera view
    engine.setCameraMode(isd::CameraMode::COCKPIT);
    isd::InputState turn = accel; turn.steer = -0.35f;
    engine.setInput(turn);
    runFrames(14);
    capture((outDir + "/05_cockpit_rhd.png").c_str(), W, H);
    std::printf("Shot 5 (Cockpit RHD): steer=%.2f\n", engine.hud().steerAngle);

    // 6. Garage — Agni V12 Supercar
    engine.setGameMode(isd::GameMode::GARAGE);
    engine.setVehicle(5);
    engine.setPaintIndex(1);
    engine.setWheelIndex(3);
    engine.setTimeOfDay(16.2f);
    engine.setOrbitYawOffset(0.55f);
    runFrames(10);
    capture((outDir + "/06_garage_supercar.png").c_str(), W, H);

    // 7. Garage — Iconic Indian Chakri Auto-Rickshaw
    engine.setVehicle(6);
    engine.setPaintIndex(6);
    engine.setOrbitYawOffset(0.65f);
    runFrames(10);
    capture((outDir + "/07_garage_auto.png").c_str(), W, H);

    // Audio synthesizer verification (verify non-silent valid PCM across engine + horn + rain!)
    engine.setAudioVolumes(1.0f, 1.0f, 1.0f, 1.0f);
    std::vector<int16_t> pcm(4410);
    engine.renderAudio(pcm.data(), int(pcm.size()), 44100);
    double energy = 0;
    for (int16_t s : pcm) energy += double(s) * double(s);
    energy = std::sqrt(energy / pcm.size());
    std::printf("Audio PCM RMS: %.1f (PASS if > 50)\n", energy);
    assert(energy > 50.0);

    // Check GL error state
    GLenum err = glGetError();
    std::printf("Final GL error: 0x%x\n", err);
    engine.shutdown();
    eglDestroyContext(dpy, ctx);
    eglDestroySurface(dpy, surf);
    eglTerminate(dpy);
    return 0;
}
