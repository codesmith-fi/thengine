#pragma once
#include "thengine/animation/RigidAnimation.h"
#include "thengine/graphics3d/Vertex3D.h"
#include "thengine/vfs/VirtualFileSystem.h"
#include <array>
#include <map>
#include <string>

namespace thengine::animation {
inline constexpr std::size_t MaxBones = 64;
using BonePalette = std::array<Matrix4x4, MaxBones>;

struct SkinnedModel {
    // GPU layout for skinned.vert only. localPos.x packs four 6-bit indices,
    // the four tint channels hold their normalized weights.
    std::vector<g3d::Vertex3D> vertices;
    std::vector<uint32_t> indices;
    std::array<float, 4> color{1,1,1,1};
    std::vector<std::size_t> joints;
    std::vector<Matrix4x4> inverseBind;
    std::map<std::string, std::shared_ptr<const RigidClip>> clips;

    // Output belongs to the calling instance. World placement is applied at draw time.
    void palette(std::span<const Matrix4x4> pose, BonePalette& output) const;
};

// Throws std::runtime_error for malformed or unsupported models.
SkinnedModel loadSkinnedModel(const std::string& path,
    const vfs::VirtualFileSystem& fs = vfs::VirtualFileSystem::global());
}
