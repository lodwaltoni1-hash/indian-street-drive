# Indian Street Drive — Realistic Open World (Native Android 3D)

> **New: [Indian Street Drive 3D v3.0 — Horizon RTX Edition](IndianStreetDrive3D/README.md)**
> Upgraded C++20 engine with **Vulkan 1.1** (primary + honest `VK_KHR_ray_query` probe) & **OpenGL ES 3.1/3.0** fallback, 1K Horizon-style PBR textures + 4 sky panoramas (34 real `.isdt` assets, zero dummy padding), toggleable **RTX FX**, 12 vehicles, 8 Indian districts + Stunt Arena, living traffic/pedestrians, AI racing (5 personalities), 10 game modes, coins/progression, and 3D garage.
> **Official Page (by EGX_senpai):** https://lodwaltoni1-hash.github.io/indian-street-drive/
> **Direct APK Download (`93.4 MB`, Android 7.0+, `arm64-v8a` + `x86_64`, v2/v3 signed):**
> **[Download `IndianStreetDrive3D-v3.0-HorizonRTX.apk`](https://raw.githubusercontent.com/lodwaltoni1-hash/indian-street-drive/v3-horizon-rtx/downloads/IndianStreetDrive3D-v3.0-HorizonRTX.apk)** • [View file page](https://github.com/lodwaltoni1-hash/indian-street-drive/blob/v3-horizon-rtx/downloads/IndianStreetDrive3D-v3.0-HorizonRTX.apk) • [PR #1](https://github.com/lodwaltoni1-hash/indian-street-drive/pull/1)

---

### v1.0.0 Baseline (preserved below)
A completely offline, native **C++17 + OpenGL ES 3.0 (`arm64-v8a`)** 3D open-world driving game for Android — zero WebView, zero external engine runtime bloat, release-signed APK.

## Architecture

```
indian-street-drive/
├── engine/                       # Shared C++17 OpenGL ES 3.0 engine (Android NDK + Linux Mesa)
│   ├── CMakeLists.txt
│   ├── jni_bridge.cpp            # Native JNI bindings for Android host
│   ├── game_engine.{hpp,cpp}     # Top-level frame & system orchestrator
│   ├── math/math.hpp             # Vectors, column-major Mat4, AABB, Frustum culling
│   ├── core/types.hpp            # Presets, weather, camera, game mode, HUD snapshot
│   ├── graphics/
│   │   ├── shader.{hpp,cpp}      # GLES 3.0 shader compiler & cached uniforms
│   │   ├── mesh.{hpp,cpp}        # Procedural geometry + GPU instancing (glDrawElementsInstanced)
│   │   ├── textures.{hpp,cpp}    # Procedural PBR texture generator (albedo + roughness + emissive)
│   │   └── renderer.{hpp,cpp}    # Multi-pass PBR: shadows, sky dome, wet puddles, volumetrics, bloom, ACES, FXAA
│   ├── world/
│   │   ├── city.{hpp,cpp}        # 1.16 km² Indian city: Ring Hwy, NH44 Flyover, Underpass, Bazaar, IT Park, Petrol, Parking
│   │   └── traffic.{hpp,cpp}     # Pooled AI traffic obeying Indian left-hand lanes & traffic lights
│   ├── vehicle/
│   │   ├── vehicle_catalog.{hpp,cpp} # 7 vehicles (Hatch, Sedan, SUV, Luxury, Sports, Supercar, Auto-Rickshaw) + 10 paints + 5 wheels
│   │   ├── vehicle_mesh.{hpp,cpp}    # Multi-part sculpted car mesh, interior, rotating steering wheel, lights, LOD
│   │   └── physics.{hpp,cpp}         # 120 Hz sub-stepped physics: torque curve, 6-speed auto, weight transfer, drift, rain grip
│   ├── camera/camera.{hpp,cpp}   # Chase, RHD Cockpit, Hood, Cinematic + collision raycast
│   ├── gameplay/game_modes.{hpp,cpp} # Free Roam, Time Trial, Checkpoints, Parking Mission, Landmarks
│   └── audio/audio_synth.{hpp,cpp}   # Lock-free 44.1 kHz PCM synthesizer (engines, turbo, screech, rain, Indian horn)
├── android/                      # Pure native Android Gradle + NDK (arm64-v8a) project
│   └── app/src/main/java/com/indianstreetdrive/game/
│       ├── MainActivity.java     # Fullscreen immersive landscape host, splash theme, back button, lifecycle
│       ├── GameGLSurfaceView.java# GLES 3.0 surface + 30/45/60/90 FPS frame pacing
│       ├── NativeBridge.java     # JNI declarations
│       ├── GameAudioEngine.java  # Dedicated low-latency AudioTrack PCM thread
│       ├── HudOverlayView.java   # Native Canvas HUD: Menu, Garage, Wheel/Button controls, Map/GPS, Settings, Layout Editor
│       └── SaveStore.java        # Offline JSON local save/load + RAM/CPU graphics auto-recommendation
└── tests/
    ├── physics_test.cpp          # Automated C++ physics, elevation, weather-grip & accel verification
    └── egl_render_test.cpp       # Linux headless Mesa EGL/GLES3 frame renderer + audio RMS test
```

## Build Commands

### 1. Run Linux headless tests & render frames
```bash
cmake -S build_linux -B build_linux/out -G Ninja
cmake --build build_linux/out -j4
./build_linux/out/physics_test
LIBGL_ALWAYS_SOFTWARE=1 ./build_linux/out/egl_render_test test_renders
```

### 2. Build Android Release APK (`arm64-v8a`)
```bash
cd android
gradle assembleRelease --no-daemon
# Output: android/app/build/outputs/apk/release/app-release.apk
```

### 3. Install on an ARM64 Android Device
```bash
adb install -r IndianStreetDrive-release.apk
```
