#pragma once
#include <string>

namespace thengine {

struct TextureRegion {
    std::string texturePath;
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
};

} // namespace thengine
