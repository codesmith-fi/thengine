#pragma once
#include <string>
#include <memory>

namespace thengine {

class Texture;

struct TextureRegion {
    std::string texturePath;
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
    std::shared_ptr<Texture> texture;
};

} // namespace thengine
