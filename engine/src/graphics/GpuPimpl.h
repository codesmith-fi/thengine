#pragma once

// Internal-only PIMPL definitions for GPU types. Not part of the public API.
#include "thengine/Renderer.h"
#include "thengine/graphics/Texture.h"
#include "thengine/graphics/Shader.h"
#include "thengine/graphics/SpriteEffect.h"

#include <SDL3/SDL_gpu.h>
#include <SDL3/SDL_video.h>

#include <string>

namespace thengine {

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

    SDL_GPUGraphicsPipeline* spritePipeline = nullptr;
    SDL_GPUGraphicsPipeline* vectorPipeline = nullptr;
    SDL_GPUBuffer* vertexBuffer = nullptr;
    SDL_GPUTransferBuffer* transferBuffer = nullptr;
    SDL_GPUSampler* sampler = nullptr;
    SDL_GPUSampler* linearSampler = nullptr;

    // On-demand depth buffer for the isolated GPU 3D pipeline (follows swapchain/RT size).
    SDL_GPUTexture* depthTexture = nullptr;
    Uint32 depthWidth = 0;
    Uint32 depthHeight = 0;
    SDL_GPUTextureFormat depthFormat = SDL_GPU_TEXTUREFORMAT_INVALID;

    SDL_GPUTextureFormat selectDepthFormat();
    SDL_GPUTexture* ensureDepthTexture(Uint32 width, Uint32 height);
    void releaseDepthTexture();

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
};

struct Shader::Impl {
    SDL_GPUDevice* device = nullptr;
    SDL_GPUShader* shader = nullptr;
};

struct SpriteEffect::Impl {
    SDL_GPUGraphicsPipeline* pipeline = nullptr;
};

} // namespace thengine
