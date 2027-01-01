#pragma once

#include "Types.h"
#include <vector>
#include <string>
#include <cstdint>

#ifdef __ANDROID__
struct AAssetManager;
#endif

namespace isd {

struct TextureData {
    int width = 0;
    int height = 0;
    bool srgb = false;
    bool mipmaps = true;
    std::vector<uint8_t> rgba;
};

#ifdef __ANDROID__
void setTextureAssetManager(AAssetManager* mgr);
#endif
void setTextureAssetRoot(const std::string& rootDir);

// Loads baked 1K Horizon-grade .isdt asset (with clean mip/downsample if maxDim < source),
// falling back to procedural generation if asset missing.
TextureData loadTextureAsset(TexId id, int maxDim);
TextureData loadSkyPanoramaAsset(int skyIdx); // 0=dawn, 1=noon, 2=sunset, 3=night
TextureData generateProceduralTexture(TexId id, int size);

} // namespace isd
