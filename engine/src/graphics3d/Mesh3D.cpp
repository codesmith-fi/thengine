#include "thengine/graphics3d/Mesh3D.h"
#include "graphics3d/Mesh3DImpl.h"
#include "graphics/GpuPimpl.h"
#include "thengine/DebugLogger.h"
#include "thengine/Renderer.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_gpu.h>

#include <algorithm>
#include <cmath>
#include <cstring>

namespace thengine::g3d {

Mesh3D::Mesh3D(std::vector<Vertex3D> vertices,
               std::vector<uint32_t> indices,
               float boundingRadius,
               std::unique_ptr<Impl> impl)
    : m_vertices(std::move(vertices))
    , m_indices(std::move(indices))
    , m_boundingRadius(boundingRadius)
    , m_impl(std::move(impl)) {}

Mesh3D::~Mesh3D() {
    if (m_impl && m_impl->device) {
        if (m_impl->vertexBuffer) {
            SDL_ReleaseGPUBuffer(m_impl->device, m_impl->vertexBuffer);
            m_impl->vertexBuffer = nullptr;
        }
        if (m_impl->indexBuffer) {
            SDL_ReleaseGPUBuffer(m_impl->device, m_impl->indexBuffer);
            m_impl->indexBuffer = nullptr;
        }
    }
}

bool Mesh3D::isUploaded() const noexcept {
    return m_impl && m_impl->vertexBuffer && m_impl->indexBuffer && m_impl->gpuIndexCount > 0;
}

uint32_t Mesh3D::vertexCount() const noexcept {
    return m_impl ? m_impl->gpuVertexCount : 0;
}

uint32_t Mesh3D::indexCount() const noexcept {
    return m_impl ? m_impl->gpuIndexCount : 0;
}

std::shared_ptr<Mesh3D> Mesh3D::create(Renderer& renderer,
                                       std::vector<Vertex3D> vertices,
                                       std::vector<uint32_t> indices) {
    if (!renderer.m_impl || !renderer.m_impl->device) {
        LOG_ERROR() << "Mesh3D::create: GPU device is null.";
        return nullptr;
    }
    if (vertices.empty() || indices.empty()) {
        LOG_ERROR() << "Mesh3D::create: vertices or indices are empty.";
        return nullptr;
    }

    SDL_GPUDevice* device = renderer.m_impl->device;
    const Uint32 vertexBytes = static_cast<Uint32>(vertices.size() * sizeof(Vertex3D));
    const Uint32 indexBytes = static_cast<Uint32>(indices.size() * sizeof(uint32_t));

    SDL_GPUBufferCreateInfo vbInfo = {};
    vbInfo.usage = SDL_GPU_BUFFERUSAGE_VERTEX;
    vbInfo.size = vertexBytes;
    SDL_GPUBuffer* vertexBuffer = SDL_CreateGPUBuffer(device, &vbInfo);
    if (!vertexBuffer) {
        LOG_ERROR() << "Mesh3D::create: failed to create vertex buffer: " << SDL_GetError();
        return nullptr;
    }

    SDL_GPUBufferCreateInfo ibInfo = {};
    ibInfo.usage = SDL_GPU_BUFFERUSAGE_INDEX;
    ibInfo.size = indexBytes;
    SDL_GPUBuffer* indexBuffer = SDL_CreateGPUBuffer(device, &ibInfo);
    if (!indexBuffer) {
        LOG_ERROR() << "Mesh3D::create: failed to create index buffer: " << SDL_GetError();
        SDL_ReleaseGPUBuffer(device, vertexBuffer);
        return nullptr;
    }

    SDL_GPUTransferBufferCreateInfo tbInfo = {};
    tbInfo.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    tbInfo.size = vertexBytes + indexBytes;
    SDL_GPUTransferBuffer* transferBuffer = SDL_CreateGPUTransferBuffer(device, &tbInfo);
    if (!transferBuffer) {
        LOG_ERROR() << "Mesh3D::create: failed to create transfer buffer: " << SDL_GetError();
        SDL_ReleaseGPUBuffer(device, indexBuffer);
        SDL_ReleaseGPUBuffer(device, vertexBuffer);
        return nullptr;
    }

    void* mapped = SDL_MapGPUTransferBuffer(device, transferBuffer, false);
    if (!mapped) {
        LOG_ERROR() << "Mesh3D::create: failed to map transfer buffer: " << SDL_GetError();
        SDL_ReleaseGPUTransferBuffer(device, transferBuffer);
        SDL_ReleaseGPUBuffer(device, indexBuffer);
        SDL_ReleaseGPUBuffer(device, vertexBuffer);
        return nullptr;
    }

    std::memcpy(mapped, vertices.data(), vertexBytes);
    std::memcpy(static_cast<char*>(mapped) + vertexBytes, indices.data(), indexBytes);
    SDL_UnmapGPUTransferBuffer(device, transferBuffer);

    SDL_GPUCommandBuffer* uploadCmd = SDL_AcquireGPUCommandBuffer(device);
    if (!uploadCmd) {
        LOG_ERROR() << "Mesh3D::create: failed to acquire upload command buffer: " << SDL_GetError();
        SDL_ReleaseGPUTransferBuffer(device, transferBuffer);
        SDL_ReleaseGPUBuffer(device, indexBuffer);
        SDL_ReleaseGPUBuffer(device, vertexBuffer);
        return nullptr;
    }

    SDL_GPUCopyPass* copyPass = SDL_BeginGPUCopyPass(uploadCmd);
    if (!copyPass) {
        LOG_ERROR() << "Mesh3D::create: failed to begin copy pass: " << SDL_GetError();
        SDL_SubmitGPUCommandBuffer(uploadCmd);
        SDL_ReleaseGPUTransferBuffer(device, transferBuffer);
        SDL_ReleaseGPUBuffer(device, indexBuffer);
        SDL_ReleaseGPUBuffer(device, vertexBuffer);
        return nullptr;
    }

    SDL_GPUTransferBufferLocation vbSrc = {};
    vbSrc.transfer_buffer = transferBuffer;
    vbSrc.offset = 0;
    SDL_GPUBufferRegion vbDst = {};
    vbDst.buffer = vertexBuffer;
    vbDst.offset = 0;
    vbDst.size = vertexBytes;
    SDL_UploadToGPUBuffer(copyPass, &vbSrc, &vbDst, false);

    SDL_GPUTransferBufferLocation ibSrc = {};
    ibSrc.transfer_buffer = transferBuffer;
    ibSrc.offset = vertexBytes;
    SDL_GPUBufferRegion ibDst = {};
    ibDst.buffer = indexBuffer;
    ibDst.offset = 0;
    ibDst.size = indexBytes;
    SDL_UploadToGPUBuffer(copyPass, &ibSrc, &ibDst, false);

    SDL_EndGPUCopyPass(copyPass);
    SDL_SubmitGPUCommandBuffer(uploadCmd);
    SDL_ReleaseGPUTransferBuffer(device, transferBuffer);

    float maxRadiusSq = 0.0f;
    for (const Vertex3D& v : vertices) {
        maxRadiusSq = std::max(maxRadiusSq, v.position.lengthSquared());
    }
    const float boundingRadius = std::sqrt(maxRadiusSq);

    auto impl = std::make_unique<Impl>();
    impl->device = device;
    impl->vertexBuffer = vertexBuffer;
    impl->indexBuffer = indexBuffer;
    impl->gpuVertexCount = static_cast<uint32_t>(vertices.size());
    impl->gpuIndexCount = static_cast<uint32_t>(indices.size());

    return std::shared_ptr<Mesh3D>(
        new Mesh3D(std::move(vertices), std::move(indices), boundingRadius, std::move(impl)));
}

} // namespace thengine::g3d
