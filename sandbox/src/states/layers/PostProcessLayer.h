#pragma once
#include "thengine/core/GameStateLayer.h"
#include "thengine/graphics/FullscreenPass.h"
#include "thengine/graphics/RenderTarget.h"
#include "thengine/graphics3d/Camera3D.h"
#include "thengine/graphics3d/Mesh3D.h"
#include "thengine/graphics3d/MeshRenderer3D.h"

#include <cstddef>
#include <memory>

class SandboxGame;

class PostProcessLayer : public thengine::GameStateLayer {
public:
    explicit PostProcessLayer(SandboxGame* game);
    ~PostProcessLayer() override = default;

    void update(float deltaTime) override;
    void render() override;

private:
    bool ensureSceneTarget(int width, int height);
    void renderScene(float aspect);
    void renderHud(int screenHeight);

    SandboxGame* m_game;
    std::unique_ptr<thengine::g3d::MeshRenderer3D> m_meshRenderer;
    std::shared_ptr<thengine::g3d::Mesh3D> m_cube;
    std::shared_ptr<thengine::g3d::Mesh3D> m_sphere;
    std::shared_ptr<thengine::RenderTarget> m_sceneTarget;
    std::shared_ptr<thengine::FullscreenPass> m_vignettePass;
    thengine::g3d::Camera3D m_camera;
    float m_time = 0.0f;
    bool m_vignetteEnabled = true;
    bool m_halfResolution = false;
    std::size_t m_windowSizeIndex = 0;
};
