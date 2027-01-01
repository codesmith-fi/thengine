#include "thengine/ui/ImGuiWindow.h"

#include "backends/imgui_impl_sdl3.h"
#include "backends/imgui_impl_sdlgpu3.h"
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

// The GPU path is needed for separate platform windows. The 2D renderer covers
// hidden runs and systems without a usable GPU device.
struct Graphics {
    SDL_Window* window = nullptr;
    SDL_GPUDevice* device = nullptr;
    SDL_Renderer* renderer = nullptr;

    bool useGpu(SDL_Window* target) {
        device = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_DXIL |
                                         SDL_GPU_SHADERFORMAT_MSL, false, nullptr);
        if (device && SDL_ClaimWindowForGPUDevice(device, target)) {
            window = target;
            return true;
        }
        if (device) SDL_DestroyGPUDevice(device);
        device = nullptr;
        return false;
    }

    ~Graphics() {
        if (window) SDL_ReleaseWindowFromGPUDevice(device, window);
        if (device) SDL_DestroyGPUDevice(device);
        if (renderer) SDL_DestroyRenderer(renderer);
    }
};

struct ImGuiContextGuard {
    ImGuiContextGuard() { IMGUI_CHECKVERSION(); ImGui::CreateContext(); }
    ~ImGuiContextGuard() { ImGui::DestroyContext(); }
};

struct Backends {
    SDL_GPUDevice* device = nullptr;
    bool platform = false;
    bool gpu = false;
    bool renderer = false;
    ~Backends() {
        if (device) SDL_WaitForGPUIdle(device);
        if (renderer) ImGui_ImplSDLRenderer3_Shutdown();
        // Separate windows hold renderer data, so close them while both backends exist.
        if (gpu) ImGui::DestroyPlatformWindows();
        if (platform) ImGui_ImplSDL3_Shutdown();
        if (gpu) ImGui_ImplSDLGPU3_Shutdown();
    }
};

void renderGpu(SDL_GPUDevice* device, SDL_Window* window) {
    SDL_GPUCommandBuffer* commands = SDL_AcquireGPUCommandBuffer(device);
    if (!commands) throw std::runtime_error(SDL_GetError());
    SDL_GPUTexture* texture = nullptr;
    if (!SDL_WaitAndAcquireGPUSwapchainTexture(commands, window, &texture, nullptr, nullptr)) {
        SDL_CancelGPUCommandBuffer(commands);
        throw std::runtime_error(SDL_GetError());
    }
    if (texture) {
        ImDrawData* draw = ImGui::GetDrawData();
        ImGui_ImplSDLGPU3_PrepareDrawData(draw, commands);
        SDL_GPUColorTargetInfo target{};
        target.texture = texture;
        target.clear_color = {16 / 255.f, 20 / 255.f, 27 / 255.f, 1};
        target.load_op = SDL_GPU_LOADOP_CLEAR;
        target.store_op = SDL_GPU_STOREOP_STORE;
        SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(commands, &target, 1, nullptr);
        ImGui_ImplSDLGPU3_RenderDrawData(draw, commands, pass);
        SDL_EndGPURenderPass(pass);
    }
    if (ImGui::GetIO().ConfigFlags & ImGuiConfigFlags_ViewportsEnable) {
        ImGui::UpdatePlatformWindows();
        ImGui::RenderPlatformWindowsDefault();
    }
    if (!SDL_SubmitGPUCommandBuffer(commands)) throw std::runtime_error(SDL_GetError());
    // A minimized window has no swapchain image to wait for.
    if (!texture) SDL_Delay(16);
}

} // namespace

int runImGuiWindow(const ImGuiWindowOptions& options, const std::function<bool()>& frame) {
    Video video;
    SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
    if (options.hidden) flags |= SDL_WINDOW_HIDDEN;
    std::unique_ptr<SDL_Window, decltype(&SDL_DestroyWindow)> window(
        SDL_CreateWindow(options.title.c_str(), options.width, options.height, flags), SDL_DestroyWindow);
    if (!window) throw std::runtime_error(SDL_GetError());
    Graphics graphics;
    const bool gpu = options.detachableWindows && !options.hidden && graphics.useGpu(window.get());
    if (!gpu) {
        graphics.renderer = SDL_CreateRenderer(window.get(), options.hidden ? "software" : nullptr);
        if (!graphics.renderer) throw std::runtime_error(SDL_GetError());
        if (!options.hidden) SDL_SetRenderVSync(graphics.renderer, 1);
    }
    const auto windowId = SDL_GetWindowID(window.get());
    ImGuiContextGuard context;
    Backends backends;
    backends.device = graphics.device;
    // Set before the backends start, which set up the main viewport for it.
    if (gpu) ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_ViewportsEnable;
    backends.platform = gpu ? ImGui_ImplSDL3_InitForSDLGPU(window.get())
                            : ImGui_ImplSDL3_InitForSDLRenderer(window.get(), graphics.renderer);
    if (!backends.platform) throw std::runtime_error("Could not initialize the ImGui platform backend.");
    if (gpu) {
        ImGui_ImplSDLGPU3_InitInfo info{};
        info.Device = graphics.device;
        info.ColorTargetFormat = SDL_GetGPUSwapchainTextureFormat(graphics.device, window.get());
        // Only the main window paces the loop when the driver allows it.
        if (SDL_WindowSupportsGPUPresentMode(graphics.device, window.get(), SDL_GPU_PRESENTMODE_MAILBOX))
            info.PresentMode = SDL_GPU_PRESENTMODE_MAILBOX;
        backends.gpu = ImGui_ImplSDLGPU3_Init(&info);
        if (!backends.gpu) throw std::runtime_error("Could not initialize the ImGui renderer.");
    } else {
        backends.renderer = ImGui_ImplSDLRenderer3_Init(graphics.renderer);
        if (!backends.renderer) throw std::runtime_error("Could not initialize the ImGui renderer.");
    }
    ImGui::GetIO().IniFilename = nullptr;
    while (true) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            ImGui_ImplSDL3_ProcessEvent(&event);
            if ((event.type == SDL_EVENT_QUIT ||
                 (event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED && event.window.windowID == windowId)) &&
                (!options.closeRequested || options.closeRequested())) return 0;
        }
        if (gpu) ImGui_ImplSDLGPU3_NewFrame();
        else ImGui_ImplSDLRenderer3_NewFrame();
        ImGui_ImplSDL3_NewFrame();
        ImGui::NewFrame();
        const bool running = frame();
        ImGui::Render();
        if (gpu) {
            renderGpu(graphics.device, window.get());
        } else {
            const auto scale = ImGui::GetIO().DisplayFramebufferScale;
            SDL_SetRenderScale(graphics.renderer, scale.x, scale.y);
            SDL_SetRenderDrawColor(graphics.renderer, 16, 20, 27, 255);
            SDL_RenderClear(graphics.renderer);
            ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), graphics.renderer);
            SDL_RenderPresent(graphics.renderer);
        }
        if (!running) return 0;
    }
}

} // namespace thengine::ui
