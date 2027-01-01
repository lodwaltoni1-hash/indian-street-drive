# Testing & Verification Report — Indian Street Drive 3D v3.0 (Horizon RTX)

## 1. Automated C++ Core Simulation Suite (`tests/test_core.cpp`)
- **Result:** **59 PASSED, 0 FAILED**
- **Verified areas:**
  - **Catalog & Upgrades:** All 12 vehicles, speed/handling class hierarchy, 12 paints, 6 wheel rims, upgrade torque/nitro boosts.
  - **8-District Indian Open World:** District classification, NH44 flyover (`y=6.5m`) with clear ground road beneath (`y=0.0m`), Metro underpass dip (`y=-3.6m`), Skyline Stunt Arena elevated decks (`y=5.8m` & `y=10.6m`), NS/EW traffic signal cycling.
  - **4-Wheel Vehicle Physics:** Ghat GT accelerates >95 km/h in 3s, automatic gear shifts + RPM tracking, wheel rotation, nitro boost + tank drain, steering + handbrake yaw rotation, braking to full stop, explicit reverse gear, headlights/indicators/engine toggles, wet-weather grip reduction.
  - **Living City AI:** 34 left-hand Indian traffic agents advancing along road graph, 42 pedestrians moving along footpaths.
  - **Competitive AI Racing:** 5 AI opponents racing along Buddh City Circuit spline, personality speed hierarchy (`Expert > Beginner`).
  - **All 10 Modes & Economy:** Every mode initializes cleanly; exact rewards verified (`1st=100`, `2nd=50`, `3rd=25`); 1,000-coin unlock tested; anti-duplicate guard blocks double-claiming.
  - **Procedural Audio Synth:** 0 amplitude while in menus; active stereo PCM waveform during gameplay.
  - **Vulkan Runtime Safety:** `VulkanRenderer::probeVulkanSupport()` safely probes Vulkan 1.1 + `VK_KHR_acceleration_structure`/`VK_KHR_ray_query` and falls back cleanly on headless Linux without crashing.

## 2. Vulkan 1.1 SPIR-V Shader Validation (`glslc` + `spirv-val`)
All 10 GLSL 450 shaders compiled with `--target-env=vulkan1.1 -O` and passed `spirv-val` with **0 errors**:
- `pbr.vert.spv` (`2,316` B), `pbr.frag.spv` (`13,156` B)
- `shadow.vert.spv` (`836` B), `shadow.frag.spv` (`152` B)
- `sky.vert.spv` (`1,468` B), `sky.frag.spv` (`4,188` B)
- `particle.vert.spv` (`2,108` B), `particle.frag.spv` (`816` B)
- `post.vert.spv` (`1,016` B), `post.frag.spv` (`3,800` B)

## 3. Horizon Asset Pack & Sign Check (`tools/bake_horizon_assets.cpp`)
- Baked **34 uncompressed `.isdt` files** (`103 MB` textures + `8.1 MB` sky panoramas) in ~12s:
  - 24× `1024×1024` seamless PBR albedo/normal/emissive maps (`4,194,320` B each)
  - 6× `512×512` Indian signage & HSRP plate maps (`1,048,592` B each; re-baked with `F/G/K` glyphs and visually verified `"CHAI / TEA & SNACKS"`)
  - 4× `1024×512` equirectangular sky panoramas (`sky_dawn`, `sky_noon`, `sky_sunset`, `sky_night`)

## 4. Offscreen OpenGL ES 3.1 Rendering Inspection (`tests/render_preview.cpp`)
Rendered 6 frames at 960×540 with **Ultra + 1K textures + RTX FX ON** on Mesa `llvmpipe` (OpenGL ES 3.1), **constant `vramEst=114MB`** across all shots (verified `texMemEst_` fix):
- `v3_preview_01_hero_golden_hour.png`: `draws=317 tris=25923 traffic=13 peds=4 mirror=1 cubemap=1` — Horizon sunset panorama, distant mountain ridges, 1K cracked asphalt, clean PCF car shadow, smooth RTX lighting (fixed earlier stepped god-ray banding & red taillight striping).
- `v3_preview_02_garage_agni_v12.png`: `draws=67 tris=7226` — Clearcoat gold metallic reflections, clean upright RHD steering wheel, zero streak artifacts.
- `v3_preview_03_rain_night.png`: `draws=214 tris=18044 traffic=8 peds=3` — Feathered taillight bounce melting into wet puddles (fixed hard red circle), sleek thin rain streaks, lit windows & headlights.
- `v3_preview_04_circuit_ai_race.png`: `draws=417 tris=29196 traffic=14` — Buddh City Circuit kerbs, AI pack, distant mountains & city traffic.
- `v3_preview_05_stunt_parkour.png`: `draws=38 tris=2722` — Skyline Stunt Arena grid, elevated sky decks, golden beacon, cyan nitro flames.
- `v3_preview_06_cockpit_mirror.png`: `draws=291 tris=24429 traffic=12 peds=4` — Crystal RHD windshield, dark A-pillar, live `384×144` interior rear-view AND side mirrors reflecting the real scene behind.

## 5. Android Native & Signed APK Verification
- **Output APK:** `dist/IndianStreetDrive3D-v3.0-HorizonRTX.apk` (`117,957,612` bytes / `113 MB`)
- **Package / Version:** `com.indianstreetdrive.game` • `versionCode=3` • `versionName="3.0.0"` (`minSdk=24`, `targetSdk=35`, `compileSdk=35`)
- **ABIs built:** `arm64-v8a/libindianstreetdrive.so` (`1,239,368` B stripped) and `x86_64/libindianstreetdrive.so` (`1,283,376` B stripped), linked with `-Wl,-z,max-page-size=16384`.
- **Zero C++ compiler errors / zero warnings.**
- **Assets:** `34/34` `.isdt` files **Stored (0% uncompressed)** for direct mmap loading.
- **Alignment:** `zipalign -c -P 16 4` **OK**.
- **Signing:** `apksigner verify --verbose` passed (**v2 = true, v3 = true**).
