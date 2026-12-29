#include "thengine/Game.h"
#include "thengine/Input.h"
#include "thengine/Renderer.h"
#include "thengine/animation/AnimationMachine.h"
#include "thengine/graphics3d/Camera3D.h"
#include "thengine/graphics3d/Mesh3D.h"
#include "thengine/graphics3d/MeshRenderer3D.h"
#include "thengine/graphics3d/Primitives3D.h"
#include <cmath>
#include <utility>
#include <string_view>
#include "IKDemo.h"
#include "FishDemo.h"
#include "RobotDemo.h"
#include "TurretDemo.h"
#include "GearGraph.h"

namespace {
using namespace thengine;
using namespace thengine::animation;
using namespace thengine::g3d;

class AnimBox final : public Game {
    AnimationMachine gear{demo::gearGraph()};
    bool deploy = true;
    float elapsed = 0;
    int scene = 0;
    demo::TurretDemo turret;
    std::unique_ptr<demo::FishDemo> fish;
    std::unique_ptr<demo::RobotDemo> robot;
    float motion = 0;
    Camera3D camera;
    std::unique_ptr<MeshRenderer3D> meshes;
    std::shared_ptr<Mesh3D> cube, sphere;
public:
    explicit AnimBox(int initial) : Game("AnimBox | Tab scene | G reverse | Space pause | Esc quit", 1100, 720), scene(initial) {}

    void onLoadContent() override {
        meshes = std::make_unique<MeshRenderer3D>(getRenderer());
        auto upload = [&](MeshData3D data) {
            return Mesh3D::create(getRenderer(), std::move(data.vertices), std::move(data.indices));
        };
        cube = upload(Primitives3D::createCube(1));
        sphere = upload(Primitives3D::createIcosphere(3, 0.5f));
        camera.position = {1.5f, 0.6f, 5};
        camera.lookAt({0, 0, 0});
        fish = std::make_unique<demo::FishDemo>(getRenderer(), *meshes);
        if (!fish->ready()) {
            fish.reset();
            if (scene == 3) scene = 0;
        }
        robot = std::make_unique<demo::RobotDemo>(getRenderer(), *meshes);
        if (!robot->ready()) {
            robot.reset();
            if (scene == 5) scene = 0;
        }
    }

    bool onUpdate(float dt) override {
        if (Input::isKeyJustPressed(Key::Tab)) {
            scene = (scene + 1) % 6;
            if (scene == 3 && !fish) scene = 4;
            if (scene == 5 && !robot) scene = 0;
        }
        if (Input::isKeyJustPressed(Key::G)) {
            if (scene == 4) turret.reverse();
            else if (scene == 5) robot->swapSword();
            else if (scene == 0) deploy = !deploy;
        }
        if (scene == 4 && !gear.paused) turret.update(dt);
        if (Input::isKeyJustPressed(Key::Space)) gear.paused = !gear.paused;
        gear.setParameter(0, deploy);
        gear.advance(dt);
        if (scene == 3 && !gear.paused) fish->advance(dt);
        if (scene == 5 && !gear.paused) robot->advance(dt);
        if (!gear.paused) motion += dt;
        elapsed += dt;
        return !Input::isKeyJustPressed(Key::Escape);
    }

    void onRender(float) override {
        auto& renderer = getRenderer();
        int w = 0, h = 0;
        renderer.getActiveTargetPixelSize(w, h);
        if (!cube || !sphere || w <= 0 || h <= 0) return;
        renderer.clear(16, 23, 39, 255);
        camera.setPerspective(0.82f, float(w) / h, 0.1f, 100);
        StarLight3D light;
        light.position = {3, 4, 6};
        meshes->setStarLight(light);
        if (!meshes->begin(camera)) return;
        using M = Matrix4x4;
        const auto body = M::createTranslation(0.45f * std::sin(elapsed), 0.85f, 0)
                        * M::createRotationZ(0.12f * std::sin(1.4f * elapsed));
        const auto parts = gear.resolve(body);
        auto draw = [&](Mesh3D& mesh, const M& frame, Vector3 size, Color color) {
            Material3D mat;
            mat.baseColor = color;
            meshes->drawMesh(mesh, frame * M::createScale(size.x, size.y, size.z), mat);
        };
        if (scene == 3) {
            fish->draw(*meshes);
            meshes->end();
            return;
        }
        if (scene == 5) {
            robot->draw(*meshes);
            meshes->end();
            return;
        }
        if (scene != 0) {
            auto primitive = [&](bool ball, const M& frame, Vector3 size, Color color) {
                draw(ball ? *sphere : *cube, frame, size, color);
            };
            if (scene == 4) turret.render(primitive);
            else demo::renderIK(scene, motion, primitive);
            meshes->end();
            return;
        }
        draw(*cube, body * M::createTranslation(0, 0.22f, 0), {3.6f, 0.44f, 1}, {64, 125, 185, 255});
        draw(*cube, parts[0], {0.19f, 1, 0.22f}, {240, 150, 45, 255});
        draw(*cube, parts[1], {0.14f, 1, 0.17f}, {190, 213, 230, 255});
        for (const auto& part : parts)
            draw(*sphere, part * M::createTranslation(0, 0.5f, 0), {0.29f, 0.29f, 0.34f}, {95, 106, 122, 255});
        const auto axle = parts[1] * M::createTranslation(0, -0.5f, 0);
        draw(*sphere, axle, {0.57f, 0.57f, 0.28f}, {52, 60, 75, 255});
        draw(*sphere, axle, {0.25f, 0.25f, 0.38f}, {240, 150, 45, 255});
        meshes->end();
    }

    void onReleaseContent() override {
        robot.reset();
        fish.reset();
        sphere.reset();
        cube.reset();
        meshes.reset();
    }
};
}

int main(int argc, char** argv) {
    const std::string_view mode = argc > 1 ? argv[1] : "";
    return AnimBox(mode == "--legs" ? 1 : mode == "--arm" ? 2 : mode == "--fish" ? 3 : mode == "--turret" ? 4 : mode == "--robot" ? 5 : 0).run();
}
