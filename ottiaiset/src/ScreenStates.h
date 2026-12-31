#pragma once

// The aquarium's existing engine state manager owns exactly one scene at a
// time. A scene renders its own background; its HUD is a separate layer.
#include "thengine/core/GameState.h"
#include "thengine/core/GameStateLayer.h"
#include "thengine/core/GameStateManager.h"
#include <functional>
#include <memory>
#include <utility>

namespace ottiaiset {

enum class Screen { World, Collection, Habitat, Lineage };

class ScreenHudLayer final : public thengine::GameStateLayer {
public:
    explicit ScreenHudLayer(std::function<void()> draw) : m_draw(std::move(draw)) {}
    void update(float) override {}
    void render() override { m_draw(); }
private:
    std::function<void()> m_draw;
};

class AquariumScreen final : public thengine::GameState {
public:
    AquariumScreen(std::function<void(float)> update, std::function<void()> draw,
                   std::function<void()> enter, std::function<void()> hud)
        : m_update(std::move(update)), m_draw(std::move(draw)), m_enter(std::move(enter)) {
        addLayer(std::make_shared<ScreenHudLayer>(std::move(hud)));
    }
    void onEnter() override { if(m_enter) m_enter(); }
    bool update(float dt) override { m_update(dt); return thengine::GameState::update(dt); }
    void render() override { m_draw(); thengine::GameState::render(); }
private:
    std::function<void(float)> m_update;
    std::function<void()> m_draw, m_enter;
};

class AquariumScreens {
public:
    void add(Screen screen, std::function<void(float)> update, std::function<void()> draw,
             std::function<void()> hud, std::function<void()> enter = {}) {
        m_manager.addState(static_cast<int>(screen),
            std::make_shared<AquariumScreen>(std::move(update),std::move(draw),std::move(enter),std::move(hud)));
    }
    void activate(Screen screen) {
        if(m_active && m_current==screen) return;
        m_current=screen;
        m_manager.activateState(static_cast<int>(screen));
        m_active=true;
    }
    [[nodiscard]] Screen current() const { return m_current; }
    bool update(float dt) { return m_manager.update(dt); }
    void render() { m_manager.render(); }
private:
    thengine::GameStateManager m_manager;
    Screen m_current=Screen::World;
    bool m_active=false;
};

} // namespace ottiaiset
