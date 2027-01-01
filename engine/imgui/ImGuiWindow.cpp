#include "thengine/ui/ImGuiWindow.h"

#include "backends/imgui_impl_sdl3.h"
#include "backends/imgui_impl_sdlrenderer3.h"
#include "imgui.h"
#include <SDL3/SDL.h>

#include <memory>
#include <stdexcept>
#include <string>

namespace thengine::ui {
namespace {

struct Video {
    Video() {
        if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) throw std::runtime_error(SDL_GetError());
    }
    ~Video() { SDL_QuitSubSystem(SDL_INIT_VIDEO); }
};

struct ImGuiContextGuard {
    ImGuiContextGuard() { IMGUI_CHECKVERSION(); ImGui::CreateContext(); }
    ~ImGuiContextGuard() { ImGui::DestroyContext(); }
};

struct Backends {
    bool platform = false;
    bool renderer = false;
    ~Backends() {
        if (renderer) ImGui_ImplSDLRenderer3_Shutdown();
        if (platform) ImGui_ImplSDL3_Shutdown();
    }
};

} // namespace

int runImGuiWindow(const ImGuiWindowOptions& options, const std::function<bool()>& frame) {
    Video video;
    SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
    if (options.hidden) flags |= SDL_WINDOW_HIDDEN;
    std::unique_ptr<SDL_Window, decltype(&SDL_DestroyWindow)> window(
        SDL_CreateWindow(options.title.c_str(), options.width, options.height, flags), SDL_DestroyWindow);
    if (!window) throw std::runtime_error(SDL_GetError());
    std::unique_ptr<SDL_Renderer, decltype(&SDL_DestroyRenderer)> renderer(
        SDL_CreateRenderer(window.get(), options.hidden ? "software" : nullptr), SDL_DestroyRenderer);
    if (!renderer) throw std::runtime_error(SDL_GetError());
    if (!options.hidden) SDL_SetRenderVSync(renderer.get(), 1);
    const auto windowId = SDL_GetWindowID(window.get());
    ImGuiContextGuard context;
    Backends backends;
    backends.platform = ImGui_ImplSDL3_InitForSDLRenderer(window.get(), renderer.get());
    if (!backends.platform) throw std::runtime_error("Could not initialize the ImGui platform backend.");
    backends.renderer = ImGui_ImplSDLRenderer3_Init(renderer.get());
    if (!backends.renderer) throw std::runtime_error("Could not initialize the ImGui renderer.");
    ImGui::GetIO().IniFilename = nullptr;
    while (true) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            ImGui_ImplSDL3_ProcessEvent(&event);
            if (event.type == SDL_EVENT_QUIT ||
                (event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED && event.window.windowID == windowId)) return 0;
        }
        ImGui_ImplSDLRenderer3_NewFrame();
        ImGui_ImplSDL3_NewFrame();
        ImGui::NewFrame();
        const bool running = frame();
        ImGui::Render();
        const auto scale = ImGui::GetIO().DisplayFramebufferScale;
        SDL_SetRenderScale(renderer.get(), scale.x, scale.y);
        SDL_SetRenderDrawColor(renderer.get(), 16, 20, 27, 255);
        SDL_RenderClear(renderer.get());
        ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), renderer.get());
        SDL_RenderPresent(renderer.get());
        if (!running) return 0;
    }
}

} // namespace thengine::ui
