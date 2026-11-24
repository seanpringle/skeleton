# Skeleton — SDL3 + ImGui rapid prototyping scaffold

## Structure

```
src/                    ← framework — don't modify
  CMakeLists.txt        self-contained library target (consumable via add_subdirectory)
  framework.h           App base class + run() entry point
  markdown.h/cpp        md4c-backed markdown renderer
  image_cache..         SDL texture cache
  helpers.h/cpp         base64, SHA-256, image downscale, slugify, sanitize_utf8, table helpers
  config.h/cpp          font settings + throttle constants
  stb_impl.cpp          stb_image implementations
vendor/
  stb/                  stb_image headers
examples/
  demo/                 example app (the old app/)
    CMakeLists.txt
    app.h / app.cpp / main.cpp
tests/
  CMakeLists.txt
  test_markdown.cpp
```

## Creating a new app

Subclass `App`, implement `render()` (and optionally `title()`), call `run()`:

```cpp
#include "framework.h"

class MyApp : public App {
    std::string title() const override { return "My App"; }
    void render() override {
        // Draw ImGui windows here
    }
};

int main() {
    MyApp app;
    return run(app);
}
```

### Quick-start (copy example)

Copy `examples/demo/` to a new directory, rename `DemoApp`, and fill in `render()`.
Then create a `CMakeLists.txt` that vendors the skeleton (see below).

### Vendor the skeleton (recommended)

Use a git submodule or subtree so framework fixes propagate automatically:

```
my_app/
  CMakeLists.txt
  app/
    app.h / app.cpp / main.cpp
  vendor/
    skeleton/        ← git submodule (only src/ and vendor/ needed)
      src/
      vendor/
```

Your `CMakeLists.txt`:

```cmake
cmake_minimum_required(VERSION 3.25)
project(my_app LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_subdirectory(vendor/skeleton/src)

add_executable(my_app app/main.cpp app/app.cpp)
target_link_libraries(my_app PRIVATE skeleton)
```

Build:
```sh
cmake -B build
cmake --build build
```

When the skeleton is updated, the app picks up fixes automatically.

## What the framework gives you

| Feature | Detail |
|---|---|
| SDL3 window + ImGui | Initialised, DPI-aware, dark style |
| Window title | Customisable via `title()` override |
| Font loading | fontconfig auto-discovery, HiDPI scaling |
| Frame throttle | Full rate for 2 s after last event, then ~10 FPS idle; opt out via `keep_active()` override |
| Hidden window | `Config::hidden_window` creates the window unmapped (`SDL_WINDOW_HIDDEN`): nothing appears on the desktop, but swapchain creation, present and `SDL_RenderReadPixels` all still work. Use it for scripted capture / batch runs, which otherwise flash one window per process |
| DPI changes | Handled dynamically on Wayland/macOS |
| Markdown rendering | `render_content()` — all GFM block types |
| Image cache | `ImageCache` with LRU eviction |
| Helpers | `base64_encode/decode`, `sha256_hex`, `downscale_rgba` |

## Globals accessible from app code

```cpp
extern SDL_Window*    g_window;      // SDL window handle
extern SDL_Renderer*  g_renderer;    // for SDL textures
extern SDL_GPUDevice* g_gpu_device;  // shared SDL_GPU device (NULL in 2D-only apps)
extern ImageCache*    g_image_cache;
extern ImFont*        g_mono_font;   // monospace font for code
```

## 3D / SDL_GPU support (optional)

Apps that need 3D can share a single `SDL_GPUDevice` with the 2D renderer
("unified device route"): the app creates the device, the framework hands it to
`SDL_CreateGPURenderer()`, so the SDL_Renderer and the app's own SDL_GPU command
buffers live on the same device, queue and swapchain.

```cpp
class MyApp : public App {
    SDL_GPUDevice* create_gpu_device() override {
        // SPIR-V is the shader format used by the Vulkan backend.
        return SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV, false, "vulkan");
    }
    void render_underlay() override {
        // Draw the 3D scene here: it is composited *under* the ImGui layer.
        gpu_scene.render();
        SDL_RenderTexture(g_renderer, gpu_scene.as_sdl_texture(), nullptr, nullptr);
    }
    void shutdown() override {
        gpu_scene.release();   // release GPU resources while the device is alive
    }
    void render() override { /* ImGui windows */ }
};
```

| Hook | When | Purpose |
|---|---|---|
| `create_gpu_device()` | before the renderer is created | Provide a device to share with the renderer (default: `nullptr` → classic 2D behaviour) |
| `render_underlay()` | after `SDL_RenderClear()`, before the ImGui draw data | Composite a 3D scene under the 2D UI |
| `shutdown()` | before the renderer/device are destroyed | Release GPU resources while the device is still alive |

All three hooks default to no-ops, so existing 2D apps are unaffected.

### Batches, captures and headless

An SDL_Renderer needs a *presentable* surface, so a window is always created — but
`Config::hidden_window` leaves it unmapped, which is the supported way to run a scripted
capture (or a seed sweep) without flashing a window per process. Rendering, presenting and
`SDL_RenderReadPixels` are unaffected (verified byte-identical output, X11/XWayland).

These shortcuts do **not** work and fail quietly or loudly:

| Attempt | Outcome |
|---|---|
| `SDL_VIDEODRIVER=dummy` | window is gone, but `SDL_CreateGPUDevice` fails → 3D content is missing from captures while the app still "passes" |
| `SDL_VIDEODRIVER=offscreen` | `SDL_CreateRenderer: This surface does not support presenting!` |
| `xvfb-run` under radv | `vkCreateSwapchainKHR VK_ERROR_INITIALIZATION_FAILED`; lavapipe is also rejected by SDL's device selection |

A failed bootstrap exits with code 1 and the SDL error (teardown only shuts down the
subsystems that actually initialised).

## Build & run (skeleton repo)

```sh
cmake -B build
cmake --build build
build/app             # run the example app
```
