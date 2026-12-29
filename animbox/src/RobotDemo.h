#pragma once
#include "thengine/animation/SkinnedModel.h"
#include "thengine/graphics3d/SkinnedMesh3D.h"

namespace demo {
// A textured character of several meshes, drawn twice. Only one carries the
// sword, which is uploaded as its own mesh and follows the same palette.
class RobotDemo {
    thengine::animation::SkinnedModel model;
    thengine::animation::RigidPlayer walk, wave;
    thengine::animation::BonePalette palette{};
    thengine::g3d::SkinnedPipelines3D pipelines;
    std::shared_ptr<thengine::g3d::SkinnedMesh3D> body, sword;
public:
    RobotDemo(thengine::Renderer& renderer, thengine::g3d::MeshRenderer3D& meshes)
        : model(thengine::animation::loadSkinnedModel("assets/models/robot.glb")),
          walk(model.clips.at("Walk")), wave(model.clips.at("Wave")),
          pipelines(thengine::g3d::SkinnedPipelines3D::create(renderer, meshes)) {
        using namespace thengine;
        walk.loop = wave.loop = true;
        auto isSword = [](const animation::ModelPart& part) { return part.name == "Robot_Sword"; };
        body = g3d::SkinnedMesh3D::create(renderer, model,
            {[=](const animation::ModelPart& part) { return !isSword(part); }, nullptr});
        sword = g3d::SkinnedMesh3D::create(renderer, model, {isSword, body});
    }

    bool ready() const { return body && sword && pipelines.isValid(); }
    void advance(float dt) {
        walk.advance(dt);
        wave.advance(dt);
    }
    void draw(thengine::g3d::MeshRenderer3D& meshes) {
        using M = thengine::Matrix4x4;
        thengine::g3d::Material3D material;
        material.specular = 0.15f;
        model.palette(walk.resolve(), palette);
        const auto left = M::createTranslation(-0.9f, -1.15f, 0) * M::createRotationY(0.35f);
        body->draw(meshes, pipelines, left, palette, material);
        sword->draw(meshes, pipelines, left, palette, material);
        model.palette(wave.resolve(), palette);
        body->draw(meshes, pipelines, M::createTranslation(0.95f, -1.15f, 0), palette, material);
    }
};
}
