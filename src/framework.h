#pragma once

#include "config.h"

#include <SDL3/SDL.h>

// ── Forward declarations (global scope — these are types from imgui / image_cache) ──
struct ImFont;
class ImageCache;

namespace skeleton {

// ── Global framework state ──
/// SDL window handle.
extern SDL_Window* g_window;
/// SDL renderer (for texture creation in ImageCache etc.).
extern SDL_Renderer* g_renderer;
/// Global image cache.
extern ImageCache* g_image_cache;
/// Mono font loaded by the framework (set during bootstrap).
extern ImFont* g_mono_font;

// ── Abstract app interface ──
/// Subclass this and implement render() to build your app.
/// Pass an instance to run() to enter the main loop.
class App {
public:
    virtual ~App() = default;

    /// Called once per frame. Draw your ImGui windows here.
    virtual void render() = 0;

    /// Optional: called for every SDL event before the default handler.
    virtual void on_event(const SDL_Event& /*event*/) {}

    /// Window title. Override to set a custom title.
    virtual std::string title() const { return "skeleton"; }

    /// Override to return true if the app needs continuous high-FPS rendering
    /// even without user input (e.g. animations, streaming).
    virtual bool keep_active() const { return false; }

    /// Schedule a capture of the framebuffer to path (PNG).
    /// Runs in the main loop after this frame's rendering and before
    /// SDL_RenderPresent(); outcome reported via on_screenshot_result().
    void schedule_screenshot(std::string path);

    /// Called from the main loop when a scheduled screenshot completes.
    virtual void on_screenshot_result(const std::string& path, bool ok) {}

    /// Request the main loop to exit after the current frame is presented.
    void quit();

    /// Exit code returned by run() on normal exit (window close / quit()).
    virtual int exit_code() const { return 0; }
};

/// Enter the SDL/ImGui main loop.
/// Initialises everything (SDL, ImGui, fonts, DPI), then calls app.render()
/// each frame until the window is closed.
/// Returns 0 on success.
int run(App& app, const Config& cfg = Config{});

} // namespace skeleton

// Bring skeleton globals into global scope for backward compatibility.
// This allows existing code that uses g_renderer, g_image_cache, etc.
// to continue working without qualifying with skeleton::.
using skeleton::g_window;
using skeleton::g_renderer;
using skeleton::g_image_cache;
using skeleton::g_mono_font;
using skeleton::App;
using skeleton::run;
