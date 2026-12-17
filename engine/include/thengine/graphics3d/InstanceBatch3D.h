#pragma once

#include "thengine/math/Matrix4x4.h"
#include "thengine/math/Vector3.h"
#include "thengine/primitives/Color.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace thengine::g3d {

/**
 * Max instances packed into one GPU draw chunk (Zero-Alloc View packer).
 * Larger visible sets are flushed in successive full-capacity draws.
 */
inline constexpr std::size_t kMaxMeshInstances3D = 1024;

/** CPU-side instance record (world-space model; renderer applies camera-relative). */
struct MeshInstance3D {
    Matrix4x4 model = Matrix4x4::identity();
    Color color{255, 255, 255, 255};
};

/**
 * Fixed-capacity packer for culled scene objects.
 * No heap growth; tryPush returns false when full (caller flushes + retries).
 */
struct InstanceBatch3D {
    std::array<MeshInstance3D, kMaxMeshInstances3D> items{};
    uint32_t count = 0;

    void clear() noexcept { count = 0; }

    [[nodiscard]] bool empty() const noexcept { return count == 0; }
    [[nodiscard]] bool full() const noexcept {
        return count >= static_cast<uint32_t>(kMaxMeshInstances3D);
    }
    [[nodiscard]] std::size_t capacity() const noexcept { return kMaxMeshInstances3D; }
    [[nodiscard]] uint32_t size() const noexcept { return count; }

    [[nodiscard]] const MeshInstance3D *data() const noexcept { return items.data(); }

    bool tryPush(const MeshInstance3D &instance) noexcept {
        if (full()) {
            return false;
        }
        items[count++] = instance;
        return true;
    }
};

/**
 * GPU vertex-rate instance layout (slot 1): column-major model + RGBA.
 * Must match mesh3d_instanced.vert attribute packing.
 */
struct alignas(16) MeshInstanceGPU {
    float model[16] = {
        1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1,
    };
    float color[4] = {1.0f, 1.0f, 1.0f, 1.0f};
};

static_assert(sizeof(MeshInstanceGPU) == 80, "MeshInstanceGPU must be 80 bytes");
static_assert(alignof(MeshInstanceGPU) == 16, "MeshInstanceGPU 16-byte aligned");

[[nodiscard]] inline MeshInstanceGPU toGpuInstance(const MeshInstance3D &src,
                                                   const Vector3 &cameraPos) noexcept {
    MeshInstanceGPU gpu;
    Matrix4x4 rel = src.model;
    rel.m[12] -= cameraPos.x;
    rel.m[13] -= cameraPos.y;
    rel.m[14] -= cameraPos.z;
    for (int i = 0; i < 16; ++i) {
        gpu.model[i] = rel.m[i];
    }
    gpu.color[0] = static_cast<float>(src.color.r) / 255.0f;
    gpu.color[1] = static_cast<float>(src.color.g) / 255.0f;
    gpu.color[2] = static_cast<float>(src.color.b) / 255.0f;
    gpu.color[3] = static_cast<float>(src.color.a) / 255.0f;
    return gpu;
}

} // namespace thengine::g3d
