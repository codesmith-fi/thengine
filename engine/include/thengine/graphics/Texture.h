#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace thengine {

class Renderer;
class ContentManager;

namespace g3d {
class MeshRenderer3D;
}

class Texture {
  friend class Renderer;
  friend class ContentManager;
  friend class RenderTarget;
  friend class PostProcessBloom;
  friend class FullscreenPass;
  friend class g3d::MeshRenderer3D;

public:
  ~Texture();

  Texture(const Texture &) = delete;
  Texture &operator=(const Texture &) = delete;
  Texture(Texture &&) = delete;
  Texture &operator=(Texture &&) = delete;

  [[nodiscard]] int getWidth() const noexcept;
  [[nodiscard]] int getHeight() const noexcept;
  [[nodiscard]] const std::string &getPath() const noexcept;

  void setLinearFilter(bool enabled) noexcept;
  [[nodiscard]] bool isLinearFiltered() const noexcept;

  static std::shared_ptr<Texture> createRenderTarget(Renderer& renderer, int width, int height);

  /**
   * Upload a CPU RGBA8 atlas once (procedural / generated). Safe for View-layer
   * caching — not for per-frame recreation.
   */
  static std::shared_ptr<Texture> createFromRGBA(Renderer& renderer,
                                                 const std::uint8_t* pixels,
                                                 int width,
                                                 int height,
                                                 const std::string& path = "procedural");

private:
  struct Impl;

  explicit Texture(std::unique_ptr<Impl> impl);

  static std::shared_ptr<Texture> loadFromFile(Renderer& renderer, const std::string& path);

  std::unique_ptr<Impl> m_impl;
};

} // namespace thengine
