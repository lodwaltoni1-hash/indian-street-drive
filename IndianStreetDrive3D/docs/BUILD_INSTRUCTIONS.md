# Build Instructions — Indian Street Drive 3D v3.0 (Horizon RTX Edition)

## Prerequisites
- **Android SDK** (`platforms/android-35`, `build-tools/35.0.0`)
- **Android NDK** `27.2.12479018` (includes `glslc`, `spirv-val`, `llvm-strip`, and `android.toolchain.cmake`)
- **CMake** `3.22.1` + Ninja
- **JDK** `17` or `21` (with `javac` and `keytool`)
- **Clang++** (`C++20`) if regenerating the `.isdt` Horizon asset pack or running host tests

## Step 1: Bake the 1K Horizon PBR Texture & Skybox Pack
Large `.isdt` binaries are excluded from Git history to stay well under GitHub's 100 MB per-file blob limit. Regenerate all 34 uncompressed GPU-ready assets (~111 MB total) in ~12 seconds:

```bash
clang++ -std=c++20 -O2 tools/bake_horizon_assets.cpp -o tools/bake_horizon_assets
./tools/bake_horizon_assets
```

Outputs:
- `app/src/main/assets/textures/` (`103 MB` — 24× `1024×1024` seamless PBR albedo/normal/emissive maps + 6× `512×512` Indian shop signs & HSRP plate)
- `app/src/main/assets/sky/` (`8.1 MB` — 4× `1024×512` equirectangular sky panoramas: dawn, noon, sunset, night)

## Step 2: Build the Signed Release APK (Offline SDK Toolchain — Verified)
Builds **all 10 Vulkan 1.1 SPIR-V shaders** (`glslc` + `spirv-val`), compiles `libindianstreetdrive.so` for **both `arm64-v8a` and `x86_64`** (16 KB ELF page alignment), compiles Android resources (`aapt2`), compiles Java (`javac --release 17`), dexes (`d8`), packs `.so` and `.isdt` assets **uncompressed (`zip -0`)** for fast mmap loading, aligns (`zipalign -f -P 16 4`), and signs (`apksigner`):

```bash
./build_apk.sh
```

**Output APK:** `dist/IndianStreetDrive3D-v3.0-HorizonRTX.apk` (~114 MB)

*(You can also open the root folder in Android Studio — Gradle project files `settings.gradle.kts`, `build.gradle.kts`, and `app/build.gradle.kts` are maintained with `versionCode = 3`, `versionName = "3.0.0"`, `noCompress += listOf("isdt")`, and an automatic `compileVulkanShaders` pre-build task.)*

## Step 3: Run Host C++ Simulation Tests & Offscreen Renderer
```bash
# Unit & integration suite (59 checks)
clang++ -std=c++20 -O2 -Iapp/src/main/cpp -I<vulkan_headers_dir> \
  tests/test_core.cpp app/src/main/cpp/core/*.cpp app/src/main/cpp/render/VulkanRenderer.cpp \
  -lvulkan -ldl -lpthread -lm -o tests/test_core && ./tests/test_core

# Offscreen OpenGL ES 3.1 screenshot renderer (requires EGL + GLES3 / Mesa llvmpipe)
clang++ -std=c++20 -O2 -Iapp/src/main/cpp -I<gles_headers_dir> \
  tests/render_preview.cpp app/src/main/cpp/core/*.cpp app/src/main/cpp/render/GLRenderer.cpp \
  -lEGL -lGLESv2 -lpthread -lm -o tests/render_preview && ./tests/render_preview
```
