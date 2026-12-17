#pragma once

#include <memory>
#include "thengine/graphics/LightTypes.h"

namespace thengine {

class Renderer;
class Shader;

class SpriteEffect {
    friend class Renderer;
public:
    SpriteEffect(Renderer& renderer, std::shared_ptr<Shader> vertexShader, std::shared_ptr<Shader> fragmentShader, BlendMode blendMode = BlendMode::Alpha);
    virtual ~SpriteEffect();

protected:
    Renderer& m_renderer;
    std::shared_ptr<Shader> m_vertexShader;
    std::shared_ptr<Shader> m_fragmentShader;

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace thengine
