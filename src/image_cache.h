#pragma once

#include <SDL3/SDL.h>
#include <string>
#include <unordered_map>
#include <vector>

/// Manages lifecycle of GPU textures for image attachments.
/// Textures are created from raw RGBA pixel data and cached by attachment_id.
/// Textures are lazily created when first requested and destroyed on clear/eviction.
/// Has a configurable memory limit with LRU eviction when exceeded.
class ImageCache {
  public:
    static constexpr size_t kDefaultMaxBytes = 256ULL * 1024 * 1024; // 256 MB

    explicit ImageCache(SDL_Renderer* renderer, size_t max_bytes = kDefaultMaxBytes);
    ~ImageCache();

    /// Load or retrieve a cached SDL_Texture* for the given RGBA pixels.
    /// Returns nullptr on failure.
    /// The returned texture is owned by the cache — do not destroy it.
    SDL_Texture* get_or_create(const std::string& key, const unsigned char* rgba, int width, int height);

    /// Check if a key already has a cached texture.
    bool has(const std::string& key) const;

    /// Retrieve the width and height of a cached texture by key.
    /// Returns true if the key exists and dimensions were populated.
    bool get_dimensions(const std::string& key, int& out_w, int& out_h) const;

    /// Evict a specific texture by key.
    void evict(const std::string& key);

    /// Evict all textures.
    void clear();

  private:
    struct CacheEntry {
        SDL_Texture* texture = nullptr;
        int width = 0;
        int height = 0;
        size_t bytes = 0;         // GPU memory used (width * height * 4)
        uint64_t last_access = 0; // monotonic counter for LRU
    };
    SDL_Renderer* renderer_ = nullptr;
    std::unordered_map<std::string, CacheEntry> cache_;
    size_t max_bytes_;
    size_t total_bytes_ = 0;
    uint64_t access_counter_ = 0;

    /// Evict least-recently-used entries until total bytes <= max_bytes.
    void enforce_memory_limit();
};
