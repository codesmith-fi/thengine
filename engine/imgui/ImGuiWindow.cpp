#include "thengine/ui/ImGuiWindow.h"

#include "backends/imgui_impl_sdl3.h"
#include "backends/imgui_impl_sdlgpu3.h"
#include "backends/imgui_impl_sdlrenderer3.h"
#include "imgui.h"
#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <memory>
#include <mutex>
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

// One file holds the main window in a section of its own, followed by ImGui's
// settings. ImGui skips the section, because it has no handler for its type.
class Layout {
public:
    explicit Layout(std::filesystem::path path) : path_(std::move(path)) {
        if (path_.empty()) return;
        std::ifstream input(path_, std::ios::binary);
        text_.assign(std::istreambuf_iterator<char>(input), {});
        Placement saved;
        int maximized = 0;
        if (std::sscanf(text_.c_str(), "[MainWindow][Main]\nPos=%d,%d\nSize=%d,%d\nMaximized=%d", &saved.x, &saved.y,
                        &saved.width, &saved.height, &maximized) != 5) return;
        if (saved.width < 320 || saved.height < 240 || saved.width > 16384 || saved.height > 16384) return;
        saved.maximized = maximized != 0;
        placement_ = saved;
        known_ = true;
    }

    [[nodiscard]] bool active() const { return !path_.empty(); }

    void restoreWindow(SDL_Window* window) {
        if (!known_) return;
        SDL_SetWindowSize(window, placement_.width, placement_.height);
        if (reachable()) SDL_SetWindowPosition(window, placement_.x, placement_.y);
        if (placement_.maximized) SDL_MaximizeWindow(window);
    }

    void restoreImGui() const {
        if (!text_.empty()) ImGui::LoadIniSettingsFromMemory(text_.c_str(), text_.size());
    }

    /// Remember the size to return to from a maximized window.
    void track(SDL_Window* window) {
        const auto flags = SDL_GetWindowFlags(window);
        if (flags & SDL_WINDOW_MINIMIZED) return;
        placement_.maximized = (flags & SDL_WINDOW_MAXIMIZED) != 0;
        if (!(flags & (SDL_WINDOW_MAXIMIZED | SDL_WINDOW_FULLSCREEN))) {
            SDL_GetWindowPosition(window, &placement_.x, &placement_.y);
            SDL_GetWindowSize(window, &placement_.width, &placement_.height);
        }
    }

    void save() {
        if (!active()) return;
        ImGui::GetIO().WantSaveIniSettings = false;
        char header[160];
        std::snprintf(header, sizeof header, "[MainWindow][Main]\nPos=%d,%d\nSize=%d,%d\nMaximized=%d\n\n", placement_.x,
                      placement_.y, placement_.width, placement_.height, placement_.maximized ? 1 : 0);
        auto text = std::string(header) + ImGui::SaveIniSettingsToMemory();
        if (text == text_) return;
        // The layout is a convenience, so a failed write only loses the latest change.
        auto temporary = path_;
        temporary += ".tmp";
        std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
        output << text;
        output.close();
        if (!output) return;
        std::error_code error;
        std::filesystem::rename(temporary, path_, error);
        if (!error) text_ = std::move(text);
    }

private:
    struct Placement { int x = 0, y = 0, width = 0, height = 0; bool maximized = false; };

    /// False when the title bar would be outside every display, such as an unplugged one.
    [[nodiscard]] bool reachable() const {
        int count = 0;
        std::unique_ptr<SDL_DisplayID, decltype(&SDL_free)> displays(SDL_GetDisplays(&count), SDL_free);
        const SDL_Rect title{placement_.x, placement_.y, placement_.width, 30};
        for (int i = 0; displays && i < count; ++i) {
            SDL_Rect bounds, visible;
            if (SDL_GetDisplayUsableBounds(displays.get()[i], &bounds) &&
                SDL_GetRectIntersection(&title, &bounds, &visible) && visible.w >= 100 && visible.h >= 10) return true;
        }
        return false;
    }

    std::filesystem::path path_;
    std::string text_;
    Placement placement_;
    bool known_ = false;
};

} // namespace

std::filesystem::path userSettingsDirectory(const std::string& application) {
    const std::unique_ptr<char, decltype(&SDL_free)> path(SDL_GetPrefPath("thengine", application.c_str()), SDL_free);
    return path ? std::filesystem::path(reinterpret_cast<const char8_t*>(path.get())) : std::filesystem::path{};
}

struct FolderDialog::State {
    std::mutex mutex;
    bool done = false;
    std::optional<std::filesystem::path> folder;
    std::string error;
};

void FolderDialog::open(const std::filesystem::path& initial) {
    if (pending()) return;
    state_ = std::make_shared<State>();
    // The callback owns a reference, because it can arrive from another thread
    // and after this object is gone.
    auto owner = std::make_unique<std::shared_ptr<State>>(state_);
    const auto finished = [](void* data, const char* const* folders, int) {
        const std::unique_ptr<std::shared_ptr<State>> reference(static_cast<std::shared_ptr<State>*>(data));
        auto& state = **reference;
        const std::scoped_lock lock(state.mutex);
        if (!folders) state.error = SDL_GetError();
        else if (*folders) state.folder = std::filesystem::path(reinterpret_cast<const char8_t*>(*folders));
        state.done = true;
    };
    const auto start = initial.u8string();
    const auto id = reinterpret_cast<std::uintptr_t>(ImGui::GetMainViewport()->PlatformHandle);
    SDL_ShowOpenFolderDialog(finished, owner.release(), SDL_GetWindowFromID(static_cast<SDL_WindowID>(id)),
                             start.empty() ? nullptr : reinterpret_cast<const char*>(start.c_str()), false);
}

bool FolderDialog::pending() const {
    if (!state_) return false;
    const std::scoped_lock lock(state_->mutex);
    return !state_->done;
}

std::optional<std::filesystem::path> FolderDialog::take() {
    if (!state_ || pending()) return {};
    const auto state = std::move(state_);
    if (!state->error.empty()) throw std::runtime_error("Could not open the folder picker: " + state->error);
    return state->folder;
}

int runImGuiWindow(const ImGuiWindowOptions& options, const std::function<bool()>& frame) {
    Video video;
    SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
    Layout layout(options.layoutFile);
    // Place a remembered window before it appears.
    if (options.hidden || layout.active()) flags |= SDL_WINDOW_HIDDEN;
    std::unique_ptr<SDL_Window, decltype(&SDL_DestroyWindow)> window(
        SDL_CreateWindow(options.title.c_str(), options.width, options.height, flags), SDL_DestroyWindow);
    if (!window) throw std::runtime_error(SDL_GetError());
    if (layout.active()) {
        layout.restoreWindow(window.get());
        if (!options.hidden) SDL_ShowWindow(window.get());
        // ImGui moves windows that fall outside the main window, so wait for its final size.
        SDL_SyncWindow(window.get());
        layout.track(window.get());
    }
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
    layout.restoreImGui();
    while (true) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            ImGui_ImplSDL3_ProcessEvent(&event);
            if ((event.type == SDL_EVENT_QUIT ||
                 (event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED && event.window.windowID == windowId)) &&
                (!options.closeRequested || options.closeRequested())) {
                layout.save();
                return 0;
            }
        }
        if (gpu) ImGui_ImplSDLGPU3_NewFrame();
        else ImGui_ImplSDLRenderer3_NewFrame();
        ImGui_ImplSDL3_NewFrame();
        ImGui::NewFrame();
        const bool running = frame();
        if (layout.active()) layout.track(window.get());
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
        if (!running || ImGui::GetIO().WantSaveIniSettings) layout.save();
        if (!running) return 0;
    }
}

} // namespace thengine::ui
