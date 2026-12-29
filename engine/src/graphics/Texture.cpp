#include "thengine/graphics/Texture.h"
#include "graphics/GpuPimpl.h"
#include "vfs/AssetReadHelper.h"
#include "thengine/Renderer.h"
#include "thengine/DebugLogger.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_gpu.h>
#include <SDL3/SDL_iostream.h>
#include <SDL3/SDL_surface.h>
#include <SDL3_image/SDL_image.h>

#include <algorithm>
#include <cstring>
#include <vector>

namespace thengine {

Texture::Texture(std::unique_ptr<Impl> impl) : m_impl(std::move(impl)) {}

Texture::~Texture() {
    if (m_impl && m_impl->device && m_impl->sampler) {
        SDL_ReleaseGPUSampler(m_impl->device, m_impl->sampler);
        m_impl->sampler = nullptr;
    }
    if (m_impl && m_impl->device && m_impl->texture) {
        SDL_ReleaseGPUTexture(m_impl->device, m_impl->texture);
        m_impl->texture = nullptr;
    }
}

int Texture::getWidth() const noexcept {
    return m_impl ? m_impl->width : 0;
}

int Texture::getHeight() const noexcept {
    return m_impl ? m_impl->height : 0;
}

const std::string& Texture::getPath() const noexcept {
    static const std::string empty;
    return m_impl ? m_impl->path : empty;
}

void Texture::setLinearFilter(bool enabled) noexcept {
    if (m_impl) {
        m_impl->linearFilter = enabled;
    }
}

bool Texture::isLinearFiltered() const noexcept {
    return m_impl && m_impl->linearFilter;
}

std::shared_ptr<Texture> Texture::createRenderTarget(Renderer& renderer, int width, int height) {
    if (!renderer.m_impl || !renderer.m_impl->device) {
        LOG_ERROR() << "GPU Device is null in Renderer.";
        return nullptr;
    }

    SDL_GPUDevice* device = renderer.m_impl->device;
    SDL_Window* window = renderer.m_impl->window;

    SDL_GPUTextureCreateInfo createInfo = {};
    createInfo.type = SDL_GPU_TEXTURETYPE_2D;
    createInfo.format = SDL_GetGPUSwapchainTextureFormat(device, window);
    createInfo.width = width;
    createInfo.height = height;
    createInfo.layer_count_or_depth = 1;
    createInfo.num_levels = 1;
    createInfo.sample_count = SDL_GPU_SAMPLECOUNT_1;
    createInfo.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;

    SDL_GPUTexture* tex = SDL_CreateGPUTexture(device, &createInfo);
    if (!tex) {
        LOG_ERROR() << "Failed to create render target texture: " << SDL_GetError();
        return nullptr;
    }

    auto impl = std::make_unique<Impl>();
    impl->device = device;
    impl->texture = tex;
    impl->width = width;
    impl->height = height;
    impl->path = "RenderTarget";
    return std::shared_ptr<Texture>(new Texture(std::move(impl)));
}

std::shared_ptr<Texture> Texture::loadFromFile(Renderer& renderer, const std::string& path) {
    if (!renderer.m_impl || !renderer.m_impl->device) {
        LOG_ERROR() << "GPU Device is null in Renderer.";
        return nullptr;
    }

    SDL_GPUDevice* device = renderer.m_impl->device;

    std::vector<uint8_t> fileBytes;
    std::string readErr;
    if (!vfs::detail::readAssetBytes(path, fileBytes, &readErr) || fileBytes.empty()) {
        LOG_ERROR() << "Failed to read image asset: " << path << " (" << readErr << ")";
        return nullptr;
    }

    SDL_IOStream* io = SDL_IOFromConstMem(fileBytes.data(), fileBytes.size());
    if (!io) {
        LOG_ERROR() << "Failed to create SDL_IOStream for image: " << path
                    << ", error: " << SDL_GetError();
        return nullptr;
    }

    SDL_Surface* originalSurface = IMG_Load_IO(io, true);
    if (!originalSurface) {
        LOG_ERROR() << "Failed to decode image: " << path << ", error: " << SDL_GetError();
        return nullptr;
    }

    // Convert surface to RGBA32 which maps to R8G8B8A8 byte order in memory
    SDL_Surface* surface = SDL_ConvertSurface(originalSurface, SDL_PIXELFORMAT_RGBA32);
    SDL_DestroySurface(originalSurface);
    if (!surface) {
        LOG_ERROR() << "Failed to convert surface to RGBA32: " << SDL_GetError();
        return nullptr;
    }

    SDL_GPUTextureCreateInfo textureInfo = {};
    textureInfo.type = SDL_GPU_TEXTURETYPE_2D;
    textureInfo.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    textureInfo.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
    textureInfo.width = surface->w;
    textureInfo.height = surface->h;
    textureInfo.layer_count_or_depth = 1;
    textureInfo.num_levels = 1;

    SDL_GPUTexture* gpuTexture = SDL_CreateGPUTexture(device, &textureInfo);
    if (!gpuTexture) {
        LOG_ERROR() << "Failed to create GPU Texture: " << SDL_GetError();
        SDL_DestroySurface(surface);
        return nullptr;
    }

    SDL_GPUTransferBufferCreateInfo transferBufferInfo = {};
    transferBufferInfo.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    transferBufferInfo.size = surface->pitch * surface->h;

    SDL_GPUTransferBuffer* transferBuffer = SDL_CreateGPUTransferBuffer(device, &transferBufferInfo);
    if (!transferBuffer) {
        LOG_ERROR() << "Failed to create GPU Transfer Buffer: " << SDL_GetError();
        SDL_ReleaseGPUTexture(device, gpuTexture);
        SDL_DestroySurface(surface);
        return nullptr;
    }

    void* map = SDL_MapGPUTransferBuffer(device, transferBuffer, false);
    if (map) {
        std::memcpy(map, surface->pixels, surface->pitch * surface->h);
        SDL_UnmapGPUTransferBuffer(device, transferBuffer);
    } else {
        LOG_ERROR() << "Failed to map GPU Transfer Buffer: " << SDL_GetError();
        SDL_ReleaseGPUTransferBuffer(device, transferBuffer);
        SDL_ReleaseGPUTexture(device, gpuTexture);
        SDL_DestroySurface(surface);
        return nullptr;
    }

    SDL_GPUCommandBuffer* cmdBuf = SDL_AcquireGPUCommandBuffer(device);
    if (!cmdBuf) {
        LOG_ERROR() << "Failed to acquire command buffer: " << SDL_GetError();
        SDL_ReleaseGPUTransferBuffer(device, transferBuffer);
        SDL_ReleaseGPUTexture(device, gpuTexture);
        SDL_DestroySurface(surface);
        return nullptr;
    }

    SDL_GPUCopyPass* copyPass = SDL_BeginGPUCopyPass(cmdBuf);

    SDL_GPUTextureTransferInfo transferInfo = {};
    transferInfo.transfer_buffer = transferBuffer;
    transferInfo.offset = 0;

    SDL_GPUTextureRegion region = {};
    region.texture = gpuTexture;
    region.w = surface->w;
    region.h = surface->h;
    region.d = 1;

    SDL_UploadToGPUTexture(copyPass, &transferInfo, &region, false);

    SDL_EndGPUCopyPass(copyPass);
    SDL_SubmitGPUCommandBuffer(cmdBuf);

    int width = surface->w;
    int height = surface->h;

    SDL_ReleaseGPUTransferBuffer(device, transferBuffer);
    SDL_DestroySurface(surface);

    auto impl = std::make_unique<Impl>();
    impl->device = device;
    impl->texture = gpuTexture;
    impl->width = width;
    impl->height = height;
    impl->path = path;
    return std::shared_ptr<Texture>(new Texture(std::move(impl)));
}

std::shared_ptr<Texture> Texture::createFromRGBA(Renderer& renderer,
                                                 const std::uint8_t* pixels,
                                                 int width,
                                                 int height,
                                                 const std::string& path) {
    return createFromPixels(renderer, pixels, width, height, path, false);
}

std::shared_ptr<Texture> Texture::createFromImage(Renderer& renderer,
                                                  const std::uint8_t* bytes,
                                                  std::size_t size,
                                                  const ImageTextureOptions& options,
                                                  const std::string& name) {
    SDL_IOStream* io = bytes && size > 0 ? SDL_IOFromConstMem(bytes, size) : nullptr;
    SDL_Surface* decoded = io ? IMG_Load_IO(io, true) : nullptr;
    SDL_Surface* surface = decoded ? SDL_ConvertSurface(decoded, SDL_PIXELFORMAT_RGBA32) : nullptr;
    SDL_DestroySurface(decoded);
    if (!surface) {
        LOG_ERROR() << "Failed to decode image: " << name << ", error: " << SDL_GetError();
        return nullptr;
    }
    // Rows can be padded; the upload expects them packed.
    const std::size_t row = static_cast<std::size_t>(surface->w) * 4u;
    std::vector<std::uint8_t> pixels(row * static_cast<std::size_t>(surface->h));
    for (int y = 0; y < surface->h; ++y) {
        std::memcpy(pixels.data() + row * static_cast<std::size_t>(y),
                    static_cast<const std::uint8_t*>(surface->pixels) + surface->pitch * y, row);
    }
    auto texture = createFromPixels(renderer, pixels.data(), surface->w, surface->h, name, options.mipmaps);
    SDL_DestroySurface(surface);
    if (!texture) {
        return nullptr;
    }

    SDL_GPUSamplerCreateInfo info = {};
    info.min_filter = info.mag_filter = options.linearFilter ? SDL_GPU_FILTER_LINEAR : SDL_GPU_FILTER_NEAREST;
    info.mipmap_mode = options.linearFilter ? SDL_GPU_SAMPLERMIPMAPMODE_LINEAR : SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
    info.address_mode_u = info.address_mode_v = info.address_mode_w =
        options.repeat ? SDL_GPU_SAMPLERADDRESSMODE_REPEAT : SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    info.max_lod = 1000.0f;
    texture->m_impl->linearFilter = options.linearFilter;
    texture->m_impl->sampler = SDL_CreateGPUSampler(texture->m_impl->device, &info);
    if (!texture->m_impl->sampler) {
        LOG_ERROR() << "Failed to create sampler for: " << name << ", error: " << SDL_GetError();
        return nullptr;
    }
    return texture;
}

std::shared_ptr<Texture> Texture::createFromPixels(Renderer& renderer,
                                                   const std::uint8_t* pixels,
                                                   int width,
                                                   int height,
                                                   const std::string& path,
                                                   bool mipmaps) {
    if (!renderer.m_impl || !renderer.m_impl->device) {
        LOG_ERROR() << "GPU Device is null in Renderer.";
        return nullptr;
    }
    if (!pixels || width <= 0 || height <= 0) {
        return nullptr;
    }

    SDL_GPUDevice* device = renderer.m_impl->device;

    SDL_GPUTextureCreateInfo textureInfo = {};
    textureInfo.type = SDL_GPU_TEXTURETYPE_2D;
    textureInfo.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    textureInfo.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
    textureInfo.width = width;
    textureInfo.height = height;
    textureInfo.layer_count_or_depth = 1;
    textureInfo.num_levels = 1;
    if (mipmaps) {
        textureInfo.usage |= SDL_GPU_TEXTUREUSAGE_COLOR_TARGET; // needed to generate the levels
        while ((std::max(width, height) >> textureInfo.num_levels) > 0) {
            ++textureInfo.num_levels;
        }
    }

    SDL_GPUTexture* gpuTexture = SDL_CreateGPUTexture(device, &textureInfo);
    if (!gpuTexture) {
        LOG_ERROR() << "Failed to create GPU Texture for: " << path << ", error: " << SDL_GetError();
        return nullptr;
    }

    const Uint32 byteSize = static_cast<Uint32>(width * height * 4);

    SDL_GPUTransferBufferCreateInfo transferBufferInfo = {};
    transferBufferInfo.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    transferBufferInfo.size = byteSize;

    SDL_GPUTransferBuffer* transferBuffer = SDL_CreateGPUTransferBuffer(device, &transferBufferInfo);
    if (!transferBuffer) {
        LOG_ERROR() << "Failed to create GPU Transfer Buffer: " << SDL_GetError();
        SDL_ReleaseGPUTexture(device, gpuTexture);
        return nullptr;
    }

    void* map = SDL_MapGPUTransferBuffer(device, transferBuffer, false);
    if (map) {
        std::memcpy(map, pixels, byteSize);
        SDL_UnmapGPUTransferBuffer(device, transferBuffer);
    } else {
        LOG_ERROR() << "Failed to map GPU Transfer Buffer: " << SDL_GetError();
        SDL_ReleaseGPUTransferBuffer(device, transferBuffer);
        SDL_ReleaseGPUTexture(device, gpuTexture);
        return nullptr;
    }

    SDL_GPUCommandBuffer* cmdBuf = SDL_AcquireGPUCommandBuffer(device);
    if (!cmdBuf) {
        LOG_ERROR() << "Failed to acquire command buffer: " << SDL_GetError();
        SDL_ReleaseGPUTransferBuffer(device, transferBuffer);
        SDL_ReleaseGPUTexture(device, gpuTexture);
        return nullptr;
    }

    SDL_GPUCopyPass* copyPass = SDL_BeginGPUCopyPass(cmdBuf);

    SDL_GPUTextureTransferInfo transferInfo = {};
    transferInfo.transfer_buffer = transferBuffer;
    transferInfo.offset = 0;

    SDL_GPUTextureRegion region = {};
    region.texture = gpuTexture;
    region.w = width;
    region.h = height;
    region.d = 1;

    SDL_UploadToGPUTexture(copyPass, &transferInfo, &region, false);

    SDL_EndGPUCopyPass(copyPass);
    if (textureInfo.num_levels > 1) {
        SDL_GenerateMipmapsForGPUTexture(cmdBuf, gpuTexture);
    }
    SDL_SubmitGPUCommandBuffer(cmdBuf);
    SDL_ReleaseGPUTransferBuffer(device, transferBuffer);

    auto impl = std::make_unique<Impl>();
    impl->device = device;
    impl->texture = gpuTexture;
    impl->width = width;
    impl->height = height;
    impl->path = path;
    return std::shared_ptr<Texture>(new Texture(std::move(impl)));
}

} // namespace thengine
