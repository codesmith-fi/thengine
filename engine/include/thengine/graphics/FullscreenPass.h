#pragma once

#include "thengine/graphics/BlendMode.h"

#include <cstddef>
#include <initializer_list>
#include <memory>
#include <span>

namespace thengine {

class Renderer;
class Shader;
class Texture;

struct FullscreenPassOptions {
  /** How the shader output is written: None (opaque), Alpha, Additive, ... */
  BlendMode blendMode = BlendMode::None;
  /**
   * true: sample every input with linear filtering (suits scaling between
   * resolutions). false: follow each texture's own setLinearFilter() setting.
   */
  bool linearFilter = true;
};

/**
 * Generic post-processing pass: runs a custom fragment shader over the whole
 * active render target (or the screen).
 *
 * Load the fragment shader with the exact resource counts it declares:
 *   auto frag = Shader::loadFromFile(renderer, "assets/shaders/x.frag", 2, 1);
 *   auto pass = FullscreenPass::create(renderer, frag);
 *   pass->draw({sceneTexture, maskTexture}, &params, sizeof(params));
 *
 * Fragment shader interface (GLSL):
 *   layout(location = 0) in vec2 inUV;   // (0,0) = top-left
 *   layout(set = 2, binding = 0..3) uniform sampler2D ...;  // inputs in order
 *   layout(set = 3, binding = 0) uniform Params { ... };    // std140
 *
 * The vertex stage is the engine's assets/shaders/fullscreen.vert. Create
 * passes at load time and keep them: create() builds a GPU pipeline, draw()
 * allocates nothing.
 */
class FullscreenPass {
public:
  static constexpr std::size_t kMaxTextures = 4;
  static constexpr std::size_t kMaxUniformBytes = 4096;

  /**
   * Returns nullptr (and logs why) if the shader is not a fragment shader with
   * 1..kMaxTextures samplers and at most one uniform block, or if the pipeline
   * cannot be created. The renderer must outlive the pass.
   */
  [[nodiscard]] static std::shared_ptr<FullscreenPass>
  create(Renderer &renderer, const std::shared_ptr<Shader> &fragmentShader,
         const FullscreenPassOptions &options = {});

  ~FullscreenPass();

  FullscreenPass(const FullscreenPass &) = delete;
  FullscreenPass &operator=(const FullscreenPass &) = delete;
  FullscreenPass(FullscreenPass &&) = delete;
  FullscreenPass &operator=(FullscreenPass &&) = delete;

  /**
   * Draw into the active render target, covering all of it whatever the input
   * sizes are. Pending 2D batches are flushed first, so submission order holds.
   *
   * The number of textures must match the shader's sampler count. `uniforms`
   * is copied during the call and must follow std140 layout; pass it whenever
   * the shader reads a uniform block.
   *
   * Returns false without drawing if the inputs are invalid, if no frame is
   * open, or if an input is also the active render target (a texture cannot be
   * read and written in the same pass).
   */
  bool draw(std::span<const std::shared_ptr<Texture>> textures,
            const void *uniforms = nullptr, std::size_t uniformSize = 0);
  bool draw(std::initializer_list<std::shared_ptr<Texture>> textures,
            const void *uniforms = nullptr, std::size_t uniformSize = 0);

private:
  struct Impl;

  explicit FullscreenPass(std::unique_ptr<Impl> impl);

  std::unique_ptr<Impl> m_impl;
};

} // namespace thengine
