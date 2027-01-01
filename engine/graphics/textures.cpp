#include "textures.hpp"
#include "../math/math.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

namespace isd {

namespace {

inline uint8_t toU8(float v) {
    return static_cast<uint8_t>(clampf(v, 0.0f, 1.0f) * 255.0f);
}

inline void setPx(std::vector<uint8_t>& buf, int w, int x, int y,
                  uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255) {
    if (x < 0 || y < 0 || x >= w) return;
    size_t idx = (size_t(y) * w + x) * 4;
    if (idx + 3 >= buf.size()) return;
    buf[idx] = r; buf[idx + 1] = g; buf[idx + 2] = b; buf[idx + 3] = a;
}

inline float noise2D(int x, int y, uint32_t seed) {
    uint32_t h = hashU32(uint32_t(x * 374761393u + y * 668265263u) ^ seed);
    return (h & 0xFFFFu) / 65535.0f;
}

inline float smoothNoise(float x, float y, uint32_t seed) {
    int xi = int(std::floor(x)), yi = int(std::floor(y));
    float xf = x - xi, yf = y - yi;
    xf = xf * xf * (3.0f - 2.0f * xf);
    yf = yf * yf * (3.0f - 2.0f * yf);
    float n00 = noise2D(xi, yi, seed);
    float n10 = noise2D(xi + 1, yi, seed);
    float n01 = noise2D(xi, yi + 1, seed);
    float n11 = noise2D(xi + 1, yi + 1, seed);
    return lerpf(lerpf(n00, n10, xf), lerpf(n01, n11, xf), yf);
}

inline float fbm(float x, float y, uint32_t seed) {
    return smoothNoise(x, y, seed) * 0.5f +
           smoothNoise(x * 2.0f, y * 2.0f, seed + 17) * 0.28f +
           smoothNoise(x * 4.0f, y * 4.0f, seed + 53) * 0.14f +
           smoothNoise(x * 8.0f, y * 8.0f, seed + 97) * 0.08f;
}

// Tiny 5x7 bitmap font for crisp shop signboards and road signs
static const uint8_t* glyph5x7(char c) {
    static const uint8_t A[7]={0x0E,0x11,0x11,0x1F,0x11,0x11,0x11};
    static const uint8_t B[7]={0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E};
    static const uint8_t C[7]={0x0E,0x11,0x10,0x10,0x10,0x11,0x0E};
    static const uint8_t D[7]={0x1C,0x12,0x11,0x11,0x11,0x12,0x1C};
    static const uint8_t E[7]={0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F};
    static const uint8_t F[7]={0x1F,0x10,0x10,0x1E,0x10,0x10,0x10};
    static const uint8_t G[7]={0x0E,0x11,0x10,0x17,0x11,0x11,0x0F};
    static const uint8_t H[7]={0x11,0x11,0x11,0x1F,0x11,0x11,0x11};
    static const uint8_t I[7]={0x0E,0x04,0x04,0x04,0x04,0x04,0x0E};
    static const uint8_t J[7]={0x07,0x02,0x02,0x02,0x12,0x12,0x0C};
    static const uint8_t K[7]={0x11,0x12,0x14,0x18,0x14,0x12,0x11};
    static const uint8_t L[7]={0x10,0x10,0x10,0x10,0x10,0x10,0x1F};
    static const uint8_t M[7]={0x11,0x1B,0x15,0x11,0x11,0x11,0x11};
    static const uint8_t N[7]={0x11,0x19,0x15,0x13,0x11,0x11,0x11};
    static const uint8_t O[7]={0x0E,0x11,0x11,0x11,0x11,0x11,0x0E};
    static const uint8_t P[7]={0x1E,0x11,0x11,0x1E,0x10,0x10,0x10};
    static const uint8_t Q[7]={0x0E,0x11,0x11,0x11,0x15,0x12,0x0D};
    static const uint8_t R[7]={0x1E,0x11,0x11,0x1E,0x14,0x12,0x11};
    static const uint8_t S[7]={0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E};
    static const uint8_t T[7]={0x1F,0x04,0x04,0x04,0x04,0x04,0x04};
    static const uint8_t U[7]={0x11,0x11,0x11,0x11,0x11,0x11,0x0E};
    static const uint8_t V[7]={0x11,0x11,0x11,0x11,0x11,0x0A,0x04};
    static const uint8_t W[7]={0x11,0x11,0x11,0x11,0x15,0x1B,0x11};
    static const uint8_t X[7]={0x11,0x11,0x0A,0x04,0x0A,0x11,0x11};
    static const uint8_t Y[7]={0x11,0x11,0x0A,0x04,0x04,0x04,0x04};
    static const uint8_t Z[7]={0x1F,0x01,0x02,0x04,0x08,0x10,0x1F};
    static const uint8_t N0[7]={0x0E,0x11,0x13,0x15,0x19,0x11,0x0E};
    static const uint8_t N4[7]={0x02,0x06,0x0A,0x12,0x1F,0x02,0x02};
    static const uint8_t N6[7]={0x0E,0x10,0x1E,0x11,0x11,0x11,0x0E};
    static const uint8_t SP[7]={0,0,0,0,0,0,0};
    switch (c) {
        case 'A': return A; case 'B': return B; case 'C': return C; case 'D': return D;
        case 'E': return E; case 'F': return F; case 'G': return G; case 'H': return H;
        case 'I': return I; case 'J': return J; case 'K': return K; case 'L': return L;
        case 'M': return M; case 'N': return N; case 'O': return O; case 'P': return P;
        case 'Q': return Q; case 'R': return R; case 'S': return S; case 'T': return T;
        case 'U': return U; case 'V': return V; case 'W': return W; case 'X': return X;
        case 'Y': return Y; case 'Z': return Z; case '0': return N0; case '4': return N4;
        case '6': return N6;
        default: return SP;
    }
}

void drawText(std::vector<uint8_t>& buf, int w, int h, int ox, int oy, int scale,
              const char* text, uint8_t r, uint8_t g, uint8_t b) {
    int cx = ox;
    for (const char* p = text; *p; ++p) {
        const uint8_t* gl = glyph5x7(*p);
        for (int row = 0; row < 7; ++row) {
            for (int col = 0; col < 5; ++col) {
                if (gl[row] & (1 << (4 - col))) {
                    for (int sy = 0; sy < scale; ++sy) {
                        for (int sx = 0; sx < scale; ++sx) {
                            int px = cx + col * scale + sx;
                            int py = oy + row * scale + sy;
                            if (px >= 0 && px < w && py >= 0 && py < h) {
                                setPx(buf, w, px, py, r, g, b, 255);
                            }
                        }
                    }
                }
            }
        }
        cx += 6 * scale;
    }
}

} // namespace

TextureLibrary::~TextureLibrary() {
    destroy();
}

void TextureLibrary::destroy() {
    for (int i = 0; i < static_cast<int>(TexId::COUNT); ++i) {
        if (ids_[i]) {
            glDeleteTextures(1, &ids_[i]);
            ids_[i] = 0;
        }
    }
}

GLuint TextureLibrary::uploadRGBA(int w, int h, const uint8_t* data, bool repeat, bool) {
    std::vector<uint8_t> flipped(size_t(w) * size_t(h) * 4);
    const size_t rowBytes = size_t(w) * 4;
    for (int y = 0; y < h; ++y) {
        std::memcpy(flipped.data() + size_t(y) * rowBytes,
                    data + size_t(h - 1 - y) * rowBytes, rowBytes);
    }
    GLuint id = 0;
    glGenTextures(1, &id);
    glBindTexture(GL_TEXTURE_2D, id);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, flipped.data());
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, repeat ? GL_REPEAT : GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, repeat ? GL_REPEAT : GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glBindTexture(GL_TEXTURE_2D, 0);
    return id;
}

void TextureLibrary::generateAll(int baseSize) {
    destroy();
    int S = clampf(float(baseSize), 256.0f, 512.0f);

    // 1. White fallback
    {
        uint8_t px[4] = {255, 255, 255, 255};
        ids_[int(TexId::WHITE)] = uploadRGBA(1, 1, px, true);
    }

    // 2. Asphalt Road (2-lane + Indian double-edge markings & subtle wear)
    auto makeAsphalt = [&](bool highway, bool plain) {
        std::vector<uint8_t> buf(S * S * 4);
        for (int y = 0; y < S; ++y) {
            float v = float(y) / S;
            for (int x = 0; x < S; ++x) {
                float u = float(x) / S;
                float n = fbm(u * 14.0f, v * 14.0f, highway ? 101 : 42);
                float grain = noise2D(x, y, 777) * 0.08f;
                float patch = fbm(u * 3.5f, v * 3.5f, 333);
                float wear = plain ? 0.0f : (std::exp(-std::pow((u - 0.25f) * 8.0f, 2.0f)) +
                                             std::exp(-std::pow((u - 0.75f) * 8.0f, 2.0f))) * 0.04f;
                float base = 0.16f + n * 0.09f + grain - wear + (patch > 0.65f ? -0.025f : 0.0f);
                // Pack roughness/puddle mask into alpha channel! (higher alpha = rougher)
                float rough = clampf(0.55f + (n - 0.5f) * 0.45f + (patch > 0.58f ? -0.28f : 0.0f), 0.12f, 0.96f);

                float r = base, g = base * 1.01f, b = base * 1.04f;

                if (!plain) {
                    // Shoulder yellow lines
                    if (u < 0.045f || u > 0.955f) {
                        r = 0.90f; g = 0.72f; b = 0.14f; rough = 0.48f;
                    }
                    // Center markings
                    if (highway) {
                        if ((u > 0.315f && u < 0.335f) || (u > 0.665f && u < 0.685f)) {
                            if (std::fmod(v * 3.0f, 1.0f) < 0.52f) {
                                r = 0.88f; g = 0.89f; b = 0.86f; rough = 0.48f;
                            }
                        }
                        if (u > 0.488f && u < 0.512f) {
                            r = 0.92f; g = 0.74f; b = 0.16f; rough = 0.46f;
                        }
                    } else {
                        if (u > 0.488f && u < 0.512f && std::fmod(v * 4.0f, 1.0f) < 0.48f) {
                            r = 0.88f; g = 0.88f; b = 0.86f; rough = 0.48f;
                        }
                    }
                }
                setPx(buf, S, x, y, toU8(r), toU8(g), toU8(b), toU8(rough));
            }
        }
        return uploadRGBA(S, S, buf.data(), true);
    };
    ids_[int(TexId::ASPHALT_ROAD)] = makeAsphalt(false, false);
    ids_[int(TexId::ASPHALT_HIGHWAY)] = makeAsphalt(true, false);
    ids_[int(TexId::ASPHALT_PLAIN)] = makeAsphalt(false, true);

    // 3. Indian Sidewalk Interlocking Pavers (terracotta & grey tiles)
    {
        std::vector<uint8_t> buf(S * S * 4);
        int tiles = 8;
        int ts = S / tiles;
        for (int y = 0; y < S; ++y) {
            for (int x = 0; x < S; ++x) {
                int tx = x / ts, ty = y / ts;
                int lx = x % ts, ly = y % ts;
                bool edge = lx < 2 || ly < 2;
                bool redTile = ((tx + ty) & 1) == 0;
                float n = fbm(float(x) / 28.0f, float(y) / 28.0f, 515) * 0.14f;
                float r, g, b;
                if (edge) { r = 0.25f; g = 0.23f; b = 0.21f; }
                else if (redTile) { r = 0.62f + n; g = 0.30f + n * 0.6f; b = 0.24f + n * 0.5f; }
                else { r = 0.56f + n; g = 0.55f + n; b = 0.53f + n; }
                setPx(buf, S, x, y, toU8(r), toU8(g), toU8(b), toU8(edge ? 0.92f : 0.72f));
            }
        }
        ids_[int(TexId::PAVER_SIDEWALK)] = uploadRGBA(S, S, buf.data(), true);
    }

    // 4. Indian Black & Yellow Curb Stripes
    {
        std::vector<uint8_t> buf(S * S * 4);
        for (int y = 0; y < S; ++y) {
            for (int x = 0; x < S; ++x) {
                bool yellow = ((x / (S / 8)) & 1) == 0;
                float n = noise2D(x, y, 808) * 0.08f;
                float dirt = (1.0f - float(y) / S) * 0.16f;
                if (yellow) setPx(buf, S, x, y, toU8(0.92f - dirt + n), toU8(0.76f - dirt + n), toU8(0.14f + n), 200);
                else setPx(buf, S, x, y, toU8(0.14f + n), toU8(0.14f + n), toU8(0.15f + n), 210);
            }
        }
        ids_[int(TexId::CURB_STRIPES)] = uploadRGBA(S, S, buf.data(), true);
    }

    // 5. Weathered Concrete (flyover piers, dividers, underpass walls)
    {
        std::vector<uint8_t> buf(S * S * 4);
        for (int y = 0; y < S; ++y) {
            for (int x = 0; x < S; ++x) {
                float u = float(x) / S, v = float(y) / S;
                float n = fbm(u * 10.0f, v * 10.0f, 909);
                float streak = smoothNoise(u * 24.0f, v * 3.0f, 611) * 0.12f;
                bool seam = (y % (S / 4) < 2) || (x % (S / 2) < 2);
                float c = 0.56f + (n - 0.5f) * 0.18f - streak * 0.5f - (seam ? 0.14f : 0.0f);
                setPx(buf, S, x, y, toU8(c * 1.02f), toU8(c * 1.0f), toU8(c * 0.96f), 215);
            }
        }
        ids_[int(TexId::CONCRETE)] = uploadRGBA(S, S, buf.data(), true);
    }

    // 6. Residential Apartment Facades + Emissive Windows
    auto makeApt = [&](Color3 wallBase, uint32_t seed) {
        std::vector<uint8_t> alb(S * S * 4);
        std::vector<uint8_t> emi(S * S * 4, 0);
        int cols = 4, rows = 6;
        int cw = S / cols, ch = S / rows;
        for (int y = 0; y < S; ++y) {
            for (int x = 0; x < S; ++x) {
                int rx = x % cw, ry = y % ch;
                int col = x / cw, row = y / ch;
                float n = fbm(float(x) / 36.0f, float(y) / 36.0f, seed) * 0.12f;
                float r = wallBase.r + n - 0.04f;
                float g = wallBase.g + n - 0.04f;
                float b = wallBase.b + n - 0.04f;
                float er = 0, eg = 0, eb = 0;

                // Floor ledge concrete band
                if (ry < 6 || ry > ch - 5) {
                    r *= 0.80f; g *= 0.79f; b *= 0.77f;
                }
                // Window & balcony recess
                float wx0 = cw * 0.16f, wx1 = cw * 0.84f;
                float wy0 = ch * 0.22f, wy1 = ch * 0.76f;
                if (rx > wx0 && rx < wx1 && ry > wy0 && ry < wy1) {
                    bool frame = (rx < wx0 + 4 || rx > wx1 - 4 || ry < wy0 + 4 || ry > wy1 - 4 ||
                                  std::abs(rx - cw * 0.5f) < 2.5f);
                    if (frame) {
                        r = 0.28f; g = 0.26f; b = 0.25f;
                    } else {
                        uint32_t wh = hashU32(uint32_t(col * 91 + row * 197 + seed));
                        bool lit = (wh % 100) < 48;
                        bool warm = (wh & 2) != 0;
                        r = 0.12f + n * 0.4f; g = 0.16f + n * 0.5f; b = 0.22f + n * 0.6f;
                        if (lit) {
                            er = warm ? 1.0f : 0.72f;
                            eg = warm ? 0.76f : 0.88f;
                            eb = warm ? 0.42f : 1.0f;
                        }
                    }
                    // Balcony railing
                    if (ry > wy1 - ch * 0.18f && (rx % 8 < 2 || ry < wy1 - ch * 0.15f)) {
                        r = 0.20f; g = 0.21f; b = 0.23f;
                        er *= 0.35f; eg *= 0.35f; eb *= 0.35f;
                    }
                }
                // Subtle AC condenser unit
                if (rx > int(cw * 0.86f) && rx < int(cw * 0.97f) && ry > int(ch * 0.54f) && ry < int(ch * 0.74f)) {
                    r = 0.76f; g = 0.77f; b = 0.78f;
                }
                setPx(alb, S, x, y, toU8(r), toU8(g), toU8(b), 205);
                setPx(emi, S, x, y, toU8(er), toU8(eg), toU8(eb), 255);
            }
        }
        return std::pair<GLuint, GLuint>{uploadRGBA(S, S, alb.data(), true), uploadRGBA(S, S, emi.data(), true)};
    };
    auto aptWarm = makeApt(Color3::hex(0xD8BC98), 11);
    ids_[int(TexId::FACADE_APT_WARM)] = aptWarm.first;
    ids_[int(TexId::FACADE_EMISSIVE_APT)] = aptWarm.second;
    auto aptBlue = makeApt(Color3::hex(0xB8C7CE), 29);
    ids_[int(TexId::FACADE_APT_BLUE)] = aptBlue.first;
    glDeleteTextures(1, &aptBlue.second);

    // 7. Modern Glass Commercial Tower + Emissive office strips
    {
        std::vector<uint8_t> alb(S * S * 4);
        std::vector<uint8_t> emi(S * S * 4, 0);
        int cols = 8, rows = 10;
        int cw = S / cols, ch = S / rows;
        for (int y = 0; y < S; ++y) {
            for (int x = 0; x < S; ++x) {
                int rx = x % cw, ry = y % ch;
                int col = x / cw, row = y / ch;
                bool mullion = rx < 3 || ry < 4;
                if (mullion) {
                    setPx(alb, S, x, y, 42, 52, 66, 90);
                    setPx(emi, S, x, y, 0, 0, 0, 255);
                } else {
                    uint32_t h = hashU32(uint32_t(col * 37 + row * 179));
                    float grad = float(ry) / ch;
                    float r = 0.14f + grad * 0.10f;
                    float g = 0.25f + grad * 0.18f;
                    float b = 0.36f + grad * 0.24f;
                    setPx(alb, S, x, y, toU8(r), toU8(g), toU8(b), 48); // very glossy!
                    if ((h % 100) < 52) {
                        bool cool = (h & 4) != 0;
                        float glow = 0.55f + (1.0f - grad) * 0.45f;
                        setPx(emi, S, x, y,
                              toU8((cool ? 0.58f : 1.0f) * glow),
                              toU8((cool ? 0.85f : 0.84f) * glow),
                              toU8((cool ? 1.0f : 0.56f) * glow), 255);
                    }
                }
            }
        }
        ids_[int(TexId::FACADE_GLASS_TOWER)] = uploadRGBA(S, S, alb.data(), true);
        ids_[int(TexId::FACADE_EMISSIVE_GLASS)] = uploadRGBA(S, S, emi.data(), true);
    }

    // 8. Indian Commercial Market Shopfronts (signboards + awnings + glowing stalls)
    {
        std::vector<uint8_t> alb(S * S * 4);
        std::vector<uint8_t> emi(S * S * 4, 0);
        // Base stucco wall
        for (int y = 0; y < S; ++y) {
            for (int x = 0; x < S; ++x) {
                float n = fbm(float(x) / 30.0f, float(y) / 30.0f, 303) * 0.1f;
                setPx(alb, S, x, y, toU8(0.84f + n), toU8(0.76f + n), toU8(0.64f + n), 205);
            }
        }
        struct Shop { const char* name; uint32_t bg; uint32_t fg; };
        const Shop shops[4] = {
            {"CHAI",   0xC83E2B, 0xFFE680},
            {"MART",   0x1A6EB5, 0xFFFFFF},
            {"SWEETS", 0xE67E22, 0xFFF7C2},
            {"DHABA",  0x1E7E4A, 0xFFE17D}
        };
        int shopW = S / 2;
        int shopH = S / 2;
        for (int row = 0; row < 2; ++row) {
            for (int col = 0; col < 2; ++col) {
                int ox = col * shopW, oy = row * shopH;
                const Shop& sh = shops[(row * 2 + col) % 4];
                Color3 bg = Color3::hex(sh.bg);
                Color3 fg = Color3::hex(sh.fg);
                // Signboard band (top of shopfront)
                int sy0 = oy + shopH / 10, sy1 = oy + shopH * 36 / 100;
                for (int y = sy0; y < sy1; ++y) {
                    for (int x = ox + 8; x < ox + shopW - 8; ++x) {
                        bool border = x < ox + 12 || x > ox + shopW - 12 || y < sy0 + 4 || y > sy1 - 4;
                        uint8_t br = border ? 250 : toU8(bg.r);
                        uint8_t bgc = border ? 235 : toU8(bg.g);
                        uint8_t bb = border ? 180 : toU8(bg.b);
                        setPx(alb, S, x, y, br, bgc, bb, 150);
                        setPx(emi, S, x, y, toU8(bg.r * 0.95f), toU8(bg.g * 0.95f), toU8(bg.b * 0.95f), 255);
                    }
                }
                int sc = std::max(2, S / 104);
                drawText(alb, S, S, ox + 22, sy0 + (sy1 - sy0 - 7 * sc) / 2, sc, sh.name, toU8(fg.r), toU8(fg.g), toU8(fg.b));
                drawText(emi, S, S, ox + 22, sy0 + (sy1 - sy0 - 7 * sc) / 2, sc, sh.name, toU8(fg.r), toU8(fg.g), toU8(fg.b));

                // Open illuminated storefront bay / glass display
                int wy0 = sy1 + 10, wy1 = oy + shopH - 10;
                for (int y = wy0; y < wy1; ++y) {
                    for (int x = ox + 14; x < ox + shopW - 14; ++x) {
                        // Striped awning near top of bay
                        if (y < wy0 + 18) {
                            bool stripe = ((x - ox) / 14) & 1;
                            setPx(alb, S, x, y, stripe ? 235 : toU8(bg.r), stripe ? 235 : toU8(bg.g), stripe ? 230 : toU8(bg.b), 195);
                        } else {
                            float shelf = ((y - wy0) % 26 < 4) ? 0.55f : 1.0f;
                            setPx(alb, S, x, y, toU8(0.32f * shelf), toU8(0.28f * shelf), toU8(0.22f * shelf), 110);
                            setPx(emi, S, x, y, toU8(0.95f * shelf), toU8(0.76f * shelf), toU8(0.42f * shelf), 255);
                        }
                    }
                }
            }
        }
        ids_[int(TexId::FACADE_SHOPFRONT)] = uploadRGBA(S, S, alb.data(), true);
        ids_[int(TexId::FACADE_EMISSIVE_SHOP)] = uploadRGBA(S, S, emi.data(), true);
    }

    // 9. Petrol Station Illuminated Fascia
    {
        std::vector<uint8_t> buf(S * S / 4 * 4);
        int H = S / 4;
        for (int y = 0; y < H; ++y) {
            for (int x = 0; x < S; ++x) {
                float v = float(y) / H;
                if (v < 0.25f) setPx(buf, S, x, y, 255, 130, 18, 120);
                else if (v < 0.78f) setPx(buf, S, x, y, 16, 118, 58, 120);
                else setPx(buf, S, x, y, 255, 220, 45, 120);
            }
        }
        int sc = std::max(3, S / 96);
        drawText(buf, S, H, S / 6, H / 3, sc, "PETROL  EV", 255, 255, 255);
        ids_[int(TexId::PETROL_SIGN)] = uploadRGBA(S, H, buf.data(), true);
    }

    // 10. Grass / Median / Roadside Earth (natural urban dusty green)
    {
        std::vector<uint8_t> buf(S * S * 4);
        for (int y = 0; y < S; ++y) {
            for (int x = 0; x < S; ++x) {
                float u = float(x) / S, v = float(y) / S;
                float n = fbm(u * 12.0f, v * 12.0f, 444);
                float g2 = noise2D(x, y, 555) * 0.06f;
                float r = 0.24f + n * 0.10f + g2;
                float g = 0.29f + n * 0.12f + g2;
                float b = 0.18f + n * 0.06f;
                setPx(buf, S, x, y, toU8(r), toU8(g), toU8(b), 238);
            }
        }
        ids_[int(TexId::GRASS_GROUND)] = uploadRGBA(S, S, buf.data(), true);
    }

    // 11. Green Indian Overhead Highway Direction Signboard
    {
        int W = S, H = S / 2;
        std::vector<uint8_t> buf(W * H * 4);
        for (int y = 0; y < H; ++y) {
            for (int x = 0; x < W; ++x) {
                bool border = x < 10 || x > W - 10 || y < 10 || y > H - 10;
                setPx(buf, W, x, y, border ? 245 : 12, border ? 245 : 112, border ? 245 : 68, 130);
            }
        }
        int sc = std::max(2, W / 78);
        drawText(buf, W, H, 32, H / 5, sc, "FLYOVER NH44", 255, 255, 255);
        drawText(buf, W, H, 32, H * 56 / 100, sc, "BAZAAR  IT PARK", 255, 224, 90);
        ids_[int(TexId::ROAD_SIGN_BOARD)] = uploadRGBA(W, H, buf.data(), false);
    }
}

} // namespace isd
