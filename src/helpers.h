#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

// ── SHA-256 ──
std::string sha256_hex(const std::vector<char>& data);

// ── Base64 ──
std::string base64_encode(const std::vector<char>& data);
std::optional<std::vector<char>> base64_decode(const std::string& encoded);

// ── Image downscale ──
std::vector<unsigned char> downscale_rgba(const unsigned char* rgba, int w, int h,
                                          int max_dim, int& out_w, int& out_h);

// ── UTF-8 sanitization ──
std::string sanitize_utf8(const std::string& s);

// ── Table blank-line fix (md4c) ──
void ensure_table_blank_lines(std::string& s);

// ── Slugify ──
std::string slugify(std::string_view text);
