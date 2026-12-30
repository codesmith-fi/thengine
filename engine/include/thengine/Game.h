#pragma once

#include <string>
#include <memory>
#include "thengine/ui/UIWidget.h"
#include "thengine/utils/Event.h"

namespace thengine {

class Renderer;
struct WindowContext;
struct SDLContext;

/** Window presentation mode (SDL-free; mapped inside Game.cpp). */
enum class DisplayMode : int {
    Windowed = 0,
    BorderlessFullscreen = 1, /**< Borderless desktop / fullscreen desktop. */
    Fullscreen = 2,           /**< Exclusive mode when available. */
};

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
    /** Request native pixel density (default true). Set before run() or in onPreWindowCreate(). */
    void setHighPixelDensity(bool enabled) noexcept { m_highPixelDensity = enabled; }

    // Window / display (SDL-free public API; PIMPL keeps SDL in Game.cpp)
    [[nodiscard]] int getWindowWidth() const noexcept;
    [[nodiscard]] int getWindowHeight() const noexcept;
    /**
     * Path to a PNG (or other SDL_image format) used as the OS window icon.
     * Relative paths resolve against the executable directory (same as assets).
     * Call before run() / onPreWindowCreate; applied right after window create.
     */
    void setWindowIconPath(std::string path);
    /** Resize the client area; updates logical width/height on success. */
    bool setWindowSize(int width, int height);
    /** true → BorderlessFullscreen; prefer setDisplayMode for exclusive. */
    void setFullscreen(bool enabled);
    [[nodiscard]] bool isFullscreen() const noexcept;
    void setDisplayMode(DisplayMode mode);
    [[nodiscard]] DisplayMode getDisplayMode() const noexcept;
    /** Toggle GPU present mode between VSYNC and IMMEDIATE/MAILBOX. */
    void setVSync(bool enabled);
    [[nodiscard]] bool isVSyncEnabled() const noexcept;
    /** Desktop/native size for the window's current display. */
    bool getDisplayNativeSize(int &width, int &height) const;
    /**
     * Writable per-user directory (SDL_GetPrefPath). Empty on failure.
     * Trailing separator included when non-empty.
     */
    [[nodiscard]] static std::string getWritablePrefPath(const std::string &org,
                                                         const std::string &app);

    /**
     * Enable/disable SDL text input (IME / TEXT_INPUT events).
     * Required for name fields and debug consoles on Windows/IME;
     * safe no-op if the window is not ready. Re-syncs if the flag drifts
     * from SDL_TextInputActive.
     */
    void setTextInputEnabled(bool enabled);
    [[nodiscard]] bool isTextInputEnabled() const noexcept;

    /** Enable/disable SDL relative mouse mode (cursor locked + raw dx/dy deltas). */
    void setRelativeMouseMode(bool enabled);
    [[nodiscard]] bool isRelativeMouseMode() const noexcept;

    /**
     * UTF-8 clipboard read (SDL_GetClipboardText). Empty on failure.
     * SDL buffer is freed inside the engine — callers never see the raw pointer.
     */
    [[nodiscard]] static std::string getClipboardText();
    /** Put UTF-8 text on the system clipboard (SDL_SetClipboardText). */
    static bool setClipboardText(const std::string &text);

    // State getters
    [[nodiscard]] float getDeltaTime() const noexcept;
    [[nodiscard]] float getTotalGameTime() const noexcept;
    [[nodiscard]] float getRealizedFPS() const noexcept;
    [[nodiscard]] bool hasWindowFocus() const noexcept;

    static Event<MouseButtonEvent&>& getMouseButtonPressedEvent() {
        static Event<MouseButtonEvent&> ev;
        return ev;
    }

protected:
    /**
     * Called after SDL init, before the window is created. Override to load
     * persisted size / display mode into setWindowSize / setDisplayMode.
     */
    virtual void onPreWindowCreate();
    virtual void onInitialize();
    virtual void onLoadContent();
    virtual bool onUpdate(float deltaTime);
    virtual void onRender(float deltaTime);
    virtual void onReleaseContent();
    virtual void onShutdown();
    /**
     * Called when the OS window loses input focus or is minimized
     * (SDL_EVENT_WINDOW_FOCUS_LOST / SDL_EVENT_WINDOW_MINIMIZED).
     */
    virtual void onWindowFocusLost();
    /**
     * Called when the OS window regains input focus or is restored
     * (SDL_EVENT_WINDOW_FOCUS_GAINED / SDL_EVENT_WINDOW_RESTORED).
     */
    virtual void onWindowFocusGained();

    Renderer& getRenderer() { return *m_renderer; }

private:
    std::string m_title;
    std::string m_windowIconPath;
    int m_width;
    int m_height;
    bool m_highPixelDensity = true;
    bool m_fullscreen = false;
    DisplayMode m_displayMode = DisplayMode::Windowed;
    bool m_isRunning;
    bool m_textInputEnabled = false;
    bool m_hasWindowFocus = true;

    void syncWindowSizeFromOs();
    void applyDisplayModeInternal(DisplayMode mode);
    /** Re-apply m_title to the SDL window (resize / mode changes, etc.). */
    void syncWindowTitle();
    /** Load m_windowIconPath and apply via SDL_SetWindowIcon (no-op if empty). */
    void syncWindowIcon();
    
    int m_fpsLimit;
    float m_deltaTime;
    float m_totalGameTime;
    float m_realizedFPS;

    std::unique_ptr<SDLContext> m_sdlContext;
    std::unique_ptr<WindowContext> m_windowContext;
    std::unique_ptr<Renderer> m_renderer;
};

} // namespace thengine
