#pragma once
#include "thengine/animation/SkinnedModel.h"
#include "thengine/graphics/Shader.h"
#include "thengine/graphics3d/Mesh3D.h"
#include "thengine/graphics3d/MeshRenderer3D.h"
#include <utility>

namespace demo {
class FishDemo {
    thengine::animation::SkinnedModel fish;
    thengine::animation::RigidPlayer cruise, sprint;
    thengine::animation::BonePalette palette{};
    std::shared_ptr<thengine::g3d::Pipeline3D> pipeline;
    std::shared_ptr<thengine::g3d::Mesh3D> mesh;
public:
    FishDemo(thengine::Renderer& renderer, thengine::g3d::MeshRenderer3D& meshes)
        : fish(thengine::animation::loadSkinnedModel("assets/models/fish.gltf")),
          cruise(fish.clips.at("Cruise")), sprint(fish.clips.at("Sprint")) {
        cruise.loop = sprint.loop = true;
        auto vert = thengine::Shader::loadFromFile(renderer,"assets/shaders/3d/skinned.vert",0,3);
        auto frag = thengine::Shader::loadFromFile(renderer,"assets/shaders/3d/mesh3d.frag",0,2);
        if (!vert || !frag) return;
        thengine::g3d::PipelineOptions3D options;
        options.cullMode = thengine::g3d::CullMode3D::None;
        pipeline = meshes.createPipeline(vert,frag,options);
        mesh = thengine::g3d::Mesh3D::create(renderer,std::move(fish.vertices),std::move(fish.indices));
    }

    bool ready() const { return mesh && pipeline; }
    void advance(float dt) {
        cruise.advance(dt);
        sprint.advance(dt);
    }
    void draw(thengine::g3d::MeshRenderer3D& meshes) {
        using namespace thengine;
        auto instance = [&](animation::RigidPlayer& player, float y, Color tint) {
            fish.palette(player.resolve(),palette);
            g3d::Material3D material;
            material.baseColor = tint;
            const auto model = Matrix4x4::createTranslation(0,y,0);
            meshes.drawMesh(*mesh,model,material,pipeline,nullptr,0,2,
                            palette.data(),sizeof(palette),2,true);
        };
        instance(cruise,0.68f,{51,209,255,255});
        instance(sprint,-0.68f,{255,153,51,255});
    }
};
}
