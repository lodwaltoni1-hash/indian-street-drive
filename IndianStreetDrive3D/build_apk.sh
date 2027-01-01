#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
SDK="${ANDROID_HOME:-/opt/android-sdk}"
NDK="$SDK/ndk/27.2.12479018"
CMAKE="$SDK/cmake/3.22.1/bin/cmake"
NINJA="$SDK/cmake/3.22.1/bin/ninja"
BT="$SDK/build-tools/35.0.0"
PLATFORM="$SDK/platforms/android-35/android.jar"
GLSLC="$NDK/shader-tools/linux-x86_64/glslc"
SVAL="$NDK/shader-tools/linux-x86_64/spirv-val"

BUILD_DIR="$ROOT/build_apk_out"
rm -rf "$BUILD_DIR"
mkdir -p "$BUILD_DIR/res_flat" "$BUILD_DIR/gen" "$BUILD_DIR/classes" "$BUILD_DIR/dex" "$BUILD_DIR/stage/lib/arm64-v8a" "$BUILD_DIR/stage/lib/x86_64" "$BUILD_DIR/stage/assets/shaders"

echo "=== [1/6] Compiling & validating Vulkan 1.1 SPIR-V shaders ==="
mkdir -p "$ROOT/app/src/main/assets/shaders"
for src in "$ROOT"/app/src/main/shaders/*.vert "$ROOT"/app/src/main/shaders/*.frag; do
    name="$(basename "$src")"
    out="$ROOT/app/src/main/assets/shaders/${name}.spv"
    "$GLSLC" --target-env=vulkan1.1 -O "$src" -o "$out"
    "$SVAL" "$out"
    cp "$out" "$BUILD_DIR/stage/assets/shaders/${name}.spv"
    echo "  SPV OK: ${name}.spv ($(wc -c < "$out") bytes)"
done

echo "=== [2/6] Building native C++ engine (libindianstreetdrive.so) ==="
for ABI in arm64-v8a x86_64; do
    echo "  -> Configuring & building ABI: $ABI"
    ABI_DIR="$BUILD_DIR/cmake_$ABI"
    "$CMAKE" -S "$ROOT/app/src/main/cpp" -B "$ABI_DIR" -G Ninja \
        -DCMAKE_MAKE_PROGRAM="$NINJA" \
        -DCMAKE_TOOLCHAIN_FILE="$NDK/build/cmake/android.toolchain.cmake" \
        -DANDROID_ABI="$ABI" \
        -DANDROID_PLATFORM=android-24 \
        -DANDROID_STL=c++_static \
        -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_SHARED_LINKER_FLAGS="-Wl,-z,max-page-size=16384"
    "$CMAKE" --build "$ABI_DIR" -j 4
    cp "$ABI_DIR/libindianstreetdrive.so" "$BUILD_DIR/stage/lib/$ABI/libindianstreetdrive.so"
    "$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-strip" --strip-unneeded "$BUILD_DIR/stage/lib/$ABI/libindianstreetdrive.so"
    echo "  -> Built $ABI/libindianstreetdrive.so ($(ls -lh "$BUILD_DIR/stage/lib/$ABI/libindianstreetdrive.so" | awk '{print $5}'))"
done

echo "=== [3/6] Compiling Android resources & linking manifest via aapt2 ==="
"$BT/aapt2" compile --dir "$ROOT/app/src/main/res" -o "$BUILD_DIR/res_flat/compiled.zip"
"$BT/aapt2" link \
    -I "$PLATFORM" \
    --manifest "$ROOT/app/src/main/AndroidManifest.xml" \
    --min-sdk-version 24 \
    --target-sdk-version 35 \
    --version-code 3 \
    --version-name "3.0.0" \
    --java "$BUILD_DIR/gen" \
    -A "$BUILD_DIR/stage/assets" \
    -o "$BUILD_DIR/unsigned_base.apk" \
    "$BUILD_DIR/res_flat/compiled.zip"

echo "=== [4/6] Compiling Java sources & dexing via d8 ==="
find "$ROOT/app/src/main/java" "$BUILD_DIR/gen" -name "*.java" > "$BUILD_DIR/sources.list"
javac --release 17 -cp "$PLATFORM" -d "$BUILD_DIR/classes" @"$BUILD_DIR/sources.list"
find "$BUILD_DIR/classes" -name "*.class" > "$BUILD_DIR/classes.list"
"$BT/d8" --lib "$PLATFORM" --min-api 24 --output "$BUILD_DIR/dex" @"$BUILD_DIR/classes.list"

echo "=== [5/6] Packaging APK (uncompressed 16KB-aligned .so + uncompressed 1K Horizon .isdt assets) ==="
cp "$BUILD_DIR/unsigned_base.apk" "$BUILD_DIR/unsigned.apk"
(
    cd "$BUILD_DIR/dex"
    zip -q -u "$BUILD_DIR/unsigned.apk" classes.dex
)
(
    cd "$BUILD_DIR/stage"
    zip -q -0 -r -u "$BUILD_DIR/unsigned.apk" lib/
)
(
    cd "$ROOT/app/src/main"
    zip -q -0 -u "$BUILD_DIR/unsigned.apk" \
        assets/textures/asphalt.isdt \
        assets/textures/asphalt_nrm.isdt \
        assets/textures/circuit.isdt \
        assets/textures/footpath.isdt \
        assets/textures/grass.isdt \
        assets/textures/dirt.isdt \
        assets/textures/bldg_glass.isdt \
        assets/textures/bldg_res.isdt \
        assets/textures/bldg_market.isdt \
        assets/textures/bldg_village.isdt \
        assets/textures/bldg_ind.isdt \
        assets/textures/metal_flake.isdt \
        assets/textures/emissive_win.isdt \
        assets/textures/tire_tread.isdt \
        assets/textures/stunt_grid.isdt \
        assets/textures/checker_kerb.isdt \
        assets/textures/sign_chai.isdt \
        assets/textures/sign_dhaba.isdt \
        assets/textures/sign_mart.isdt \
        assets/textures/sign_sweets.isdt \
        assets/textures/sign_petrol.isdt \
        assets/textures/plate_hsrp.isdt \
        assets/sky/*.isdt
    zip -q -6 -u "$BUILD_DIR/unsigned.apk" \
        assets/textures/circuit_nrm.isdt \
        assets/textures/footpath_nrm.isdt \
        assets/textures/grass_nrm.isdt \
        assets/textures/dirt_nrm.isdt \
        assets/textures/bldg_glass_nrm.isdt \
        assets/textures/bldg_res_nrm.isdt \
        assets/textures/bldg_ind_nrm.isdt \
        assets/textures/tire_tread_nrm.isdt
)

echo "=== [6/6] Aligning & signing release APK ==="
KS="$BUILD_DIR/isd_release.keystore"
keytool -genkeypair -v -keystore "$KS" -storepass isdgame123 -keypass isdgame123 \
    -alias isd_key -keyalg RSA -keysize 2048 -validity 10000 \
    -dname "CN=IndianStreetDrive3D, OU=Studio, O=ISD, L=Mumbai, ST=MH, C=IN" >/dev/null 2>&1

OUT_DIR="$ROOT/dist"
mkdir -p "$OUT_DIR"
OUT_APK="$OUT_DIR/IndianStreetDrive3D-v3.0-HorizonRTX.apk"
"$BT/zipalign" -f -P 16 4 "$BUILD_DIR/unsigned.apk" "$BUILD_DIR/aligned.apk"
"$BT/apksigner" sign \
    --ks "$KS" --ks-pass pass:isdgame123 --key-pass pass:isdgame123 \
    --ks-key-alias isd_key \
    --out "$OUT_APK" \
    "$BUILD_DIR/aligned.apk"

"$BT/apksigner" verify --verbose "$OUT_APK"
echo "=== SUCCESS! APK DELIVERED: $OUT_APK ($(ls -lh "$OUT_APK" | awk '{print $5}')) ==="
