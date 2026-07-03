#include "thengine/Game.h"
#include "thengine/Renderer.h"
#include "thengine/Input.h"
#include "thengine/ui/UIManager.h"
#include "thengine/ui/UIWindow.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_timer.h>
#include <SDL3/SDL_video.h>
#include <iostream>
#include "thengine/DebugLogger.h"

namespace thengine {

struct WindowContext {
    SDL_Window* window = nullptr;

    ~WindowContext() {
        if (window) {
            SDL_DestroyWindow(window);
        }
    }
};

// Internal RAII helper for SDL subsystems
struct SDLContext {
  SDLContext() {
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS)) {
      LOG_ERROR() << "Failed to initialize SDL3: " << SDL_GetError();
    }
  }
  ~SDLContext() { SDL_Quit(); }
};

Game::Game(const std::string &title, int width, int height)
    : m_title(title), m_width(width), m_height(height), m_isRunning(false),
      m_fpsLimit(-1), m_deltaTime(0.0f), m_totalGameTime(0.0f),
      m_realizedFPS(0.0f) {}

Game::~Game() = default;

float Game::getDeltaTime() const noexcept { return m_deltaTime; }
float Game::getTotalGameTime() const noexcept { return m_totalGameTime; }
float Game::getRealizedFPS() const noexcept { return m_realizedFPS; }
void Game::setFramerateLimit(int fps) noexcept { m_fpsLimit = fps; }

// Empty implementations for lifecycle hooks
void Game::onInitialize() {}
void Game::onLoadContent() {}
bool Game::onUpdate(float /*deltaTime*/) { return true; }
void Game::onRender(float /*deltaTime*/) {}
void Game::onReleaseContent() {}
void Game::onShutdown() {}

int Game::run() {
  m_sdlContext = std::make_unique<SDLContext>();

  m_windowContext = std::make_unique<WindowContext>();
  m_windowContext->window = SDL_CreateWindow(m_title.c_str(), m_width, m_height, 0);
  if (!m_windowContext->window) {
    LOG_ERROR() << "Failed to create SDL window: " << SDL_GetError();
    return -1;
  }

  // Use the Renderer private constructor
  m_renderer = std::unique_ptr<Renderer>(new Renderer(m_windowContext->window));

  onInitialize();
  onLoadContent();

  m_isRunning = true;
  Uint64 lastTimeMs = SDL_GetTicks();
  Uint64 fpsTimerMs = lastTimeMs;
  Uint32 frameCount = 0;

  while (m_isRunning) {
    Uint64 currentTimeMs = SDL_GetTicks();
    float dt = static_cast<float>(currentTimeMs - lastTimeMs) / 1000.0f;
    lastTimeMs = currentTimeMs;

    m_deltaTime = dt;
    m_totalGameTime = static_cast<float>(currentTimeMs);

    thengine::Input::clearMouseWheelDelta();

    SDL_Event event;
    while (SDL_PollEvent(&event)) {
      if (event.type == SDL_EVENT_QUIT) {
        m_isRunning = false;
      } else if (event.type == SDL_EVENT_MOUSE_WHEEL) {
        thengine::Input::setMouseWheelDelta(event.wheel.y);
      } else if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
        MouseButtonEvent mouseEvent{ static_cast<float>(event.button.x), static_cast<float>(event.button.y), false };
        for (auto* window : UIManager::getInstance().getWindows()) {
            if (window && window->isVisible()) {
                if (window->onMouseButtonPressed(mouseEvent.x, mouseEvent.y)) {
                    mouseEvent.handled = true;
                    break;
                }
            }
        }
        if (!mouseEvent.handled) {
            getMouseButtonPressedEvent().invoke(mouseEvent);
        }
      }
    }

    if (!onUpdate(dt)) {
      m_isRunning = false;
    }
    if (m_renderer->beginFrame()) {
      onRender(dt);
      m_renderer->endFrame();
    }

    // Frame timing and limiting
    frameCount++;
    if (currentTimeMs - fpsTimerMs >= 1000) {
      m_realizedFPS = static_cast<float>(frameCount);
      frameCount = 0;
      fpsTimerMs = currentTimeMs;
    }

    if (m_fpsLimit > 0) {
      float targetFrameTimeMs = 1000.0f / static_cast<float>(m_fpsLimit);
      Uint64 elapsedTimeMs = SDL_GetTicks() - currentTimeMs;

      if (static_cast<float>(elapsedTimeMs) < targetFrameTimeMs) {
        SDL_Delay(static_cast<Uint32>(targetFrameTimeMs - elapsedTimeMs));
      }

      // Re-read time after delay to keep dt accurate for next frame
      lastTimeMs = SDL_GetTicks();
    }
  }

  onReleaseContent();
  onShutdown();

  return 0;
}

} // namespace thengine
