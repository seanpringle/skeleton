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
| DPI changes | Handled dynamically on Wayland/macOS |
| Markdown rendering | `render_content()` — all GFM block types |
| Image cache | `ImageCache` with LRU eviction |
| Helpers | `base64_encode/decode`, `sha256_hex`, `downscale_rgba` |

## Globals accessible from app code

```cpp
extern SDL_Window*    g_window;      // SDL window handle
extern SDL_Renderer*  g_renderer;    // for SDL textures
extern ImageCache*    g_image_cache;
extern ImFont*        g_mono_font;   // monospace font for code
```

## Build & run (skeleton repo)

```sh
cmake -B build
cmake --build build
build/app             # run the example app
```
