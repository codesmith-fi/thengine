#pragma once

#include <memory>

namespace thengine {

class Renderer;
class Texture;

// Offscreen color target (SAMPLE + COLOR_TARGET). Public API has zero SDL.
class RenderTarget {
  friend class Renderer;
  friend class PostProcessBloom;

public:
  ~RenderTarget();

  RenderTarget(const RenderTarget &) = delete;
  RenderTarget &operator=(const RenderTarget &) = delete;
  RenderTarget(RenderTarget &&) = delete;
  RenderTarget &operator=(RenderTarget &&) = delete;

  static std::shared_ptr<RenderTarget> create(Renderer &renderer, int width, int height);

  [[nodiscard]] int getWidth() const noexcept;
  [[nodiscard]] int getHeight() const noexcept;
  [[nodiscard]] std::shared_ptr<Texture> getTexture() const noexcept;

private:
  struct Impl;

  explicit RenderTarget(std::unique_ptr<Impl> impl);

  std::unique_ptr<Impl> m_impl;
};

} // namespace thengine
