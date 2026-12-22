#include "thengine/ContentManager.h"
#include "thengine/graphics/Texture.h"
#include "thengine/graphics/Shader.h"
#include "thengine/Renderer.h"
#include "thengine/DebugLogger.h"
#include "thengine/graphics/SpriteFont.h"
#include "thengine/Sound.h"

#define STB_TRUETYPE_IMPLEMENTATION
#include "graphics/FontAtlas.h"

#include <fstream>
#include <vector>

namespace thengine {

ContentManager::ContentManager(Renderer& renderer)
    : m_renderer(renderer) {
}

template<>
std::shared_ptr<Texture> ContentManager::load<Texture>(const std::string& path) {
    auto it = m_cache.find(path);
    if (it != m_cache.end()) {
        try {
            return std::any_cast<std::shared_ptr<Texture>>(it->second);
        } catch (const std::bad_any_cast& e) {
            LOG_ERROR() << "Failed to cast cached resource for: " << path << " to Texture";
        }
    }

    auto texturePtr = Texture::loadFromFile(m_renderer, path);
    if (!texturePtr) {
        m_cache[path] = std::shared_ptr<Texture>(nullptr);
        return nullptr;
    }

    m_cache[path] = texturePtr;
    m_renderer.registerTexture(path, texturePtr);
    return texturePtr;
}

template<>
std::shared_ptr<Shader> ContentManager::load<Shader>(const std::string& path) {
    auto it = m_cache.find(path);
    if (it != m_cache.end()) {
        try {
            return std::any_cast<std::shared_ptr<Shader>>(it->second);
        } catch (const std::bad_any_cast& e) {
            LOG_ERROR() << "Failed to cast cached resource for: " << path << " to Shader";
        }
    }

    auto shaderPtr = Shader::loadFromFile(m_renderer, path);
    if (!shaderPtr) {
        return nullptr;
    }

    m_cache[path] = shaderPtr;
    return shaderPtr;
}

std::shared_ptr<SpriteFont> ContentManager::loadFont(const std::string& path, float fontSize, int atlasWidth, int atlasHeight) {
    std::string cacheKey = path + ":" + std::to_string(fontSize);
    auto it = m_cache.find(cacheKey);
    if (it != m_cache.end()) {
        try {
            return std::any_cast<std::shared_ptr<SpriteFont>>(it->second);
        } catch (const std::bad_any_cast& e) {
            LOG_ERROR() << "Failed to cast cached resource for: " << cacheKey << " to SpriteFont";
        }
    }

    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file.is_open()) {
        LOG_ERROR() << "Failed to open font file: " << path;
        return nullptr;
    }

    std::streamsize size = file.tellg();
    file.seekg(0, std::ios::beg);

    std::vector<uint8_t> ttfBuffer(size);
    if (!file.read(reinterpret_cast<char*>(ttfBuffer.data()), size)) {
        LOG_ERROR() << "Failed to read font file: " << path;
        return nullptr;
    }
    file.close();

    detail::FontAtlas atlas(atlasWidth, atlasHeight);
    if (!atlas.pack(ttfBuffer.data(), fontSize)) {
        LOG_ERROR() << "Failed to pack font " << path << " at size " << fontSize
                    << " into " << atlas.width << "x" << atlas.height;
        return nullptr;
    }

    const int effW = atlas.width;
    const int effH = atlas.height;
    std::vector<uint8_t> rgbaPixels(static_cast<std::size_t>(effW) * static_cast<std::size_t>(effH) * 4u, 0);
    for (int i = 0; i < effW * effH; ++i) {
        rgbaPixels[i * 4 + 0] = 255;
        rgbaPixels[i * 4 + 1] = 255;
        rgbaPixels[i * 4 + 2] = 255;
        rgbaPixels[i * 4 + 3] = atlas.pixels[i];
    }

    auto texture = Texture::createFromRGBA(
        m_renderer, rgbaPixels.data(), effW, effH, path + "_atlas");
    if (!texture) {
        return nullptr;
    }
    texture->setLinearFilter(true);

    std::unordered_map<uint32_t, GlyphInfo> glyphs;
    for (int i = 0; i < detail::FontAtlas::count; ++i) {
        uint32_t c = static_cast<uint32_t>(detail::FontAtlas::first + i);
        const auto& pc = atlas.glyphs[i];

        GlyphInfo glyph;
        glyph.sourceRect = Rectangle(
            static_cast<float>(pc.x0),
            static_cast<float>(pc.y0),
            static_cast<float>(pc.x1 - pc.x0),
            static_cast<float>(pc.y1 - pc.y0)
        );
        glyph.offsetX = pc.xoff;
        glyph.offsetY = pc.yoff;
        glyph.advanceX = pc.xadvance;

        glyphs[c] = glyph;
    }

    auto fontPtr = std::make_shared<SpriteFont>(texture, fontSize, glyphs);
    m_cache[cacheKey] = fontPtr;
    return fontPtr;
}

template<>
std::shared_ptr<Sound> ContentManager::load<Sound>(const std::string& path) {
    auto it = m_cache.find(path);
    if (it != m_cache.end()) {
        try {
            return std::any_cast<std::shared_ptr<Sound>>(it->second);
        } catch (const std::bad_any_cast& e) {
            LOG_ERROR() << "Failed to cast cached resource for: " << path << " to Sound";
        }
    }

    auto sound = std::make_shared<Sound>();
    if (!sound->load(path)) {
        LOG_ERROR() << "Failed to load Sound from path: " << path;
        m_cache[path] = std::shared_ptr<Sound>(nullptr);
        return nullptr;
    }

    m_cache[path] = sound;
    return sound;
}

} // namespace thengine
