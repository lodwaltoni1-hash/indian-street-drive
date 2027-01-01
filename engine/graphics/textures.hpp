#pragma once

#include <GLES3/gl3.h>
#include <cstdint>

namespace isd {

enum class TexId : int {
    WHITE = 0,
    ASPHALT_ROAD,
    ASPHALT_HIGHWAY,
    ASPHALT_PLAIN,
    PAVER_SIDEWALK,
    CURB_STRIPES,
    CONCRETE,
    FACADE_APT_WARM,
    FACADE_APT_BLUE,
    FACADE_GLASS_TOWER,
    FACADE_SHOPFRONT,
    FACADE_EMISSIVE_APT,
    FACADE_EMISSIVE_GLASS,
    FACADE_EMISSIVE_SHOP,
    PETROL_SIGN,
    GRASS_GROUND,
    ROAD_SIGN_BOARD,
    COUNT
};

class TextureLibrary {
public:
    TextureLibrary() = default;
    ~TextureLibrary();

    void generateAll(int baseSize = 512);
    void destroy();

    GLuint get(TexId id) const {
        int i = static_cast<int>(id);
        return (i >= 0 && i < static_cast<int>(TexId::COUNT)) ? ids_[i] : 0;
    }

private:
    GLuint ids_[static_cast<int>(TexId::COUNT)]{};
    GLuint uploadRGBA(int w, int h, const uint8_t* data, bool repeat = true, bool srgbHint = false);
};

} // namespace isd
