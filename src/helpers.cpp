#include "helpers.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>

#include "../vendor/stb/stb_image.h"
#include <openssl/sha.h>

// Forward declarations for stb_image_write and stb_image_resize2
extern "C" {
unsigned char* stbi_write_png_to_mem(const unsigned char* pixels, int stride_bytes, int x, int y, int n, int* out_len);
unsigned char* stbir_resize_uint8_srgb(const unsigned char* input_pixels, int input_w, int input_h,
    int input_stride_in_bytes, unsigned char* output_pixels, int output_w, int output_h,
    int output_stride_in_bytes, int pixel_layout);
}

// ---------------------------------------------------------------------------
// SHA-256 (minimal implementation using OpenSSL)
// ---------------------------------------------------------------------------

std::string sha256_hex(const std::vector<char>& data) {
    unsigned char hash[SHA256_DIGEST_LENGTH];
    SHA256(reinterpret_cast<const unsigned char*>(data.data()), data.size(), hash);
    std::string result;
    result.reserve(64);
    static const char hex[] = "0123456789abcdef";
    for (int i = 0; i < SHA256_DIGEST_LENGTH; ++i) {
        result += hex[(hash[i] >> 4) & 0xF];
        result += hex[hash[i] & 0xF];
    }
    return result;
}

// ---------------------------------------------------------------------------
// Base64 encoding/decoding
// ---------------------------------------------------------------------------

static const char kBase64Chars[] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

std::string base64_encode(const std::vector<char>& data) {
    std::string result;
    result.reserve(((data.size() + 2) / 3) * 4);
    size_t i = 0;
    while (i + 3 <= data.size()) {
        auto b0 = static_cast<unsigned char>(data[i]);
        auto b1 = static_cast<unsigned char>(data[i + 1]);
        auto b2 = static_cast<unsigned char>(data[i + 2]);
        result += kBase64Chars[b0 >> 2];
        result += kBase64Chars[((b0 & 0x03) << 4) | (b1 >> 4)];
        result += kBase64Chars[((b1 & 0x0F) << 2) | (b2 >> 6)];
        result += kBase64Chars[b2 & 0x3F];
        i += 3;
    }
    if (i + 1 == data.size()) {
        auto b0 = static_cast<unsigned char>(data[i]);
        result += kBase64Chars[b0 >> 2];
        result += kBase64Chars[(b0 & 0x03) << 4];
        result += "==";
    } else if (i + 2 == data.size()) {
        auto b0 = static_cast<unsigned char>(data[i]);
        auto b1 = static_cast<unsigned char>(data[i + 1]);
        result += kBase64Chars[b0 >> 2];
        result += kBase64Chars[((b0 & 0x03) << 4) | (b1 >> 4)];
        result += kBase64Chars[(b1 & 0x0F) << 2];
        result += "=";
    }
    return result;
}

std::optional<std::vector<char>> base64_decode(const std::string& encoded) {
    std::array<unsigned char, 256> rev{};
    rev.fill(255);
    for (int i = 0; i < 64; ++i)
        rev[static_cast<unsigned char>(kBase64Chars[i])] = static_cast<unsigned char>(i);
    rev[static_cast<unsigned char>('=')] = 0;

    std::vector<char> result;
    result.reserve((encoded.size() * 3) / 4);
    size_t pad = 0;
    for (size_t i = 0; i < encoded.size(); ++i) {
        auto c = static_cast<unsigned char>(encoded[i]);
        if (rev[c] == 255) {
            if (c == '=') {
                ++pad;
                continue;
            }
            if (c == ' ' || c == '\t' || c == '\n' || c == '\r')
                continue;
            return std::nullopt;
        }
        if (i % 4 == 3) {
            auto a = rev[static_cast<unsigned char>(encoded[i - 3])];
            auto b = rev[static_cast<unsigned char>(encoded[i - 2])];
            auto cc = rev[static_cast<unsigned char>(encoded[i - 1])];
            auto d = rev[c];
            result.push_back(static_cast<char>((a << 2) | (b >> 4)));
            result.push_back(static_cast<char>(((b & 0x0F) << 4) | (cc >> 2)));
            result.push_back(static_cast<char>(((cc & 0x03) << 6) | d));
            if (pad >= 2) result.pop_back();
            if (pad >= 1) result.pop_back();
        }
    }
    return result;
}

// ---------------------------------------------------------------------------
// Downscale RGBA pixels
// ---------------------------------------------------------------------------

std::vector<unsigned char> downscale_rgba(const unsigned char* rgba, int w, int h,
                                          int max_dim, int& out_w, int& out_h) {
    int longest = std::max(w, h);
    if (longest <= max_dim) {
        out_w = w;
        out_h = h;
        return std::vector<unsigned char>(rgba, rgba + static_cast<size_t>(w) * h * 4);
    }

    float scale = static_cast<float>(max_dim) / static_cast<float>(longest);
    int new_w = static_cast<int>(std::round(static_cast<float>(w) * scale));
    int new_h = static_cast<int>(std::round(static_cast<float>(h) * scale));
    if (new_w < 1) new_w = 1;
    if (new_h < 1) new_h = 1;

    std::vector<unsigned char> result(static_cast<size_t>(new_w) * new_h * 4);
    auto* res = stbir_resize_uint8_srgb(rgba, w, h, 0,
                                        result.data(), new_w, new_h, 0, 4);
    if (!res) {
        out_w = 0;
        out_h = 0;
        return {};
    }

    out_w = new_w;
    out_h = new_h;
    return result;
}

// ---------------------------------------------------------------------------
// UTF-8 sanitization — replace invalid byte sequences with U+FFFD.
// Validates structural UTF-8 AND semantic constraints:
//   - Rejects overlong encodings (e.g. C0 BF for U+007F)
//   - Rejects encoded UTF-16 surrogates (ED A0 80 .. ED BF BF)
//   - Rejects codepoints above U+10FFFF (F4 90 ..)
// Each invalid byte (lead or continuation) is replaced by one U+FFFD.
// ---------------------------------------------------------------------------

std::string sanitize_utf8(const std::string& s) {
    std::string result;
    result.reserve(s.size());
    size_t i = 0;
    while (i < s.size()) {
        auto b = static_cast<unsigned char>(s[i]);

        if (b <= 0x7F) {
            result += s[i];
            i += 1;
        } else if (b >= 0xC2 && b <= 0xDF && i + 1 < s.size() && static_cast<unsigned char>(s[i + 1]) >= 0x80 &&
            static_cast<unsigned char>(s[i + 1]) <= 0xBF) {
            result.append(s, i, 2);
            i += 2;
        } else if (b >= 0xE0 && b <= 0xEF && i + 2 < s.size()) {
            auto c1 = static_cast<unsigned char>(s[i + 1]);
            auto c2 = static_cast<unsigned char>(s[i + 2]);
            bool ok = (c1 >= 0x80 && c1 <= 0xBF && c2 >= 0x80 && c2 <= 0xBF);
            if (b == 0xE0)
                ok = ok && (c1 >= 0xA0);
            if (b == 0xED)
                ok = ok && (c1 <= 0x9F);

            if (ok) {
                result.append(s, i, 3);
                i += 3;
            } else {
                result += "\xEF\xBF\xBD";
                i += 1;
            }
        } else if (b >= 0xF0 && b <= 0xF4 && i + 3 < s.size()) {
            auto c1 = static_cast<unsigned char>(s[i + 1]);
            auto c2 = static_cast<unsigned char>(s[i + 2]);
            auto c3 = static_cast<unsigned char>(s[i + 3]);
            bool ok = (c1 >= 0x80 && c1 <= 0xBF && c2 >= 0x80 && c2 <= 0xBF && c3 >= 0x80 && c3 <= 0xBF);
            if (b == 0xF0)
                ok = ok && (c1 >= 0x90);
            if (b == 0xF4)
                ok = ok && (c1 <= 0x8F);

            if (ok) {
                result.append(s, i, 4);
                i += 4;
            } else {
                result += "\xEF\xBF\xBD";
                i += 1;
            }
        } else {
            result += "\xEF\xBF\xBD";
            i += 1;
        }
    }
    return result;
}

// ---------------------------------------------------------------------------
// Table blank-line fix for md4c
// ---------------------------------------------------------------------------

void ensure_table_blank_lines(std::string& s) {
    if (s.size() < 2)
        return;
    std::string result;
    size_t i = 0;
    while (i < s.size()) {
        auto pos = s.find("\n|", i);
        if (pos == std::string::npos) {
            result += s.substr(i);
            break;
        }
        // Copy up to and including the '\n' before '|'
        result += s.substr(i, pos - i + 1);

        bool need_newline = true;

        // Condition 1: already preceded by '\n' (blank line exists)
        if (pos > 0 && s[pos - 1] == '\n')
            need_newline = false;

        // Condition 2: previous line is a table row continuation
        if (need_newline) {
            size_t line_start = s.rfind('\n', pos - 1);
            line_start = (line_start == std::string::npos) ? 0 : line_start + 1;
            if (line_start < s.size() && s[line_start] == '|')
                need_newline = false;
        }

        if (need_newline)
            result += '\n';

        // Resume from the '|' position (pos + 1)
        i = pos + 1;
    }
    s = std::move(result);
}

// ---------------------------------------------------------------------------
// Slugify — GitHub-style heading anchor generation
// ---------------------------------------------------------------------------

std::string slugify(std::string_view text) {
    constexpr size_t kMaxSlugLen = 256;
    std::string slug;
    bool last_was_hyphen = false;
    for (char c : text) {
        if (std::isalnum(static_cast<unsigned char>(c))) {
            slug += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            last_was_hyphen = false;
        } else if ((c == ' ' || c == '-') && !last_was_hyphen) {
            slug += '-';
            last_was_hyphen = true;
        }
        if (slug.size() >= kMaxSlugLen)
            break;
    }
    if (!slug.empty() && slug.back() == '-')
        slug.pop_back();
    return slug;
}
