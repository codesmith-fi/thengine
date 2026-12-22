#include "../src/graphics/FontAtlas.h"

#include <cstdio>
#include <fstream>
#include <iterator>

using thengine::detail::FontAtlas;

int main(int argc, char** argv) {
    if (argc != 2) return 1;
    std::ifstream file(argv[1], std::ios::binary);
    std::vector<unsigned char> font(std::istreambuf_iterator<char>{file}, {});
    if (font.empty()) return 1;

    for (int size : {18, 24, 64, 88, 92, 96, 100, 104, 108, 128, 192}) {
        FontAtlas atlas(512, 512);
        if (!atlas.pack(font.data(), static_cast<float>(size))) return 1;
        std::printf("%d px -> %d x %d\n", size, atlas.width, atlas.height);
        if (size <= 88 && (atlas.width != 1024 || atlas.height != 1024)) return 1;
        if (size >= 92 && atlas.width == 1024 && atlas.height == 1024) return 1;
        for (const auto& glyph : atlas.glyphs) {
            if (glyph.x1 > atlas.width || glyph.y1 > atlas.height) return 1;
        }
        for (int cp : {'A', 'W', '9', '?'}) {
            if (atlas.glyphs[cp - FontAtlas::first].xadvance <= 0) return 1;
        }
        for (int cp : {0xC4, 0xF6, 0x17D, 0x17F}) {
            const auto& g = atlas.glyphs[cp - FontAtlas::first];
            if (g.x0 >= g.x1 || g.y0 >= g.y1 || g.xadvance <= 0) return 1;
        }
    }
    FontAtlas custom(1024, 2048);
    if (!custom.pack(font.data(), 96) || custom.width != 1024 || custom.height != 2048) return 1;
    FontAtlas invalid(INT_MAX, 1024);
    return invalid.pack(font.data(), 24) ? 1 : 0;
}
