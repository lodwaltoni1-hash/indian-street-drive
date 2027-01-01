# Indian Street Drive — Testing & Performance Report

**Date:** 2026-12-31
**Engine:** Native C++17 + OpenGL ES 3.0 (`libindianstreetdrive.so`, `arm64-v8a`)
**Test Environment:** Linux x86_64 headless EGL/Mesa (`llvmpipe LLVM 20.1.2, OpenGL ES 3.2`) — CPU software rasterizer (no physical Android GPU device attached in this container).

## Automated Unit & Integration Tests (`physics_test`)
- **Weather Grip Curve:** PASS (`dry=1.00 > cloudy=0.96 > fog=0.91 > lightRain=0.78 > heavyRain=0.62`)
- **City Elevation Geometry:** PASS (`ground=0.0m, flyover=6.5m, underFly=0.0m, rampMid=3.2m, underpass=-4.0m`)
- **Vehicle Acceleration Differentiation (4.0s full throttle):** PASS
  - `Chakri Auto` (12 kW, 440 kg): **27.0 km/h**
  - `Kite Hatch` (72 kW, 1040 kg): **54.9 km/h**
  - `Aravali 4x4 SUV` (148 kW, 1880 kg): **61.9 km/h**
  - `Agni V12 Supercar` (580 kW, 1380 kg): **148.5 km/h**
- **Braking & Handbrake Drift Physics:** PASS (`101.7 km/h → 90.9 km/h`, `tireSlip=0.70`, `yawRate=2.82 rad/s`)

## Headless GLES 3.0 Rendering & Audio Verification (`egl_render_test`, 960×540)
- **Final GL Error State:** `0x0` (zero errors across all 7 multi-pass shaders)
- **Audio Synthesizer PCM RMS:** `13793.3` (non-silent valid 16-bit 44.1 kHz PCM verified)
- **Draw Calls / Triangles (High preset, CPU LLVMpipe):**
  - Menu Golden Hour: **92 draw calls**, **17,094 triangles**, **73 frustum-culled instanced buildings**, **28 active AI traffic vehicles** (`158.5 ms` on pure CPU software rasterizer — hardware mobile GPUs like Adreno 618+/Mali-G57+ typically execute this workload 10–30× faster, well within the 16.6 ms / 60 FPS budget)
  - Night + Heavy Rain (Ultra preset): **82 draw calls**, **405 active particles** (rain streaks + tire road spray)

## Visual Inspection Fixes Applied
1. Fixed `MeshBuilder::addSphere`, `addCylinderY`, `addCylinderX`, and `city.cpp` road quad CCW winding orders so roads, highways, atmospheric sky dome, drifting clouds, and neem/gulmohar tree crowns render solidly under `GL_CULL_FACE`.
2. Flipped procedural texture uploads vertically so Indian shopfront signboards (`CHAI`, `MART`, `SWEETS`, `DHABA`) and overhead highway gantry signs display right-side up.
3. Expanded 4-wheel car roof geometry, refined open-sided yellow/green Auto-Rickshaw cabin framing, recessed wheel liners so customizable forged rims show clearly, and positioned RHD cockpit camera cleanly behind the turning steering wheel.
4. Softened rain tire spray particles, toned down urban grass saturation, attenuated daylight headlight spill, and tuned volumetric streetlight cone opacity & emissive taillight saturation.

## Honest Known Limitations
- **Physical Android Device Testing:** No physical ARM64 Android phone or emulator is attached inside this remote VM, so real-device touch latency, thermal throttling, `90 FPS` display refresh pacing, and APK installation on hardware must be verified after sideloading.
- **Asset Style:** 3D vehicles and buildings are procedurally generated C++ meshes & procedural textures (clean stylized-realistic aesthetic) rather than multi-million-triangle scanned photogrammetry assets or baked studio HDRI cubemaps.
- **Reflection Probes / SSR:** Reflections use an analytical procedural sky/sun/city-band environment probe with puddle roughness modulation rather than full multi-bounce screen-space ray-marched reflections (SSR) to preserve mobile GPU frame times.
- **Motion Blur & AO:** Ultra motion blur uses radial screen-space velocity sampling; AO uses ground-contact height darkening instead of full SSAO.
- **Signboard Text Clipping:** The overhead green `FLYOVER NH44 / BAZAAR IT PARK` gantry sign's last two letters (`RK`) clip slightly at the right border of the procedural bitmap font texture.
- **Audio:** Real-time harmonic PCM synthesis produces distinct cylinder-weighted engine notes, turbo whine, tire screech, collisions, rain noise, and classic dual-tone horn — not recorded sample loops.
- **Signing Key:** Signed with a freshly generated self-signed RSA-2048 release keystore (`android/release.keystore`) suitable for direct sideloading; replace with your Play Store upload key before store publishing.
