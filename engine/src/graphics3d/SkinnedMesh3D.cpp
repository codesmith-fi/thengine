#include "thengine/graphics3d/SkinnedMesh3D.h"
#include "thengine/graphics/Shader.h"
#include "thengine/graphics/Texture.h"
#include "thengine/graphics3d/Mesh3D.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace thengine::g3d {

SkinnedPipelines3D SkinnedPipelines3D::create(Renderer& renderer, MeshRenderer3D& meshes, CullMode3D cullMode) {
    SkinnedPipelines3D result;
    PipelineOptions3D options;
    options.cullMode = cullMode;
    auto load = [&](const char* vert, const char* frag, uint32_t samplers) -> std::shared_ptr<Pipeline3D> {
        auto v = Shader::loadFromFile(renderer, vert, 0, 3);
        auto f = Shader::loadFromFile(renderer, frag, samplers, 2);
        return v && f ? meshes.createPipeline(v, f, options) : nullptr;
    };
    result.plain = load("assets/shaders/3d/skinned.vert", "assets/shaders/3d/mesh3d.frag", 0);
    result.textured = load("assets/shaders/3d/skinned_textured.vert", "assets/shaders/3d/mesh3d_textured.frag", 1);
    return result;
}

bool SkinnedPipelines3D::isValid() const noexcept {
    return plain && plain->isValid() && textured && textured->isValid();
}

std::shared_ptr<SkinnedMesh3D> SkinnedMesh3D::create(Renderer& renderer, const animation::SkinnedModel& model) {
    return create(renderer, model, {});
}

std::shared_ptr<SkinnedMesh3D> SkinnedMesh3D::create(Renderer& renderer, const animation::SkinnedModel& model,
                                                     const Options& options) {
    struct Group {
        std::array<float, 4> color;
        int texture;
        std::vector<Vertex3D> vertices;
        std::vector<uint32_t> indices;
    };
    auto result = std::make_shared<SkinnedMesh3D>();
    const bool share = options.shareTextures && options.shareTextures->textures_.size() == model.textures.size();
    if (share) result->textures_ = options.shareTextures->textures_;
    else result->textures_.resize(model.textures.size());

    std::vector<Group> groups;
    for (const auto& part : model.parts) {
        if (options.include && !options.include(part)) continue;
        int texture = part.texture;
        if (texture >= 0) {
            const auto& image = model.textures.at(std::size_t(texture));
            auto& loaded = result->textures_[std::size_t(texture)];
            if (!loaded) {
                loaded = Texture::createFromImage(renderer, image.image.data(), image.image.size(),
                                                  {image.linearFilter, image.repeat, true}, image.name);
            }
            if (!loaded) texture = -1; // Logged by Texture. The plain colour remains.
        }
        auto group = std::find_if(groups.begin(), groups.end(), [&](const Group& g) {
            return g.texture == texture && g.color == part.color;
        });
        if (group == groups.end()) group = groups.insert(group, Group{part.color, texture, {}, {}});
        const auto base = uint32_t(group->vertices.size());
        const auto first = model.vertices.begin() + part.firstVertex;
        group->vertices.insert(group->vertices.end(), first, first + part.vertexCount);
        for (uint32_t i = 0; i < part.indexCount; ++i)
            group->indices.push_back(model.indices.at(part.firstIndex + i) - part.firstVertex + base);
    }
    for (auto& group : groups) {
        auto mesh = Mesh3D::create(renderer, std::move(group.vertices), std::move(group.indices));
        if (!mesh || !mesh->isUploaded()) return nullptr;
        result->batches_.push_back({group.color, group.texture, std::move(mesh)});
    }
    return result->batches_.empty() ? nullptr : result;
}

void SkinnedMesh3D::draw(MeshRenderer3D& meshes, const SkinnedPipelines3D& pipelines, const Matrix4x4& world,
                         const animation::BonePalette& palette, const Material3D& material) const {
    auto tint = [](uint8_t channel, float factor) {
        return uint8_t(std::lround(float(channel) * std::clamp(factor, 0.0f, 1.0f)));
    };
    for (const auto& batch : batches_) {
        const Texture* texture = batch.texture >= 0 ? textures_[std::size_t(batch.texture)].get() : nullptr;
        Material3D own = material;
        own.baseColor = {tint(material.baseColor.r, batch.color[0]), tint(material.baseColor.g, batch.color[1]),
                         tint(material.baseColor.b, batch.color[2]), tint(material.baseColor.a, batch.color[3])};
        const auto& pipeline = texture ? pipelines.textured : pipelines.plain;
        if (!pipeline) continue; // Null would mean the renderer's unskinned default.
        meshes.drawMesh(*batch.mesh, world, own, pipeline, nullptr, 0, 2,
                        palette.data(), sizeof(palette), 2, true, texture);
    }
}
}
