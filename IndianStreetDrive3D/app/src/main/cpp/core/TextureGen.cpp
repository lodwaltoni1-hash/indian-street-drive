#include "TextureGen.h"
#include "Math3D.h"
#include <cmath>
#include <cstring>
#include <algorithm>
#include <fstream>
#ifdef __ANDROID__
#include <android/asset_manager.h>
#endif

namespace isd {

namespace {
#ifdef __ANDROID__
AAssetManager* gAssetMgr = nullptr;
#endif
std::string gAssetRoot;

TextureData downsampleBox(const TextureData& src, int targetMax) {
    if (src.width <= targetMax && src.height <= targetMax) return src;
    int scale = 2;
    while (src.width / scale > targetMax && src.height / scale > targetMax && scale < 8) scale *= 2;
    int nw = std::max(1, src.width / scale);
    int nh = std::max(1, src.height / scale);
    TextureData dst;
    dst.width = nw; dst.height = nh; dst.mipmaps = true;
    dst.rgba.resize(size_t(nw) * nh * 4);
    for (int y = 0; y < nh; ++y) {
        for (int x = 0; x < nw; ++x) {
            uint32_t sr = 0, sg = 0, sb = 0, sa = 0;
            for (int dy = 0; dy < scale; ++dy) {
                for (int dx = 0; dx < scale; ++dx) {
                    int sx = std::min(src.width - 1, x * scale + dx);
                    int sy = std::min(src.height - 1, y * scale + dy);
                    size_t si = size_t(sy * src.width + sx) * 4;
                    sr += src.rgba[si + 0]; sg += src.rgba[si + 1];
                    sb += src.rgba[si + 2]; sa += src.rgba[si + 3];
                }
            }
            uint32_t cnt = uint32_t(scale * scale);
            size_t di = size_t(y * nw + x) * 4;
            dst.rgba[di + 0] = uint8_t(sr / cnt);
            dst.rgba[di + 1] = uint8_t(sg / cnt);
            dst.rgba[di + 2] = uint8_t(sb / cnt);
            dst.rgba[di + 3] = uint8_t(sa / cnt);
        }
    }
    return dst;
}

bool readIsdt(const std::string& relPath, TextureData& out) {
    auto parse = [&](const uint8_t* data, size_t len) -> bool {
        if (len < 16 || std::memcmp(data, "ISDT", 4) != 0) return false;
        uint32_t w = 0, h = 0, c = 0;
        std::memcpy(&w, data + 4, 4);
        std::memcpy(&h, data + 8, 4);
        std::memcpy(&c, data + 12, 4);
        size_t need = size_t(w) * h * 4;
        if (c != 4 || w == 0 || h == 0 || len < 16 + need) return false;
        out.width = int(w); out.height = int(h); out.mipmaps = true;
        out.rgba.resize(need);
        std::memcpy(out.rgba.data(), data + 16, need);
        return true;
    };
#ifdef __ANDROID__
    if (gAssetMgr) {
        AAsset* a = AAssetManager_open(gAssetMgr, relPath.c_str(), AASSET_MODE_BUFFER);
        if (a) {
            size_t len = static_cast<size_t>(AAsset_getLength(a));
            std::vector<uint8_t> buf(len);
            AAsset_read(a, buf.data(), len);
            AAsset_close(a);
            if (parse(buf.data(), buf.size())) return true;
        }
    }
#endif
    if (!gAssetRoot.empty()) {
        std::ifstream fs(gAssetRoot + "/" + relPath, std::ios::binary | std::ios::ate);
        if (fs) {
            size_t len = static_cast<size_t>(fs.tellg());
            fs.seekg(0);
            std::vector<uint8_t> buf(len);
            fs.read(reinterpret_cast<char*>(buf.data()), len);
            if (parse(buf.data(), buf.size())) return true;
        }
    }
    return false;
}

const char* texAssetPath(TexId id) {
    switch (id) {
        case TexId::Asphalt:             return "textures/asphalt.isdt";
        case TexId::AsphaltNormal:       return "textures/asphalt_nrm.isdt";
        case TexId::CircuitTarmac:       return "textures/circuit.isdt";
        case TexId::Footpath:            return "textures/footpath.isdt";
        case TexId::BuildingResidential: return "textures/bldg_res.isdt";
        case TexId::BuildingMarket:      return "textures/bldg_market.isdt";
        case TexId::BuildingGlass:       return "textures/bldg_glass.isdt";
        case TexId::BuildingIndustrial:  return "textures/bldg_ind.isdt";
        case TexId::BuildingVillage:     return "textures/bldg_village.isdt";
        case TexId::GroundGrass:         return "textures/grass.isdt";
        case TexId::GroundDirt:          return "textures/dirt.isdt";
        case TexId::MetalBrushed:        return "textures/metal_flake.isdt";
        case TexId::ShopSignChai:        return "textures/sign_chai.isdt";
        case TexId::ShopSignDhaba:       return "textures/sign_dhaba.isdt";
        case TexId::ShopSignMart:        return "textures/sign_mart.isdt";
        case TexId::ShopSignSweets:      return "textures/sign_sweets.isdt";
        case TexId::ShopSignPetrol:      return "textures/sign_petrol.isdt";
        case TexId::LicensePlate:        return "textures/plate_hsrp.isdt";
        case TexId::CheckerKerb:         return "textures/checker_kerb.isdt";
        case TexId::EmissiveWindows:     return "textures/emissive_win.isdt";
        case TexId::TireTread:           return "textures/tire_tread.isdt";
        case TexId::StuntGrid:           return "textures/stunt_grid.isdt";
        default:                         return nullptr;
    }
}
} // namespace

#ifdef __ANDROID__
void setTextureAssetManager(AAssetManager* mgr) { gAssetMgr = mgr; }
#endif
void setTextureAssetRoot(const std::string& rootDir) { gAssetRoot = rootDir; }

TextureData loadTextureAsset(TexId id, int maxDim) {
    const char* rel = texAssetPath(id);
    if (rel) {
        TextureData td;
        if (readIsdt(rel, td)) {
            return (maxDim > 0 && maxDim < 1024) ? downsampleBox(td, maxDim) : td;
        }
    }
    return generateProceduralTexture(id, std::min(512, std::max(64, maxDim)));
}

TextureData loadSkyPanoramaAsset(int skyIdx) {
    static const char* kSkies[4] = {
        "sky/sky_dawn.isdt", "sky/sky_noon.isdt", "sky/sky_sunset.isdt", "sky/sky_night.isdt"
    };
    TextureData td;
    if (skyIdx >= 0 && skyIdx < 4 && readIsdt(kSkies[skyIdx], td)) return td;
    td.width = 4; td.height = 4; td.rgba.assign(64, 140);
    return td;
}

namespace {
inline void putPx(TextureData& td, int x, int y, uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255) {
    if (x < 0 || x >= td.width || y < 0 || y >= td.height) return;
    size_t idx = size_t(y * td.width + x) * 4;
    td.rgba[idx + 0] = r;
    td.rgba[idx + 1] = g;
    td.rgba[idx + 2] = b;
    td.rgba[idx + 3] = a;
}

inline void fillRect(TextureData& td, int x0, int y0, int x1, int y1, uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255) {
    x0 = std::max(0, x0); y0 = std::max(0, y0);
    x1 = std::min(td.width, x1); y1 = std::min(td.height, y1);
    for (int y = y0; y < y1; ++y)
        for (int x = x0; x < x1; ++x)
            putPx(td, x, y, r, g, b, a);
}

// Tiny crisp 5x7 bitmap font for Indian street signage!
const uint8_t* glyph5x7(char c) {
    static const uint8_t space[7] = {0,0,0,0,0,0,0};
    static const uint8_t A[7] = {0x0E,0x11,0x11,0x1F,0x11,0x11,0x11};
    static const uint8_t B[7] = {0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E};
    static const uint8_t C[7] = {0x0E,0x11,0x10,0x10,0x10,0x11,0x0E};
    static const uint8_t D[7] = {0x1C,0x12,0x11,0x11,0x11,0x12,0x1C};
    static const uint8_t E[7] = {0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F};
    static const uint8_t H[7] = {0x11,0x11,0x11,0x1F,0x11,0x11,0x11};
    static const uint8_t I[7] = {0x0E,0x04,0x04,0x04,0x04,0x04,0x0E};
    static const uint8_t L[7] = {0x10,0x10,0x10,0x10,0x10,0x10,0x1F};
    static const uint8_t M[7] = {0x11,0x1B,0x15,0x15,0x11,0x11,0x11};
    static const uint8_t O[7] = {0x0E,0x11,0x11,0x11,0x11,0x11,0x0E};
    static const uint8_t P[7] = {0x1E,0x11,0x11,0x1E,0x10,0x10,0x10};
    static const uint8_t R[7] = {0x1E,0x11,0x11,0x1E,0x14,0x12,0x11};
    static const uint8_t S[7] = {0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E};
    static const uint8_t T[7] = {0x1F,0x04,0x04,0x04,0x04,0x04,0x04};
    static const uint8_t V[7] = {0x11,0x11,0x11,0x11,0x11,0x0A,0x04};
    static const uint8_t W[7] = {0x11,0x11,0x11,0x15,0x15,0x1B,0x11};
    static const uint8_t dash[7] = {0,0,0,0x0E,0,0,0};
    switch (c) {
        case 'A': return A; case 'B': return B; case 'C': return C; case 'D': return D;
        case 'E': return E; case 'H': return H; case 'I': return I; case 'L': return L;
        case 'M': return M; case 'O': return O; case 'P': return P; case 'R': return R;
        case 'S': return S; case 'T': return T; case 'V': return V; case 'W': return W;
        case '-': return dash; default: return space;
    }
}

void drawText(TextureData& td, const char* text, int startX, int startY, int scale, uint8_t r, uint8_t g, uint8_t b) {
    int cx = startX;
    for (int i = 0; text[i]; ++i) {
        const uint8_t* rows = glyph5x7(text[i]);
        for (int ry = 0; ry < 7; ++ry) {
            for (int rx = 0; rx < 5; ++rx) {
                if ((rows[ry] >> (4 - rx)) & 1) {
                    fillRect(td, cx + rx * scale, startY + ry * scale,
                             cx + (rx + 1) * scale, startY + (ry + 1) * scale, r, g, b);
                }
            }
        }
        cx += 6 * scale;
    }
}

void makeSign(TextureData& td, const char* text, uint8_t bgR, uint8_t bgG, uint8_t bgB,
              uint8_t bdR, uint8_t bdG, uint8_t bdB, uint8_t fgR, uint8_t fgG, uint8_t fgB) {
    fillRect(td, 0, 0, td.width, td.height, bgR, bgG, bgB);
    int b = std::max(4, td.height / 14);
    fillRect(td, 0, 0, td.width, b, bdR, bdG, bdB);
    fillRect(td, 0, td.height - b, td.width, td.height, bdR, bdG, bdB);
    fillRect(td, 0, 0, b, td.height, bdR, bdG, bdB);
    fillRect(td, td.width - b, 0, td.width, td.height, bdR, bdG, bdB);
    int len = int(std::strlen(text));
    int scale = std::max(2, std::min(td.width / std::max(1, len * 6 + 4), td.height / 12));
    int tw = len * 6 * scale;
    int th = 7 * scale;
    drawText(td, text, (td.width - tw) / 2, (td.height - th) / 2, scale, fgR, fgG, fgB);
}
} // namespace

TextureData generateProceduralTexture(TexId id, int size) {
    size = std::clamp(size, 64, 512);
    TextureData td;
    td.width = size;
    td.height = size;
    td.rgba.assign(size_t(size * size * 4), 255);

    switch (id) {
        case TexId::White:
            break;

        case TexId::Asphalt:
        case TexId::CircuitTarmac: {
            bool isCirc = (id == TexId::CircuitTarmac);
            for (int y = 0; y < size; ++y) {
                for (int x = 0; x < size; ++x) {
                    float u = float(x) / size;
                    float n = hash01(uint32_t(x * 73 + y * 151 + 19));
                    float tireWear = std::exp(-std::pow((u - 0.25f) * 8.0f, 2.0f)) +
                                     std::exp(-std::pow((u - 0.75f) * 8.0f, 2.0f));
                    int base = isCirc ? 46 : 52;
                    int val = int(base + n * 24 - tireWear * 10);
                    uint8_t r = uint8_t(clampf(val, 22, 110));
                    uint8_t g = uint8_t(clampf(val + 1, 22, 112));
                    uint8_t b = uint8_t(clampf(val + 4, 24, 118));
                    // Side white edge lines
                    if (u < 0.03f || u > 0.97f) { r = 225; g = 225; b = 220; }
                    // Indian dashed yellow center divider!
                    else if (std::fabs(u - 0.50f) < (isCirc ? 0.008f : 0.014f)) {
                        if (isCirc) {
                            if ((y * 4 / size) % 2 == 0) { r = 230; g = 230; b = 225; }
                        } else if ((y * 3 / size) % 2 == 0) {
                            r = 238; g = 186; b = 34;
                        }
                    }
                    // Subtle lane dashes
                    else if (!isCirc && (std::fabs(u - 0.26f) < 0.008f || std::fabs(u - 0.74f) < 0.008f)) {
                        if ((y * 5 / size) % 3 == 0) { r = 205; g = 205; b = 200; }
                    }
                    putPx(td, x, y, r, g, b, 255);
                }
            }
            break;
        }

        case TexId::AsphaltNormal: {
            for (int y = 0; y < size; ++y) {
                for (int x = 0; x < size; ++x) {
                    float hL = hash01(uint32_t(((x - 1 + size) % size) * 73 + y * 151));
                    float hR = hash01(uint32_t(((x + 1) % size) * 73 + y * 151));
                    float hD = hash01(uint32_t(x * 73 + ((y - 1 + size) % size) * 151));
                    float hU = hash01(uint32_t(x * 73 + ((y + 1) % size) * 151));
                    float nx = (hL - hR) * 0.45f;
                    float ny = (hD - hU) * 0.45f;
                    putPx(td, x, y,
                          uint8_t(clampf((nx * 0.5f + 0.5f) * 255.0f, 0, 255)),
                          uint8_t(clampf((ny * 0.5f + 0.5f) * 255.0f, 0, 255)),
                          242, 255);
                }
            }
            break;
        }

        case TexId::Footpath: {
            // Iconic Indian black-and-yellow striped kerb edge + paver blocks!
            for (int y = 0; y < size; ++y) {
                for (int x = 0; x < size; ++x) {
                    float u = float(x) / size;
                    float n = hash01(uint32_t(x * 41 + y * 83));
                    if (u < 0.16f || u > 0.84f) {
                        bool yellow = ((y * 4) / size) % 2 == 0;
                        if (yellow) putPx(td, x, y, 232, 188, 28, 255);
                        else putPx(td, x, y, 36, 36, 40, 255);
                    } else {
                        bool joint = (x % std::max(8, size / 12) == 0) || (y % std::max(8, size / 12) == 0);
                        int v = joint ? 115 : int(162 + n * 28);
                        putPx(td, x, y, uint8_t(v), uint8_t(v - 2), uint8_t(v - 6), 255);
                    }
                }
            }
            break;
        }

        case TexId::CheckerKerb: {
            // Red/white racing circuit kerb
            for (int y = 0; y < size; ++y) {
                bool red = ((y * 4) / size) % 2 == 0;
                for (int x = 0; x < size; ++x) {
                    if (red) putPx(td, x, y, 212, 34, 28, 255);
                    else putPx(td, x, y, 238, 238, 235, 255);
                }
            }
            break;
        }

        case TexId::BuildingResidential:
        case TexId::BuildingMarket:
        case TexId::BuildingGlass:
        case TexId::BuildingIndustrial:
        case TexId::BuildingVillage: {
            bool isGlass = (id == TexId::BuildingGlass);
            bool isInd   = (id == TexId::BuildingIndustrial);
            bool isVil   = (id == TexId::BuildingVillage);
            int cols = isGlass ? 8 : (isVil ? 2 : 5);
            int rows = isGlass ? 10 : (isVil ? 2 : 6);
            for (int y = 0; y < size; ++y) {
                for (int x = 0; x < size; ++x) {
                    float n = hash01(uint32_t(x * 31 + y * 57));
                    if (isInd) {
                        int rib = int(std::sin(float(x) * 0.45f) * 16);
                        int v = int(150 + rib + n * 14);
                        putPx(td, x, y, uint8_t(v), uint8_t(v + 4), uint8_t(v + 8), 255);
                        continue;
                    }
                    int fx = (x * cols) % size;
                    int fy = (y * rows) % size;
                    int cellX = (x * cols) / size;
                    int cellY = (y * rows) / size;
                    bool inWin = (fx > size * 0.16f && fx < size * 0.84f && fy > size * 0.18f && fy < size * 0.82f);
                    if (isGlass) {
                        if (fx < size * 0.08f || fy < size * 0.08f) {
                            putPx(td, x, y, 36, 46, 58, 255);
                        } else {
                            float grad = 0.72f + 0.28f * (float(fy) / size);
                            uint8_t lit = (hash01(uint32_t(cellX * 29 + cellY * 67 + 11)) > 0.65f) ? 38 : 0;
                            putPx(td, x, y,
                                  uint8_t(clampf((58 + lit) * grad, 0, 255)),
                                  uint8_t(clampf((102 + lit) * grad, 0, 255)),
                                  uint8_t(clampf((144 + lit) * grad, 0, 255)), 255);
                        }
                    } else if (inWin) {
                        float warm = hash01(uint32_t(cellX * 43 + cellY * 97 + int(id)));
                        if (warm > 0.52f) putPx(td, x, y, 118, 112, 92, 255);
                        else putPx(td, x, y, 42, 54, 68, 255);
                    } else {
                        int v = int(202 + n * 24);
                        putPx(td, x, y, uint8_t(v), uint8_t(v - 6), uint8_t(v - 14), 255);
                    }
                }
            }
            break;
        }

        case TexId::EmissiveWindows: {
            fillRect(td, 0, 0, size, size, 0, 0, 0, 255);
            int cols = 6, rows = 8;
            for (int cy = 0; cy < rows; ++cy) {
                for (int cx = 0; cx < cols; ++cx) {
                    if (hash01(uint32_t(cx * 53 + cy * 97 + 7)) > 0.58f) {
                        int x0 = (cx * size) / cols + size / (cols * 5);
                        int x1 = ((cx + 1) * size) / cols - size / (cols * 5);
                        int y0 = (cy * size) / rows + size / (rows * 4);
                        int y1 = ((cy + 1) * size) / rows - size / (rows * 4);
                        uint8_t cool = (cx + cy) % 3 == 0 ? 1 : 0;
                        fillRect(td, x0, y0, x1, y1, cool ? 190 : 255, cool ? 225 : 210, cool ? 255 : 138);
                    }
                }
            }
            break;
        }

        case TexId::GroundGrass: {
            for (int y = 0; y < size; ++y) {
                for (int x = 0; x < size; ++x) {
                    float n = hash01(uint32_t(x * 17 + y * 131));
                    float patch = 0.5f + 0.5f * std::sin(float(x) * 0.08f) * std::cos(float(y) * 0.07f);
                    putPx(td, x, y,
                          uint8_t(clampf(52 + patch * 24 + n * 24, 0, 255)),
                          uint8_t(clampf(94 + patch * 26 + n * 28, 0, 255)),
                          uint8_t(clampf(42 + n * 18, 0, 255)), 255);
                }
            }
            break;
        }

        case TexId::GroundDirt: {
            for (int y = 0; y < size; ++y) {
                for (int x = 0; x < size; ++x) {
                    float n = hash01(uint32_t(x * 37 + y * 89 + 13));
                    putPx(td, x, y,
                          uint8_t(clampf(148 + n * 42, 0, 255)),
                          uint8_t(clampf(106 + n * 32, 0, 255)),
                          uint8_t(clampf(66 + n * 24, 0, 255)), 255);
                }
            }
            break;
        }

        case TexId::MetalBrushed: {
            for (int y = 0; y < size; ++y) {
                float streak = hash01(uint32_t(y * 193 + 5)) * 18.0f;
                for (int x = 0; x < size; ++x) {
                    int v = int(196 + streak + hash01(uint32_t(x * 13 + y * 7)) * 12);
                    uint8_t b = uint8_t(clampf(v, 140, 245));
                    putPx(td, x, y, b, b, uint8_t(clampf(b + 3, 0, 255)), 255);
                }
            }
            break;
        }

        case TexId::TireTread: {
            for (int y = 0; y < size; ++y) {
                for (int x = 0; x < size; ++x) {
                    bool groove = (x % std::max(8, size / 8) < 2) || (((y + (x / 4) * 3) % std::max(10, size / 10)) < 2);
                    uint8_t v = groove ? 18 : 34;
                    putPx(td, x, y, v, v, uint8_t(v + 2), 255);
                }
            }
            break;
        }

        case TexId::StuntGrid: {
            for (int y = 0; y < size; ++y) {
                for (int x = 0; x < size; ++x) {
                    bool line = (x % std::max(16, size / 8) < 3) || (y % std::max(16, size / 8) < 3);
                    if (line) putPx(td, x, y, 232, 236, 242, 255);
                    else putPx(td, x, y, 64, 70, 82, 255);
                }
            }
            break;
        }

        case TexId::ShopSignChai:   makeSign(td, "CHAI",   142, 42, 16,  248, 212, 82,  255, 245, 215); break;
        case TexId::ShopSignDhaba:  makeSign(td, "DHABA",   22, 88, 44,  248, 200, 56,  255, 250, 224); break;
        case TexId::ShopSignMart:   makeSign(td, "MART",    18, 56, 128, 242, 244, 248, 255, 232, 92);  break;
        case TexId::ShopSignSweets: makeSign(td, "SWEETS", 168, 26, 58,  250, 210, 92,  255, 248, 228); break;
        case TexId::ShopSignPetrol: makeSign(td, "PETROL-EV", 16, 62, 134, 242, 118, 28, 255, 255, 255); break;
        case TexId::LicensePlate:   makeSign(td, "MH-12-IS", 242, 242, 236, 24, 52, 140, 20, 22, 28); break;
        default: break;
    }

    return td;
}

} // namespace isd
