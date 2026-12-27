#pragma once

#include "thengine/graphics/LightTypes.h"
#include "thengine/graphics/Vertex.h"
#include "thengine/primitives/Color.h"
#include "thengine/primitives/Vector2.h"
#include "thengine/math/Matrix4.h"

#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace thengine {

class Texture;
class SpriteEffect;
class Shader;
class Game;
class ContentManager;
class RenderTarget;
class PostProcessBloom;
class FullscreenPass;

namespace g3d {
class Mesh3D;
class MeshRenderer3D;
} // namespace g3d

class Renderer {
  friend class Game;
  friend class ContentManager;
  friend class Texture;
  friend class Shader;
  friend class SpriteEffect;
  friend class VectorBatch;
  friend class RenderTarget;
  friend class PostProcessBloom;
  friend class FullscreenPass;
  friend class g3d::Mesh3D;
  friend class g3d::MeshRenderer3D;

public:
  static constexpr size_t NUM_FRAMES = 3;
  static constexpr size_t MAX_VERTICES_PER_FRAME = 600000;
  static constexpr size_t MAX_VERTICES = NUM_FRAMES * MAX_VERTICES_PER_FRAME;

  ~Renderer();

  // Prevent copy/move
  Renderer(const Renderer &) = delete;
  Renderer &operator=(const Renderer &) = delete;
  Renderer(Renderer &&) = delete;
  Renderer &operator=(Renderer &&) = delete;

  bool beginFrame();
  void endFrame();

  /**
   * True when the GPU device exists and at least one draw pipeline was created.
   * If false, the game loop must not run — draws would be no-ops or unsafe.
   */
  [[nodiscard]] bool isGraphicsReady() const noexcept;

  void clear(uint8_t r, uint8_t g, uint8_t b, uint8_t a);
  void fillRect(const Vector2 &pos, const Vector2 &size, const Color &color);

  // Support for SpriteBatch drawing
  void drawBatched(std::shared_ptr<Texture> texture, const Vertex *vertices,
                   size_t vertexCount, std::shared_ptr<SpriteEffect> effect = nullptr,
                   const Matrix4& transformMatrix = Matrix4::identity());

  // Support for VectorBatch drawing (untextured colored verts)
  void drawVectorBatched(const Vertex *vertices, size_t vertexCount,
                         const Matrix4 &transformMatrix = Matrix4::identity());

  void getWindowSizeInPixels(int &width, int &height) const;

  /**
   * Prefer VSYNC when enabled; otherwise IMMEDIATE (or MAILBOX fallback).
   * Waits for GPU idle, then reconfigures the swapchain present mode.
   * Must be called between frames (not while a command buffer is open).
   * Safe no-op if the GPU device / window is unavailable.
   */
  void setVSync(bool enabled);
  [[nodiscard]] bool isVSyncEnabled() const noexcept;

  /**
   * Drop cached swapchain drawable size so UI / bloom read OS pixels until the
   * next successful acquire. Cheap; safe on ordinary resize events.
   */
  void invalidateSwapchainSize();

  /**
   * Call after display-mode changes (fullscreen transitions). Invalidates
   * cached drawable size and re-applies the current present mode so drivers
   * that rebuild the swapchain on exclusive/borderless keep VSync settings.
   */
  void notifySurfaceChanged();

  // Effect registration (required for sprite effects)
  void registerEffect(int id, std::shared_ptr<SpriteEffect> effect);

  // Texture registry for TextureRegion resolution
  void registerTexture(const std::string& path, std::shared_ptr<Texture> texture);
  std::shared_ptr<Texture> getTexture(const std::string& path) const;
  void clearTextures();

  // Set active render target texture. Pass nullptr to restore screen target.
  // The new target is cleared by its first draw. To return to a target whose
  // contents must survive, use pushRenderTarget() / popRenderTarget().
  void setRenderTarget(std::shared_ptr<Texture> texture);

  /** Active render target texture, or nullptr when drawing to the screen. */
  [[nodiscard]] std::shared_ptr<Texture> getRenderTarget() const noexcept;

  /**
   * Save the active target and switch to `texture` (nullptr = screen). Like
   * setRenderTarget(), the new target is cleared by its first draw.
   */
  void pushRenderTarget(std::shared_ptr<Texture> texture);

  /**
   * Return to the target that was active at the matching pushRenderTarget().
   * Its contents are kept: it is not cleared again if it was already drawn to,
   * and its 3D depth is unaffected by what the nested target drew. If it had no
   * 3D pass before the push, a MeshRenderer3D pass with clearDepth = false
   * continues from the nested target's depth instead (same size only).
   * Pushes left open when the frame ends are unwound by endFrame().
   */
  void popRenderTarget();

  // Query pixel dimensions of the active render target or swapchain drawable.
  void getActiveTargetPixelSize(int& outW, int& outH) const noexcept;

  // GPU-to-GPU copy from an offscreen RenderTarget texture into the active color target
  // (e.g., swapchain) outside of any active render pass. Marks the frame as cleared.
  bool copyTextureToActiveColorTarget(const std::shared_ptr<Texture>& src);

  // Flush pending batched draws to the current render target.
  void flush();

  /**
   * Vertices that still fit in this frame's ring slot after the current write
   * cursor and any pending CPU batch. VectorBatch / SpriteBatch use this so a
   * mid-frame flush cannot build a MAX-sized packet against an already-full
   * slot (which previously logged "frame ring slot exhausted").
   */
  [[nodiscard]] size_t remainingVertexCapacity() const noexcept;

private:
  struct Impl;

  // Opaque platform window handle from Game.
  explicit Renderer(void *window);

  // Internal pipeline helper used by SpriteEffect (friend).
  void createPipelineForEffect(SpriteEffect& effect, Shader& vertexShader,
                               Shader& fragmentShader, BlendMode blendMode);

  std::unique_ptr<Impl> m_impl;

  size_t m_vertexOffset = 0;
  size_t m_currentFrameIndex = 0;
  /** True after at least one successful upload into this frame's ring slot. */
  bool m_slotUploadsThisFrame = false;

  struct RenderBatch {
    std::shared_ptr<Texture> texture = nullptr;
    size_t startVertex = 0;
    size_t vertexCount = 0;
    std::shared_ptr<SpriteEffect> effect = nullptr;
    Matrix4 transform{};
    bool isVector = false;

    // Snapshot of lighting properties at the time of draw
    bool hasLighting = false;
    float ambientColor[4] = {};
    float ambientIntensity = 1.0f;
    int activeLightCount = 0;
    PointLight lights[10] = {};
  };

  std::vector<Vertex> m_frameVertices;
  std::vector<RenderBatch> m_frameBatches;

  std::unordered_map<int, std::shared_ptr<SpriteEffect>> m_Effects;
  std::unordered_map<std::string, std::shared_ptr<Texture>> m_loadedTextures;

  float m_clearColor[4] = {0.39f, 0.58f, 0.93f, 1.0f};
  bool m_hasClearedThisFrame = false;

  void initPipeline();
  void cleanupPipeline();
  void renderCurrentBatches();
};

} // namespace thengine
