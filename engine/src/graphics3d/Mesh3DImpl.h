#pragma once

#include "thengine/graphics3d/Mesh3D.h"

#include <SDL3/SDL_gpu.h>
#include <cstdint>

namespace thengine::g3d {

struct Mesh3D::Impl {
    SDL_GPUDevice* device = nullptr;
    SDL_GPUBuffer* vertexBuffer = nullptr;
    SDL_GPUBuffer* indexBuffer = nullptr;
    uint32_t gpuVertexCount = 0;
    uint32_t gpuIndexCount = 0;
};

} // namespace thengine::g3d
