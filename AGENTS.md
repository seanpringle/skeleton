# Skeleton — SDL3 + ImGui rapid prototyping scaffold

## Structure

```
src/            ← framework — don't modify
  framework.h    App base class + run() entry point
  markdown.h/cpp md4c-backed markdown renderer
  image_cache..  SDL texture cache
  attachment..   base64, SHA-256, image downscale
  types.h/cpp    slugify, sanitize_utf8, table helpers
  config.h/cpp   font settings + throttle constants
  stb_impl.cpp   stb_image implementations
app/            ← your code
  app.h          your App subclass declaration
  app.cpp        your render() implementation
  main.cpp       entry point: instantiate app, call run()
```

## Creating a new app

Subclass `App`, implement `render()`, call `run()`:

```cpp
#include "framework.h"

class MyApp : public App {
    void render() override {
        // Draw ImGui windows here
    }
};

int main() {
    MyApp app;
    return run(app);
}
```

## What the framework gives you

| Feature | Detail |
|---|---|
| SDL3 window + ImGui | Initialised, DPI-aware, dark style |
| Font loading | fontconfig auto-discovery, HiDPI scaling |
| Variable FPS | Full rate for 2 s after last event, then ~10 FPS idle |
| DPI changes | Handled dynamically on Wayland/macOS |
| Markdown rendering | `render_content()` — all GFM block types |
| Image cache | `ImageCache` with LRU eviction |
| Helpers | `base64_encode/decode`, `sha256_hex`, `downscale_rgba` |

## Globals accessible from app code

```cpp
extern SDL_Renderer* g_renderer;   // for SDL textures
extern ImageCache*   g_image_cache;
extern ImFont*       g_mono_font;  // monospace font for code
```

## Build & run

```sh
cmake -B build
cmake --build build
build/app             # run the example app
```

## Quick-start template

To start fresh: copy `app/` to a new directory, change `DemoApp` to your
class name, and fill in `render()`. Link against the `skeleton` library.
