#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <algorithm>
#include <sys/stat.h>

static constexpr float kPi = 3.14159265358979323846f;
static constexpr float kTwoPi = 6.28318530717958647692f;

inline float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }
inline float smoothstep(float e0, float e1, float x) {
    float t = clampf((x - e0) / (e1 - e0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

inline uint32_t hash2(int x, int y, uint32_t seed) {
    uint32_t h = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u + seed * 1442695041u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}
inline float hashF(int x, int y, uint32_t seed) {
    return float(hash2(x, y, seed) & 0xFFFFFFu) / float(0x1000000u);
}

// Tileable value noise with integer period for 100% seamless textures!
float tileNoise(float u, float v, int period, uint32_t seed) {
    float fx = u * period, fy = v * period;
    int ix = int(std::floor(fx)), iy = int(std::floor(fy));
    float tx = fx - ix, ty = fy - iy;
    tx = tx * tx * (3.0f - 2.0f * tx);
    ty = ty * ty * (3.0f - 2.0f * ty);
    int x0 = ((ix % period) + period) % period;
    int y0 = ((iy % period) + period) % period;
    int x1 = (x0 + 1) % period;
    int y1 = (y0 + 1) % period;
    float a = hashF(x0, y0, seed), b = hashF(x1, y0, seed);
    float c = hashF(x0, y1, seed), d = hashF(x1, y1, seed);
    return lerpf(lerpf(a, b, tx), lerpf(c, d, tx), ty);
}

float tileFbm(float u, float v, int basePeriod, int octaves, uint32_t seed) {
    float sum = 0.0f, amp = 0.5f, norm = 0.0f;
    int p = basePeriod;
    for (int i = 0; i < octaves; ++i) {
        sum += tileNoise(u, v, p, seed + i * 31u) * amp;
        norm += amp;
        amp *= 0.5f;
        p *= 2;
    }
    return sum / norm;
}

struct Img {
    int w, h;
    std::vector<uint8_t> rgba;
    Img(int w_, int h_) : w(w_), h(h_), rgba(size_t(w_) * h_ * 4, 255) {}
    void set(int x, int y, float r, float g, float b, float a = 1.0f) {
        if (x < 0 || x >= w || y < 0 || y >= h) return;
        size_t i = size_t(y * w + x) * 4;
        rgba[i + 0] = uint8_t(clampf(r * 255.0f, 0.0f, 255.0f));
        rgba[i + 1] = uint8_t(clampf(g * 255.0f, 0.0f, 255.0f));
        rgba[i + 2] = uint8_t(clampf(b * 255.0f, 0.0f, 255.0f));
        rgba[i + 3] = uint8_t(clampf(a * 255.0f, 0.0f, 255.0f));
    }
    void fillRect(int x0, int y0, int x1, int y1, float r, float g, float b) {
        x0 = std::max(0, x0); y0 = std::max(0, y0);
        x1 = std::min(w, x1); y1 = std::min(h, y1);
        for (int y = y0; y < y1; ++y)
            for (int x = x0; x < x1; ++x)
                set(x, y, r, g, b);
    }
    void saveIsdt(const std::string& path) const {
        FILE* f = std::fopen(path.c_str(), "wb");
        if (!f) { std::fprintf(stderr, "Failed to write %s\n", path.c_str()); std::exit(1); }
        uint32_t hdr[4];
        std::memcpy(&hdr[0], "ISDT", 4);
        hdr[1] = uint32_t(w);
        hdr[2] = uint32_t(h);
        hdr[3] = 4u;
        std::fwrite(hdr, 4, 4, f);
        std::fwrite(rgba.data(), 1, rgba.size(), f);
        std::fclose(f);
        std::printf("  Baked %-36s (%dx%d, %.2f MB)\n", path.c_str(), w, h, rgba.size() / (1024.0 * 1024.0));
    }
};

Img heightToNormal(const std::vector<float>& hgt, int w, int h, float strength) {
    Img nrm(w, h);
    auto at = [&](int x, int y) {
        x = ((x % w) + w) % w;
        y = ((y % h) + h) % h;
        return hgt[size_t(y) * w + x];
    };
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            float dx = (at(x + 1, y) - at(x - 1, y)) * strength;
            float dy = (at(x, y + 1) - at(x, y - 1)) * strength;
            float len = std::sqrt(dx * dx + dy * dy + 1.0f);
            float nx = -dx / len, ny = -dy / len, nz = 1.0f / len;
            nrm.set(x, y, nx * 0.5f + 0.5f, ny * 0.5f + 0.5f, nz * 0.5f + 0.5f, 1.0f);
        }
    }
    return nrm;
}

const uint8_t* glyph5x7(char c) {
    static const uint8_t sp[7]={0,0,0,0,0,0,0};
    static const uint8_t A[7]={0x0E,0x11,0x11,0x1F,0x11,0x11,0x11};
    static const uint8_t B[7]={0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E};
    static const uint8_t C[7]={0x0E,0x11,0x10,0x10,0x10,0x11,0x0E};
    static const uint8_t D[7]={0x1C,0x12,0x11,0x11,0x11,0x12,0x1C};
    static const uint8_t E[7]={0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F};
    static const uint8_t F[7]={0x1F,0x10,0x10,0x1E,0x10,0x10,0x10};
    static const uint8_t G[7]={0x0E,0x11,0x10,0x17,0x11,0x11,0x0F};
    static const uint8_t H[7]={0x11,0x11,0x11,0x1F,0x11,0x11,0x11};
    static const uint8_t I[7]={0x0E,0x04,0x04,0x04,0x04,0x04,0x0E};
    static const uint8_t K[7]={0x11,0x12,0x14,0x18,0x14,0x12,0x11};
    static const uint8_t L[7]={0x10,0x10,0x10,0x10,0x10,0x10,0x1F};
    static const uint8_t M[7]={0x11,0x1B,0x15,0x15,0x11,0x11,0x11};
    static const uint8_t N[7]={0x11,0x19,0x15,0x13,0x11,0x11,0x11};
    static const uint8_t O[7]={0x0E,0x11,0x11,0x11,0x11,0x11,0x0E};
    static const uint8_t P[7]={0x1E,0x11,0x11,0x1E,0x10,0x10,0x10};
    static const uint8_t R[7]={0x1E,0x11,0x11,0x1E,0x14,0x12,0x11};
    static const uint8_t S[7]={0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E};
    static const uint8_t T[7]={0x1F,0x04,0x04,0x04,0x04,0x04,0x04};
    static const uint8_t U[7]={0x11,0x11,0x11,0x11,0x11,0x11,0x0E};
    static const uint8_t V[7]={0x11,0x11,0x11,0x11,0x11,0x0A,0x04};
    static const uint8_t W[7]={0x11,0x11,0x11,0x15,0x15,0x1B,0x11};
    static const uint8_t Y[7]={0x11,0x11,0x0A,0x04,0x04,0x04,0x04};
    static const uint8_t Z[7]={0x1F,0x01,0x02,0x04,0x08,0x10,0x1F};
    static const uint8_t n1[7]={0x04,0x0C,0x04,0x04,0x04,0x04,0x0E};
    static const uint8_t n2[7]={0x0E,0x11,0x01,0x06,0x08,0x10,0x1F};
    static const uint8_t dash[7]={0,0,0,0x0E,0,0,0};
    static const uint8_t amp[7]={0x0C,0x12,0x14,0x08,0x15,0x12,0x0D};
    switch (c) {
        case 'A': return A; case 'B': return B; case 'C': return C; case 'D': return D;
        case 'E': return E; case 'F': return F; case 'G': return G; case 'H': return H;
        case 'I': return I; case 'K': return K; case 'L': return L;
        case 'M': return M; case 'N': return N; case 'O': return O; case 'P': return P;
        case 'R': return R; case 'S': return S; case 'T': return T; case 'U': return U;
        case 'V': return V; case 'W': return W; case 'Y': return Y; case 'Z': return Z;
        case '1': return n1; case '2': return n2; case '-': return dash; case '&': return amp;
        default: return sp;
    }
}

void bakeSign(const std::string& path, const char* title, const char* sub,
              float bgR, float bgG, float bgB, float bdR, float bdG, float bdB, float fgR, float fgG, float fgB) {
    const int S = 512;
    Img im(S, S);
    for (int y = 0; y < S; ++y) {
        float grad = 0.86f + 0.24f * (1.0f - float(y) / S);
        for (int x = 0; x < S; ++x) {
            float wear = 0.94f + 0.08f * tileFbm(float(x)/S, float(y)/S, 8, 3, 77);
            im.set(x, y, bgR * grad * wear, bgG * grad * wear, bgB * grad * wear);
        }
    }
    int b = 26;
    im.fillRect(0, 0, S, b, bdR, bdG, bdB);
    im.fillRect(0, S - b, S, S, bdR, bdG, bdB);
    im.fillRect(0, 0, b, S, bdR, bdG, bdB);
    im.fillRect(S - b, 0, S, S, bdR, bdG, bdB);
    auto drawLine = [&](const char* txt, int cy, int scale, float r, float g, float bl) {
        int len = int(std::strlen(txt));
        int tw = len * 6 * scale - scale;
        int sx = (S - tw) / 2;
        for (int i = 0; i < len; ++i) {
            const uint8_t* rows = glyph5x7(txt[i]);
            for (int ry = 0; ry < 7; ++ry)
                for (int rx = 0; rx < 5; ++rx)
                    if ((rows[ry] >> (4 - rx)) & 1)
                        im.fillRect(sx + i * 6 * scale + rx * scale, cy + ry * scale,
                                    sx + i * 6 * scale + (rx + 1) * scale, cy + (ry + 1) * scale, r, g, bl);
        }
    };
    int l1 = int(std::strlen(title));
    int sc1 = std::max(4, std::min(12, (S - 84) / std::max(1, l1 * 6)));
    drawLine(title, 148, sc1, fgR, fgG, fgB);
    drawLine(sub, 290, 5, bdR, bdG, bdB);
    im.saveIsdt(path);
}

void bakeSky(const std::string& path, float zr, float zg, float zb, float hr, float hg, float hb,
             float sunR, float sunG, float sunB, float cloudLitR, float cloudLitG, float cloudLitB,
             float cloudDarkR, float cloudDarkG, float cloudDarkB, float sunElev, float cloudAmt, bool nightStars) {
    const int W = 1024, H = 512;
    Img im(W, H);
    float sunU = 0.28f;
    float sx = std::cos(sunElev) * std::cos(sunU * kTwoPi);
    float sy = std::sin(sunElev);
    float sz = std::cos(sunElev) * std::sin(sunU * kTwoPi);
    for (int y = 0; y < H; ++y) {
        float v = float(y) / float(H - 1);
        float elev = (0.5f - v) * kPi; // +pi/2 zenith top, -pi/2 nadir bottom
        float ce = std::cos(elev), se = std::sin(elev);
        for (int x = 0; x < W; ++x) {
            float u = float(x) / float(W);
            float az = u * kTwoPi;
            float dx = ce * std::cos(az), dy = se, dz = ce * std::sin(az);
            float h01 = clampf(dy, 0.0f, 1.0f);
            float r = lerpf(hr, zr, std::pow(h01, 0.52f));
            float g = lerpf(hg, zg, std::pow(h01, 0.52f));
            float b = lerpf(hb, zb, std::pow(h01, 0.52f));
            // Below horizon: warm atmospheric ground scatter
            if (dy < 0.0f) {
                float gt = clampf(-dy * 3.0f, 0.0f, 1.0f);
                r = lerpf(hr, hr * 0.35f, gt);
                g = lerpf(hg, hg * 0.32f, gt);
                b = lerpf(hb, hb * 0.36f, gt);
            }
            // Horizon Mie sun glow + sharp solar disc
            float sdot = std::max(0.0f, dx * sx + dy * sy + dz * sz);
            float glow = std::pow(sdot, 16.0f) * 0.65f + std::pow(sdot, 160.0f) * 1.4f;
            float disc = smoothstep(0.9980f, 0.9994f, sdot) * 2.5f;
            r += sunR * (glow + disc); g += sunG * (glow + disc); b += sunB * (glow + disc);

            // Layered Forza-Horizon volumetric fBm clouds
            if (dy > 0.02f) {
                float cu = u * 2.0f;
                float cv = (1.0f / (dy + 0.18f)) * 0.45f;
                float c1 = tileFbm(cu, cv, 4, 5, 101);
                float c2 = tileFbm(cu * 2.0f + 0.2f, cv * 1.7f, 6, 4, 211);
                float density = smoothstep(0.62f - cloudAmt * 0.38f, 0.88f, c1 * 0.68f + c2 * 0.32f);
                density *= smoothstep(0.02f, 0.20f, dy);
                float lightMix = clampf(c2 * 0.8f + sdot * 0.55f, 0.0f, 1.0f);
                float cr = lerpf(cloudDarkR, cloudLitR, lightMix);
                float cg = lerpf(cloudDarkG, cloudLitG, lightMix);
                float cb = lerpf(cloudDarkB, cloudLitB, lightMix);
                r = lerpf(r, cr, density * 0.82f);
                g = lerpf(g, cg, density * 0.82f);
                b = lerpf(b, cb, density * 0.82f);
            }
            // Crisp starry night dome + subtle Milky Way band
            if (nightStars && dy > 0.06f) {
                float mw = std::exp(-std::pow((u - 0.55f + dy * 0.25f) * 6.0f, 2.0f));
                float n = tileFbm(u, v, 8, 4, 509);
                r += mw * n * 0.06f; g += mw * n * 0.08f; b += mw * n * 0.14f;
                if (hashF(x, y, 991) > 0.9965f) {
                    float st = hashF(x, y, 419) * 0.85f + 0.15f;
                    r += st; g += st * 0.96f; b += st * 1.05f;
                }
            }
            im.set(x, y, r, g, b);
        }
    }
    im.saveIsdt(path);
}

int main() {
    const std::string tDir = "/home/antigravity/IndianStreetDrive3D/app/src/main/assets/textures";
    const std::string sDir = "/home/antigravity/IndianStreetDrive3D/app/src/main/assets/sky";
    mkdir("/home/antigravity/IndianStreetDrive3D/app/src/main/assets", 0755);
    mkdir(tDir.c_str(), 0755);
    mkdir(sDir.c_str(), 0755);

    const int S = 1024;
    std::vector<float> hgt(size_t(S) * S);

    std::printf("=== BAKING HORIZON-QUALITY 1K PBR ASSET PACK ===\n");

    // 1. City Asphalt (1024x1024 Albedo + Normal)
    {
        Img im(S, S);
        for (int y = 0; y < S; ++y) {
            float v = float(y) / S;
            for (int x = 0; x < S; ++x) {
                float u = float(x) / S;
                float coarse = tileFbm(u, v, 8, 5, 11);
                float grit = hashF(x, y, 23);
                float cracks = std::fabs(tileFbm(u, v, 6, 4, 37) - 0.5f);
                float crackDark = 1.0f - smoothstep(0.014f, 0.0f, cracks) * 0.45f;
                float wear = std::exp(-std::pow((u - 0.26f) * 9.0f, 2.0f)) + std::exp(-std::pow((u - 0.74f) * 9.0f, 2.0f));
                float base = (0.16f + coarse * 0.11f + grit * 0.07f - wear * 0.035f) * crackDark;
                float r = base, g = base + 0.004f, b = base + 0.012f;
                float hv = base + grit * 0.15f - (1.0f - crackDark) * 0.5f;

                // Crisp weathered white edges & Indian dashed yellow divider
                float paintNoise = 0.86f + 0.22f * tileFbm(u, v, 24, 2, 53);
                if (u < 0.028f || u > 0.972f) {
                    r = 0.88f * paintNoise; g = 0.88f * paintNoise; b = 0.84f * paintNoise; hv += 0.04f;
                } else if (std::fabs(u - 0.50f) < 0.013f && ((y * 3 / S) % 2 == 0)) {
                    r = 0.95f * paintNoise; g = 0.72f * paintNoise; b = 0.12f * paintNoise; hv += 0.04f;
                } else if ((std::fabs(u - 0.26f) < 0.007f || std::fabs(u - 0.74f) < 0.007f) && ((y * 5 / S) % 3 == 0)) {
                    r = 0.82f * paintNoise; g = 0.82f * paintNoise; b = 0.79f * paintNoise;
                }
                im.set(x, y, r, g, b);
                hgt[size_t(y) * S + x] = hv;
            }
        }
        im.saveIsdt(tDir + "/asphalt.isdt");
        heightToNormal(hgt, S, S, 4.5f).saveIsdt(tDir + "/asphalt_nrm.isdt");
    }

    // 2. Racing Circuit Tarmac (fresh rubbered track!)
    {
        Img im(S, S);
        for (int y = 0; y < S; ++y) {
            float v = float(y) / S;
            for (int x = 0; x < S; ++x) {
                float u = float(x) / S;
                float n = tileFbm(u, v, 10, 5, 103);
                float g0 = hashF(x, y, 109);
                float groove = std::exp(-std::pow((u - 0.5f) * 3.8f, 2.0f)) * 0.04f;
                float val = 0.14f + n * 0.08f + g0 * 0.06f - groove;
                float r = val, g = val + 0.003f, b = val + 0.010f;
                if (u < 0.03f || u > 0.97f) { r = 0.92f; g = 0.92f; b = 0.90f; }
                else if (std::fabs(u - 0.5f) < 0.008f && ((y * 4 / S) % 2 == 0)) { r = 0.90f; g = 0.90f; b = 0.88f; }
                im.set(x, y, r, g, b);
                hgt[size_t(y) * S + x] = val + g0 * 0.12f;
            }
        }
        im.saveIsdt(tDir + "/circuit.isdt");
        heightToNormal(hgt, S, S, 3.8f).saveIsdt(tDir + "/circuit_nrm.isdt");
    }

    // 3. Footpath Pavers + Indian Black/Yellow Kerb
    {
        Img im(S, S);
        for (int y = 0; y < S; ++y) {
            float v = float(y) / S;
            for (int x = 0; x < S; ++x) {
                float u = float(x) / S;
                float n = tileFbm(u, v, 12, 4, 151);
                if (u < 0.16f || u > 0.84f) {
                    bool yellow = ((y * 4) / S) % 2 == 0;
                    float w = 0.86f + n * 0.22f;
                    if (yellow) im.set(x, y, 0.94f * w, 0.74f * w, 0.10f * w);
                    else im.set(x, y, 0.14f * w, 0.14f * w, 0.16f * w);
                    hgt[size_t(y) * S + x] = 0.8f + n * 0.1f;
                } else {
                    int gx = int(u * 12.0f), gy = int(v * 20.0f);
                    float fx = (u * 12.0f) - gx + ((gy % 2) * 0.5f);
                    fx -= std::floor(fx);
                    float fy = (v * 20.0f) - gy;
                    bool mortar = (fx < 0.055f || fx > 0.945f || fy < 0.07f || fy > 0.93f);
                    float tint = 0.88f + 0.18f * hashF(gx, gy, 173);
                    float col = (mortar ? 0.36f : 0.62f * tint) + (n - 0.5f) * 0.14f;
                    im.set(x, y, col * 1.03f, col * 0.99f, col * 0.93f);
                    hgt[size_t(y) * S + x] = mortar ? 0.2f : 0.75f + n * 0.15f;
                }
            }
        }
        im.saveIsdt(tDir + "/footpath.isdt");
        heightToNormal(hgt, S, S, 6.0f).saveIsdt(tDir + "/footpath_nrm.isdt");
    }

    // 4. Lush Forza-Horizon Golden Meadow Grass
    {
        Img im(S, S);
        for (int y = 0; y < S; ++y) {
            float v = float(y) / S;
            for (int x = 0; x < S; ++x) {
                float u = float(x) / S;
                float patch = tileFbm(u, v, 6, 5, 223);
                float blades = tileFbm(u * 2.0f, v * 2.0f, 32, 3, 241);
                float gR = lerpf(0.16f, 0.36f, patch) + (blades - 0.5f) * 0.12f;
                float gG = lerpf(0.32f, 0.52f, patch) + (blades - 0.5f) * 0.15f;
                float gB = lerpf(0.10f, 0.18f, patch) + (blades - 0.5f) * 0.06f;
                im.set(x, y, gR, gG, gB);
                hgt[size_t(y) * S + x] = blades * 0.7f + patch * 0.3f;
            }
        }
        im.saveIsdt(tDir + "/grass.isdt");
        heightToNormal(hgt, S, S, 4.2f).saveIsdt(tDir + "/grass_nrm.isdt");
    }

    // 5. Warm Indian Village Terracotta Laterite Earth
    {
        Img im(S, S);
        for (int y = 0; y < S; ++y) {
            float v = float(y) / S;
            for (int x = 0; x < S; ++x) {
                float u = float(x) / S;
                float n = tileFbm(u, v, 8, 5, 307);
                float peb = hashF(x, y, 311);
                float r = 0.52f + n * 0.24f + peb * 0.06f;
                float g = 0.36f + n * 0.18f + peb * 0.05f;
                float b = 0.22f + n * 0.12f + peb * 0.04f;
                im.set(x, y, r, g, b);
                hgt[size_t(y) * S + x] = n * 0.8f + peb * 0.2f;
            }
        }
        im.saveIsdt(tDir + "/dirt.isdt");
        heightToNormal(hgt, S, S, 5.5f).saveIsdt(tDir + "/dirt_nrm.isdt");
    }

    // 6. Modern Reflective Glass Curtain-Wall Skyscraper
    {
        Img im(S, S);
        const int cols = 8, rows = 12;
        for (int y = 0; y < S; ++y) {
            float v = float(y) / S;
            int cy = int(v * rows);
            float fy = (v * rows) - cy;
            for (int x = 0; x < S; ++x) {
                float u = float(x) / S;
                int cx = int(u * cols);
                float fx = (u * cols) - cx;
                bool mullion = (fx < 0.065f || fx > 0.935f || fy < 0.075f || fy > 0.925f);
                if (mullion) {
                    im.set(x, y, 0.14f, 0.17f, 0.22f);
                    hgt[size_t(y) * S + x] = 0.95f;
                } else {
                    float roomSeed = hashF(cx, cy, 401);
                    float grad = 0.66f + 0.34f * fy;
                    float blinds = (fy > 0.62f && roomSeed > 0.45f) ? 0.12f : 0.0f;
                    im.set(x, y, (0.18f + roomSeed * 0.14f + blinds) * grad,
                                 (0.36f + roomSeed * 0.18f + blinds) * grad,
                                 (0.56f + roomSeed * 0.20f + blinds) * grad);
                    hgt[size_t(y) * S + x] = 0.42f + 0.03f * std::sin(u * 25.0f);
                }
            }
        }
        im.saveIsdt(tDir + "/bldg_glass.isdt");
        heightToNormal(hgt, S, S, 7.0f).saveIsdt(tDir + "/bldg_glass_nrm.isdt");
    }

    // 7. Indian Residential Apartment Stucco + Balconies + Louvers
    {
        Img im(S, S);
        const int cols = 5, rows = 6;
        for (int y = 0; y < S; ++y) {
            float v = float(y) / S;
            int cy = int(v * rows);
            float fy = (v * rows) - cy;
            for (int x = 0; x < S; ++x) {
                float u = float(x) / S;
                int cx = int(u * cols);
                float fx = (u * cols) - cx;
                float stucco = tileFbm(u, v, 14, 4, 443);
                bool win = (fx > 0.18f && fx < 0.82f && fy > 0.22f && fy < 0.78f);
                bool rail = (fx > 0.14f && fx < 0.86f && fy > 0.14f && fy < 0.22f);
                if (rail) {
                    im.set(x, y, 0.22f, 0.24f, 0.26f);
                    hgt[size_t(y) * S + x] = 0.9f;
                } else if (win) {
                    float warm = hashF(cx, cy, 461);
                    im.set(x, y, warm > 0.5f ? 0.34f : 0.14f, warm > 0.5f ? 0.32f : 0.19f, warm > 0.5f ? 0.26f : 0.26f);
                    hgt[size_t(y) * S + x] = 0.15f;
                } else {
                    float s = 0.78f + stucco * 0.18f - fy * 0.05f;
                    im.set(x, y, s, s * 0.96f, s * 0.90f);
                    hgt[size_t(y) * S + x] = 0.65f + stucco * 0.15f;
                }
            }
        }
        im.saveIsdt(tDir + "/bldg_res.isdt");
        heightToNormal(hgt, S, S, 5.2f).saveIsdt(tDir + "/bldg_res_nrm.isdt");
    }

    // 8. Market Bazaar Facade + Village Mud-Plaster + Corrugated Steel
    {
        Img mkt(S, S), vil(S, S), ind(S, S);
        std::vector<float> indH(size_t(S) * S);
        for (int y = 0; y < S; ++y) {
            float v = float(y) / S;
            for (int x = 0; x < S; ++x) {
                float u = float(x) / S;
                float n = tileFbm(u, v, 10, 4, 521);
                // Market arches & shutters
                int cx = int(u * 4), cy = int(v * 3);
                float fx = u * 4 - cx, fy = v * 3 - cy;
                bool shutter = (cy == 2 && fx > 0.12f && fx < 0.88f && fy > 0.18f);
                if (shutter) {
                    float rib = 0.5f + 0.5f * std::sin(v * 180.0f);
                    mkt.set(x, y, 0.28f + rib * 0.18f, 0.30f + rib * 0.18f, 0.36f + rib * 0.18f);
                } else if (fx > 0.20f && fx < 0.80f && fy > 0.22f && fy < 0.72f) {
                    mkt.set(x, y, 0.22f, 0.18f, 0.14f);
                } else {
                    float s = 0.76f + n * 0.22f;
                    mkt.set(x, y, s, s * 0.90f, s * 0.74f);
                }
                // Village warm plaster
                float vn = tileFbm(u, v, 6, 5, 577);
                vil.set(x, y, 0.78f + vn * 0.20f, 0.65f + vn * 0.18f, 0.48f + vn * 0.14f);
                // Industrial corrugated metal
                float rib = std::sin(u * 96.0f * kTwoPi);
                float rust = smoothstep(0.66f, 0.92f, tileFbm(u, v, 8, 4, 601));
                float mc = 0.56f + rib * 0.14f + n * 0.10f;
                ind.set(x, y, lerpf(mc, 0.48f, rust * 0.65f), lerpf(mc + 0.02f, 0.24f, rust * 0.65f), lerpf(mc + 0.05f, 0.14f, rust * 0.65f));
                indH[size_t(y) * S + x] = rib * 0.5f + 0.5f;
            }
        }
        mkt.saveIsdt(tDir + "/bldg_market.isdt");
        vil.saveIsdt(tDir + "/bldg_village.isdt");
        ind.saveIsdt(tDir + "/bldg_ind.isdt");
        heightToNormal(indH, S, S, 6.5f).saveIsdt(tDir + "/bldg_ind_nrm.isdt");
    }

    // 9. Brushed Metal & Carbon Fiber Weave / Tire Tread / Stunt Deck / Kerb / Emissive Windows
    {
        Img metal(S, S), em(S, S), tire(S, S), stunt(S, S), kerb(S, S);
        std::vector<float> tireH(size_t(S) * S);
        for (int y = 0; y < S; ++y) {
            float v = float(y) / S;
            float rowStreak = hashF(0, y, 643) * 0.08f;
            for (int x = 0; x < S; ++x) {
                float u = float(x) / S;
                // Brushed aluminum + subtle metallic flake sparkle
                float fl = hashF(x, y, 659);
                float mv = 0.74f + rowStreak + fl * 0.08f;
                metal.set(x, y, mv, mv, mv + 0.02f);

                // Emissive warm/cool skyscraper interior windows
                int ec = 8, er = 12;
                int ex = int(u * ec), ey = int(v * er);
                float efx = u * ec - ex, efy = v * er - ey;
                if (efx > 0.14f && efx < 0.86f && efy > 0.18f && efy < 0.82f && hashF(ex, ey, 709) > 0.54f) {
                    bool cool = (hashF(ex, ey, 733) > 0.65f);
                    float br = 0.65f + 0.35f * hashF(ex, ey, 743);
                    em.set(x, y, cool ? 0.68f * br : 1.0f * br, cool ? 0.84f * br : 0.80f * br, cool ? 1.0f * br : 0.46f * br);
                } else {
                    em.set(x, y, 0, 0, 0);
                }

                // Sports V-groove Tire Tread
                float chevron = std::fmod(std::fabs(u - 0.5f) * 8.0f + v * 12.0f, 1.0f);
                bool groove = (std::fabs(u - 0.5f) < 0.025f) || (std::fabs(u - 0.25f) < 0.02f) || (std::fabs(u - 0.75f) < 0.02f) || (chevron < 0.16f);
                float tv = groove ? 0.06f : 0.16f + hashF(x, y, 761) * 0.04f;
                tire.set(x, y, tv, tv, tv + 0.01f);
                tireH[size_t(y) * S + x] = groove ? 0.1f : 0.85f;

                // Stunt arena diamond-plate & glowing grid
                float gx = std::fmod(u * 8.0f, 1.0f), gy = std::fmod(v * 8.0f, 1.0f);
                bool line = (gx < 0.045f || gy < 0.045f);
                bool chev = (std::fmod((u * 4.0f + std::fabs(v - 0.5f) * 4.0f), 1.0f) < 0.12f);
                if (line) stunt.set(x, y, 0.90f, 0.92f, 0.96f);
                else if (chev) stunt.set(x, y, 0.92f, 0.46f, 0.12f);
                else {
                    float sn = 0.22f + tileFbm(u, v, 16, 3, 797) * 0.10f;
                    stunt.set(x, y, sn, sn + 0.02f, sn + 0.06f);
                }

                // Weathered FIA red/white circuit kerb
                bool red = ((y * 4) / S) % 2 == 0;
                float kn = 0.86f + 0.18f * tileFbm(u, v, 12, 3, 811);
                if (red) kerb.set(x, y, 0.84f * kn, 0.12f * kn, 0.10f * kn);
                else kerb.set(x, y, 0.92f * kn, 0.92f * kn, 0.90f * kn);
            }
        }
        metal.saveIsdt(tDir + "/metal_flake.isdt");
        em.saveIsdt(tDir + "/emissive_win.isdt");
        tire.saveIsdt(tDir + "/tire_tread.isdt");
        heightToNormal(tireH, S, S, 7.0f).saveIsdt(tDir + "/tire_tread_nrm.isdt");
        stunt.saveIsdt(tDir + "/stunt_grid.isdt");
        kerb.saveIsdt(tDir + "/checker_kerb.isdt");
    }

    // 10. 4 High-Resolution Horizon Equirectangular Sky Panoramas (1024x512 x 4 = 8 MB)
    bakeSky(sDir + "/sky_dawn.isdt",   0.18f,0.28f,0.58f,  0.96f,0.58f,0.40f,  1.0f,0.72f,0.42f,  1.0f,0.76f,0.58f, 0.34f,0.28f,0.44f, 0.14f, 0.45f, false);
    bakeSky(sDir + "/sky_noon.isdt",   0.12f,0.38f,0.82f,  0.66f,0.82f,0.96f,  1.0f,0.96f,0.86f,  1.0f,1.0f,1.0f,   0.58f,0.68f,0.82f, 0.78f, 0.40f, false);
    bakeSky(sDir + "/sky_sunset.isdt", 0.16f,0.18f,0.48f,  0.98f,0.48f,0.20f,  1.0f,0.68f,0.28f,  1.0f,0.74f,0.44f, 0.32f,0.20f,0.36f, 0.16f, 0.56f, false);
    bakeSky(sDir + "/sky_night.isdt",  0.02f,0.04f,0.12f,  0.08f,0.13f,0.28f,  0.52f,0.62f,0.88f, 0.18f,0.24f,0.38f, 0.04f,0.06f,0.14f, 0.40f, 0.25f, true);

    // 11. 6 Crisp 512x512 Indian Signage Textures (6 MB)
    bakeSign(tDir + "/sign_chai.isdt",   "CHAI",   "TEA & SNACKS", 0.56f,0.16f,0.06f, 0.98f,0.82f,0.30f, 1.0f,0.96f,0.86f);
    bakeSign(tDir + "/sign_dhaba.isdt",  "DHABA",  "HIGHWAY FOOD", 0.08f,0.34f,0.17f, 0.98f,0.78f,0.22f, 1.0f,0.98f,0.88f);
    bakeSign(tDir + "/sign_mart.isdt",   "MART",   "SUPER BAZAAR", 0.07f,0.22f,0.52f, 0.96f,0.96f,0.98f, 1.0f,0.92f,0.34f);
    bakeSign(tDir + "/sign_sweets.isdt", "SWEETS", "ROYAL MITHAI", 0.66f,0.10f,0.22f, 0.98f,0.82f,0.34f, 1.0f,0.97f,0.88f);
    bakeSign(tDir + "/sign_petrol.isdt", "PETROL", "FUEL & EV",    0.06f,0.24f,0.54f, 0.96f,0.46f,0.10f, 1.0f,1.0f,1.0f);
    bakeSign(tDir + "/plate_hsrp.isdt",  "MH 12",  "ISD 2027",     0.94f,0.94f,0.92f, 0.08f,0.20f,0.56f, 0.08f,0.09f,0.12f);

    std::printf("=== ALL HORIZON ASSETS BAKED SUCCESSFULLY! ===\n");
    return 0;
}
