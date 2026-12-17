#include "thengine/graphics/SpriteEffect.h"
#include "graphics/GpuPimpl.h"
#include "thengine/graphics/Shader.h"
#include "thengine/Renderer.h"
#include <SDL3/SDL_gpu.h>

namespace thengine {

SpriteEffect::SpriteEffect(Renderer& renderer, std::shared_ptr<Shader> vertexShader, std::shared_ptr<Shader> fragmentShader, BlendMode blendMode)
    : m_renderer(renderer)
    , m_vertexShader(std::move(vertexShader))
    , m_fragmentShader(std::move(fragmentShader))
    , m_impl(std::make_unique<Impl>()) {
    if (m_vertexShader && m_fragmentShader) {
        m_renderer.createPipelineForEffect(*this, *m_vertexShader, *m_fragmentShader, blendMode);
    }
}

SpriteEffect::~SpriteEffect() {
    if (m_impl && m_impl->pipeline && m_renderer.m_impl && m_renderer.m_impl->device) {
        SDL_ReleaseGPUGraphicsPipeline(m_renderer.m_impl->device, m_impl->pipeline);
        m_impl->pipeline = nullptr;
    }
}

} // namespace thengine
