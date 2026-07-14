#include "types.h"

#include <algorithm>
#include <cctype>
#include <string>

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
