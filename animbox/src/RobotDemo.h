#pragma once
#include "thengine/animation/SkinnedModel.h"
#include "thengine/graphics3d/SkinnedMesh3D.h"

namespace demo {
// Base colour textures three ways:
// - one character of several meshes with an embedded atlas, drawn twice, the
//   second time with a tint
// - the sword as a mesh of its own, so that it can change hands (G)
// - a still floor without a skin, with a repeating texture in its own file
class RobotDemo {
    thengine::animation::SkinnedModel model, ground;
    thengine::animation::RigidPlayer walk, wave;
    thengine::animation::BonePalette palette{}, still{};
    thengine::g3d::SkinnedPipelines3D pipelines;
    std::shared_ptr<thengine::g3d::SkinnedMesh3D> body, sword, floor;
    bool swordLeft = true;
public:
    RobotDemo(thengine::Renderer& renderer, thengine::g3d::MeshRenderer3D& meshes)
        : model(thengine::animation::loadSkinnedModel("assets/models/robot.glb")),
          ground(thengine::animation::loadSkinnedModel("assets/models/floor.gltf")),
          walk(model.clips.at("Walk")), wave(model.clips.at("Wave")),
          pipelines(thengine::g3d::SkinnedPipelines3D::create(renderer, meshes)) {
        using namespace thengine;
        walk.loop = wave.loop = true;
        auto isSword = [](const animation::ModelPart& part) { return part.name == "Robot_Sword"; };
        body = g3d::SkinnedMesh3D::create(renderer, model,
            {[=](const animation::ModelPart& part) { return !isSword(part); }, nullptr});
        sword = g3d::SkinnedMesh3D::create(renderer, model, {isSword, body});
        floor = g3d::SkinnedMesh3D::create(renderer, ground);
        ground.palette(animation::RigidPlayer(ground.clips.at("@rest")).resolve(), still);
    }

    bool ready() const { return body && sword && floor && pipelines.isValid(); }
    void swapSword() { swordLeft = !swordLeft; }
    void advance(float dt) {
        walk.advance(dt);
        wave.advance(dt);
    }
    void draw(thengine::g3d::MeshRenderer3D& meshes) {
        using M = thengine::Matrix4x4;
        thengine::g3d::Material3D material;
        material.specular = 0.15f;
        floor->draw(meshes, pipelines, M::createTranslation(0, -1.15f, 0), still, material);

        model.palette(walk.resolve(), palette);
        const auto left = M::createTranslation(-0.9f, -1.15f, 0) * M::createRotationY(0.35f);
        body->draw(meshes, pipelines, left, palette, material);
        if (swordLeft) sword->draw(meshes, pipelines, left, palette, material);

        model.palette(wave.resolve(), palette);
        const auto right = M::createTranslation(0.95f, -1.15f, 0);
        if (!swordLeft) sword->draw(meshes, pipelines, right, palette, material);
        material.baseColor = {150, 235, 170, 255};
        body->draw(meshes, pipelines, right, palette, material);
    }
};
}
