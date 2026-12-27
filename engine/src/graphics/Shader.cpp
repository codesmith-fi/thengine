#include "thengine/graphics/Shader.h"
#include "graphics/GpuPimpl.h"
#include "thengine/Renderer.h"
#include "thengine/DebugLogger.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_gpu.h>

#include <fstream>
#include <vector>

namespace thengine {

Shader::Shader(std::unique_ptr<Impl> impl) : m_impl(std::move(impl)) {}

Shader::~Shader() {
    if (m_impl && m_impl->device && m_impl->shader) {
        SDL_ReleaseGPUShader(m_impl->device, m_impl->shader);
        m_impl->shader = nullptr;
    }
}

std::shared_ptr<Shader> Shader::loadFromFile(Renderer& renderer,
                                             const std::string& path,
                                             int numSamplersOverride,
                                             int numUniformBuffersOverride) {
    if (!renderer.m_impl || !renderer.m_impl->device) {
        LOG_ERROR() << "GPU Device is null in Renderer.";
        return nullptr;
    }

    SDL_GPUDevice* device = renderer.m_impl->device;
    SDL_GPUShaderFormat supportedFormats = SDL_GetGPUShaderFormats(device);
    std::string resolvedPath = path;
    SDL_GPUShaderFormat selectedFormat = SDL_GPU_SHADERFORMAT_INVALID;

    bool hasExtension = false;
    if (path.size() >= 4) {
        std::string ext = path.substr(path.size() - 4);
        if (ext == ".spv" || ext == ".msl") {
            hasExtension = true;
            selectedFormat = (ext == ".spv") ? SDL_GPU_SHADERFORMAT_SPIRV : SDL_GPU_SHADERFORMAT_MSL;
        }
    }
    if (path.size() >= 5 && !hasExtension) {
        std::string ext = path.substr(path.size() - 5);
        if (ext == ".dxil") {
            hasExtension = true;
            selectedFormat = SDL_GPU_SHADERFORMAT_DXIL;
        }
    }

    if (!hasExtension) {
        if (supportedFormats & SDL_GPU_SHADERFORMAT_SPIRV) {
            resolvedPath += ".spv";
            selectedFormat = SDL_GPU_SHADERFORMAT_SPIRV;
        } else if (supportedFormats & SDL_GPU_SHADERFORMAT_DXIL) {
            resolvedPath += ".dxil";
            selectedFormat = SDL_GPU_SHADERFORMAT_DXIL;
        } else if (supportedFormats & SDL_GPU_SHADERFORMAT_MSL) {
            resolvedPath += ".msl";
            selectedFormat = SDL_GPU_SHADERFORMAT_MSL;
        } else {
            LOG_ERROR() << "No supported shader format for active GPU device.";
            return nullptr;
        }
    }

    std::ifstream file(resolvedPath, std::ios::binary | std::ios::ate);
    if (!file.is_open()) {
        if (const char* base = SDL_GetBasePath()) {
            const std::string baseResolved = std::string(base) + resolvedPath;
            file.open(baseResolved, std::ios::binary | std::ios::ate);
            if (file.is_open()) {
                resolvedPath = baseResolved;
            }
        }
    }
    if (!file.is_open()) {
        LOG_ERROR() << "Failed to open shader file: " << resolvedPath;
        return nullptr;
    }

    std::streamsize size = file.tellg();
    file.seekg(0, std::ios::beg);

    std::vector<uint8_t> buffer(size);
    if (!file.read(reinterpret_cast<char*>(buffer.data()), size)) {
        LOG_ERROR() << "Failed to read shader file: " << resolvedPath;
        return nullptr;
    }

    SDL_GPUShaderStage stage;
    uint32_t numSamplers = 0;
    uint32_t numUniformBuffers = 0;

    if (resolvedPath.find(".vert") != std::string::npos || resolvedPath.find(".vertex") != std::string::npos) {
        stage = SDL_GPU_SHADERSTAGE_VERTEX;
        numSamplers = 0;
        numUniformBuffers = 1;
    } else if (resolvedPath.find(".frag") != std::string::npos || resolvedPath.find(".fragment") != std::string::npos) {
        stage = SDL_GPU_SHADERSTAGE_FRAGMENT;
        numSamplers = 1;
        numUniformBuffers = 1;
    } else {
        LOG_ERROR() << "Could not infer shader stage from path: " << resolvedPath << ". Expected '.vert' or '.frag' in filename.";
        return nullptr;
    }

    if (numSamplersOverride >= 0) {
        numSamplers = static_cast<uint32_t>(numSamplersOverride);
    }
    if (numUniformBuffersOverride >= 0) {
        numUniformBuffers = static_cast<uint32_t>(numUniformBuffersOverride);
    }

    SDL_GPUShaderCreateInfo shaderInfo = {};
    shaderInfo.code = buffer.data();
    shaderInfo.code_size = buffer.size();
    shaderInfo.entrypoint = "main";
    shaderInfo.format = selectedFormat;
    shaderInfo.stage = stage;
    shaderInfo.num_samplers = numSamplers;
    shaderInfo.num_storage_textures = 0;
    shaderInfo.num_storage_buffers = 0;
    shaderInfo.num_uniform_buffers = numUniformBuffers;

    SDL_GPUShader* gpuShader = SDL_CreateGPUShader(device, &shaderInfo);
    if (!gpuShader) {
        LOG_ERROR() << "Failed to create GPU Shader from: " << resolvedPath << ", error: " << SDL_GetError();
        return nullptr;
    }

    auto impl = std::make_unique<Impl>();
    impl->device = device;
    impl->shader = gpuShader;
    impl->isFragment = (stage == SDL_GPU_SHADERSTAGE_FRAGMENT);
    impl->numSamplers = numSamplers;
    impl->numUniformBuffers = numUniformBuffers;
    return std::shared_ptr<Shader>(new Shader(std::move(impl)));
}

} // namespace thengine
