#include "helpers.h"

#include <catch2/catch_test_macros.hpp>
#include <string>

// ===================================================================
// slugify tests
// ===================================================================

TEST_CASE("slugify basic", "[slugify]") {
    CHECK(slugify("Hello World") == "hello-world");
    CHECK(slugify("Foo Bar Baz") == "foo-bar-baz");
    CHECK(slugify("  leading spaces") == "-leading-spaces");
    CHECK(slugify("trailing spaces  ") == "trailing-spaces");
    CHECK(slugify("Special!@#Characters") == "specialcharacters");
    CHECK(slugify("Already-kebab-case") == "already-kebab-case");
    CHECK(slugify("") == "");
    CHECK(slugify("A") == "a");
    CHECK(slugify("a") == "a");
}

TEST_CASE("slugify consecutive delimiters", "[slugify]") {
    CHECK(slugify("many   spaces") == "many-spaces");
    CHECK(slugify("hyphen - dash") == "hyphen-dash");
    CHECK(slugify("  trim  ") == "-trim");
}

TEST_CASE("slugify unicode", "[slugify]") {
    // Non-ASCII characters are stripped
    CHECK(slugify("café") == "caf");
    CHECK(slugify("über cool") == "ber-cool");
}

// ===================================================================
// ensure_table_blank_lines tests
// ===================================================================

TEST_CASE("table_blank_lines no change needed", "[table]") {
    std::string s = "Some text\n\n| H1 | H2 |\n|----|----|\n| A  | B  |\n";
    auto orig = s;
    ensure_table_blank_lines(s);
    CHECK(s == orig);
}

TEST_CASE("table_blank_lines inserts blank line", "[table]") {
    std::string s = "Some text\n| H1 | H2 |\n|----|----|\n| A  | B  |\n";
    ensure_table_blank_lines(s);
    // Should insert a '\n' before the '|'
    CHECK(s.find("\n\n|") != std::string::npos);
}

TEST_CASE("table_blank_lines table continuation no insertion", "[table]") {
    std::string s = "| H1 | H2 |\n|----|----|\n| A  | B  |\n";
    auto orig = s;
    ensure_table_blank_lines(s);
    CHECK(s == orig);
}

TEST_CASE("table_blank_lines empty string", "[table]") {
    std::string s;
    ensure_table_blank_lines(s);
    CHECK(s.empty());
}

// ── Additional table tests ported from Cima ──

TEST_CASE("table_blank_lines leaves multiple blank lines unchanged", "[table]") {
    std::string s = "text\n\n\n| A |";
    ensure_table_blank_lines(s);
    CHECK(s == "text\n\n\n| A |");
}

TEST_CASE("table_blank_lines only inserts for first row of table", "[table]") {
    std::string s = "text\n| A |\n| B |";
    ensure_table_blank_lines(s);
    CHECK(s == "text\n\n| A |\n| B |");
}

TEST_CASE("table_blank_lines leaves leading newline unchanged", "[table]") {
    std::string s = "\n| A |";
    ensure_table_blank_lines(s);
    CHECK(s == "\n| A |");
}

TEST_CASE("table_blank_lines does nothing with no table", "[table]") {
    std::string s = "no table here";
    ensure_table_blank_lines(s);
    CHECK(s == "no table here");
}

TEST_CASE("table_blank_lines two separate tables both get blanks", "[table]") {
    std::string s = "a\n| 1 |\n\nb\n| 2 |";
    ensure_table_blank_lines(s);
    CHECK(s == "a\n\n| 1 |\n\nb\n\n| 2 |");
}

TEST_CASE("table_blank_lines multi-row multi-table", "[table]") {
    std::string s = "x\n| 1 |\n| 2 |\n\ny\n| 3 |";
    ensure_table_blank_lines(s);
    CHECK(s == "x\n\n| 1 |\n| 2 |\n\ny\n\n| 3 |");
}
