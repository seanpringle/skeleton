#include "gui_app.h"
#include "gui_markdown.h"
#include "image_cache.h"
#include "config.h"

#include <chrono>
#include <thread>

#include "imgui.h"
#include "backends/imgui_impl_sdl3.h"
#include "backends/imgui_impl_sdlrenderer3.h"

using namespace ImGui;

// ── Global instances ──
SDL_Renderer* g_renderer = nullptr;
ImageCache* g_image_cache = nullptr;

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

// ═══════════════════════════════════════════════════════════════════
// GuiBootstrap — RAII for SDL + ImGui lifecycle
// ═══════════════════════════════════════════════════════════════════

ImFont* mono_font = nullptr;

/// Set to true by the event handler when the display scale changes.
static bool g_display_scale_changed = false;

void load_fonts(SDL_Window* window, const Config& cfg, float font_scale = 1.0f) {
    ImFontConfig font_cfg;
    font_cfg.OversampleH = 2;
    float fs = static_cast<float>(cfg.font_size) * font_scale;

    std::string sans_path, mono_path;
    if (find_font_pair(sans_path, mono_path, cfg)) {
        ImGui::GetIO().Fonts->Clear();
        ImGui::GetIO().Fonts->AddFontFromFileTTF(sans_path.c_str(), fs, &font_cfg);
        mono_font = ImGui::GetIO().Fonts->AddFontFromFileTTF(mono_path.c_str(), fs, &font_cfg);
    }

    if (!mono_font) {
        SDL_Log("Warning: fontconfig unavailable or no fonts found; "
                "using ImGui built-in default font");
        mono_font = ImGui::GetIO().Fonts->Fonts[0];
    }
}

struct GuiBootstrap {
    SDL_Window* window = nullptr;
    SDL_Renderer* renderer = nullptr;
    int result_code = 0;

    GuiBootstrap(const Config& cfg) {
        if (!SDL_Init(SDL_INIT_VIDEO)) {
            SDL_Log("SDL_Init error: %s", SDL_GetError());
            result_code = 1;
            return;
        }

        window = SDL_CreateWindow("skeleton", 1280, 720,
            SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
        if (!window) {
            SDL_Log("SDL_CreateWindow error: %s", SDL_GetError());
            result_code = 1;
            return;
        }
        SDL_MaximizeWindow(window);

        renderer = SDL_CreateRenderer(window, NULL);
        if (!renderer) {
            SDL_Log("SDL_CreateRenderer error: %s", SDL_GetError());
            result_code = 1;
            return;
        }

        g_renderer = renderer;
        g_image_cache = new ImageCache(renderer);

        SDL_SetRenderVSync(renderer, 1);

        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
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
        ImGui_ImplSDLRenderer3_Init(renderer);
    }

    ~GuiBootstrap() {
        delete g_image_cache;
        g_image_cache = nullptr;
        g_renderer = nullptr;
        ImGui_ImplSDLRenderer3_Shutdown();
        ImGui_ImplSDL3_Shutdown();
        ImGui::DestroyContext();

        if (renderer)
            SDL_DestroyRenderer(renderer);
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

static bool handle_sdl_events(bool& had_events) {
    had_events = false;
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        had_events = true;
        ImGui_ImplSDL3_ProcessEvent(&event);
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
// Test markdown string
// ═══════════════════════════════════════════════════════════════════

static const char* kTestMarkdown = R"(
# Heading 1

A paragraph with **bold**, *italic*, ~~strikethrough~~, `inline code`, and a [link](https://example.com).

## Heading 2

> A blockquote with multiple lines.
> Second line of the quote.

### Heading 3

- Unordered list item 1
- Unordered list item 2
  - Nested unordered item

#### Heading 4

1. Ordered list item 1
2. Ordered list item 2

```cpp
// Code block
int main() {
    return 0;
}
```

| Column A | Column B | Column C |
|----------|----------|----------|
| Cell 1   | Cell 2   | Cell 3   |
| Cell 4   | Cell 5   | Cell 6   |

---

Horizontal rule above.

A final paragraph with `inline code`, **bold text**, and _emphasised text_.
)";

// ═══════════════════════════════════════════════════════════════════
// Frame rendering
// ═══════════════════════════════════════════════════════════════════

static void render_frame(bool& show_demo, bool& done) {
    if (show_demo)
        ImGui::ShowDemoWindow(&show_demo);

    // Markdown test window
    SetNextWindowSize(ImVec2(600, 500), ImGuiCond_FirstUseEver);
    if (Begin("Markdown Test", nullptr, ImGuiWindowFlags_None)) {
        if (CollapsingHeader("Test Markdown", ImGuiTreeNodeFlags_DefaultOpen)) {
            render_content(kTestMarkdown);
        }
        if (CollapsingHeader("Raw Source")) {
            PushFont(mono_font);
            TextUnformatted(kTestMarkdown);
            PopFont();
        }
    }
    End();

    // Show the demo window toggle
    if (BeginMainMenuBar()) {
        if (MenuItem("Demo Window", nullptr, &show_demo)) {}
        EndMainMenuBar();
    }
}

// ═══════════════════════════════════════════════════════════════════
// gui_main — application entry point
// ═══════════════════════════════════════════════════════════════════

int gui_main(const Config& cfg) {
    GuiBootstrap gfx(cfg);
    if (gfx.result_code)
        return gfx.result_code;

    // ── Frame throttle state ──
    using Clock = std::chrono::steady_clock;
    auto last_event_time = Clock::now();
    bool is_idle = false;
    bool done = false;
    bool show_demo = true;

    while (!done) {
        bool had_events = false;

        // ── Event handling ──
        if (is_idle) {
            SDL_Event event;
            if (SDL_WaitEventTimeout(&event, kDefaultIdlePollMs)) {
                ImGui_ImplSDL3_ProcessEvent(&event);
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
            if (handle_sdl_events(more)) {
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

        render_frame(show_demo, done);

        ImGui::Render();
        SDL_SetRenderDrawColor(gfx.renderer, 18, 18, 18, 255);
        SDL_RenderClear(gfx.renderer);
        ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), gfx.renderer);
        SDL_RenderPresent(gfx.renderer);

        if (done)
            break;

        // ── Decide whether to throttle next frame ──
        auto idle_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            Clock::now() - last_event_time).count();

        is_idle = idle_ms >= kDefaultActiveDurationMs;
    }

    return 0;
}
