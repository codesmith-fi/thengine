#include "PostProcessLayer.h"
#include "SandboxGame.h"
#include "thengine/Input.h"
#include "thengine/Renderer.h"
#include "thengine/graphics/Shader.h"
#include "thengine/graphics/SpriteBatch.h"
#include "thengine/graphics3d/Primitives3D.h"
#include "thengine/math/Quaternion.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <utility>

namespace {

// std140 layout matching assets/shaders/vignette.frag.
struct VignetteParams {
    float color[4]; // rgb = edge color, a = strength
    float shape[4]; // inner radius, outer radius, aspect, unused
};

constexpr std::array<std::pair<int, int>, 3> kWindowSizes = {{
    {WINDOW_WIDTH, WINDOW_HEIGHT},
    {800, 600},
    {1000, 500},
}};

} // namespace

PostProcessLayer::PostProcessLayer(SandboxGame* game) : m_game(game) {
    if (!m_game) return;

    namespace g3d = thengine::g3d;
    thengine::Renderer& renderer = m_game->getRenderer();
    m_meshRenderer = std::make_unique<g3d::MeshRenderer3D>(renderer);

    g3d::MeshData3D cube = g3d::Primitives3D::createCube(1.6f);
    m_cube = g3d::Mesh3D::create(renderer, std::move(cube.vertices), std::move(cube.indices));
    g3d::MeshData3D sphere = g3d::Primitives3D::createIcosphere(3, 0.8f);
    m_sphere = g3d::Mesh3D::create(renderer, std::move(sphere.vertices), std::move(sphere.indices));

    auto vignette = thengine::Shader::loadFromFile(renderer, "assets/shaders/vignette.frag", 1, 1);
    m_vignettePass = thengine::FullscreenPass::create(renderer, vignette);

    m_camera.position = thengine::Vector3(0.0f, 1.5f, 6.0f);
    m_camera.lookAt(thengine::Vector3(0.0f, 0.0f, 0.0f));
}

void PostProcessLayer::update(float deltaTime) {
    if (!m_game) return;

    m_time += deltaTime;
    m_game->m_fpsCounter.update(deltaTime);

    if (thengine::Input::isKeyJustPressed(thengine::Key::V)) {
        m_vignetteEnabled = !m_vignetteEnabled;
    }
    if (thengine::Input::isKeyJustPressed(thengine::Key::H)) {
        m_halfResolution = !m_halfResolution;
    }
    if (thengine::Input::isKeyJustPressed(thengine::Key::R)) {
        m_windowSizeIndex = (m_windowSizeIndex + 1) % kWindowSizes.size();
        m_game->setWindowSize(kWindowSizes[m_windowSizeIndex].first,
                              kWindowSizes[m_windowSizeIndex].second);
    }
    if (thengine::Input::isKeyJustPressed(thengine::Key::F)) {
        m_game->setFullscreen(!m_game->isFullscreen());
    }
}

// Recreates the target only when the wanted size changes.
bool PostProcessLayer::ensureSceneTarget(int width, int height) {
    if (!m_sceneTarget || m_sceneTarget->getWidth() != width ||
        m_sceneTarget->getHeight() != height) {
        m_sceneTarget = thengine::RenderTarget::create(m_game->getRenderer(), width, height);
    }
    return m_sceneTarget != nullptr;
}

void PostProcessLayer::render() {
    if (!m_game) return;

    thengine::Renderer& renderer = m_game->getRenderer();
    int width = 0;
    int height = 0;
    renderer.getActiveTargetPixelSize(width, height);
    if (width <= 0 || height <= 0) return;

    const int divisor = m_halfResolution ? 2 : 1;
    if (!ensureSceneTarget(std::max(1, width / divisor), std::max(1, height / divisor))) return;

    const float aspect = static_cast<float>(width) / static_cast<float>(height);

    // 1. 3D scene into the offscreen target; pop returns to whatever was active.
    renderer.clear(24, 32, 56, 255);
    renderer.pushRenderTarget(m_sceneTarget->getTexture());
    renderScene(aspect);
    renderer.popRenderTarget();

    // 2. Offscreen target through the vignette shader to the active target.
    if (m_vignettePass) {
        const VignetteParams params = {
            {0.0f, 0.0f, 0.0f, m_vignetteEnabled ? 0.9f : 0.0f},
            {0.35f, 0.95f, aspect, 0.0f},
        };
        m_vignettePass->draw({m_sceneTarget->getTexture()}, &params, sizeof(params));
    }

    // 3. HUD on top, unaffected by the effect.
    renderHud(height);
}

void PostProcessLayer::renderScene(float aspect) {
    using thengine::Matrix4x4;
    using thengine::Quaternion;
    using thengine::Vector3;

    m_camera.setPerspective(1.04719755f, aspect, 0.1f, 100.0f);

    thengine::g3d::StarLight3D light;
    light.position = Vector3(6.0f, 8.0f, 8.0f);
    m_meshRenderer->setStarLight(light);

    if (!m_meshRenderer->begin(m_camera)) return;

    if (m_cube) {
        thengine::g3d::Material3D material;
        material.baseColor = thengine::Color(230, 140, 60, 255);
        const Quaternion spin = Quaternion::fromAxisAngle(Vector3(0.3f, 1.0f, 0.0f).normalized(), m_time * 0.7f);
        m_meshRenderer->drawMesh(*m_cube, spin.toMatrix4x4(), material);
    }
    if (m_sphere) {
        constexpr int kSphereCount = 6;
        for (int i = 0; i < kSphereCount; ++i) {
            const float angle = m_time * 0.4f + static_cast<float>(i) * 6.2831853f / kSphereCount;
            thengine::g3d::Material3D material;
            material.baseColor = (i % 2 == 0) ? thengine::Color(90, 170, 240, 255)
                                              : thengine::Color(120, 220, 130, 255);
            m_meshRenderer->drawMesh(
                *m_sphere,
                Matrix4x4::createTranslation(std::cos(angle) * 3.4f, 0.0f, std::sin(angle) * 3.4f),
                material);
        }
    }
    m_meshRenderer->end();
}

void PostProcessLayer::renderHud(int screenHeight) {
    if (!m_game->m_debugFont) return;

    m_game->m_spriteBatch->begin();
    m_game->m_spriteBatch->drawString(
        m_game->m_debugFont,
        std::format("Näkymä: {}x{} | Vinjetti: {} | FPS: {:.0f}", m_sceneTarget->getWidth(),
                    m_sceneTarget->getHeight(), m_vignetteEnabled ? "päällä" : "pois",
                    m_game->m_fpsCounter.getFps()),
        thengine::Vector2(20.0f, 20.0f), thengine::Color(255, 255, 255, 255));
    m_game->m_spriteBatch->drawString(
        m_game->m_debugFont, "V=Vinjetti | H=Puolikas | R=Koko | F=Koko näyttö | TAB=Vaihda",
        thengine::Vector2(20.0f, static_cast<float>(screenHeight) - 40.0f),
        thengine::Color(0, 255, 0, 255));
    m_game->m_spriteBatch->end();
}
