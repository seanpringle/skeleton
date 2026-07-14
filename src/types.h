#pragma once

#include <string>
#include <string_view>

/// Ensure there is a blank line before table headers for md4c.
/// md4c requires a blank line before a GFM table header. This function
/// inserts extra '\n' before "\n|" when no blank line already exists
/// and the preceding line is not a table row continuation.
void ensure_table_blank_lines(std::string& s);

/// UTF-8 sanitization — replace invalid byte sequences with U+FFFD.
std::string sanitize_utf8(const std::string& s);

/// GitHub-style slug generation for heading anchor matching.
/// Lowercase, hyphens for spaces, strip non-alnum, collapse hyphens.
std::string slugify(std::string_view text);
