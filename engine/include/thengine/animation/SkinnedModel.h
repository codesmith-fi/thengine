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

// A base colour image, still encoded (PNG or JPEG).
struct ModelTexture {
    std::string name;
    std::vector<uint8_t> image;
    bool linearFilter = true;
    bool repeat = true;
};

// One primitive of the model: a range of SkinnedModel::vertices and indices.
struct ModelPart {
    std::string name;     // Of the glTF node, for example "Knight_Helmet".
    std::string material;
    std::array<float, 4> color{1,1,1,1};
    int texture = -1;     // Into SkinnedModel::textures. -1 = colour only.
    uint32_t firstVertex = 0, vertexCount = 0;
    uint32_t firstIndex = 0, indexCount = 0; // Indices count from vertex 0 of the model.
};

struct SkinnedModel {
    // All parts together. GPU layout for the skinned shaders only: localPos.x packs
    // four 6-bit indices, the four tint channels hold their normalized weights,
    // and localPos.yz is the texture coordinate (zero without a texture).
    std::vector<g3d::Vertex3D> vertices;
    std::vector<uint32_t> indices;
    std::array<float, 4> color{1,1,1,1}; // Of the first part.
    std::vector<std::size_t> joints;
    std::vector<Matrix4x4> inverseBind;
    std::map<std::string, std::shared_ptr<const RigidClip>> clips;
    std::vector<ModelPart> parts;
    std::vector<ModelTexture> textures;

    // Output belongs to the calling instance. World placement is applied at draw time.
    void palette(std::span<const Matrix4x4> pose, BonePalette& output) const;
};

// Throws std::runtime_error for malformed or unsupported models. A texture that
// cannot be read is logged and its parts keep their plain colour.
// g3d::SkinnedMesh3D uploads and draws the result.
SkinnedModel loadSkinnedModel(const std::string& path,
    const vfs::VirtualFileSystem& fs = vfs::VirtualFileSystem::global());
}
