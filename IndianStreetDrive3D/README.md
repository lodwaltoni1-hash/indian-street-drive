# Indian Street Drive 3D — v3.0 Horizon RTX Edition

Open-world 3D Indian driving & racing game for Android built with a custom C++20 engine, **Vulkan 1.1** (primary, dynamically probed via `dlopen`) + **OpenGL ES 3.1 / 3.0** fallback, 1K Horizon-inspired PBR texture pack, toggleable **RTX FX**, realistic 4-wheel physics, living Indian traffic/pedestrians, and competitive AI racing.

## Download APK
Download the signed **93.4 MB** APK (`IndianStreetDrive3D-v3.0-HorizonRTX.apk`, `arm64-v8a` + `x86_64`, 16 KB page-aligned, APK Signature v2/v3) directly from GitHub:
- **[Direct Download (`IndianStreetDrive3D-v3.0-HorizonRTX.apk`)](https://github.com/lodwaltoni1-hash/indian-street-drive/raw/v3-horizon-rtx/downloads/IndianStreetDrive3D-v3.0-HorizonRTX.apk)**

*(Contains all 34 genuine `.isdt` assets — 26 active 1K PBR textures, Indian signs & 4 sky panoramas stored uncompressed `0%` + 8 companion normal maps losslessly deflated — zero dummy padding.)*

## Key Features
- **Horizon 1K PBR Texture & Skybox Pack (`tools/bake_horizon_assets.cpp`):** 24× `1024×1024` seamless PBR albedo/normal/emissive maps (`103 MB`), 6× `512×512` Indian shop signs & HSRP plate (`CHAI / TEA & SNACKS`, Dhaba, Mart, Sweets, Petrol), and 4× `1024×512` equirectangular sky panoramas (`8.1 MB`: dawn, noon, sunset, night).
- **Toggleable RTX FX & Hardware RT Probe:** Probes `VK_KHR_acceleration_structure` + `VK_KHR_ray_query` honestly on Vulkan devices (`[RT-HW]` badge when supported) while delivering cross-device shader-based RTX FX: `192×192` dynamic cubemap probe, `384×144` live rear-view mirror RTT, 8× anisotropic filtering, smooth 20-tap jittered volumetric sun god-rays, high-speed chromatic aberration, clearcoat metallic paint, wet-road puddles, and Horizon ACES grading.
- **8 Interconnected Indian Districts + Stunt Arena:** West Residency, Chandni Bazaar, Cyber IT Park, Peenya Industrial, NH44 Expressway + Flyover (`y=6.5m`) & Metro Underpass (`y=-3.6m`), Sonpur Village, Buddh City Racing Circuit, Skyline Stunt & Parkour Arena, surrounded by 360° distant mountain ridges.
- **12 Indian Vehicles & 4-Wheel Physics:** Hatchbacks, auto-rickshaw, sedans, SUV, EV scooter, cruiser bike, luxury sedan, sports coupe, supercar, track GT, city bus, and cargo truck — suspension compression, weight transfer, gears, RPM, drifting, handbrake, nitro, lights, indicators, horn.
- **Living City & AI Racing:** 34 traffic vehicles obeying signals, 42 footpath pedestrians, 5 AI racers across 5 personalities (`Beginner`–`Expert`) and 4 difficulty targets (`Easy 1:2`, `Normal 1:5`, `Hard 1:10`, `Expert`).
- **10 Playable Modes & Progression:** Quick Race, Street Race, Circuit Race, Time Trial, Checkpoint Race, AI Championship, Free Roam, Drift Challenge, Parking Challenge, Stunt & Parkour — exact `100 / 50 / 25` coin rewards with anti-duplicate protection and 1,000-coin car unlocks.
- **3 Control Layouts + 6-Channel Procedural Audio:** Wheel, Buttons, Tilt (+ calibration & drag editor), 5 camera angles + Garage orbit, and 44.1 kHz stereo procedural engine/drift/horn/rain/traffic/music synth.

## Documentation
- [Build Instructions](docs/BUILD_INSTRUCTIONS.md)
- [Feature Report](docs/FEATURE_REPORT.md)
- [Testing & Verification Report](docs/TESTING_REPORT.md)
- [Known Limitations](docs/KNOWN_LIMITATIONS.md)
- [Phase 1 APK Inspection Report](docs/INSPECTION_REPORT.md)

## Quick Build
```bash
clang++ -std=c++20 -O2 tools/bake_horizon_assets.cpp -o tools/bake_horizon_assets && ./tools/bake_horizon_assets
./build_apk.sh
```
