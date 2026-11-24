#include "framework.h"
#include "markdown.h"
#include "image_cache.h"

#include <chrono>
#include <thread>
#include <cstdio>

#include "imgui.h"
#include "backends/imgui_impl_sdl3.h"
#include "backends/imgui_impl_sdlrenderer3.h"

using namespace skeleton;

// ── Global instances ──
namespace skeleton {
SDL_Window* g_window = nullptr;
SDL_Renderer* g_renderer = nullptr;
SDL_GPUDevice* g_gpu_device = nullptr;
ImageCache* g_image_cache = nullptr;
ImFont* g_mono_font = nullptr;
}

// ── Screenshot / quit state (main thread only — same thread as run()) ──
namespace {
struct ScreenshotState {
    std::string path;
    bool pending = false;
};
ScreenshotState g_screenshot;
bool g_quit_requested = false;
}

namespace skeleton {

void App::schedule_screenshot(std::string path) {
    g_screenshot.path = std::move(path);
    g_screenshot.pending = true;
}

void App::quit() {
    g_quit_requested = true;
}

}

// ── Fontconfig helpers ──

#include <fontconfig/fontconfig.h>

static std::string find_system_font(const std::string& pattern_str) {
    FcPattern* pattern = FcNameParse(reinterpret_cast<const FcChar8*>(pattern_str.c_str()));
    if (!pattern)
        return {};

    FcConfigSubstitute(nullptr, pattern, FcMatchPattern);
    FcDefaultSubstitute(pattern);

    FcResult result;
    FcPattern* match = FcFontMatch(nullptr, pattern, &result);
    FcPatternDestroy(pattern);

    if (!match || result != FcResultMatch) {
        FcPatternDestroy(match);
        return {};
    }

    FcChar8* file = nullptr;
    if (FcPatternGetString(match, FC_FILE, 0, &file) != FcResultMatch) {
        FcPatternDestroy(match);
        return {};
    }

    std::string path = reinterpret_cast<const char*>(file);
    FcPatternDestroy(match);
    return path;
}

static bool find_font_pair(std::string& out_sans, std::string& out_mono, const Config& cfg) {
    FcInit();

    if (!cfg.font_sans.empty())
        out_sans = cfg.font_sans;
    if (!cfg.font_mono.empty())
        out_mono = cfg.font_mono;

    auto try_family = [&](const std::string& sans_name, const std::string& mono_name) -> bool {
        if (out_sans.empty()) {
            std::string p = find_system_font(sans_name);
            if (p.empty())
                return false;
            out_sans = std::move(p);
        }
        if (out_mono.empty()) {
            std::string p = find_system_font(mono_name);
            if (p.empty())
                return false;
            out_mono = std::move(p);
        }
        return true;
    };

    if (try_family("DejaVu Sans", "DejaVu Sans Mono"))
        return true;
    if (try_family("Liberation Sans", "Liberation Mono"))
        return true;
    if (try_family("sans-serif", "monospace"))
        return true;

    return false;
}

// Try to find a symbol/emoji fallback font for codepoints DejaVu doesn't cover.
// Search order: explicit path → Symbola → Noto Sans Symbols 2 → Noto Emoji.
// Noto Color Emoji is intentionally skipped: it's a CBDT/CBLC bitmap font that
// stb_truetype (our rasterizer) cannot handle.
static bool find_fallback_font(std::string& out_path, const Config& cfg) {
    // Explicit path in config takes priority
    if (!cfg.font_fallback.empty()) {
        // Check if file exists (basic sanity)
        if (FILE* f = fopen(cfg.font_fallback.c_str(), "rb")) {
            fclose(f);
            out_path = cfg.font_fallback;
            return true;
        }
        SDL_Log("Warning: font_fallback '%s' not found, falling back to auto-detect",
                cfg.font_fallback.c_str());
    }

    // Auto-detect candidates via fontconfig
    static const char* candidates[] = {
        "Symbola",
        "Noto Sans Symbols 2",
        "Noto Emoji",
    };

    for (const char* name : candidates) {
        std::string p = find_system_font(name);
        if (!p.empty()) {
            out_path = std::move(p);
            SDL_Log("Using fallback font: %s", out_path.c_str());
            return true;
        }
    }

    return false;
}

// ═══════════════════════════════════════════════════════════════════
// GuiBootstrap — RAII for SDL + ImGui lifecycle
// ═══════════════════════════════════════════════════════════════════

// Alias mono_font → g_mono_font so markdown still works via the old name.
// markdown.h declares `extern ImFont* mono_font`; point it at g_mono_font.
ImFont* mono_font = nullptr;

/// Set to true by the event handler when the display scale changes.
static bool g_display_scale_changed = false;

static void load_fonts(SDL_Window* window, const Config& cfg, float font_scale = 1.0f) {
    ImFontConfig font_cfg;
    font_cfg.OversampleH = 2;
    float fs = static_cast<float>(cfg.font_size) * font_scale;

    std::string sans_path, mono_path;
    if (find_font_pair(sans_path, mono_path, cfg)) {
        ImGuiIO& io = ImGui::GetIO();
        io.Fonts->Clear();

        // 1. Find fallback font (reused for both sans and mono merges below)
        std::string fallback_path;
        bool has_fallback = find_fallback_font(fallback_path, cfg);

        // 2. Load base sans font → Fonts[0]
        io.Fonts->AddFontFromFileTTF(sans_path.c_str(), fs, &font_cfg);

        // 3. Merge fallback into sans (Fonts.back() == Fonts[0])
        //
        // GlyphRanges is left null (default). The SDL renderer3 backend sets
        // ImGuiBackendFlags_RendererHasTextures so glyphs load on-demand and
        // all source codepoints (incl. SMP emoji from the fallback) are
        // reachable. A backend WITHOUT that flag would preload only
        // GetGlyphRangesDefault() (Latin-only) — SMP codepoints would silently
        // disappear. Re-evaluate GlyphRanges before swapping backends.
        if (has_fallback) {
            ImFontConfig merge_cfg;
            merge_cfg.MergeMode = true;
            merge_cfg.OversampleH = 2;
            io.Fonts->AddFontFromFileTTF(fallback_path.c_str(), fs, &merge_cfg);
        }

        // 4. Load mono font → Fonts[1]
        mono_font = io.Fonts->AddFontFromFileTTF(mono_path.c_str(), fs, &font_cfg);

        // 5. Merge fallback into mono (Fonts.back() == Fonts[1])
        if (has_fallback) {
            ImFontConfig merge_cfg;  // separate instance for future GlyphOffset tuning
            merge_cfg.MergeMode = true;
            merge_cfg.OversampleH = 2;
            io.Fonts->AddFontFromFileTTF(fallback_path.c_str(), fs, &merge_cfg);
        }
    }

    if (!mono_font) {
        SDL_Log("Warning: fontconfig unavailable or no fonts found; "
                "using ImGui built-in default font");
        mono_font = ImGui::GetIO().Fonts->Fonts[0];
    }
    g_mono_font = mono_font;
}

struct GuiBootstrap {
    SDL_Window* window = nullptr;
    SDL_Renderer* renderer = nullptr;
    SDL_GPUDevice* gpu_device = nullptr;
    int result_code = 0;
    // How far the constructor got. Teardown must not touch a subsystem that was
    // never initialised: an early return (renderer creation failed) used to reach
    // ImGui_ImplSDLRenderer3_Shutdown() with no ImGui context and segfault.
    bool imgui_context_ = false;
    bool imgui_sdl_backend_ = false;
    bool imgui_renderer_backend_ = false;

    GuiBootstrap(const std::string& title, const Config& cfg, App& app) {
        if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO)) {
            SDL_Log("SDL_Init error: %s", SDL_GetError());
            result_code = 1;
            return;
        }

        SDL_WindowFlags window_flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
        if (cfg.hidden_window) {
            // Unmapped window: a batch of scripted runs must not flash a window each.
            window_flags |= SDL_WINDOW_HIDDEN;
            SDL_Log("Window: %dx%d (hidden)", cfg.window_width, cfg.window_height);
        }
        window = SDL_CreateWindow(title.c_str(), cfg.window_width, cfg.window_height,
            window_flags);
        if (!window) {
            SDL_Log("SDL_CreateWindow error: %s", SDL_GetError());
            result_code = 1;
            return;
        }

        if (cfg.maximize_window && !cfg.hidden_window) {
            SDL_MaximizeWindow(window);
        }

        // Optional: the app may provide an SDL_GPUDevice so that 3D rendering
        // (SDL_GPU) and 2D rendering (SDL_Renderer) share a single device,
        // command queue and swapchain.
        gpu_device = app.create_gpu_device();
        if (gpu_device) {
            renderer = SDL_CreateGPURenderer(gpu_device, window);
        } else {
            renderer = SDL_CreateRenderer(window, NULL);
        }
        if (!renderer) {
            SDL_Log("SDL_CreateRenderer error: %s", SDL_GetError());
            result_code = 1;
            return;
        }

        g_window = window;
        g_renderer = renderer;
        g_gpu_device = gpu_device;
        g_image_cache = new ImageCache(renderer);

        SDL_SetRenderVSync(renderer, 1);

        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        imgui_context_ = true;
        ImGuiIO& io = ImGui::GetIO();
        io.IniFilename = nullptr;
        ImGui::StyleColorsDark();

        {
            float pixel_density = SDL_GetWindowPixelDensity(window);
            float display_scale = SDL_GetWindowDisplayScale(window);
            if (display_scale <= 0.0f)
                display_scale = 1.0f;

            if (pixel_density > 1.0f) {
                // Points-based platform (Wayland / macOS)
                SDL_SetRenderScale(renderer, display_scale, display_scale);
            } else {
                // Pixels-based platform (X11 / Windows)
                if (display_scale > 1.0f)
                    ImGui::GetStyle().ScaleAllSizes(display_scale);
            }
        }

        {
            float pixel_density = SDL_GetWindowPixelDensity(window);
            float font_scale = (pixel_density > 1.0f) ? 1.0f : SDL_GetWindowDisplayScale(window);
            if (font_scale <= 0.0f)
                font_scale = 1.0f;
            load_fonts(window, cfg, font_scale);
        }

        ImGui_ImplSDL3_InitForSDLRenderer(window, renderer);
        imgui_sdl_backend_ = true;
        ImGui_ImplSDLRenderer3_Init(renderer);
        imgui_renderer_backend_ = true;
    }

    ~GuiBootstrap() {
        delete g_image_cache;
        g_image_cache = nullptr;
        g_window = nullptr;
        g_renderer = nullptr;
        g_gpu_device = nullptr;
        if (imgui_renderer_backend_)
            ImGui_ImplSDLRenderer3_Shutdown();
        if (imgui_sdl_backend_)
            ImGui_ImplSDL3_Shutdown();
        if (imgui_context_)
            ImGui::DestroyContext();

        if (renderer)
            SDL_DestroyRenderer(renderer);
        // The device must outlive the renderer (and the app's GPU resources,
        // which are released in App::shutdown() before we get here).
        if (gpu_device)
            SDL_DestroyGPUDevice(gpu_device);
        if (window)
            SDL_DestroyWindow(window);
        SDL_Quit();
    }

    GuiBootstrap(const GuiBootstrap&) = delete;
    GuiBootstrap& operator=(const GuiBootstrap&) = delete;
};

// ═══════════════════════════════════════════════════════════════════
// SDL event handling
// ═══════════════════════════════════════════════════════════════════

static bool handle_sdl_events(App& app, bool& had_events) {
    had_events = false;
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        had_events = true;
        ImGui_ImplSDL3_ProcessEvent(&event);
        app.on_event(event);
        if (event.type == SDL_EVENT_QUIT)
            return true;
        if (event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED)
            return true;
        if (event.type == SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED) {
            g_display_scale_changed = true;
        }
    }
    return false;
}

static void handle_display_scale_change(SDL_Window* window, SDL_Renderer* renderer) {
    g_display_scale_changed = false;

    float pixel_density = SDL_GetWindowPixelDensity(window);
    if (pixel_density <= 1.0f)
        return;

    float new_scale = SDL_GetWindowDisplayScale(window);
    if (new_scale <= 0.0f)
        new_scale = 1.0f;

    SDL_SetRenderScale(renderer, new_scale, new_scale);
    SDL_Log("Display scale changed: re-applied render scale=%.2f", new_scale);
}

// ═══════════════════════════════════════════════════════════════════
// run — application entry point (main loop)
// ═══════════════════════════════════════════════════════════════════

namespace skeleton {

int run(App& app, const Config& cfg) {
    // Reset per-run state (guards against a second run() in the same process).
    g_screenshot = {};
    g_quit_requested = false;

    GuiBootstrap gfx(app.title(), cfg, app);
    if (gfx.result_code) {
        // The bootstrap failed: let the app release anything it already owns
        // (the device may have been created before the renderer failed).
        app.shutdown();
        return gfx.result_code;
    }

    // ── Frame throttle state ──
    using Clock = std::chrono::steady_clock;
    auto last_event_time = Clock::now();
    bool is_idle = false;
    bool done = false;

    while (!done) {
        bool had_events = false;

        // ── Event handling ──
        if (is_idle) {
            SDL_Event event;
            if (SDL_WaitEventTimeout(&event, kDefaultIdlePollMs)) {
                ImGui_ImplSDL3_ProcessEvent(&event);
                app.on_event(event);
                had_events = true;
                if (event.type == SDL_EVENT_QUIT || event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) {
                    done = true;
                    break;
                }
                if (event.type == SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED) {
                    g_display_scale_changed = true;
                }
            }
        }

        // Drain all remaining events
        {
            bool more = false;
            if (handle_sdl_events(app, more)) {
                done = true;
                break;
            }
            if (more)
                had_events = true;
        }

        if (had_events)
            last_event_time = Clock::now();

        // ── Handle deferred display scale changes ──
        if (g_display_scale_changed)
            handle_display_scale_change(gfx.window, gfx.renderer);

        // ── Render frame ──
        ImGui_ImplSDLRenderer3_NewFrame();
        ImGui_ImplSDL3_NewFrame();
        ImGui::NewFrame();

        app.render();

        ImGui::Render();
        SDL_SetRenderDrawColor(gfx.renderer, 18, 18, 18, 255);
        SDL_RenderClear(gfx.renderer);

        // ── Underlay (e.g. a 3D scene) sits between the clear and the UI ──
        app.render_underlay();

        ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), gfx.renderer);

        // ── Scheduled screenshot (before present: captures the current backbuffer) ──
        if (g_screenshot.pending) {
            g_screenshot.pending = false;
            std::string path = std::move(g_screenshot.path);
            bool ok = false;
            if (SDL_Surface* surface = SDL_RenderReadPixels(gfx.renderer, nullptr)) {
                ok = SDL_SavePNG(surface, path.c_str());
                SDL_DestroySurface(surface);
            }
            SDL_Log("Screenshot %s: %s", path.c_str(),
                    ok ? "saved" : SDL_GetError());
            app.on_screenshot_result(path, ok);
        }

        SDL_RenderPresent(gfx.renderer);

        if (done || g_quit_requested)
            break;

        // ── Decide whether to throttle next frame ──
        auto idle_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            Clock::now() - last_event_time).count();

        is_idle = !app.keep_active() && idle_ms >= kDefaultActiveDurationMs;
    }

    // Give the app a chance to release GPU resources while the device is alive.
    app.shutdown();

    return app.exit_code();
}

} // namespace skeleton
