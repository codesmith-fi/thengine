#pragma once

#include <cstdint>
#include <memory>

namespace thengine {

class Renderer;

/** Screen-space gravity well for the optional lens pass (UV in [0,1]). */
struct GravityLensWell {
  float screenPosX = 0.0f;
  float screenPosY = 0.0f;
  float mass = 0.0f;
  float radius = 0.02f;
};

/**
 * Transient shock ring for the lens pass (screen UV, same space as GravityLensWell).
 * Radius / maxRadius are in UV space after aspect correction inside the shader
 * (match the lens well “soft radius” convention).
 */
struct GravityLensShockwave {
  float screenPosX = 0.0f;
  float screenPosY = 0.0f;
  float radius = 0.0f;
  float intensity = 0.0f;
  float maxRadius = 0.0f;
  float speed = 0.0f;
};

/**
 * Mid-capture raymarched Gargantua black-hole overlay (screen-space).
 * Applied after nebula/starfield into the bloom scene RT so ships drawn
 * afterward sit on top. Missing SPIR-V → applyBlackHolePass() returns false
 * and the caller keeps the VectorBatch celestial fallback.
 *
 * Background snapshot reuses lensRT (so the later multi-body gravity_lens
 * pass cannot run in the same frame while BH is active — CombatLayer
 * disables lens wells for BH sectors).
 */
struct BlackHoleVisualParams {
  /** Black-hole center in screen pixels (same space as WINDOW_WIDTH/HEIGHT). */
  float screenPosX = 0.0f;
  float screenPosY = 0.0f;
  float timeSeconds = 0.0f;
  /** View pitch in radians (~0.22 shows the classic Interstellar warped arc). */
  float cameraPitch = 0.22f;
  float resolutionX = 1280.0f;
  float resolutionY = 720.0f;
  /**
   * Runtime raymarch caps (UBO hdr1.zw). Shader loops use fixed compile-time
   * maxima with early break; HIGH baseline = 12 disk / 20 geodesic.
   */
  float maxDiskSteps = 12.0f;
  float maxGeodesicDisks = 20.0f;
};

/**
 * Mid-capture neutron_star.frag overlay (solo NeutronStar or binary pulsar).
 * Screen-space disk; beamAngle syncs from jet / BinarySystemProfile.
 */
struct NeutronStarVisualParams {
  float resolutionX = 1280.0f;
  float resolutionY = 720.0f;
  float timeSeconds = 0.0f;
  float pulsarScreenX = 0.0f;
  float pulsarScreenY = 0.0f;
  float pulsarRadiusPixels = 40.0f;
  float beamAngle = 0.0f;
  /**
   * TexCoord UV multiplier for neutron_star.frag (body0.w). 0 = shader
   * default 3.6. Larger values shrink core/glow within the same disk so
   * polar jets can keep radiusPixels extent (BinaryPulsarGiant).
   */
  float uvScale = 0.0f;
};

/**
 * Mid-capture magnetar.frag overlay (Magnetar sectors).
 * Screen-space disk; empCharge drives magnetic loop/burst intensity.
 */
struct MagnetarVisualParams {
  float resolutionX = 1280.0f;
  float resolutionY = 720.0f;
  float timeSeconds = 0.0f;
  float empCharge = 0.0f;
  float magnetarScreenX = 0.0f;
  float magnetarScreenY = 0.0f;
  float magnetarRadiusPixels = 40.0f;
  float uvScale = 1.0f;
};

/**
 * Mid-capture BinaryPulsarGiant overlays (screen-space disks = world quads).
 * Giant uses red_giant.frag; pulsar uses neutron_star.frag with beamAngle.
 * Applied after nebula/starfield into the bloom scene RT (alpha blend).
 */
struct BinaryCelestialVisualParams {
  float resolutionX = 1280.0f;
  float resolutionY = 720.0f;
  float timeSeconds = 0.0f;
  /** Giant center in screen pixels; radiusPixels = worldRadius * zoom. */
  float giantScreenX = 0.0f;
  float giantScreenY = 0.0f;
  float giantRadiusPixels = 100.0f;
  /** Pulsar center + visual radius (typically bodyRadius * 4.5 * zoom). */
  float pulsarScreenX = 0.0f;
  float pulsarScreenY = 0.0f;
  float pulsarRadiusPixels = 40.0f;
  /** Synced from BinarySystemProfile::jetAngle. */
  float beamAngle = 0.0f;
  /** Forwarded to NeutronStarVisualParams::uvScale (0 = frag default). */
  float pulsarUvScale = 0.0f;
};

// Bright-pass → separable Gaussian blur → additive composite.
// Optional gravitational lens runs on the full-res scene *before* bright-pass /
// composite: scene → lens distort → bloom chain → swapchain.
// Optional mid-capture Gargantua black-hole pass (nebula/stars → BH → ships).
// Bright-pass also injects procedural stellar corona for gravity wells with
// mass > 0.5 (see bloom_bright.frag / stellar_glow.frag) so soft plasma
// clouds bypass the luminance threshold before blur.
// Scene is captured at full resolution; bright-pass and blur run at 1/4 res
// (GPU texture→texture only — no CPU readback in the chain). begin()/end()
// redirect draws into the offscreen scene target, then bloom to the prior
// target (typically the swapchain). Public API has zero SDL.
//
// API boundary note (Architecture.md §6): The celestial / glitch / implosion
// passes below are frozen legacy APIs kept for existing dependent games. Do not
// add new game-specific fullscreen effects to PostProcessBloom.
class PostProcessBloom {
  friend class Renderer;

public:
  static constexpr int kMaxGravityWells = 8;
  static constexpr int kMaxGravityShockwaves = 8;

  explicit PostProcessBloom(Renderer &renderer);
  ~PostProcessBloom();

  PostProcessBloom(const PostProcessBloom &) = delete;
  PostProcessBloom &operator=(const PostProcessBloom &) = delete;
  PostProcessBloom(PostProcessBloom &&) = delete;
  PostProcessBloom &operator=(PostProcessBloom &&) = delete;

  void setIntensity(float intensity) noexcept;
  void setBlurSpread(float spread) noexcept;
  void setThreshold(float threshold) noexcept;
  void setEnabled(bool enabled) noexcept;
  /**
   * Optional matrix/scanline glitch in bloom_composite (0 = off).
   * SpaceRogue drives this from life-support urgency; other demos leave 0.
   */
  void setMatrixGlitch(float intensity, float timeSeconds,
                       float seed = 0.0f) noexcept;
  /**
   * Radial 2D suck-in / implosion transition in bloom_composite (0 = off,
   * 1 = fully collapsed to screen center with black void + thin CAD border).
   */
  void setRadialImplosion(float progress, float edgeR = 0.35f,
                          float edgeG = 0.86f, float edgeB = 0.96f) noexcept;
  /**
   * Single-pass spiral screen blur + vignette after bloom composite
   * (player death → Game Over). blurAmount 0 = skip pass; fadeAlpha darkens
   * toward the edges while leaving the blurred battlefield readable under UI.
   */
  void setScreenDeathFx(float blurAmount, float fadeAlpha = 0.0f) noexcept;

  /** When true, begin() captures even if bloom itself is disabled. */
  void setGravityLensEnabled(bool enabled) noexcept;
  /**
   * When true, begin() captures so applyBlackHolePass() can snapshot the
   * background even if bloom/lens are off. Release-safe if SPIR-V missing.
   */
  void setBlackHoleEffectEnabled(bool enabled) noexcept;
  /**
   * When true, begin() captures so applyBinaryCelestialPass() can alpha-blend
   * red giant + neutron star overlays even if bloom/lens are off.
   */
  void setBinaryCelestialEffectEnabled(bool enabled) noexcept;
  /**
   * When true, begin() captures so applyNeutronStarPass() can alpha-blend
   * neutron_star.frag for solo NeutronStar sectors even if bloom/lens are off.
   */
  void setNeutronStarEffectEnabled(bool enabled) noexcept;
  void setMagnetarEffectEnabled(bool enabled) noexcept;
  /**
   * Upload up to kMaxGravityWells wells plus optional shockwaves for the lens pass.
   * wellCount <= 0 clears wells; shockwaveCount may still apply rings on a passthrough.
   */
  void setGravityWells(const GravityLensWell *wells, int wellCount,
                       float timeSeconds,
                       const GravityLensShockwave *shockwaves = nullptr,
                       int shockwaveCount = 0) noexcept;

  [[nodiscard]] float getIntensity() const noexcept;
  [[nodiscard]] float getBlurSpread() const noexcept;
  [[nodiscard]] float getThreshold() const noexcept;
  [[nodiscard]] bool isEnabled() const noexcept;
  [[nodiscard]] bool isGravityLensEnabled() const noexcept;
  [[nodiscard]] bool isBlackHoleEffectEnabled() const noexcept;
  [[nodiscard]] bool isBinaryCelestialEffectEnabled() const noexcept;
  [[nodiscard]] bool isNeutronStarEffectEnabled() const noexcept;
  [[nodiscard]] bool isMagnetarEffectEnabled() const noexcept;
  [[nodiscard]] bool hasBlackHolePipeline() const noexcept;
  [[nodiscard]] bool hasBinaryCelestialPipeline() const noexcept;
  [[nodiscard]] bool hasNeutronStarPipeline() const noexcept;
  [[nodiscard]] bool hasMagnetarPipeline() const noexcept;
  [[nodiscard]] int gravityWellCount() const noexcept;

  /** True if begin() will capture (bloom / lens / black-hole / celestial / death FX). */
  [[nodiscard]] bool wantsSceneCapture() const noexcept;
  [[nodiscard]] float screenDeathBlurAmount() const noexcept;
  [[nodiscard]] float screenDeathFadeAlpha() const noexcept;

  // Redirect subsequent draws into the internal scene color target.
  void begin();
  /**
   * Mid-capture: snapshot scene → lensRT, then composite Gargantua BH back
   * into the scene RT. Call after starfield/nebula, before ships.
   * @return true when the GPU pass ran (caller should skip VectorBatch BH).
   */
  [[nodiscard]] bool applyBlackHolePass(const BlackHoleVisualParams &params);
  /**
   * Mid-capture: alpha-blend neutron_star.frag into the scene RT.
   * Used for solo NeutronStar and as the pulsar half of BinaryPulsarGiant.
   * @return true when the GPU pass ran (caller should skip VectorBatch pulsar).
   */
  [[nodiscard]] bool applyNeutronStarPass(const NeutronStarVisualParams &params);
  [[nodiscard]] bool applyMagnetarPass(const MagnetarVisualParams &params);
  /**
   * Mid-capture: alpha-blend red_giant + neutron_star disks into the scene RT.
   * Call after starfield/nebula, before ships (BinaryPulsarGiant sectors).
   * @return true when both GPU passes ran (caller should skip VectorBatch stars).
   */
  [[nodiscard]] bool
  applyBinaryCelestialPass(const BinaryCelestialVisualParams &params);
  // Flush draws, optional lens, bloom stages, composite to prior target.
  void end();

private:
  struct Impl;

  std::unique_ptr<Impl> m_impl;
};

} // namespace thengine
