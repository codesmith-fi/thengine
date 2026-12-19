#include "thengine/graphics/PostProcessBloom.h"
#include "graphics/GpuPimpl.h"
#include "thengine/DebugLogger.h"
#include "thengine/graphics/LightTypes.h"
#include "thengine/graphics/RenderTarget.h"
#include "thengine/graphics/Texture.h"

#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_gpu.h>

#include <algorithm>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

namespace thengine {
namespace {

std::vector<uint8_t> readBinaryFile(const std::string &path) {
  std::ifstream file(path, std::ios::binary | std::ios::ate);
  if (!file.is_open()) {
    return {};
  }
  std::streamsize size = file.tellg();
  file.seekg(0, std::ios::beg);
  std::vector<uint8_t> buffer(static_cast<size_t>(size));
  file.read(reinterpret_cast<char *>(buffer.data()), size);
  return buffer;
}

std::vector<uint8_t> readBloomShaderBinary(const std::string &relativePath,
                                           std::string &resolvedPathOut) {
  resolvedPathOut = relativePath;
  std::vector<uint8_t> code = readBinaryFile(relativePath);
  if (!code.empty()) {
    return code;
  }
  if (const char *base = SDL_GetBasePath()) {
    resolvedPathOut = std::string(base) + relativePath;
    code = readBinaryFile(resolvedPathOut);
  }
  return code;
}

SDL_GPUShader *loadBloomShader(SDL_GPUDevice *device, const std::string &basePath,
                               SDL_GPUShaderStage stage, uint32_t numSamplers,
                               uint32_t numUniformBuffers) {
  SDL_GPUShaderFormat supportedFormats = SDL_GetGPUShaderFormats(device);
  std::string path = basePath;
  SDL_GPUShaderFormat format = SDL_GPU_SHADERFORMAT_INVALID;

  if (supportedFormats & SDL_GPU_SHADERFORMAT_SPIRV) {
    path += ".spv";
    format = SDL_GPU_SHADERFORMAT_SPIRV;
  } else if (supportedFormats & SDL_GPU_SHADERFORMAT_DXIL) {
    path += ".dxil";
    format = SDL_GPU_SHADERFORMAT_DXIL;
  } else if (supportedFormats & SDL_GPU_SHADERFORMAT_MSL) {
    path += ".msl";
    format = SDL_GPU_SHADERFORMAT_MSL;
  } else {
    return nullptr;
  }

  std::string resolvedPath;
  std::vector<uint8_t> code = readBloomShaderBinary(path, resolvedPath);
  if (code.empty()) {
    LOG_ERROR() << "Failed to read bloom shader: " << path
                << " (tried cwd and SDL_GetBasePath)";
    return nullptr;
  }
  path = resolvedPath;

  SDL_GPUShaderCreateInfo info = {};
  info.code = code.data();
  info.code_size = code.size();
  info.entrypoint = "main";
  info.format = format;
  info.stage = stage;
  info.num_samplers = numSamplers;
  info.num_uniform_buffers = numUniformBuffers;
  SDL_GPUShader *shader = SDL_CreateGPUShader(device, &info);
  if (!shader) {
    LOG_ERROR() << "SDL_CreateGPUShader failed for " << path << ": "
                << SDL_GetError() << " (samplers=" << numSamplers
                << ", ubos=" << numUniformBuffers << ", bytes=" << code.size()
                << ")";
  }
  return shader;
}

// std140-friendly layout matching gravity_lens.frag LensParams.
struct LensUniforms {
  float hdr0[4]; // resolution.xy, time, gravitySourceCount
  float hdr1[4]; // shockwaveCount (+ unused)
  float gravitySources[PostProcessBloom::kMaxGravityWells][4];
  float shockA[PostProcessBloom::kMaxGravityShockwaves][4]; // xy, radius, intensity
  float shockB[PostProcessBloom::kMaxGravityShockwaves][4];   // maxRadius, speed, pad
};

// std140-friendly layout matching black_hole_gargantua.frag BlackHoleParams.
struct BlackHoleUniforms {
  float hdr0[4]; // resolution.xy, time, cameraPitch
  float hdr1[4]; // blackHoleScreenPos.xy, maxDiskSteps, maxGeodesicDisks
};

// std140-friendly layout matching red_giant.frag / neutron_star.frag.
struct BinaryCelestialUniforms {
  float hdr0[4];  // resolution.xy, time, beamAngle (0 for giant)
  float body0[4]; // screenPos.xy, radiusPixels, uvScale (0 = frag default 3.6)
};

} // namespace

struct PostProcessBloom::Impl {
  Renderer *renderer = nullptr;

  float intensity = 1.25f;
  float blurSpread = 1.6f;
  float threshold = 0.08f;
  float glitchIntensity = 0.0f;
  float glitchTime = 0.0f;
  float glitchSeed = 0.0f;
  float radialImplosion = 0.0f;
  float radialEdgeR = 0.35f;
  float radialEdgeG = 0.86f;
  float radialEdgeB = 0.96f;
  float screenDeathBlur = 0.0f;
  float screenDeathFade = 0.0f;
  SDL_GPUTexture *priorRenderTarget = nullptr;
  uint32_t priorTargetWidth = 0;
  uint32_t priorTargetHeight = 0;
  bool enabled = true;
  bool gravityLensEnabled = false;
  bool blackHoleEffectEnabled = false;
  bool binaryCelestialEffectEnabled = false;
  bool neutronStarEffectEnabled = false;
  bool magnetarEffectEnabled = false;
  bool capturing = false;
  /** True after a successful mid-capture BH pass this begin()/end() cycle. */
  bool blackHoleAppliedThisFrame = false;
  /** True after a successful binary celestial mid-pass this cycle. */
  bool binaryCelestialAppliedThisFrame = false;
  /** True after a successful neutron_star mid-pass this cycle (solo or binary). */
  bool neutronStarAppliedThisFrame = false;
  bool magnetarAppliedThisFrame = false;

  GravityLensWell wells[kMaxGravityWells] = {};
  int wellCount = 0;
  GravityLensShockwave shockwaves[kMaxGravityShockwaves] = {};
  int shockwaveCount = 0;
  float lensTime = 0.0f;

  int sceneW = 0;
  int sceneH = 0;
  int blurW = 0;
  int blurH = 0;

  std::shared_ptr<RenderTarget> sceneRT;
  std::shared_ptr<RenderTarget> lensRT;
  std::shared_ptr<RenderTarget> brightRT;
  std::shared_ptr<RenderTarget> blurA;
  std::shared_ptr<RenderTarget> blurB;

  SDL_GPUGraphicsPipeline *brightPipeline = nullptr;
  SDL_GPUGraphicsPipeline *blurPipeline = nullptr;
  SDL_GPUGraphicsPipeline *compositePipeline = nullptr;
  SDL_GPUGraphicsPipeline *screenBlurPipeline = nullptr;
  SDL_GPUGraphicsPipeline *lensPipeline = nullptr;
  SDL_GPUGraphicsPipeline *blackHolePipeline = nullptr;
  SDL_GPUGraphicsPipeline *redGiantPipeline = nullptr;
  SDL_GPUGraphicsPipeline *neutronStarPipeline = nullptr;
  SDL_GPUGraphicsPipeline *magnetarPipeline = nullptr;

  bool initPipelines();
  void releasePipelines();
  bool ensureTargets(int width, int height);
  void fullscreenPass(SDL_GPUTexture *dest, int destW, int destH,
                      SDL_GPUGraphicsPipeline *pipeline,
                      SDL_GPUTexture *src0, SDL_GPUTexture *src1,
                      const void *fragUniforms, uint32_t fragUniformSize,
                      bool clearDest, bool bindSamplers = true);
};

bool PostProcessBloom::Impl::initPipelines() {
  if (!renderer || !renderer->m_impl || !renderer->m_impl->device) {
    return false;
  }
  SDL_GPUDevice *device = renderer->m_impl->device;

  SDL_GPUShader *vert =
      loadBloomShader(device, "assets/shaders/fullscreen.vert",
                      SDL_GPU_SHADERSTAGE_VERTEX, 0, 0);
  SDL_GPUShader *brightFrag =
      loadBloomShader(device, "assets/shaders/bloom_bright.frag",
                      SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 1);
  SDL_GPUShader *blurFrag =
      loadBloomShader(device, "assets/shaders/bloom_blur.frag",
                      SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 1);
  SDL_GPUShader *compFrag =
      loadBloomShader(device, "assets/shaders/bloom_composite.frag",
                      SDL_GPU_SHADERSTAGE_FRAGMENT, 2, 1);
  // Death blur is optional: missing SPIR-V skips the post-composite pass.
  SDL_GPUShader *screenBlurVert =
      loadBloomShader(device, "assets/shaders/screen_blur.vert",
                      SDL_GPU_SHADERSTAGE_VERTEX, 0, 0);
  SDL_GPUShader *screenBlurFrag =
      loadBloomShader(device, "assets/shaders/screen_blur.frag",
                      SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 1);
  // Lens / black-hole are optional: missing SPIR-V disables the effect but
  // keeps bloom.
  SDL_GPUShader *lensFrag =
      loadBloomShader(device, "assets/shaders/gravity_lens.frag",
                      SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 1);
  SDL_GPUShader *blackHoleFrag =
      loadBloomShader(device, "assets/shaders/black_hole_gargantua.frag",
                      SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 1);
  // Binary celestial overlays: no samplers (procedural + transparent bg).
  SDL_GPUShader *redGiantFrag =
      loadBloomShader(device, "assets/shaders/red_giant.frag",
                      SDL_GPU_SHADERSTAGE_FRAGMENT, 0, 1);
  SDL_GPUShader *neutronStarFrag =
      loadBloomShader(device, "assets/shaders/neutron_star.frag",
                      SDL_GPU_SHADERSTAGE_FRAGMENT, 0, 1);
  SDL_GPUShader *magnetarFrag =
      loadBloomShader(device, "assets/shaders/magnetar.frag",
                      SDL_GPU_SHADERSTAGE_FRAGMENT, 0, 1);

  if (!vert || !brightFrag || !blurFrag || !compFrag) {
    LOG_ERROR() << "PostProcessBloom: failed to load one or more core shaders";
    if (vert) SDL_ReleaseGPUShader(device, vert);
    if (brightFrag) SDL_ReleaseGPUShader(device, brightFrag);
    if (blurFrag) SDL_ReleaseGPUShader(device, blurFrag);
    if (compFrag) SDL_ReleaseGPUShader(device, compFrag);
    if (screenBlurVert) SDL_ReleaseGPUShader(device, screenBlurVert);
    if (screenBlurFrag) SDL_ReleaseGPUShader(device, screenBlurFrag);
    if (lensFrag) SDL_ReleaseGPUShader(device, lensFrag);
    if (blackHoleFrag) SDL_ReleaseGPUShader(device, blackHoleFrag);
    if (redGiantFrag) SDL_ReleaseGPUShader(device, redGiantFrag);
    if (neutronStarFrag) SDL_ReleaseGPUShader(device, neutronStarFrag);
    if (magnetarFrag) SDL_ReleaseGPUShader(device, magnetarFrag);
    return false;
  }

  brightPipeline =
      renderer->m_impl->createFullscreenPipeline(vert, brightFrag, BlendMode::None);
  blurPipeline =
      renderer->m_impl->createFullscreenPipeline(vert, blurFrag, BlendMode::None);
  compositePipeline =
      renderer->m_impl->createFullscreenPipeline(vert, compFrag, BlendMode::None);
  if (screenBlurVert && screenBlurFrag) {
    screenBlurPipeline = renderer->m_impl->createFullscreenPipeline(
        screenBlurVert, screenBlurFrag, BlendMode::None);
  } else if (screenBlurFrag) {
    // Fallback: reuse shared fullscreen triangle vert.
    screenBlurPipeline = renderer->m_impl->createFullscreenPipeline(
        vert, screenBlurFrag, BlendMode::None);
  }
  if (lensFrag) {
    lensPipeline =
        renderer->m_impl->createFullscreenPipeline(vert, lensFrag, BlendMode::None);
  }
  if (blackHoleFrag) {
    blackHolePipeline = renderer->m_impl->createFullscreenPipeline(
        vert, blackHoleFrag, BlendMode::None);
  }
  if (redGiantFrag) {
    redGiantPipeline = renderer->m_impl->createFullscreenPipeline(
        vert, redGiantFrag, BlendMode::Alpha);
    if (!redGiantPipeline) {
      LOG_ERROR() << "PostProcessBloom: red_giant.frag pipeline create failed "
                     "(SRC_ALPHA blend)";
    }
  } else {
    LOG_ERROR() << "PostProcessBloom: red_giant.frag.spv missing or invalid — "
                   "BinaryPulsarGiant giant will fall back to VectorBatch";
  }
  if (neutronStarFrag) {
    neutronStarPipeline = renderer->m_impl->createFullscreenPipeline(
        vert, neutronStarFrag, BlendMode::Alpha);
    if (!neutronStarPipeline) {
      LOG_ERROR() << "PostProcessBloom: neutron_star.frag pipeline create "
                     "failed (SRC_ALPHA blend)";
    }
  } else {
    LOG_ERROR() << "PostProcessBloom: neutron_star.frag.spv missing or invalid "
                   "— BinaryPulsarGiant pulsar will fall back to VectorBatch";
  }
  if (magnetarFrag) {
    magnetarPipeline = renderer->m_impl->createFullscreenPipeline(
        vert, magnetarFrag, BlendMode::Alpha);
    if (!magnetarPipeline) {
      LOG_ERROR() << "PostProcessBloom: magnetar.frag pipeline create failed "
                     "(SRC_ALPHA blend)";
    }
  } else {
    LOG_WARN() << "PostProcessBloom: magnetar.frag.spv missing or invalid — "
                  "Magnetar will fall back to VectorBatch";
  }

  SDL_ReleaseGPUShader(device, vert);
  SDL_ReleaseGPUShader(device, brightFrag);
  SDL_ReleaseGPUShader(device, blurFrag);
  SDL_ReleaseGPUShader(device, compFrag);
  if (screenBlurVert) {
    SDL_ReleaseGPUShader(device, screenBlurVert);
  }
  if (screenBlurFrag) {
    SDL_ReleaseGPUShader(device, screenBlurFrag);
  }
  if (lensFrag) {
    SDL_ReleaseGPUShader(device, lensFrag);
  }
  if (blackHoleFrag) {
    SDL_ReleaseGPUShader(device, blackHoleFrag);
  }
  if (redGiantFrag) {
    SDL_ReleaseGPUShader(device, redGiantFrag);
  }
  if (neutronStarFrag) {
    SDL_ReleaseGPUShader(device, neutronStarFrag);
  }
  if (magnetarFrag) {
    SDL_ReleaseGPUShader(device, magnetarFrag);
  }

  if (!brightPipeline || !blurPipeline || !compositePipeline) {
    releasePipelines();
    return false;
  }

  if (lensPipeline && blackHolePipeline) {
    LOG_INFO() << "PostProcessBloom pipelines ready (gravity lens + black hole)";
  } else if (lensPipeline) {
    LOG_INFO() << "PostProcessBloom pipelines ready (with gravity lens)";
  } else if (blackHolePipeline) {
    LOG_INFO() << "PostProcessBloom pipelines ready (with black hole)";
  } else {
    LOG_INFO() << "PostProcessBloom pipelines ready (lens/BH unavailable)";
  }
  if (redGiantPipeline && neutronStarPipeline) {
    LOG_INFO() << "PostProcessBloom binary celestial pipelines ready "
                  "(red_giant + neutron_star, alpha blend)";
  } else {
    LOG_WARN() << "PostProcessBloom binary celestial pipelines UNAVAILABLE "
                  "(redGiant=" << (redGiantPipeline != nullptr)
               << " neutronStar=" << (neutronStarPipeline != nullptr) << ")";
  }
  return true;
}

void PostProcessBloom::Impl::releasePipelines() {
  if (!renderer || !renderer->m_impl || !renderer->m_impl->device) {
    brightPipeline = blurPipeline = compositePipeline = screenBlurPipeline =
        lensPipeline = blackHolePipeline = redGiantPipeline =
            neutronStarPipeline = magnetarPipeline = nullptr;
    return;
  }
  SDL_GPUDevice *device = renderer->m_impl->device;
  if (brightPipeline) {
    SDL_ReleaseGPUGraphicsPipeline(device, brightPipeline);
    brightPipeline = nullptr;
  }
  if (blurPipeline) {
    SDL_ReleaseGPUGraphicsPipeline(device, blurPipeline);
    blurPipeline = nullptr;
  }
  if (compositePipeline) {
    SDL_ReleaseGPUGraphicsPipeline(device, compositePipeline);
    compositePipeline = nullptr;
  }
  if (screenBlurPipeline) {
    SDL_ReleaseGPUGraphicsPipeline(device, screenBlurPipeline);
    screenBlurPipeline = nullptr;
  }
  if (lensPipeline) {
    SDL_ReleaseGPUGraphicsPipeline(device, lensPipeline);
    lensPipeline = nullptr;
  }
  if (blackHolePipeline) {
    SDL_ReleaseGPUGraphicsPipeline(device, blackHolePipeline);
    blackHolePipeline = nullptr;
  }
  if (redGiantPipeline) {
    SDL_ReleaseGPUGraphicsPipeline(device, redGiantPipeline);
    redGiantPipeline = nullptr;
  }
  if (neutronStarPipeline) {
    SDL_ReleaseGPUGraphicsPipeline(device, neutronStarPipeline);
    neutronStarPipeline = nullptr;
  }
  if (magnetarPipeline) {
    SDL_ReleaseGPUGraphicsPipeline(device, magnetarPipeline);
    magnetarPipeline = nullptr;
  }
}

bool PostProcessBloom::Impl::ensureTargets(int width, int height) {
  if (width <= 0 || height <= 0) {
    return false;
  }

  // Bright-pass + separable blur run at 1/4 native resolution.
  // Chose quarter over half: ~4× less fillrate on the blur chain, and the
  // coarser texels naturally widen/soften neon glow. Scene capture stays
  // full-res so vector edges remain sharp at composite. Half-res looked
  // tighter but cost more; quarter still reads as intentional CRT/neon haze
  // rather than mush for thin bright lines.
  constexpr int kBloomDownscale = 4;
  const int bloomW = std::max(1, width / kBloomDownscale);
  const int bloomH = std::max(1, height / kBloomDownscale);

  if (sceneRT && sceneW == width && sceneH == height &&
      blurA && blurW == bloomW && blurH == bloomH && lensRT) {
    return true;
  }

  sceneRT = RenderTarget::create(*renderer, width, height);
  lensRT = RenderTarget::create(*renderer, width, height);
  brightRT = RenderTarget::create(*renderer, bloomW, bloomH);
  blurA = RenderTarget::create(*renderer, bloomW, bloomH);
  blurB = RenderTarget::create(*renderer, bloomW, bloomH);

  if (!sceneRT || !lensRT || !brightRT || !blurA || !blurB) {
    LOG_ERROR() << "PostProcessBloom: failed to create render targets";
    sceneRT.reset();
    lensRT.reset();
    brightRT.reset();
    blurA.reset();
    blurB.reset();
    sceneW = sceneH = blurW = blurH = 0;
    return false;
  }

  sceneW = width;
  sceneH = height;
  blurW = bloomW;
  blurH = bloomH;
  LOG_INFO() << "PostProcessBloom targets: scene " << sceneW << "x" << sceneH
             << ", bloom chain " << blurW << "x" << blurH << " (1/"
             << kBloomDownscale << " res)";
  return true;
}

void PostProcessBloom::Impl::fullscreenPass(SDL_GPUTexture *dest, int destW, int destH,
                                            SDL_GPUGraphicsPipeline *pipeline,
                                            SDL_GPUTexture *src0, SDL_GPUTexture *src1,
                                            const void *fragUniforms, uint32_t fragUniformSize,
                                            bool clearDest, bool bindSamplers) {
  Renderer::Impl *ri = renderer->m_impl.get();
  if (!ri || !ri->cmdBuf || !dest || !pipeline) {
    return;
  }
  if (bindSamplers && !src0) {
    return;
  }

  if (ri->renderPass) {
    SDL_EndGPURenderPass(ri->renderPass);
    ri->renderPass = nullptr;
  }

  SDL_GPUColorTargetInfo colorTarget = {};
  colorTarget.texture = dest;
  colorTarget.clear_color = {0.0f, 0.0f, 0.0f, 1.0f};
  colorTarget.load_op = clearDest ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_LOAD;
  colorTarget.store_op = SDL_GPU_STOREOP_STORE;

  SDL_GPURenderPass *pass = SDL_BeginGPURenderPass(ri->cmdBuf, &colorTarget, 1, nullptr);
  if (!pass) {
    return;
  }

  SDL_GPUViewport viewport = {0.0f, 0.0f, static_cast<float>(destW),
                              static_cast<float>(destH), 0.0f, 1.0f};
  SDL_SetGPUViewport(pass, &viewport);
  SDL_BindGPUGraphicsPipeline(pass, pipeline);

  if (bindSamplers) {
    SDL_GPUSampler *sampler = ri->linearSampler ? ri->linearSampler : ri->sampler;
    SDL_GPUTextureSamplerBinding bindings[2] = {};
    bindings[0].texture = src0;
    bindings[0].sampler = sampler;
    uint32_t numSamplers = 1;
    if (src1) {
      bindings[1].texture = src1;
      bindings[1].sampler = sampler;
      numSamplers = 2;
    }
    SDL_BindGPUFragmentSamplers(pass, 0, bindings, numSamplers);
  }

  if (fragUniforms && fragUniformSize > 0) {
    SDL_PushGPUFragmentUniformData(ri->cmdBuf, 0, fragUniforms, fragUniformSize);
  }

  SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
  SDL_EndGPURenderPass(pass);
}

PostProcessBloom::PostProcessBloom(Renderer &renderer)
    : m_impl(std::make_unique<Impl>()) {
  m_impl->renderer = &renderer;
  if (!m_impl->initPipelines()) {
    LOG_ERROR() << "PostProcessBloom: pipeline init failed — bloom disabled";
    m_impl->enabled = false;
  }
}

PostProcessBloom::~PostProcessBloom() {
  if (m_impl) {
    m_impl->releasePipelines();
  }
}

void PostProcessBloom::setIntensity(float intensity) noexcept {
  m_impl->intensity = std::max(0.0f, intensity);
}

void PostProcessBloom::setBlurSpread(float spread) noexcept {
  m_impl->blurSpread = std::max(0.0f, spread);
}

void PostProcessBloom::setThreshold(float threshold) noexcept {
  m_impl->threshold = std::max(0.0f, threshold);
}

void PostProcessBloom::setEnabled(bool enabled) noexcept {
  m_impl->enabled = enabled;
}

void PostProcessBloom::setMatrixGlitch(float intensity, float timeSeconds,
                                       float seed) noexcept {
  m_impl->glitchIntensity = std::clamp(intensity, 0.0f, 1.0f);
  m_impl->glitchTime = timeSeconds;
  m_impl->glitchSeed = seed;
}

void PostProcessBloom::setRadialImplosion(float progress, float edgeR,
                                          float edgeG, float edgeB) noexcept {
  m_impl->radialImplosion = std::clamp(progress, 0.0f, 1.0f);
  m_impl->radialEdgeR = edgeR;
  m_impl->radialEdgeG = edgeG;
  m_impl->radialEdgeB = edgeB;
}

void PostProcessBloom::setScreenDeathFx(float blurAmount,
                                        float fadeAlpha) noexcept {
  m_impl->screenDeathBlur = std::clamp(blurAmount, 0.0f, 1.0f);
  m_impl->screenDeathFade = std::clamp(fadeAlpha, 0.0f, 1.0f);
}

void PostProcessBloom::setGravityLensEnabled(bool enabled) noexcept {
  m_impl->gravityLensEnabled = enabled;
}

void PostProcessBloom::setBlackHoleEffectEnabled(bool enabled) noexcept {
  m_impl->blackHoleEffectEnabled = enabled;
}

void PostProcessBloom::setBinaryCelestialEffectEnabled(bool enabled) noexcept {
  m_impl->binaryCelestialEffectEnabled = enabled;
}

void PostProcessBloom::setNeutronStarEffectEnabled(bool enabled) noexcept {
  m_impl->neutronStarEffectEnabled = enabled;
}

void PostProcessBloom::setMagnetarEffectEnabled(bool enabled) noexcept {
  m_impl->magnetarEffectEnabled = enabled;
}

void PostProcessBloom::setGravityWells(const GravityLensWell *wells, int wellCount,
                                       float timeSeconds,
                                       const GravityLensShockwave *shockwaves,
                                       int shockwaveCount) noexcept {
  m_impl->lensTime = timeSeconds;
  if (!wells || wellCount <= 0) {
    m_impl->wellCount = 0;
  } else {
    m_impl->wellCount = std::clamp(wellCount, 0, kMaxGravityWells);
    for (int i = 0; i < m_impl->wellCount; ++i) {
      m_impl->wells[i] = wells[i];
    }
  }

  if (!shockwaves || shockwaveCount <= 0) {
    m_impl->shockwaveCount = 0;
  } else {
    m_impl->shockwaveCount = std::clamp(shockwaveCount, 0, kMaxGravityShockwaves);
    for (int i = 0; i < m_impl->shockwaveCount; ++i) {
      m_impl->shockwaves[i] = shockwaves[i];
    }
  }
}

float PostProcessBloom::getIntensity() const noexcept { return m_impl->intensity; }
float PostProcessBloom::getBlurSpread() const noexcept { return m_impl->blurSpread; }
float PostProcessBloom::getThreshold() const noexcept { return m_impl->threshold; }
bool PostProcessBloom::isEnabled() const noexcept { return m_impl->enabled; }
bool PostProcessBloom::isGravityLensEnabled() const noexcept {
  return m_impl->gravityLensEnabled;
}
bool PostProcessBloom::isBlackHoleEffectEnabled() const noexcept {
  return m_impl->blackHoleEffectEnabled;
}
bool PostProcessBloom::isBinaryCelestialEffectEnabled() const noexcept {
  return m_impl->binaryCelestialEffectEnabled;
}
bool PostProcessBloom::isNeutronStarEffectEnabled() const noexcept {
  return m_impl->neutronStarEffectEnabled;
}
bool PostProcessBloom::isMagnetarEffectEnabled() const noexcept {
  return m_impl->magnetarEffectEnabled;
}
bool PostProcessBloom::hasBlackHolePipeline() const noexcept {
  return m_impl && m_impl->blackHolePipeline != nullptr;
}
bool PostProcessBloom::hasBinaryCelestialPipeline() const noexcept {
  return m_impl && m_impl->redGiantPipeline != nullptr &&
         m_impl->neutronStarPipeline != nullptr;
}
bool PostProcessBloom::hasNeutronStarPipeline() const noexcept {
  return m_impl && m_impl->neutronStarPipeline != nullptr;
}
bool PostProcessBloom::hasMagnetarPipeline() const noexcept {
  return m_impl && m_impl->magnetarPipeline != nullptr;
}
int PostProcessBloom::gravityWellCount() const noexcept { return m_impl->wellCount; }

bool PostProcessBloom::wantsSceneCapture() const noexcept {
  if (!m_impl || !m_impl->compositePipeline) {
    return false;
  }
  const bool lens = m_impl->gravityLensEnabled && m_impl->lensPipeline != nullptr &&
                    (m_impl->wellCount > 0 || m_impl->shockwaveCount > 0);
  const bool blackHole =
      m_impl->blackHoleEffectEnabled && m_impl->blackHolePipeline != nullptr;
  const bool binaryCelestial = m_impl->binaryCelestialEffectEnabled &&
                               hasBinaryCelestialPipeline();
  const bool neutronStar =
      m_impl->neutronStarEffectEnabled && hasNeutronStarPipeline();
  const bool magnetar =
      m_impl->magnetarEffectEnabled && hasMagnetarPipeline();
  const bool radial = m_impl->radialImplosion > 0.0005f;
  const bool deathFx = m_impl->screenDeathBlur > 0.001f ||
                       m_impl->screenDeathFade > 0.001f;
  return m_impl->enabled || lens || blackHole || binaryCelestial ||
         neutronStar || magnetar || radial || deathFx;
}

float PostProcessBloom::screenDeathBlurAmount() const noexcept {
  return m_impl ? m_impl->screenDeathBlur : 0.0f;
}

float PostProcessBloom::screenDeathFadeAlpha() const noexcept {
  return m_impl ? m_impl->screenDeathFade : 0.0f;
}

void PostProcessBloom::begin() {
  if (!m_impl || !m_impl->renderer || m_impl->capturing) {
    return;
  }
  // Disabled = draw straight to the current target (swapchain); no RT capture.
  if (!wantsSceneCapture()) {
    return;
  }

  int w = 0;
  int h = 0;
  m_impl->renderer->getWindowSizeInPixels(w, h);
  if (!m_impl->ensureTargets(w, h)) {
    return;
  }

  if (Renderer::Impl *ri = m_impl->renderer->m_impl.get()) {
    m_impl->priorRenderTarget = ri->currentRenderTarget;
    m_impl->priorTargetWidth = ri->currentTargetWidth;
    m_impl->priorTargetHeight = ri->currentTargetHeight;
  } else {
    m_impl->priorRenderTarget = nullptr;
    m_impl->priorTargetWidth = 0;
    m_impl->priorTargetHeight = 0;
  }

  m_impl->renderer->setRenderTarget(m_impl->sceneRT->getTexture());
  m_impl->capturing = true;
  m_impl->blackHoleAppliedThisFrame = false;
  m_impl->binaryCelestialAppliedThisFrame = false;
  m_impl->neutronStarAppliedThisFrame = false;
  m_impl->magnetarAppliedThisFrame = false;
}

bool PostProcessBloom::applyBlackHolePass(const BlackHoleVisualParams &params) {
  if (!m_impl || !m_impl->renderer || !m_impl->capturing ||
      !m_impl->blackHolePipeline || !m_impl->compositePipeline ||
      !m_impl->sceneRT || !m_impl->lensRT) {
    return false;
  }

  Renderer &renderer = *m_impl->renderer;
  renderer.flush();

  Renderer::Impl *ri = renderer.m_impl.get();
  if (!ri || !ri->cmdBuf) {
    return false;
  }

  SDL_GPUTexture *sceneTex = m_impl->sceneRT->getTexture()->m_impl->texture;
  SDL_GPUTexture *lensTex = m_impl->lensRT->getTexture()->m_impl->texture;
  if (!sceneTex || !lensTex) {
    return false;
  }

  // Snapshot nebula/starfield into lensRT (reuse as u_backgroundTex).
  struct CompositeParams {
    float intensity;
    float glitchIntensity;
    float glitchTime;
    float glitchSeed;
    float radialImplosion;
    float radialEdgeR;
    float radialEdgeG;
    float radialEdgeB;
  };
  CompositeParams cp = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
  m_impl->fullscreenPass(lensTex, m_impl->sceneW, m_impl->sceneH,
                         m_impl->compositePipeline, sceneTex, sceneTex, &cp,
                         sizeof(cp), true);

  BlackHoleUniforms bu = {};
  bu.hdr0[0] = params.resolutionX > 0.0f ? params.resolutionX
                                         : static_cast<float>(m_impl->sceneW);
  bu.hdr0[1] = params.resolutionY > 0.0f ? params.resolutionY
                                         : static_cast<float>(m_impl->sceneH);
  bu.hdr0[2] = params.timeSeconds;
  bu.hdr0[3] = params.cameraPitch;
  bu.hdr1[0] = params.screenPosX;
  bu.hdr1[1] = params.screenPosY;
  bu.hdr1[2] = params.maxDiskSteps > 0.0f ? params.maxDiskSteps : 12.0f;
  bu.hdr1[3] =
      params.maxGeodesicDisks > 0.0f ? params.maxGeodesicDisks : 20.0f;

  m_impl->fullscreenPass(sceneTex, m_impl->sceneW, m_impl->sceneH,
                         m_impl->blackHolePipeline, lensTex, nullptr, &bu,
                         sizeof(bu), true);

  // Keep subsequent combat draws loading into the scene RT (do not call
  // setRenderTarget — that would clear the BH composite).
  ri->currentRenderTarget = sceneTex;
  ri->currentTargetWidth = m_impl->sceneW;
  ri->currentTargetHeight = m_impl->sceneH;
  renderer.m_hasClearedThisFrame = true;
  m_impl->blackHoleAppliedThisFrame = true;
  return true;
}

bool PostProcessBloom::applyNeutronStarPass(
    const NeutronStarVisualParams &params) {
  if (!m_impl || !m_impl->renderer || !m_impl->capturing ||
      !m_impl->neutronStarPipeline || !m_impl->sceneRT) {
    LOG_WARN() << "applyNeutronStarPass skipped (capturing="
               << (m_impl && m_impl->capturing)
               << " neutron=" << (m_impl && m_impl->neutronStarPipeline)
               << " sceneRT=" << (m_impl && m_impl->sceneRT) << ")";
    return false;
  }

  Renderer &renderer = *m_impl->renderer;
  renderer.flush();

  Renderer::Impl *ri = renderer.m_impl.get();
  if (!ri || !ri->cmdBuf) {
    return false;
  }

  SDL_GPUTexture *sceneTex = m_impl->sceneRT->getTexture()->m_impl->texture;
  if (!sceneTex) {
    return false;
  }

  BinaryCelestialUniforms pulsarU = {};
  pulsarU.hdr0[0] = params.resolutionX > 0.0f
                        ? params.resolutionX
                        : static_cast<float>(m_impl->sceneW);
  pulsarU.hdr0[1] = params.resolutionY > 0.0f
                        ? params.resolutionY
                        : static_cast<float>(m_impl->sceneH);
  pulsarU.hdr0[2] = params.timeSeconds;
  pulsarU.hdr0[3] = params.beamAngle;
  pulsarU.body0[0] = params.pulsarScreenX;
  pulsarU.body0[1] = params.pulsarScreenY;
  pulsarU.body0[2] = std::max(1.0f, params.pulsarRadiusPixels);
  pulsarU.body0[3] = params.uvScale;

  // Alpha-blend onto nebula/starfield already in the scene RT (no clear).
  m_impl->fullscreenPass(sceneTex, m_impl->sceneW, m_impl->sceneH,
                         m_impl->neutronStarPipeline, nullptr, nullptr, &pulsarU,
                         sizeof(pulsarU), false, false);

  ri->currentRenderTarget = sceneTex;
  ri->currentTargetWidth = m_impl->sceneW;
  ri->currentTargetHeight = m_impl->sceneH;
  renderer.m_hasClearedThisFrame = true;
  m_impl->neutronStarAppliedThisFrame = true;
  return true;
}

bool PostProcessBloom::applyMagnetarPass(const MagnetarVisualParams &params) {
  if (!m_impl || !m_impl->renderer || !m_impl->capturing ||
      !m_impl->magnetarPipeline || !m_impl->sceneRT) {
    return false;
  }

  Renderer &renderer = *m_impl->renderer;
  renderer.flush();

  Renderer::Impl *ri = renderer.m_impl.get();
  if (!ri || !ri->cmdBuf) {
    return false;
  }

  SDL_GPUTexture *sceneTex = m_impl->sceneRT->getTexture()->m_impl->texture;
  if (!sceneTex) {
    return false;
  }

  BinaryCelestialUniforms magU = {};
  magU.hdr0[0] = params.resolutionX > 0.0f
                     ? params.resolutionX
                     : static_cast<float>(m_impl->sceneW);
  magU.hdr0[1] = params.resolutionY > 0.0f
                     ? params.resolutionY
                     : static_cast<float>(m_impl->sceneH);
  magU.hdr0[2] = params.timeSeconds;
  magU.hdr0[3] = params.empCharge;
  magU.body0[0] = params.magnetarScreenX;
  magU.body0[1] = params.magnetarScreenY;
  magU.body0[2] = std::max(1.0f, params.magnetarRadiusPixels);
  magU.body0[3] = params.uvScale > 0.0f ? params.uvScale : 1.0f;

  // Alpha-blend onto nebula/starfield already in the scene RT (no clear).
  m_impl->fullscreenPass(sceneTex, m_impl->sceneW, m_impl->sceneH,
                         m_impl->magnetarPipeline, nullptr, nullptr, &magU,
                         sizeof(magU), false, false);

  ri->currentRenderTarget = sceneTex;
  ri->currentTargetWidth = m_impl->sceneW;
  ri->currentTargetHeight = m_impl->sceneH;
  renderer.m_hasClearedThisFrame = true;
  m_impl->magnetarAppliedThisFrame = true;
  return true;
}

bool PostProcessBloom::applyBinaryCelestialPass(
    const BinaryCelestialVisualParams &params) {
  if (!m_impl || !m_impl->renderer || !m_impl->capturing ||
      !m_impl->redGiantPipeline || !m_impl->neutronStarPipeline ||
      !m_impl->sceneRT) {
    LOG_WARN() << "applyBinaryCelestialPass skipped (capturing="
               << (m_impl && m_impl->capturing)
               << " redGiant=" << (m_impl && m_impl->redGiantPipeline)
               << " neutron=" << (m_impl && m_impl->neutronStarPipeline)
               << " sceneRT=" << (m_impl && m_impl->sceneRT) << ")";
    return false;
  }

  Renderer &renderer = *m_impl->renderer;
  renderer.flush();

  Renderer::Impl *ri = renderer.m_impl.get();
  if (!ri || !ri->cmdBuf) {
    return false;
  }

  SDL_GPUTexture *sceneTex = m_impl->sceneRT->getTexture()->m_impl->texture;
  if (!sceneTex) {
    return false;
  }

  BinaryCelestialUniforms giantU = {};
  giantU.hdr0[0] = params.resolutionX > 0.0f
                       ? params.resolutionX
                       : static_cast<float>(m_impl->sceneW);
  giantU.hdr0[1] = params.resolutionY > 0.0f
                       ? params.resolutionY
                       : static_cast<float>(m_impl->sceneH);
  giantU.hdr0[2] = params.timeSeconds;
  giantU.hdr0[3] = 0.0f;
  giantU.body0[0] = params.giantScreenX;
  giantU.body0[1] = params.giantScreenY;
  giantU.body0[2] = std::max(1.0f, params.giantRadiusPixels);
  giantU.body0[3] = 0.0f;

  // Alpha-blend onto nebula/starfield already in the scene RT (no clear).
  m_impl->fullscreenPass(sceneTex, m_impl->sceneW, m_impl->sceneH,
                         m_impl->redGiantPipeline, nullptr, nullptr, &giantU,
                         sizeof(giantU), false, false);

  ri->currentRenderTarget = sceneTex;
  ri->currentTargetWidth = m_impl->sceneW;
  ri->currentTargetHeight = m_impl->sceneH;
  renderer.m_hasClearedThisFrame = true;

  NeutronStarVisualParams pulsar = {};
  pulsar.resolutionX = params.resolutionX;
  pulsar.resolutionY = params.resolutionY;
  pulsar.timeSeconds = params.timeSeconds;
  pulsar.pulsarScreenX = params.pulsarScreenX;
  pulsar.pulsarScreenY = params.pulsarScreenY;
  pulsar.pulsarRadiusPixels = params.pulsarRadiusPixels;
  pulsar.beamAngle = params.beamAngle;
  pulsar.uvScale = params.pulsarUvScale;
  if (!applyNeutronStarPass(pulsar)) {
    return false;
  }

  m_impl->binaryCelestialAppliedThisFrame = true;
  return true;
}

void PostProcessBloom::end() {
  if (!m_impl || !m_impl->renderer || !m_impl->capturing) {
    return;
  }
  m_impl->capturing = false;

  Renderer &renderer = *m_impl->renderer;
  renderer.flush();

  Renderer::Impl *ri = renderer.m_impl.get();
  if (!ri || !ri->cmdBuf || !ri->swapchainTexture || !m_impl->sceneRT) {
    renderer.setRenderTarget(nullptr);
    return;
  }

  SDL_GPUTexture *sceneTex = m_impl->sceneRT->getTexture()->m_impl->texture;
  SDL_GPUTexture *colorTex = sceneTex;

  // Skip multi-body lens when the mid-capture BH pass already used lensRT as
  // the background snapshot (would overwrite / double-warp the same buffer).
  // Solo neutron_star mid-pass owns the whole core (no wells uploaded). Binary
  // still runs lens for the giant well; the pulsar well is omitted upstream.
  const bool soloNeutronOwnsCore = (m_impl->neutronStarAppliedThisFrame ||
                                    m_impl->magnetarAppliedThisFrame) &&
                                   !m_impl->binaryCelestialAppliedThisFrame;
  const bool runLens = m_impl->gravityLensEnabled && m_impl->lensPipeline &&
                       m_impl->lensRT && !m_impl->blackHoleAppliedThisFrame &&
                       !soloNeutronOwnsCore &&
                       (m_impl->wellCount > 0 || m_impl->shockwaveCount > 0);
  if (runLens) {
    LensUniforms lu = {};
    lu.hdr0[0] = static_cast<float>(m_impl->sceneW);
    lu.hdr0[1] = static_cast<float>(m_impl->sceneH);
    lu.hdr0[2] = m_impl->lensTime;
    lu.hdr0[3] = static_cast<float>(m_impl->wellCount);
    lu.hdr1[0] = static_cast<float>(m_impl->shockwaveCount);
    for (int i = 0; i < m_impl->wellCount; ++i) {
      lu.gravitySources[i][0] = m_impl->wells[i].screenPosX;
      lu.gravitySources[i][1] = m_impl->wells[i].screenPosY;
      lu.gravitySources[i][2] = m_impl->wells[i].mass;
      lu.gravitySources[i][3] = m_impl->wells[i].radius;
    }
    for (int i = 0; i < m_impl->shockwaveCount; ++i) {
      const GravityLensShockwave &sw = m_impl->shockwaves[i];
      lu.shockA[i][0] = sw.screenPosX;
      lu.shockA[i][1] = sw.screenPosY;
      lu.shockA[i][2] = sw.radius;
      lu.shockA[i][3] = sw.intensity;
      lu.shockB[i][0] = sw.maxRadius;
      lu.shockB[i][1] = sw.speed;
    }

    SDL_GPUTexture *lensTex = m_impl->lensRT->getTexture()->m_impl->texture;
    m_impl->fullscreenPass(lensTex, m_impl->sceneW, m_impl->sceneH,
                           m_impl->lensPipeline, sceneTex, nullptr, &lu,
                           sizeof(lu), true);
    colorTex = lensTex;
  }

  const bool runBloom = m_impl->enabled && m_impl->brightPipeline &&
                        m_impl->blurPipeline && m_impl->intensity > 0.0f;

  // Composite must cover the full swapchain drawable (not just scene size)
  // or a resize leaves letterboxed black borders around a stale viewport.
  const int swapW = ri->swapchainWidth > 0 ? static_cast<int>(ri->swapchainWidth)
                                           : m_impl->sceneW;
  const int swapH = ri->swapchainHeight > 0
                        ? static_cast<int>(ri->swapchainHeight)
                        : m_impl->sceneH;

  SDL_GPUTexture *destTex = m_impl->priorRenderTarget
                                ? m_impl->priorRenderTarget
                                : ri->swapchainTexture;
  const int destW = m_impl->priorRenderTarget && m_impl->priorTargetWidth > 0
                        ? static_cast<int>(m_impl->priorTargetWidth)
                        : swapW;
  const int destH = m_impl->priorRenderTarget && m_impl->priorTargetHeight > 0
                        ? static_cast<int>(m_impl->priorTargetHeight)
                        : swapH;

  const bool runDeathBlur = m_impl->screenBlurPipeline &&
                            m_impl->screenDeathBlur > 0.001f && m_impl->lensRT &&
                            m_impl->sceneRT;
  // Intermediate for death blur: never bind the same texture as sample + dest.
  SDL_GPUTexture *deathMidTex = nullptr;
  int deathMidW = destW;
  int deathMidH = destH;
  if (runDeathBlur) {
    SDL_GPUTexture *sceneTexRT = m_impl->sceneRT->getTexture()->m_impl->texture;
    SDL_GPUTexture *lensTexRT = m_impl->lensRT->getTexture()->m_impl->texture;
    deathMidTex = (colorTex == sceneTexRT) ? lensTexRT : sceneTexRT;
    deathMidW = m_impl->sceneW;
    deathMidH = m_impl->sceneH;
  }
  SDL_GPUTexture *compositeDest = runDeathBlur ? deathMidTex : destTex;
  const int compositeW = runDeathBlur ? deathMidW : destW;
  const int compositeH = runDeathBlur ? deathMidH : destH;

  auto runScreenDeathBlur = [&]() {
    if (!runDeathBlur || !deathMidTex) {
      return;
    }
    struct ScreenBlurParams {
      float texelSizeX;
      float texelSizeY;
      float blurAmount;
      float fadeAlpha;
    } sbp = {1.0f / static_cast<float>(std::max(1, deathMidW)),
             1.0f / static_cast<float>(std::max(1, deathMidH)),
             m_impl->screenDeathBlur, m_impl->screenDeathFade};
    m_impl->fullscreenPass(destTex, destW, destH, m_impl->screenBlurPipeline,
                           deathMidTex, nullptr, &sbp, sizeof(sbp), true);
  };

  if (!runBloom) {
    // Passthrough: sharp (possibly lensed) scene only.
    struct CompositeParams {
      float intensity;
      float glitchIntensity;
      float glitchTime;
      float glitchSeed;
      float radialImplosion;
      float radialEdgeR;
      float radialEdgeG;
      float radialEdgeB;
    } cp = {0.0f,
            m_impl->glitchIntensity,
            m_impl->glitchTime,
            m_impl->glitchSeed,
            m_impl->radialImplosion,
            m_impl->radialEdgeR,
            m_impl->radialEdgeG,
            m_impl->radialEdgeB};

    m_impl->fullscreenPass(compositeDest, compositeW, compositeH,
                           m_impl->compositePipeline, colorTex, colorTex, &cp,
                           sizeof(cp), true);
    runScreenDeathBlur();
    ri->currentRenderTarget = m_impl->priorRenderTarget;
    ri->currentTargetWidth = m_impl->priorTargetWidth;
    ri->currentTargetHeight = m_impl->priorTargetHeight;
    m_impl->priorRenderTarget = nullptr;
    m_impl->priorTargetWidth = 0;
    m_impl->priorTargetHeight = 0;
    renderer.m_hasClearedThisFrame = true;
    return;
  }

  SDL_GPUTexture *brightTex = m_impl->brightRT->getTexture()->m_impl->texture;
  SDL_GPUTexture *blurATex = m_impl->blurA->getTexture()->m_impl->texture;
  SDL_GPUTexture *blurBTex = m_impl->blurB->getTexture()->m_impl->texture;

  // Bright extract + stellar corona inject (stars: well mass > 0.5).
  // Layout must match bloom_bright.frag BrightParams (std140).
  struct BrightParams {
    float threshold;
    float time;
    float wellCount;
    float pad0;
    float wells[PostProcessBloom::kMaxGravityWells][4];
    float resolution[2];
    float pad1[2];
  } bp = {};
  bp.threshold = m_impl->threshold;
  bp.time = m_impl->lensTime;
  bp.wellCount = static_cast<float>(m_impl->wellCount);
  bp.resolution[0] = static_cast<float>(m_impl->sceneW);
  bp.resolution[1] = static_cast<float>(m_impl->sceneH);
  for (int i = 0; i < m_impl->wellCount; ++i) {
    bp.wells[i][0] = m_impl->wells[i].screenPosX;
    bp.wells[i][1] = m_impl->wells[i].screenPosY;
    bp.wells[i][2] = m_impl->wells[i].mass;
    bp.wells[i][3] = m_impl->wells[i].radius;
  }

  m_impl->fullscreenPass(brightTex, m_impl->blurW, m_impl->blurH, m_impl->brightPipeline,
                         colorTex, nullptr, &bp, sizeof(bp), true);

  struct BlurParams {
    float texelSize[2];
    float direction[2];
    float spread;
    float pad[3];
  };

  const float invW = 1.0f / static_cast<float>(m_impl->blurW);
  const float invH = 1.0f / static_cast<float>(m_impl->blurH);

  // Two separable iterations for a softer retro glow
  SDL_GPUTexture *src = brightTex;
  SDL_GPUTexture *dstA = blurATex;
  SDL_GPUTexture *dstB = blurBTex;

  for (int i = 0; i < 2; ++i) {
    BlurParams horiz = {{invW, invH}, {1.0f, 0.0f}, m_impl->blurSpread, {0, 0, 0}};
    m_impl->fullscreenPass(dstA, m_impl->blurW, m_impl->blurH, m_impl->blurPipeline,
                           src, nullptr, &horiz, sizeof(horiz), true);

    BlurParams vert = {{invW, invH}, {0.0f, 1.0f}, m_impl->blurSpread, {0, 0, 0}};
    m_impl->fullscreenPass(dstB, m_impl->blurW, m_impl->blurH, m_impl->blurPipeline,
                           dstA, nullptr, &vert, sizeof(vert), true);
    src = dstB;
  }

  struct CompositeParams {
    float intensity;
    float glitchIntensity;
    float glitchTime;
    float glitchSeed;
    float radialImplosion;
    float radialEdgeR;
    float radialEdgeG;
    float radialEdgeB;
  } cp = {m_impl->intensity,
          m_impl->glitchIntensity,
          m_impl->glitchTime,
          m_impl->glitchSeed,
          m_impl->radialImplosion,
          m_impl->radialEdgeR,
          m_impl->radialEdgeG,
          m_impl->radialEdgeB};

  m_impl->fullscreenPass(compositeDest, compositeW, compositeH,
                         m_impl->compositePipeline, colorTex, src, &cp,
                         sizeof(cp), true);
  runScreenDeathBlur();

  // Restore prior render target (or swapchain) without clearing again
  ri->currentRenderTarget = m_impl->priorRenderTarget;
  ri->currentTargetWidth = m_impl->priorTargetWidth;
  ri->currentTargetHeight = m_impl->priorTargetHeight;
  m_impl->priorRenderTarget = nullptr;
  m_impl->priorTargetWidth = 0;
  m_impl->priorTargetHeight = 0;
  renderer.m_hasClearedThisFrame = true;
}

} // namespace thengine
