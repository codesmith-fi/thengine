#pragma once

#include <string>
#include <memory>
#include "thengine/ui/UIWidget.h"
#include "thengine/utils/Event.h"

namespace thengine {

class Renderer;
struct WindowContext;
struct SDLContext;

class Game {
public:
    Game(const std::string& title = "thengine Game", int width = 800, int height = 600);
    virtual ~Game();

    // Prevent copy/move
    Game(const Game&) = delete;
    Game& operator=(const Game&) = delete;
    Game(Game&&) = delete;
    Game& operator=(Game&&) = delete;

    // Core loop
    int run();

    // Configuration
    void setFramerateLimit(int fps) noexcept;

    // State getters
    [[nodiscard]] float getDeltaTime() const noexcept;
    [[nodiscard]] float getTotalGameTime() const noexcept;
    [[nodiscard]] float getRealizedFPS() const noexcept;

    static Event<MouseButtonEvent&>& getMouseButtonPressedEvent() {
        static Event<MouseButtonEvent&> ev;
        return ev;
    }

protected:
    virtual void onInitialize();
    virtual void onLoadContent();
    virtual bool onUpdate(float deltaTime);
    virtual void onRender(float deltaTime);
    virtual void onReleaseContent();
    virtual void onShutdown();

    Renderer& getRenderer() { return *m_renderer; }

private:
    std::string m_title;
    int m_width;
    int m_height;
    bool m_isRunning;
    
    int m_fpsLimit;
    float m_deltaTime;
    float m_totalGameTime;
    float m_realizedFPS;

    std::unique_ptr<SDLContext> m_sdlContext;
    std::unique_ptr<WindowContext> m_windowContext;
    std::unique_ptr<Renderer> m_renderer;
};

} // namespace thengine
