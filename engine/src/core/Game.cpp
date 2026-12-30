#include "thengine/Game.h"
#include "thengine/Renderer.h"
#include "thengine/Input.h"
#include "../input/ControllerState.h"
#include "../input/TouchState.h"
#include "thengine/ui/UIManager.h"
#include "thengine/ui/UIWindow.h"
#include "thengine/vfs/VirtualFileSystem.h"
#include "vfs/AssetReadHelper.h"

#include <SDL3/SDL_clipboard.h>
#include <SDL3/SDL_error.h>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_iostream.h>
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_messagebox.h>
#include <SDL3/SDL_stdinc.h>
#include <SDL3/SDL_surface.h>
#include <SDL3/SDL_timer.h>
#include <SDL3/SDL_version.h>
#include <SDL3/SDL_video.h>
#include <SDL3_image/SDL_image.h>
#include <filesystem>
#include <iostream>
#include <utility>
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
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS | SDL_INIT_GAMEPAD |
                  SDL_INIT_AUDIO)) {
      LOG_ERROR() << "Failed to initialize SDL3: " << SDL_GetError();
    }
  }
  ~SDLContext() {
    thengine::detail::resetTouches();
    thengine::detail::shutdownControllers();
    SDL_Quit();
  }
};

Game::Game(const std::string &title, int width, int height)
    : m_title(title), m_width(width), m_height(height), m_isRunning(false),
      m_fpsLimit(-1), m_deltaTime(0.0f), m_totalGameTime(0.0f),
      m_realizedFPS(0.0f) {}

Game::~Game() = default;

float Game::getDeltaTime() const noexcept { return m_deltaTime; }
float Game::getTotalGameTime() const noexcept { return m_totalGameTime; }
float Game::getRealizedFPS() const noexcept { return m_realizedFPS; }
bool Game::hasWindowFocus() const noexcept { return m_hasWindowFocus; }
void Game::setFramerateLimit(int fps) noexcept { m_fpsLimit = fps; }

void Game::syncWindowTitle() {
  if (!m_windowContext || !m_windowContext->window || m_title.empty()) {
    return;
  }
  if (!SDL_SetWindowTitle(m_windowContext->window, m_title.c_str())) {
    LOG_WARN() << "SDL_SetWindowTitle failed: " << SDL_GetError();
  }
}

void Game::setWindowIconPath(std::string path) {
  m_windowIconPath = std::move(path);
  if (m_windowContext && m_windowContext->window) {
    syncWindowIcon();
  }
}

void Game::syncWindowIcon() {
  if (!m_windowContext || !m_windowContext->window || m_windowIconPath.empty()) {
    return;
  }
  std::vector<uint8_t> iconBytes;
  std::string readErr;
  if (!vfs::detail::readAssetBytes(m_windowIconPath, iconBytes, &readErr) ||
      iconBytes.empty()) {
    LOG_WARN() << "Failed to read window icon '" << m_windowIconPath
               << "': " << readErr;
    return;
  }
  SDL_IOStream *io = SDL_IOFromConstMem(iconBytes.data(), iconBytes.size());
  if (!io) {
    LOG_WARN() << "Failed to create IOStream for window icon '"
               << m_windowIconPath << "': " << SDL_GetError();
    return;
  }
  SDL_Surface *icon = IMG_Load_IO(io, true);
  if (!icon) {
    LOG_WARN() << "Failed to decode window icon '" << m_windowIconPath
               << "': " << SDL_GetError();
    return;
  }
  if (!SDL_SetWindowIcon(m_windowContext->window, icon)) {
    LOG_WARN() << "SDL_SetWindowIcon failed: " << SDL_GetError();
  }
  SDL_DestroySurface(icon);
}

int Game::getWindowWidth() const noexcept { return m_width; }
int Game::getWindowHeight() const noexcept { return m_height; }

void Game::syncWindowSizeFromOs() {
  if (!m_windowContext || !m_windowContext->window) {
    return;
  }
  int logicalW = 0;
  int logicalH = 0;
  const bool haveLogical =
      SDL_GetWindowSize(m_windowContext->window, &logicalW, &logicalH) &&
      logicalW > 0 && logicalH > 0;

  // Prefer drawable pixels so WINDOW_* / UI match VectorBatch + ortho.
  int pixelW = 0;
  int pixelH = 0;
  if (SDL_GetWindowSizeInPixels(m_windowContext->window, &pixelW, &pixelH) &&
      pixelW > 0 && pixelH > 0) {
    m_width = pixelW;
    m_height = pixelH;
    if (haveLogical) {
      thengine::Input::setMousePixelScale(
          static_cast<float>(pixelW) / static_cast<float>(logicalW),
          static_cast<float>(pixelH) / static_cast<float>(logicalH));
    } else {
      const float density = SDL_GetWindowPixelDensity(m_windowContext->window);
      thengine::Input::setMousePixelScale(density, density);
    }
    return;
  }
  if (haveLogical) {
    m_width = logicalW;
    m_height = logicalH;
    thengine::Input::setMousePixelScale(1.0f, 1.0f);
  }
}

bool Game::setWindowSize(int width, int height) {
  if (width <= 0 || height <= 0) {
    return false;
  }
  if (!m_windowContext || !m_windowContext->window) {
    m_width = width;
    m_height = height;
    return true;
  }
  // Client-area resize only makes sense in windowed mode.
  if (m_displayMode != DisplayMode::Windowed) {
    applyDisplayModeInternal(DisplayMode::Windowed);
  }
  // Convert target drawable pixel dimensions into SDL logical window units on HiDPI displays.
  const float density = SDL_GetWindowPixelDensity(m_windowContext->window);
  const float safeDensity = (density > 0.05f) ? density : 1.0f;
  const int reqLogicalW =
      std::max(1, static_cast<int>(std::lround(static_cast<float>(width) / safeDensity)));
  const int reqLogicalH =
      std::max(1, static_cast<int>(std::lround(static_cast<float>(height) / safeDensity)));
  if (!SDL_SetWindowSize(m_windowContext->window, reqLogicalW, reqLogicalH)) {
    LOG_WARN() << "SDL_SetWindowSize failed: " << SDL_GetError();
    return false;
  }
  SDL_SyncWindow(m_windowContext->window);
  syncWindowSizeFromOs();
  // Size-only change: drop stale drawable cache. Present mode is unchanged
  // (fullscreen→windowed already ran notifySurfaceChanged above).
  if (m_renderer) {
    m_renderer->invalidateSwapchainSize();
  }
  syncWindowTitle();
  LOG_INFO() << "Window resized to " << m_width << "x" << m_height;
  return true;
}

void Game::applyDisplayModeInternal(DisplayMode mode) {
  if (!m_windowContext || !m_windowContext->window) {
    m_displayMode = mode;
    m_fullscreen = (mode != DisplayMode::Windowed);
    return;
  }

  SDL_Window *window = m_windowContext->window;

  auto finishModeChange = [this](DisplayMode applied, const char *label) {
    m_displayMode = applied;
    m_fullscreen = (applied != DisplayMode::Windowed);
    syncWindowSizeFromOs();
    // Display-mode switches rebuild the GPU swapchain; re-apply present mode
    // and drop stale drawable sizes so bloom/UI match the new surface.
    if (m_renderer) {
      m_renderer->notifySurfaceChanged();
    }
    syncWindowTitle();
    LOG_INFO() << "Display mode: " << label << " (" << m_width << "x"
               << m_height << ")";
  };

  if (mode == DisplayMode::Windowed) {
    if (!SDL_SetWindowFullscreen(window, false)) {
      LOG_WARN() << "SDL_SetWindowFullscreen(false) failed: " << SDL_GetError();
    }
    // Clear any exclusive mode so a later fullscreen request is borderless
    // unless Fullscreen is chosen again.
    SDL_SetWindowFullscreenMode(window, nullptr);
    SDL_SyncWindow(window);
    finishModeChange(DisplayMode::Windowed, "WINDOWED");
    return;
  }

  if (mode == DisplayMode::BorderlessFullscreen) {
    // NULL mode → borderless desktop fullscreen.
    if (!SDL_SetWindowFullscreenMode(window, nullptr)) {
      LOG_WARN() << "SDL_SetWindowFullscreenMode(null) failed: "
                 << SDL_GetError();
    }
    if (!SDL_SetWindowFullscreen(window, true)) {
      LOG_WARN() << "SDL_SetWindowFullscreen(true) failed: " << SDL_GetError();
      return;
    }
    SDL_SyncWindow(window);
    finishModeChange(DisplayMode::BorderlessFullscreen, "BORDERLESS WINDOW");
    return;
  }

  // Exclusive fullscreen: pick closest mode to the requested client size.
  const SDL_DisplayID display = SDL_GetDisplayForWindow(window);
  if (!display) {
    LOG_WARN() << "SDL_GetDisplayForWindow failed: " << SDL_GetError()
               << " — falling back to borderless";
    applyDisplayModeInternal(DisplayMode::BorderlessFullscreen);
    return;
  }

  SDL_DisplayMode closest = {};
  int wantW = m_width > 0 ? m_width : 1920;
  int wantH = m_height > 0 ? m_height : 1080;
  if (const SDL_DisplayMode *desk = SDL_GetDesktopDisplayMode(display)) {
    const float dens = (desk->pixel_density > 0.05f) ? desk->pixel_density : 1.0f;
    const int deskPxW = static_cast<int>(std::lround(static_cast<float>(desk->w) * dens));
    const int deskPxH = static_cast<int>(std::lround(static_cast<float>(desk->h) * dens));
    if (wantW <= 1280 && wantH <= 720 && deskPxW > wantW && deskPxH > wantH) {
      wantW = deskPxW;
      wantH = deskPxH;
    }
  }
  if (!SDL_GetClosestFullscreenDisplayMode(display, wantW, wantH, 0.0f, true,
                                           &closest)) {
    LOG_WARN() << "SDL_GetClosestFullscreenDisplayMode failed: "
               << SDL_GetError() << " — falling back to borderless";
    applyDisplayModeInternal(DisplayMode::BorderlessFullscreen);
    return;
  }

  if (!SDL_SetWindowFullscreenMode(window, &closest)) {
    LOG_WARN() << "SDL_SetWindowFullscreenMode failed: " << SDL_GetError()
               << " — falling back to borderless";
    applyDisplayModeInternal(DisplayMode::BorderlessFullscreen);
    return;
  }
  if (!SDL_SetWindowFullscreen(window, true)) {
    LOG_WARN() << "SDL_SetWindowFullscreen(true) failed: " << SDL_GetError();
    SDL_SetWindowFullscreenMode(window, nullptr);
    return;
  }
  SDL_SyncWindow(window);
  finishModeChange(DisplayMode::Fullscreen, "FULLSCREEN");
}

void Game::setFullscreen(bool enabled) {
  setDisplayMode(enabled ? DisplayMode::BorderlessFullscreen
                         : DisplayMode::Windowed);
}

void Game::setDisplayMode(DisplayMode mode) {
  applyDisplayModeInternal(mode);
}

DisplayMode Game::getDisplayMode() const noexcept { return m_displayMode; }

bool Game::isFullscreen() const noexcept {
  return m_displayMode != DisplayMode::Windowed;
}

void Game::setVSync(bool enabled) {
  if (m_renderer) {
    m_renderer->setVSync(enabled);
  }
}

bool Game::isVSyncEnabled() const noexcept {
  return m_renderer && m_renderer->isVSyncEnabled();
}

bool Game::getDisplayNativeSize(int &width, int &height) const {
  width = 0;
  height = 0;
  if (!m_windowContext || !m_windowContext->window) {
    return false;
  }
  const SDL_DisplayID display =
      SDL_GetDisplayForWindow(m_windowContext->window);
  if (!display) {
    LOG_WARN() << "SDL_GetDisplayForWindow failed: " << SDL_GetError();
    return false;
  }
  const SDL_DisplayMode *mode = SDL_GetDesktopDisplayMode(display);
  if (!mode) {
    LOG_WARN() << "SDL_GetDesktopDisplayMode failed: " << SDL_GetError();
    return false;
  }
  const float dens = (mode->pixel_density > 0.05f) ? mode->pixel_density : 1.0f;
  width = static_cast<int>(std::lround(static_cast<float>(mode->w) * dens));
  height = static_cast<int>(std::lround(static_cast<float>(mode->h) * dens));
  return width > 0 && height > 0;
}

std::string Game::getWritablePrefPath(const std::string &org,
                                      const std::string &app) {
  char *path = SDL_GetPrefPath(org.c_str(), app.c_str());
  if (!path) {
    LOG_WARN() << "SDL_GetPrefPath failed: " << SDL_GetError();
    return {};
  }
  std::string result(path);
  SDL_free(path);
  return result;
}

void Game::setTextInputEnabled(bool enabled) {
  if (!m_windowContext || !m_windowContext->window) {
    m_textInputEnabled = enabled;
    return;
  }
  // Re-sync when our flag drifted from SDL (e.g. Windows IME left active after
  // a state change). Avoid no-op only when both agree.
  const bool sdlActive = SDL_TextInputActive(m_windowContext->window);
  if (m_textInputEnabled == enabled && sdlActive == enabled) {
    return;
  }
  if (enabled) {
    if (!SDL_StartTextInput(m_windowContext->window)) {
      LOG_WARN() << "SDL_StartTextInput failed: " << SDL_GetError();
      m_textInputEnabled = false;
      return;
    }
  } else {
    if (!SDL_StopTextInput(m_windowContext->window)) {
      LOG_WARN() << "SDL_StopTextInput failed: " << SDL_GetError();
    }
  }
  m_textInputEnabled = enabled;
}

bool Game::isTextInputEnabled() const noexcept { return m_textInputEnabled; }

void Game::setRelativeMouseMode(bool enabled) {
  if (!m_windowContext || !m_windowContext->window) {
    return;
  }
  if (!SDL_SetWindowRelativeMouseMode(m_windowContext->window, enabled)) {
    LOG_WARN() << "SDL_SetWindowRelativeMouseMode(" << enabled
               << ") failed: " << SDL_GetError();
  }
}

bool Game::isRelativeMouseMode() const noexcept {
  if (!m_windowContext || !m_windowContext->window) {
    return false;
  }
  return SDL_GetWindowRelativeMouseMode(m_windowContext->window);
}

std::string Game::getClipboardText() {
  char *text = SDL_GetClipboardText();
  if (!text) {
    LOG_WARN() << "SDL_GetClipboardText failed: " << SDL_GetError();
    return {};
  }
  std::string result(text);
  SDL_free(text);
  return result;
}

bool Game::setClipboardText(const std::string &text) {
  if (!SDL_SetClipboardText(text.c_str())) {
    LOG_WARN() << "SDL_SetClipboardText failed: " << SDL_GetError();
    return false;
  }
  return true;
}

// Empty implementations for lifecycle hooks
void Game::onPreWindowCreate() {}
void Game::onInitialize() {}
void Game::onLoadContent() {}
bool Game::onUpdate(float /*deltaTime*/) { return true; }
void Game::onRender(float /*deltaTime*/) {}
void Game::onReleaseContent() {}
void Game::onShutdown() {}
void Game::onWindowFocusLost() {}
void Game::onWindowFocusGained() {}

int Game::run() {
  m_sdlContext = std::make_unique<SDLContext>();

  // Resolve relative asset paths (e.g. "assets/...") against the executable
  // directory so the app works regardless of the process working directory.
  std::string resolvedBaseDir;
  if (const char* basePath = SDL_GetBasePath()) {
    resolvedBaseDir = basePath;
    std::error_code ec;
    std::filesystem::current_path(basePath, ec);
    if (ec) {
      LOG_WARN() << "Failed to set working directory to '" << basePath
                 << "': " << ec.message();
    } else {
      LOG_INFO() << "Working directory set to: " << basePath;
    }
  } else {
    LOG_WARN() << "SDL_GetBasePath failed: " << SDL_GetError()
               << " — asset loads will use the process working directory";
  }

  // Configure default VFS mounts before onPreWindowCreate() and Renderer init.
  // Games may still add custom mounts or override settings in onPreWindowCreate().
  {
    auto &vfs = vfs::VirtualFileSystem::global();
    const std::filesystem::path baseFs =
        resolvedBaseDir.empty() ? std::filesystem::current_path()
                                : vfs::detail::utf8ToFsPath(resolvedBaseDir);
    const std::filesystem::path paksDir = baseFs / "paks";
    const std::filesystem::path assetsDir = baseFs / "assets";

    auto toUtf8 = [](const std::filesystem::path &p) {
      const auto u8 = p.u8string();
      return std::string(reinterpret_cast<const char *>(u8.data()), u8.size());
    };

#ifdef THENGINE_DEFAULT_PAK_ONLY
    std::vector<std::string> autoMountErrors;
    vfs.setMode(vfs::MountMode::PakOnly);
    if (!vfs.hasMountedPaks()) {
      std::size_t mounted = vfs.mountPaksInDirectory(toUtf8(paksDir), 0, &autoMountErrors);
      if (mounted == 0) {
        mounted = vfs.mountPaksInDirectory(toUtf8(baseFs), 0, &autoMountErrors);
      }
      for (const auto &err : autoMountErrors) {
        LOG_ERROR() << "VFS auto-mount error: " << err;
      }
      if (mounted == 0) {
        LOG_ERROR() << "VFS PakOnly mode found 0 valid PAK archive(s) in '"
                    << toUtf8(paksDir) << "' or '" << toUtf8(baseFs) << "'";
      } else {
        LOG_INFO() << "VFS initialized in PakOnly mode (" << mounted
                   << " PAK archive(s) mounted)";
      }
    }
#else
    if (!vfs.hasMountedDirectories() && !vfs.hasMountedPaks()) {
      vfs.setMode(vfs::MountMode::LooseFirst);
      std::error_code ec;
      if (std::filesystem::is_directory(assetsDir, ec) && !ec) {
        auto res = vfs.mountDirectory("assets", toUtf8(assetsDir), 10);
        if (!res.ok) {
          LOG_WARN() << "VFS failed to mount loose assets dir: " << res.error;
        }
      }
      if (std::filesystem::is_directory(paksDir, ec) && !ec) {
        std::vector<std::string> mountErrors;
        const std::size_t mounted =
            vfs.mountPaksInDirectory(toUtf8(paksDir), 0, &mountErrors);
        for (const auto &err : mountErrors) {
          LOG_WARN() << "VFS PAK mount warning: " << err;
        }
        if (mounted > 0) {
          LOG_INFO() << "VFS mounted " << mounted
                     << " PAK archive(s) alongside loose assets";
        }
      }
    }
#endif
  }

  // Games load persisted resolution / display mode here (window not yet open).
  onPreWindowCreate();

  // In PakOnly mode, fail fast with a clear diagnostic if no valid PAK archives
  // are mounted (neither auto-mounted nor mounted by onPreWindowCreate()).
  if (vfs::VirtualFileSystem::global().getMode() == vfs::MountMode::PakOnly &&
      !vfs::VirtualFileSystem::global().hasMountedPaks()) {
    const std::string title =
        (m_title.empty() ? std::string("thengine") : m_title) +
        " — missing asset packs";
    const char *message =
        "No valid .pak asset archives could be loaded.\n\n"
        "Ensure the paks/ directory containing the game's .pak files is "
        "present next to the executable and not corrupted. See the log for "
        "details.";
    LOG_ERROR() << message;
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, title.c_str(), message,
                             nullptr);
    return -1;
  }

  m_windowContext = std::make_unique<WindowContext>();
  m_windowContext->window =
      SDL_CreateWindow(m_title.c_str(), m_width, m_height,
                       m_highPixelDensity ? SDL_WINDOW_HIGH_PIXEL_DENSITY : 0);
  if (!m_windowContext->window) {
    LOG_ERROR() << "Failed to create SDL window: " << SDL_GetError();
    return -1;
  }
  syncWindowTitle();
  syncWindowIcon();

  {
    const int linked = static_cast<int>(SDL_GetVersion());
    LOG_INFO() << "SDL runtime " << SDL_VERSIONNUM_MAJOR(linked) << '.'
               << SDL_VERSIONNUM_MINOR(linked) << '.'
               << SDL_VERSIONNUM_MICRO(linked) << " (" << SDL_GetRevision()
               << "), compiled against " << SDL_MAJOR_VERSION << '.'
               << SDL_MINOR_VERSION << '.' << SDL_MICRO_VERSION;
  }

  // Use the Renderer private constructor (opaque window handle)
  m_renderer = std::unique_ptr<Renderer>(new Renderer(m_windowContext->window));
  if (!m_renderer->isGraphicsReady()) {
    const std::string title =
        (m_title.empty() ? std::string("thengine") : m_title) +
        " — graphics init failed";
#ifdef __EMSCRIPTEN__
    const char* message =
        "Could not initialize WebGPU.\n\n"
        "Check browser WebGPU support, hardware acceleration and graphics "
        "drivers. See the browser console for details.";
#else
    const char* message =
        "Could not create a usable GPU pipeline.\n\n"
        "Need a usable GPU backend:\n"
        "  • Vulkan + assets/shaders/*.spv (preferred when available), or\n"
        "  • D3D12 + assets/shaders/*.dxil (Windows without a Vulkan ICD).\n\n"
        "Win11 VMs often lack Vulkan — rebuild with DXIL packaged, or install "
        "a GPU driver with Vulkan and optionally set SDL_GPU_DRIVER=vulkan.\n\n"
        "Keep shader binaries next to the executable. See the log for details.";
#endif
    LOG_ERROR() << message;
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, title.c_str(), message,
                             m_windowContext->window);
    return -1;
  }

  // Apply non-windowed modes now that the OS window exists.
  if (m_displayMode != DisplayMode::Windowed) {
    applyDisplayModeInternal(m_displayMode);
  }
  syncWindowSizeFromOs();

  onInitialize();
  onLoadContent();

  m_isRunning = true;
  Uint64 lastTimeNs = SDL_GetTicksNS();
  Uint64 fpsTimerNs = lastTimeNs;
  Uint32 frameCount = 0;

  while (m_isRunning) {
    Uint64 currentTimeNs = SDL_GetTicksNS();
    float dt = static_cast<float>(currentTimeNs - lastTimeNs) / 1.0e9f;
    lastTimeNs = currentTimeNs;

    m_deltaTime = dt;
    m_totalGameTime = static_cast<float>(currentTimeNs) / 1.0e9f;

    thengine::Input::beginFrame();

    SDL_Event event;
    while (SDL_PollEvent(&event)) {
      if (event.type == SDL_EVENT_QUIT) {
        m_isRunning = false;
      } else if (event.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED ||
                 event.type == SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED ||
                 event.type == SDL_EVENT_WINDOW_RESIZED) {
        syncWindowSizeFromOs();
        if (m_renderer) {
          m_renderer->invalidateSwapchainSize();
        }
      } else if (event.type == SDL_EVENT_WINDOW_FOCUS_LOST ||
                 event.type == SDL_EVENT_WINDOW_MINIMIZED) {
        m_hasWindowFocus = false;
        thengine::detail::cancelTouches();
        onWindowFocusLost();
      } else if (event.type == SDL_EVENT_WINDOW_FOCUS_GAINED ||
                 event.type == SDL_EVENT_WINDOW_RESTORED) {
        m_hasWindowFocus = true;
        onWindowFocusGained();
      } else if (event.type == SDL_EVENT_FINGER_DOWN ||
                 event.type == SDL_EVENT_FINGER_MOTION ||
                 event.type == SDL_EVENT_FINGER_UP ||
                 event.type == SDL_EVENT_FINGER_CANCELED) {
        if (m_hasWindowFocus || event.type == SDL_EVENT_FINGER_UP ||
            event.type == SDL_EVENT_FINGER_CANCELED) {
          thengine::detail::processTouchEvent(event.tfinger);
        }
      } else if (event.type == SDL_EVENT_MOUSE_MOTION) {
        thengine::Input::accumulateMouseDelta(event.motion.xrel, event.motion.yrel);
      } else if (event.type == SDL_EVENT_MOUSE_WHEEL) {
        thengine::Input::setMouseWheelDelta(event.wheel.y);
      } else if (event.type == SDL_EVENT_TEXT_INPUT) {
        if (event.text.text) {
          thengine::Input::appendTextInput(event.text.text);
        }
      } else if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
        const float dens = (m_windowContext && m_windowContext->window)
                               ? SDL_GetWindowPixelDensity(m_windowContext->window)
                               : 1.0f;
        const float safeDens = (dens > 0.05f) ? dens : 1.0f;
        MouseButtonEvent mouseEvent{
            static_cast<float>(event.button.x) * safeDens,
            static_cast<float>(event.button.y) * safeDens,
            false};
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
    const bool rendered = m_renderer->beginFrame();
    if (rendered) {
      onRender(dt);
      m_renderer->endFrame();
    }

    // Frame timing and limiting
    frameCount++;
    if (currentTimeNs - fpsTimerNs >= 1000000000ULL) {
      m_realizedFPS = static_cast<float>(frameCount);
      frameCount = 0;
      fpsTimerNs = currentTimeNs;
    }

    if (!rendered) {
      // Prevent 100% CPU busy-spin when minimized or swapchain is unavailable
      // (VSync does not block when no frame is presented).
      constexpr Uint64 kMinimizedFrameNs = 16000000ULL; // ~60 Hz idle floor
      const Uint64 elapsedTimeNs = SDL_GetTicksNS() - currentTimeNs;
      if (elapsedTimeNs < kMinimizedFrameNs) {
        SDL_DelayNS(kMinimizedFrameNs - elapsedTimeNs);
      }
    } else if (m_fpsLimit > 0) {
      const Uint64 targetFrameTimeNs =
          1000000000ULL / static_cast<Uint64>(m_fpsLimit);
      const Uint64 elapsedTimeNs = SDL_GetTicksNS() - currentTimeNs;

      if (elapsedTimeNs < targetFrameTimeNs) {
        SDL_DelayNS(targetFrameTimeNs - elapsedTimeNs);
      }
    } else if (!isVSyncEnabled()) {
      // Prevent runaway >1000 FPS command-buffer flooding when VSync is off
      // and a lightweight UI/overlay frame completes in microseconds.
      constexpr Uint64 kMinUncappedFrameNs = 1000000ULL; // 1 ms (1000 FPS cap)
      const Uint64 elapsedTimeNs = SDL_GetTicksNS() - currentTimeNs;
      if (elapsedTimeNs < kMinUncappedFrameNs) {
        SDL_DelayNS(kMinUncappedFrameNs - elapsedTimeNs);
      }
    }

#ifdef __EMSCRIPTEN__
    // The browser only presents, and only delivers input, when we give the
    // thread back. With ASYNCIFY this sleep does that.
    SDL_Delay(0);
#endif
  }

  onReleaseContent();
  onShutdown();

  return 0;
}

} // namespace thengine
