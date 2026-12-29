#pragma once

// Internal-only PIMPL definitions for GPU types. Not part of the public API.
#include "thengine/Renderer.h"
#include "thengine/graphics/Texture.h"
#include "thengine/graphics/Shader.h"
#include "thengine/graphics/SpriteEffect.h"

#include <SDL3/SDL_gpu.h>
#include <SDL3/SDL_video.h>

#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace thengine {

// Depth texture of one render target (RAII).
struct DepthBuffer {
    SDL_GPUDevice* device = nullptr;
    SDL_GPUTexture* texture = nullptr;
    Uint32 width = 0;
    Uint32 height = 0;

    DepthBuffer() = default;
    DepthBuffer(const DepthBuffer&) = delete;
    DepthBuffer& operator=(const DepthBuffer&) = delete;
    ~DepthBuffer() {
        if (device && texture) {
            SDL_ReleaseGPUTexture(device, texture);
        }
    }
};

struct Renderer::Impl {
    SDL_Window* window = nullptr;
    SDL_GPUDevice* device = nullptr;
    bool vsyncEnabled = false;

    SDL_GPUCommandBuffer* cmdBuf = nullptr;
    SDL_GPUTexture* swapchainTexture = nullptr;
    Uint32 swapchainWidth = 0;
    Uint32 swapchainHeight = 0;
    SDL_GPUTexture* currentRenderTarget = nullptr;
    SDL_GPURenderPass* renderPass = nullptr;
    int currentTargetWidth = 0;
    int currentTargetHeight = 0;
    // Owner of currentRenderTarget (null = swapchain). Change all of these
    // together through bindTarget().
    std::shared_ptr<Texture> currentTargetTexture;

    struct SavedTarget {
        std::shared_ptr<Texture> texture;
        bool hasCleared = false;
        std::shared_ptr<DepthBuffer> activeDepth;
        bool targetHasDepth = false;
    };
    std::vector<SavedTarget> targetStack; // reserved in initPipeline()

    void bindTarget(std::shared_ptr<Texture> texture) noexcept;

    SDL_GPUGraphicsPipeline* spritePipeline = nullptr;
    SDL_GPUGraphicsPipeline* vectorPipeline = nullptr;
    SDL_GPUBuffer* vertexBuffer = nullptr;
    SDL_GPUTransferBuffer* transferBuffer = nullptr;
    SDL_GPUSampler* sampler = nullptr;
    SDL_GPUSampler* linearSampler = nullptr;

    // Depth for the 3D pipeline. Every render target owns its depth buffer
    // (Texture::Impl::depth; the swapchain's is here), created on first 3D use.
    std::shared_ptr<DepthBuffer> swapchainDepth;
    // Depth used by the latest 3D pass. Passes with clearDepth == false continue
    // it even after setRenderTarget() to another target of the same size: games
    // depend on that. pushRenderTarget()/popRenderTarget() save and restore it.
    std::shared_ptr<DepthBuffer> activeDepth;
    bool targetHasDepth = false; // a 3D pass ran since the target was set
    SDL_GPUTextureFormat depthFormat = SDL_GPU_TEXTUREFORMAT_INVALID;

    SDL_GPUTextureFormat selectDepthFormat();
    std::shared_ptr<DepthBuffer> createDepthBuffer(Uint32 width, Uint32 height);
    // Depth texture for a 3D pass on the active target. Sets clearDepth when the
    // buffer is new and has no contents to preserve. Returns null on failure.
    SDL_GPUTexture* acquireDepthTexture(Uint32 width, Uint32 height, bool& clearDepth);

    SDL_GPUGraphicsPipeline* createGraphicsPipeline(SDL_GPUShader* vertShader,
                                                    SDL_GPUShader* fragShader,
                                                    BlendMode blendMode);

    // Fullscreen triangle pipeline (no vertex buffers / attributes).
    SDL_GPUGraphicsPipeline* createFullscreenPipeline(SDL_GPUShader* vertShader,
                                                       SDL_GPUShader* fragShader,
                                                       BlendMode blendMode,
                                                       uint32_t numColorTargets = 1);
};

struct Texture::Impl {
    SDL_GPUDevice* device = nullptr;
    SDL_GPUTexture* texture = nullptr;
    int width = 0;
    int height = 0;
    std::string path;
    bool linearFilter = false;
    SDL_GPUSampler* sampler = nullptr; // own sampler for 3D meshes (createFromImage only)
    std::shared_ptr<DepthBuffer> depth; // only for 3D render targets
};

struct Shader::Impl {
    SDL_GPUDevice* device = nullptr;
    SDL_GPUShader* shader = nullptr;
    bool isFragment = false;
    Uint32 numSamplers = 0;
    Uint32 numUniformBuffers = 0;
};

struct SpriteEffect::Impl {
    SDL_GPUGraphicsPipeline* pipeline = nullptr;
};

inline void fillBlendState(BlendMode blendMode, SDL_GPUColorTargetBlendState& blend) noexcept {
    if (blendMode == BlendMode::None) {
        blend.enable_blend = false;
        return;
    }
    blend.enable_blend = true;
    switch (blendMode) {
    case BlendMode::Additive:
        blend.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
        blend.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        blend.color_blend_op = SDL_GPU_BLENDOP_ADD;
        blend.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        blend.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        blend.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
        break;
    case BlendMode::AdditivePremultiplied:
        blend.src_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        blend.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        blend.color_blend_op = SDL_GPU_BLENDOP_ADD;
        blend.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        blend.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        blend.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
        break;
    case BlendMode::SoftAdditive:
        blend.src_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        blend.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_COLOR;
        blend.color_blend_op = SDL_GPU_BLENDOP_ADD;
        blend.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        blend.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
        blend.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
        break;
    case BlendMode::Multiplicative:
        blend.src_color_blendfactor = SDL_GPU_BLENDFACTOR_DST_COLOR;
        blend.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ZERO;
        blend.color_blend_op = SDL_GPU_BLENDOP_ADD;
        blend.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_DST_ALPHA;
        blend.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ZERO;
        blend.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
        break;
    case BlendMode::Alpha:
    default:
        blend.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
        blend.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
        blend.color_blend_op = SDL_GPU_BLENDOP_ADD;
        blend.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        blend.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
        blend.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
        break;
    }
}

} // namespace thengine
