#include "image_cache.h"

ImageCache::ImageCache(SDL_Renderer* renderer, size_t max_bytes)
    : renderer_(renderer), max_bytes_(max_bytes) {}

ImageCache::~ImageCache() {
    clear();
}

SDL_Texture* ImageCache::get_or_create(const std::string& key, const unsigned char* rgba, int width, int height) {
    auto it = cache_.find(key);
    if (it != cache_.end()) {
        it->second.last_access = ++access_counter_;
        return it->second.texture;
    }

    // If no key but also no pixel data, we can't create — caller must provide data
    if (!rgba || width <= 0 || height <= 0)
        return nullptr;

    if (!renderer_)
        return nullptr;

    SDL_Texture* tex = SDL_CreateTexture(renderer_, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, width, height);
    if (!tex) {
        SDL_Log("ImageCache: SDL_CreateTexture failed: %s", SDL_GetError());
        return nullptr;
    }

    SDL_ClearError();
    if (SDL_UpdateTexture(tex, nullptr, rgba, width * 4)) {
        size_t tex_bytes = static_cast<size_t>(width) * height * 4;
        // Enforce memory limit before inserting
        while (total_bytes_ + tex_bytes > max_bytes_ && !cache_.empty())
            enforce_memory_limit();

        CacheEntry entry;
        entry.texture = tex;
        entry.width = width;
        entry.height = height;
        entry.bytes = tex_bytes;
        entry.last_access = ++access_counter_;
        cache_[key] = std::move(entry);
        total_bytes_ += tex_bytes;
        return tex;
    }

    SDL_Log("ImageCache: SDL_UpdateTexture failed: %s", SDL_GetError());
    SDL_DestroyTexture(tex);
    return nullptr;
}

bool ImageCache::has(const std::string& key) const {
    return cache_.find(key) != cache_.end();
}

bool ImageCache::get_dimensions(const std::string& key, int& out_w, int& out_h) const {
    auto it = cache_.find(key);
    if (it == cache_.end())
        return false;
    out_w = it->second.width;
    out_h = it->second.height;
    return true;
}

void ImageCache::evict(const std::string& key) {
    auto it = cache_.find(key);
    if (it != cache_.end()) {
        total_bytes_ -= it->second.bytes;
        SDL_DestroyTexture(it->second.texture);
        cache_.erase(it);
    }
}

void ImageCache::clear() {
    for (auto& [key, entry] : cache_) {
        (void)key;
        SDL_DestroyTexture(entry.texture);
    }
    cache_.clear();
    total_bytes_ = 0;
}

void ImageCache::enforce_memory_limit() {
    // Find the entry with the smallest last_access (LRU)
    auto lru_it = cache_.begin();
    for (auto it = cache_.begin(); it != cache_.end(); ++it) {
        if (it->second.last_access < lru_it->second.last_access)
            lru_it = it;
    }
    if (lru_it != cache_.end()) {
        total_bytes_ -= lru_it->second.bytes;
        SDL_DestroyTexture(lru_it->second.texture);
        cache_.erase(lru_it);
    }
}
