#pragma once

#include <string>

namespace skeleton {

// ── Frame throttle defaults ──
inline constexpr int kDefaultActiveDurationMs = 2000; // stay at full rate for 2s after last event
inline constexpr int kDefaultIdlePollMs = 100;        // poll interval when idle (ms) ≈ 10 FPS

struct Config {
    // Font settings (empty paths = auto-detect via fontconfig)
    std::string font_sans;     // path to sans-serif font file
    std::string font_mono;     // path to monospace font file
    std::string font_fallback; // path to symbol/emoji fallback font (empty = auto-detect)
    int font_size = 18;        // base font size in points (before display scaling)
    int window_width = 1280;
    int window_height = 720;
    bool maximize_window = true;
    // Create the window unmapped (SDL_WINDOW_HIDDEN): nothing appears on the
    // desktop, but the surface is still a real window, so SDL_GPU/SDL_Renderer
    // can create a swapchain, present and SDL_RenderReadPixels normally.
    // Use for scripted capture / headless-batch runs.
    bool hidden_window = false;
};

} // namespace skeleton
