#include "thengine/graphics/RenderTarget.h"
#include "thengine/graphics/Texture.h"
#include "thengine/Renderer.h"
#include "thengine/DebugLogger.h"

namespace thengine {

struct RenderTarget::Impl {
  std::shared_ptr<Texture> texture;
};

RenderTarget::RenderTarget(std::unique_ptr<Impl> impl) : m_impl(std::move(impl)) {}

RenderTarget::~RenderTarget() = default;

std::shared_ptr<RenderTarget> RenderTarget::create(Renderer &renderer, int width, int height) {
  if (width <= 0 || height <= 0) {
    LOG_ERROR() << "RenderTarget::create: invalid size " << width << "x" << height;
    return nullptr;
  }

  auto texture = Texture::createRenderTarget(renderer, width, height);
  if (!texture) {
    return nullptr;
  }

  auto impl = std::make_unique<Impl>();
  impl->texture = std::move(texture);
  return std::shared_ptr<RenderTarget>(new RenderTarget(std::move(impl)));
}

int RenderTarget::getWidth() const noexcept {
  return m_impl && m_impl->texture ? m_impl->texture->getWidth() : 0;
}

int RenderTarget::getHeight() const noexcept {
  return m_impl && m_impl->texture ? m_impl->texture->getHeight() : 0;
}

std::shared_ptr<Texture> RenderTarget::getTexture() const noexcept {
  return m_impl ? m_impl->texture : nullptr;
}

} // namespace thengine
