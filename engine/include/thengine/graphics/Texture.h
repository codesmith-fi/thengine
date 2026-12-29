#pragma once

#include <cstddef>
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

/** How a texture made by Texture::createFromImage() is sampled on 3D meshes. */
struct ImageTextureOptions {
  bool linearFilter = true;
  bool repeat = true;  // false = clamp to edge
  bool mipmaps = true;
};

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

  /**
   * Decode an image file held in memory (PNG, JPEG...) and upload it once, for
   * example the texture of a glTF model. Returns null if it cannot be decoded.
   * MeshRenderer3D samples it as the options say; textures from the other
   * factories keep the renderer's nearest, clamped sampling there.
   */
  static std::shared_ptr<Texture> createFromImage(Renderer& renderer,
                                                  const std::uint8_t* bytes,
                                                  std::size_t size,
                                                  const ImageTextureOptions& options = {},
                                                  const std::string& name = "image");

private:
  struct Impl;

  static std::shared_ptr<Texture> createFromPixels(Renderer& renderer, const std::uint8_t* pixels,
                                                   int width, int height, const std::string& path,
                                                   bool mipmaps);

  explicit Texture(std::unique_ptr<Impl> impl);

  static std::shared_ptr<Texture> loadFromFile(Renderer& renderer, const std::string& path);

  std::unique_ptr<Impl> m_impl;
};

} // namespace thengine
