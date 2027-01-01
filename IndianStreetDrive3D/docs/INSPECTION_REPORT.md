# Phase 1 — Existing APK Forensic Inspection Report

**Inspected File:** `IndianStreetDrive-release-5fyge6.apk` (`600 KB`, `647,749` bytes uncompressed)

## 1. Identified Engine, Package & Build Stack
| Property | Original APK Value |
|---|---|
| **Package ID** | `com.indianstreetdrive.game` |
| **Version** | `versionCode=1`, `versionName="1.0.0"` |
| **SDK Levels** | `minSdkVersion=24`, `targetSdkVersion=35`, `compileSdkVersion=35` |
| **Build Tooling** | Android Gradle Plugin `8.5.2`, LLD `18.0.3`, NDK r27 Clang `18.0.3` |
| **Game Engine** | **Custom native C++ engine (`namespace isd`)** — NOT Unity, Unreal, or Godot |
| **Graphics API** | **OpenGL ES 3.0 only** (`libGLESv3.so`, `uses-feature glEsVersion=0x30000`) |
| **Vulkan Support** | **None** (no `libvulkan`, no Vulkan headers/symbols, no fallback probe) |
| **Native ABIs** | `arm64-v8a` only (`libindianstreetdrive.so`, `571 KB`, unstripped symbols) |
| **Audio Backend** | Procedural `isd::AudioSynth` streamed via Java `AudioTrack` (`GameAudioEngine`) |
| **UI Layer** | Java `Canvas` overlay (`HudOverlayView`) over `GLSurfaceView` |
| **Persistence** | JSON file `isd_save.json` via `SaveStore` |
| **Bundled Assets** | None (0 external textures/models; everything procedurally generated in C++) |

## 2. Recovered Architecture & Reusable Concepts
Because `libindianstreetdrive.so` was unstripped and `classes.dex` was unobfuscated, we recovered:
- **Core Java classes:** `MainActivity`, `NativeBridge`, `GameGLSurfaceView`, `HudOverlayView`, `GameAudioEngine`, `SaveStore`
- **Core C++ modules (`isd::`):** `Shader`, `Renderer`, `TextureLibrary`, `CityWorld`, `TrafficSystem`, `VehiclePhysics`, `CameraController`, `GameplayManager`, `AudioSynth`, `GameEngine`
- **Original 7 Vehicles (all preserved in v2.0):** `Chakri Auto`, `Kite Hatch`, `Vayu Sedan`, `Aravali 4x4`, `Monarch S8`, `Ghat GT`, `Agni V12`
- **Original 10 Paints & 4 Wheel Styles (all preserved in v2.0):** Pearl White, Obsidian Black, Ruby Red, Imperial Blue, Saffron Flame, Emerald Metallic, Champagne Gold, Cyan Electric, Graphite Matte, Auto Yellow; Classic 5-Spoke, Sport 8-Spoke, Aero Chrome, Bronze Forged.
- **Original City Landmarks (all preserved in v2.0):** West Residency Enclave, Chandni Bazaar Market, Cyber IT Park Plaza, NH44 Central Flyover, Metro Underpass, Grand Mall Parking Lot, Express Petrol Station, NH44 Fuel & EV Pump, Ring Expressway North.

## 3. What CANNOT Be Recovered From a Compiled APK
Being transparent:
- Original `.cpp` / `.h` / `.java` source files, comments, git history, and original Gradle scripts cannot be recovered verbatim from a compiled binary APK.
- Original signing keystore is unavailable (v2.0 release APK is signed with a newly generated release keystore inside `build_apk_out/`).
- Therefore, v2.0 preserves the package ID, save file name (`isd_save.json`), JNI conventions, vehicle/paint/wheel catalogs, and city districts inside a **clean, upgraded C++20 / Vulkan 1.1 + OpenGL ES 3.1/3.0 codebase**.

## 4. Major Deficiencies Identified in v1.0.0
1. **No Vulkan backend** or runtime GPU API detection/fallback.
2. **No real reflections** — `envSample()` used an analytical sky/city-band approximation; no cubemap reflection probe and no real-time rear-view mirror render target.
3. **Limited game modes** — only Free Roam, Time Trial, Checkpoints, Parking (no Quick/Street/Circuit/Championship races, no Drift Challenge, no Stunt & Parkour Arena).
4. **No AI Racing opponents** and no racing personalities or difficulty tuning.
5. **No pedestrians**, limited traffic variety (missing buses, motorcycles, scooters, cargo trucks).
6. **No coins, dealership, 1,000-coin car unlocking, or functional upgrades.**
7. **Incomplete controls** — no tilt steering + calibration, manual gear up/down, indicators, reverse pedal, engine start/stop, nitro, or camera distance slider.
8. **Missing districts** — no Industrial Area, Village Outskirts, Dedicated Racing Circuit, or Stunt & Parkour Arena.
9. **Single ABI (`arm64-v8a`)** — v2.0 ships both `arm64-v8a` and `x86_64` with 16 KB page alignment.
