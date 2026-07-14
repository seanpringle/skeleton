#pragma once

#include "config.h"

#include <SDL3/SDL.h>

#include <memory>
#include <string>

/// Global SDL renderer (for texture creation in ImageCache).
extern SDL_Renderer* g_renderer;

/// Global image cache for attachment thumbnails.
class ImageCache;
extern ImageCache* g_image_cache;

int gui_main(const Config& cfg);
