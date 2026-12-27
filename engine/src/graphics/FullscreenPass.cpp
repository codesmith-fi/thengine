#include "thengine/graphics/FullscreenPass.h"
#include "graphics/GpuPimpl.h"
#include "thengine/DebugLogger.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_gpu.h>

namespace thengine {

struct FullscreenPass::Impl {
  Renderer *renderer = nullptr;
  SDL_GPUGraphicsPipeline *pipeline = nullptr;
  Uint32 numSamplers = 0;
  Uint32 numUniformBuffers = 0;
  bool linearFilter = true;
  bool loggedRejection = false;

  // Log only the first rejection: draw() runs every frame.
  bool reject(const char *reason) {
    if (!loggedRejection) {
      LOG_ERROR() << "FullscreenPass::draw skipped: " << reason;
      loggedRejection = true;
    }
    return false;
  }
};

FullscreenPass::FullscreenPass(std::unique_ptr<Impl> impl)
    : m_impl(std::move(impl)) {}

FullscreenPass::~FullscreenPass() {
  Renderer::Impl *ri = m_impl->renderer->m_impl.get();
  if (ri && ri->device && m_impl->pipeline) {
    SDL_ReleaseGPUGraphicsPipeline(ri->device, m_impl->pipeline);
  }
}

std::shared_ptr<FullscreenPass>
FullscreenPass::create(Renderer &renderer,
                       const std::shared_ptr<Shader> &fragmentShader,
                       const FullscreenPassOptions &options) {
  if (!renderer.m_impl || !renderer.m_impl->device || !fragmentShader ||
      !fragmentShader->m_impl) {
    LOG_ERROR() << "FullscreenPass::create: missing GPU device or shader";
    return nullptr;
  }
  const Shader::Impl &frag = *fragmentShader->m_impl;
  if (!frag.isFragment || frag.numSamplers < 1 ||
      frag.numSamplers > kMaxTextures || frag.numUniformBuffers > 1) {
    LOG_ERROR() << "FullscreenPass::create: need a fragment shader with 1-"
                << kMaxTextures << " samplers and at most 1 uniform block (got "
                << frag.numSamplers << " samplers, " << frag.numUniformBuffers
                << " uniform blocks)";
    return nullptr;
  }

  auto vert =
      Shader::loadFromFile(renderer, "assets/shaders/fullscreen.vert", 0, 0);
  if (!vert) {
    return nullptr;
  }
  SDL_GPUGraphicsPipeline *pipeline = renderer.m_impl->createFullscreenPipeline(
      vert->m_impl->shader, frag.shader, options.blendMode);
  if (!pipeline) {
    return nullptr;
  }

  auto impl = std::make_unique<Impl>();
  impl->renderer = &renderer;
  impl->pipeline = pipeline;
  impl->numSamplers = frag.numSamplers;
  impl->numUniformBuffers = frag.numUniformBuffers;
  impl->linearFilter = options.linearFilter;
  return std::shared_ptr<FullscreenPass>(new FullscreenPass(std::move(impl)));
}

bool FullscreenPass::draw(
    std::initializer_list<std::shared_ptr<Texture>> textures,
    const void *uniforms, std::size_t uniformSize) {
  return draw(std::span<const std::shared_ptr<Texture>>(textures.begin(),
                                                        textures.size()),
              uniforms, uniformSize);
}

bool FullscreenPass::draw(std::span<const std::shared_ptr<Texture>> textures,
                          const void *uniforms, std::size_t uniformSize) {
  Renderer &renderer = *m_impl->renderer;
  Renderer::Impl *ri = renderer.m_impl.get();
  if (!ri || !ri->cmdBuf) {
    return m_impl->reject("no frame is open");
  }
  if (textures.size() != m_impl->numSamplers) {
    return m_impl->reject("texture count differs from the shader's samplers");
  }
  if ((uniforms == nullptr) != (uniformSize == 0) ||
      uniformSize > kMaxUniformBytes) {
    return m_impl->reject("invalid uniform pointer or size");
  }
  if (uniformSize > 0 && m_impl->numUniformBuffers == 0) {
    return m_impl->reject("the shader was loaded without a uniform block");
  }

  SDL_GPUTexture *target =
      ri->currentRenderTarget ? ri->currentRenderTarget : ri->swapchainTexture;
  if (!target) {
    return m_impl->reject("no render target");
  }

  SDL_GPUTextureSamplerBinding bindings[kMaxTextures] = {};
  for (std::size_t i = 0; i < textures.size(); ++i) {
    const Texture::Impl *tex = textures[i] ? textures[i]->m_impl.get() : nullptr;
    if (!tex || !tex->texture) {
      return m_impl->reject("an input texture is null");
    }
    if (tex->texture == target) {
      return m_impl->reject("an input texture is the active render target");
    }
    const bool linear = m_impl->linearFilter || tex->linearFilter;
    bindings[i].texture = tex->texture;
    bindings[i].sampler = linear ? ri->linearSampler : ri->sampler;
  }

  // Keep submission order with pending 2D draws, then leave their pass.
  renderer.flush();
  if (ri->renderPass) {
    SDL_EndGPURenderPass(ri->renderPass);
    ri->renderPass = nullptr;
  }

  SDL_GPUColorTargetInfo colorTarget = {};
  colorTarget.texture = target;
  colorTarget.clear_color = {renderer.m_clearColor[0], renderer.m_clearColor[1],
                             renderer.m_clearColor[2], renderer.m_clearColor[3]};
  colorTarget.load_op = renderer.m_hasClearedThisFrame ? SDL_GPU_LOADOP_LOAD
                                                       : SDL_GPU_LOADOP_CLEAR;
  colorTarget.store_op = SDL_GPU_STOREOP_STORE;

  SDL_GPURenderPass *pass =
      SDL_BeginGPURenderPass(ri->cmdBuf, &colorTarget, 1, nullptr);
  if (!pass) {
    return m_impl->reject(SDL_GetError());
  }
  renderer.m_hasClearedThisFrame = true;

  int width = 0;
  int height = 0;
  renderer.getActiveTargetPixelSize(width, height);
  const SDL_GPUViewport viewport = {0.0f, 0.0f, static_cast<float>(width),
                                    static_cast<float>(height), 0.0f, 1.0f};
  SDL_SetGPUViewport(pass, &viewport);
  SDL_BindGPUGraphicsPipeline(pass, m_impl->pipeline);
  SDL_BindGPUFragmentSamplers(pass, 0, bindings, m_impl->numSamplers);
  if (uniformSize > 0) {
    SDL_PushGPUFragmentUniformData(ri->cmdBuf, 0, uniforms,
                                   static_cast<Uint32>(uniformSize));
  }
  SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
  SDL_EndGPURenderPass(pass);
  return true;
}

} // namespace thengine
