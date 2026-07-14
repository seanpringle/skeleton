#pragma once

#include <optional>
#include <string>
#include <vector>

/// Compute SHA-256 hex digest of raw data.
std::string sha256_hex(const std::vector<char>& data);

/// Base64-encode raw bytes. Returns the encoded string (without line breaks).
std::string base64_encode(const std::vector<char>& data);

/// Base64-decode a string back to raw bytes. Returns nullopt on failure.
std::optional<std::vector<char>> base64_decode(const std::string& encoded);

/// Downscale RGBA pixel data so the longest edge does not exceed max_dim.
/// Returns new RGBA data and sets out_w/out_h. If no resize is needed,
/// returns a copy of the original data.
/// Returns empty vector on failure.
std::vector<unsigned char> downscale_rgba(const unsigned char* rgba, int w, int h,
                                          int max_dim, int& out_w, int& out_h);
