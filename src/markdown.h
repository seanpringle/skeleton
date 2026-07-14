#pragma once

#include <functional>
#include <map>
#include <string>
#include <string_view>

// ── Mono font (set by gui_app.cpp during font loading) ──
struct ImFont;
extern ImFont* mono_font;

/// Callback invoked when a wiki-link [[target]] is clicked.
using WikilinkCallback = std::function<void(std::string)>;

/// Map of header slug → Y position in window-local coordinates.
using HeaderAnchorMap = std::map<std::string, float>;

/// Render markdown text via md4c into ImGui widgets.
/// If wikilink_cb is set, [[target]] links become clickable.
/// If anchors_out is non-null, headings are slugified and their
/// Y positions recorded for later scroll-to-anchor use.
void render_content(const std::string& text,
                    WikilinkCallback wikilink_cb = nullptr,
                    HeaderAnchorMap* anchors_out = nullptr);
