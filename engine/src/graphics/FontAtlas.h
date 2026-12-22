#pragma once

#include "stb_truetype.h"

#include <algorithm>
#include <climits>
#include <vector>

namespace thengine::detail {

struct FontAtlas {
    static constexpr int first = 0x20;
    static constexpr int count = 0x180 - first;
    int width;
    int height;
    std::vector<unsigned char> pixels;
    stbtt_packedchar glyphs[count]{};

    FontAtlas(int w, int h) : width(std::max(w, 1024)), height(std::max(h, 1024)) {}

    bool pack(const unsigned char* font, float size) {
        // Bound automatic growth, but respect larger explicit dimensions.
        constexpr int maxAuto = 4096;
        for (;;) {
            // stb stores coordinates in unsigned shorts and the RGBA upload uses int arithmetic.
            if (width > USHRT_MAX || height > USHRT_MAX || width > INT_MAX / 4 / height)
                return false;

            pixels.resize(width * height);
            stbtt_pack_context context;
            if (!stbtt_PackBegin(&context, pixels.data(), width, height, 0, 2, nullptr))
                return false;

            stbtt_pack_range range{size, first, nullptr, count, glyphs, 2, 2};
            const bool packed = stbtt_PackFontRanges(&context, font, 0, &range, 1) != 0;
            stbtt_PackEnd(&context);
            if (packed) return true;

            // Double only the shorter side to avoid quadrupling memory for a small overflow.
            int& side = width <= height ? width : height;
            if (side >= maxAuto) return false;
            side = std::min(side * 2, maxAuto);
        }
    }
};

} // namespace thengine::detail
