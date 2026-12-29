#pragma once
#include "thengine/animation/SkinnedModel.h"
#include "thengine/graphics3d/MeshRenderer3D.h"
#include <functional>
#include <memory>
#include <vector>

namespace thengine::g3d {
class Mesh3D;

// The pipelines of skinned meshes. Create once and share between all models.
struct SkinnedPipelines3D {
    std::shared_ptr<Pipeline3D> plain, textured;

    static SkinnedPipelines3D create(Renderer& renderer, MeshRenderer3D& meshes,
                                     CullMode3D cullMode = CullMode3D::Back);
    [[nodiscard]] bool isValid() const noexcept;
};

/**
 * A SkinnedModel on the GPU, with its textures. Parts that share a colour and
 * a texture become one draw. One object serves every instance of the model:
 * pass each instance's own palette and placement to draw().
 */
class SkinnedMesh3D {
public:
    struct Options {
        // Picks the parts to upload. Empty = all. Models can carry every weapon
        // at once: make one mesh per item and draw it with the same palette.
        std::function<bool(const animation::ModelPart&)> include;
        // Another mesh of the same model whose textures are reused.
        std::shared_ptr<const SkinnedMesh3D> shareTextures;
    };

    // Null when nothing was included or the GPU upload failed.
    static std::shared_ptr<SkinnedMesh3D> create(Renderer& renderer, const animation::SkinnedModel& model,
                                                 const Options& options);
    static std::shared_ptr<SkinnedMesh3D> create(Renderer& renderer, const animation::SkinnedModel& model);

    // Between MeshRenderer3D::begin() and end(). Keep this object alive until end().
    // The material's base colour tints the model. Never culled: animation can
    // leave the rest pose's bounds.
    void draw(MeshRenderer3D& meshes, const SkinnedPipelines3D& pipelines, const Matrix4x4& world,
              const animation::BonePalette& palette, const Material3D& material = {}) const;

    [[nodiscard]] std::size_t drawCount() const noexcept { return batches_.size(); }

private:
    struct Batch {
        std::array<float, 4> color;
        int texture;
        std::shared_ptr<Mesh3D> mesh;
    };
    std::vector<Batch> batches_;
    std::vector<std::shared_ptr<Texture>> textures_; // As in SkinnedModel::textures.
};
}
