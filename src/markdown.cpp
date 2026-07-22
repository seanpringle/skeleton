#include "markdown.h"
#include "helpers.h"

#include <cassert>

#define IMGUI_DEFINE_MATH_OPERATORS
#include "imgui.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_misc.h>
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <map>
#include <md4c.h>
#include <string>
#include <sstream>
#include <unordered_map>

using namespace ImGui;
using std::string;
using std::string_view;
using std::stringstream;
using std::unordered_map;
using std::vector;

namespace {

// ── Copy-button state (persistent across frames) ──
static unordered_map<string, double> s_copy_timestamps;

static string copy_key(int block_idx, const string& content) {
    // code_blocks index + content hash prevents stale "Copied!" on reordered content
    return std::to_string(block_idx) + "_" + std::to_string(std::hash<string>{}(content));
}

static void sweep_copy_timestamps() {
    double now = GetTime();
    for (auto it = s_copy_timestamps.begin(); it != s_copy_timestamps.end();) {
        if (now - it->second > 5.0)
            it = s_copy_timestamps.erase(it);
        else
            ++it;
    }
}

void text_unformatted_ellipsis(const string& text) {
    auto canvas = GetContentRegionAvail();
    auto size = CalcTextSize(text.c_str());
    if (size.x < canvas.x) {
        TextUnformatted(text.c_str());
        return;
    }
    auto glyph = CalcTextSize("_");
    int cols = std::max(0, std::min(int(text.size()), int(canvas.x / glyph.x) - 4));
    stringstream ss;
    ss << string_view(text.data(), cols) << "...";
    TextUnformatted(ss.str().c_str());
}

void text_unformatted_inline_wrap(const string& text, string_view href,
                                  string_view wikilink_target = {},
                                  WikilinkCallback wikilink_cb = nullptr) {
    auto blit = [&](string_view chunk) {
        auto size = CalcTextSize(chunk.data(), chunk.data() + chunk.size());
        if (!(GetContentRegionAvail().x > size.x))
            NewLine();
        auto pos = GetCursorPos();
        TextUnformatted(chunk.data(), chunk.data() + chunk.size());
        SetCursorPos(ImVec2(pos.x + size.x, pos.y));

        if (!href.empty()) {
            if (IsItemHovered()) {
                SetMouseCursor(ImGuiMouseCursor_Hand);
                BeginTooltip();
                TextUnformatted(href.data());
                EndTooltip();
            }
            if (IsItemClicked()) {
                if (!SDL_OpenURL(href.data()))
                    SDL_Log("SDL_OpenURL failed: %s", SDL_GetError());
            }
        } else if (!wikilink_target.empty() && wikilink_cb) {
            if (IsItemHovered()) {
                SetMouseCursor(ImGuiMouseCursor_Hand);
                BeginTooltip();
                Text("Open: %.*s", int(wikilink_target.size()), wikilink_target.data());
                EndTooltip();
            }
            if (IsItemClicked() && wikilink_cb) {
                wikilink_cb(std::string(wikilink_target));
            }
        }
    };

    string_view cur(text);

    while (cur.size()) {
        if (std::isspace(cur.front())) {
            blit(string_view(cur.data(), 1));
            cur.remove_prefix(1);
            continue;
        }
        auto left = cur;
        while (cur.size() && !std::isspace(cur.front()))
            cur.remove_prefix(1);
        blit(string_view(left.data(), left.size() - cur.size()));
    }
}

void text_unformatted_inline_wrap(const string& text) {
    text_unformatted_inline_wrap(text, {});
}

struct RenderCtx {
    int style_depth = 0;
    int tables = 0;
    ImFont* mono_font = nullptr;
    // code block rendering
    bool in_code_block = false;
    string code_buf;
    int code_blocks = 0;
    int list_levels = 0;
    string link_href;
    // wikilink state
    string wikilink_target;
    WikilinkCallback wikilink_callback;
    // heading tracking for anchor scroll
    HeaderAnchorMap* anchors_out = nullptr;
    string heading_text;
    int in_heading = 0;
    float heading_y_pos = 0.0f;

    vector<float> indents;

    void indent(float w) {
        Indent(w);
        indents.push_back(w);
    }

    void unindent() {
        if (indents.size()) {
            Unindent(indents.back());
            indents.pop_back();
        }
    }

    void newline(MD_BLOCKTYPE /*type*/) { NewLine(); }
    void newline(MD_TEXTTYPE /*type*/) { NewLine(); }
};

static int enter_block_cb(MD_BLOCKTYPE type, void* detail, void* userdata) {
    auto& ctx = *static_cast<RenderCtx*>(userdata);
    switch (type) {
    case MD_BLOCK_DOC:
        break;
    case MD_BLOCK_P:
        PushTextWrapPos(0);
        break;
    case MD_BLOCK_H: {
        auto* h = static_cast<MD_BLOCK_H_DETAIL*>(detail);

        if (ctx.anchors_out) {
            ctx.heading_text.clear();
            ctx.in_heading = 1;
            ctx.heading_y_pos = GetCursorPosY();
        }

        float width = GetContentRegionAvail().x - GetStyle().ItemSpacing.x;
        GetWindowDrawList()->AddRectFilled(
            GetCursorScreenPos(), GetCursorScreenPos() + ImVec2(width, GetFrameHeight()), GetColorU32(ImGuiCol_TableHeaderBg));

        auto header_color = [&]() {
            if (h->level == 1)
                return IM_COL32(255, 255, 255, 255);
            if (h->level == 2)
                return IM_COL32(100, 100, 255, 255);
            if (h->level == 3)
                return IM_COL32(100, 200, 100, 255);
            if (h->level == 4)
                return IM_COL32(255, 100, 100, 255);
            return IM_COL32(100, 100, 100, 255);
        };

        float bar = GetStyle().ItemSpacing.x / 4;
        for (int i = 0; i < h->level; i++) {
            GetWindowDrawList()->AddRectFilled(
                GetCursorScreenPos() + ImVec2(bar * i * 2, 0), GetCursorScreenPos() + ImVec2(bar * i * 2 + bar, GetFrameHeight()), header_color());
        }

        SetCursorPos(ImVec2(GetCursorPosX() + bar * h->level * 2 - bar - bar + GetStyle().ItemSpacing.x,
            GetCursorPosY() + (GetFrameHeight() - GetTextLineHeight()) / 2));

        PushTextWrapPos(0);
        ctx.style_depth++;
        PushStyleColor(ImGuiCol_Text, IM_COL32(255, 255, 255, 255));
        break;
    }
    case MD_BLOCK_CODE: {
        ctx.in_code_block = true;
        ctx.code_buf.clear();
        break;
    }
    case MD_BLOCK_HR:
        Separator();
        break;
    case MD_BLOCK_UL:
        if (ctx.list_levels)
            ctx.newline(type);
        ctx.indent(GetStyle().IndentSpacing);
        ctx.list_levels++;
        break;
    case MD_BLOCK_OL:
        if (ctx.list_levels)
            ctx.newline(type);
        ctx.indent(GetStyle().IndentSpacing);
        ctx.list_levels++;
        break;
    case MD_BLOCK_LI: {
        auto* li = static_cast<MD_BLOCK_LI_DETAIL*>(detail);
        auto before = GetCursorPos();
        if (li->is_task) {
            string mark = (li->task_mark == 'x' || li->task_mark == 'X') ? "[x] " : "[ ] ";
            text_unformatted_inline_wrap(mark);
        } else {
            Bullet();
        }
        auto after = GetCursorPos();
        SetCursorPos(before);
        ctx.indent(after.x - before.x);
        break;
    }
    case MD_BLOCK_TABLE: {
        auto* table = static_cast<MD_BLOCK_TABLE_DETAIL*>(detail);
        string tid = "##tbl" + std::to_string(++ctx.tables);
        ImVec2 size(GetContentRegionAvail().x - GetStyle().ItemSpacing.x, 0);
        BeginTable(tid.c_str(), table->col_count, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg, size);
        for (unsigned i = 0; i < table->col_count; i++) {
            string cid = "##c" + std::to_string(i);
            ImGuiTableColumnFlags flags = (i == table->col_count - 1) ? ImGuiTableColumnFlags_WidthStretch : ImGuiTableColumnFlags_None;
            TableSetupColumn(cid.c_str(), flags);
        }
        break;
    }
    case MD_BLOCK_THEAD:
        break;
    case MD_BLOCK_TBODY:
        break;
    case MD_BLOCK_TR:
        TableNextRow();
        break;
    case MD_BLOCK_TH: {
        TableNextColumn();
        PushStyleColor(ImGuiCol_Text, IM_COL32(255, 255, 255, 255));
        ctx.style_depth++;
        break;
    }
    case MD_BLOCK_TD: {
        TableNextColumn();
        break;
    }
    case MD_BLOCK_QUOTE:
        ctx.indent(GetStyle().IndentSpacing);
        PushStyleColor(ImGuiCol_Text, IM_COL32(180, 180, 180, 255));
        ctx.style_depth++;
        break;
    case MD_BLOCK_HTML:
        break;
    }
    return 0;
}

static int leave_block_cb(MD_BLOCKTYPE type, void* detail, void* userdata) {
    auto& ctx = *static_cast<RenderCtx*>(userdata);
    switch (type) {
    case MD_BLOCK_DOC:
        break;
    case MD_BLOCK_P:
        PopTextWrapPos();
        ctx.newline(type);
        if (ctx.list_levels == 0)
            ctx.newline(type);
        break;
    case MD_BLOCK_H:
        PopStyleColor();
        ctx.style_depth--;
        PopTextWrapPos();
        if (ctx.in_heading && ctx.anchors_out) {
            auto slug = slugify(ctx.heading_text);
            if (!slug.empty())
                ctx.anchors_out->emplace(std::move(slug), ctx.heading_y_pos);
            ctx.in_heading = 0;
        }
        ctx.newline(type);
        ctx.newline(type);
        break;
    case MD_BLOCK_CODE: {
        PushFont(ctx.mono_font);

        auto extents = CalcTextSize(ctx.code_buf.c_str());
        float height = std::min(GetTextLineHeightWithSpacing() * 15, extents.y);
        height += GetStyle().WindowPadding.y * 2;
        float width = GetContentRegionAvail().x - GetStyle().ItemSpacing.x;
        if (extents.x > width)
            height += GetStyle().ScrollbarSize;

        string id = std::to_string(++ctx.code_blocks);

        PushStyleColor(ImGuiCol_ChildBg, GetColorU32(ImGuiCol_TableRowBgAlt));
        BeginChild(id.c_str(),
            ImVec2(width, height),
            ImGuiChildFlags_AlwaysUseWindowPadding,
            ImGuiWindowFlags_HorizontalScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
        PopStyleColor();

        TextUnformatted(ctx.code_buf.c_str());

        // ── Copy button overlay (inside child, at fixed screen position) ──
        sweep_copy_timestamps();

        if (!ctx.code_buf.empty()) {
            // Child window's screen rect — use GetWindowPos/Size (inside the child)
            ImVec2 child_min = GetWindowPos();
            ImVec2 child_max = child_min + GetWindowSize();

            // Check hover on child region (reliable, no item-state dependency)
            if (IsMouseHoveringRect(child_min, child_max)) {
                float pad = 4.0f * (GetFontSize() / 18.0f); // DPI-aware scaling

                // Only inset for vertical scrollbar when content exceeds the 15-line cap
                float sb_inset = (extents.y > GetTextLineHeightWithSpacing() * 15)
                    ? GetStyle().ScrollbarSize : 0.0f;

                // Size button wide enough for both "Copy" and "Copied!" so it doesn't overflow
                float text_w = std::max(CalcTextSize("Copy").x, CalcTextSize("Copied!").x);
                ImVec2 btn_size = ImVec2(
                    text_w + GetStyle().FramePadding.x * 2,
                    GetFrameHeight()
                );

                // Top-right, inset by WindowPadding, scrollbar track (if visible), and pad
                ImVec2 btn_br = child_max
                    - ImVec2(GetStyle().WindowPadding.x + sb_inset + pad,
                             GetStyle().WindowPadding.y + pad);
                ImVec2 btn_tl = btn_br - btn_size;

                // Save layout cursor so the invisible button doesn't drift subsequent items
                ImVec2 saved_cursor = GetCursorPos();

                SetCursorScreenPos(btn_tl);
                string btn_id = "##mdcopy_" + id;
                InvisibleButton(btn_id.c_str(), btn_size);

                bool btn_hovered = IsItemHovered();
                bool clicked = IsItemClicked();

                // Draw the button visuals with the child window's draw list
                ImDrawList* dl = GetWindowDrawList();
                ImU32 bg_col = btn_hovered ? IM_COL32(120, 120, 120, 220)
                                           : IM_COL32(80, 80, 80, 200);
                dl->AddRectFilled(btn_tl, btn_br, bg_col, 4.0f);

                // Determine label
                string key = copy_key(ctx.code_blocks, ctx.code_buf);
                double now = GetTime();
                auto it = s_copy_timestamps.find(key);
                bool show_copied = (it != s_copy_timestamps.end() && now - it->second < 1.5);
                const char* label = show_copied ? "Copied!" : "Copy";

                ImVec2 text_size = CalcTextSize(label);
                ImVec2 text_pos = btn_tl + (btn_size - text_size) * 0.5f;
                dl->AddText(text_pos, IM_COL32(255, 255, 255, 255), label);

                if (clicked) {
                    SetClipboardText(ctx.code_buf.c_str());
                    s_copy_timestamps[key] = now;
                }

                SetCursorPos(saved_cursor); // restore layout — no drift
            }
        }

        EndChild();
        PopFont();

        ctx.newline(type);
        ctx.in_code_block = false;
        break;
    }
    case MD_BLOCK_HR:
        ctx.newline(type);
        break;
    case MD_BLOCK_UL:
        ctx.unindent();
        if (ctx.list_levels < 2)
            ctx.newline(type);
        ctx.list_levels--;
        break;
    case MD_BLOCK_OL:
        ctx.unindent();
        if (ctx.list_levels < 2)
            ctx.newline(type);
        ctx.list_levels--;
        break;
    case MD_BLOCK_LI:
        ctx.newline(type);
        ctx.unindent();
        break;
    case MD_BLOCK_TABLE:
        EndTable();
        ctx.newline(type);
        break;
    case MD_BLOCK_THEAD:
        break;
    case MD_BLOCK_TBODY:
        break;
    case MD_BLOCK_TR:
        break;
    case MD_BLOCK_TH:
        PopStyleColor();
        ctx.style_depth--;
        break;
    case MD_BLOCK_TD:
        break;
    case MD_BLOCK_QUOTE:
        PopStyleColor();
        ctx.style_depth--;
        ctx.unindent();
        ctx.newline(type);
        break;
    case MD_BLOCK_HTML:
        break;
    }
    return 0;
}

static int enter_span_cb(MD_SPANTYPE type, void* detail, void* userdata) {
    auto& ctx = *static_cast<RenderCtx*>(userdata);
    switch (type) {
    case MD_SPAN_STRONG:
        PushStyleColor(ImGuiCol_Text, IM_COL32(255, 255, 255, 255));
        ctx.style_depth++;
        break;
    case MD_SPAN_CODE:
        PushStyleColor(ImGuiCol_Text, IM_COL32(200, 200, 255, 255));
        PushFont(ctx.mono_font);
        ctx.style_depth++;
        break;
    case MD_SPAN_A:
        PushStyleColor(ImGuiCol_Text, IM_COL32(100, 150, 255, 255));
        ctx.style_depth++;
        {
            auto* a = static_cast<MD_SPAN_A_DETAIL*>(detail);
            ctx.link_href.assign(a->href.text, a->href.size);
        }
        break;
    case MD_SPAN_DEL:
        PushStyleColor(ImGuiCol_Text, IM_COL32(140, 140, 140, 255));
        ctx.style_depth++;
        break;
    case MD_SPAN_EM:
        break;
    case MD_SPAN_U:
        break;
    case MD_SPAN_IMG:
    case MD_SPAN_LATEXMATH:
    case MD_SPAN_LATEXMATH_DISPLAY:
        break;
    case MD_SPAN_WIKILINK: {
        auto* w = static_cast<MD_SPAN_WIKILINK_DETAIL*>(detail);
        ctx.wikilink_target.assign(w->target.text, w->target.size);
        PushStyleColor(ImGuiCol_Text, IM_COL32(180, 200, 120, 255));
        ctx.style_depth++;
        break;
    }
    default:
        (void)detail;
        break;
    }
    return 0;
}

static int leave_span_cb(MD_SPANTYPE type, void* detail, void* userdata) {
    auto& ctx = *static_cast<RenderCtx*>(userdata);
    switch (type) {
    case MD_SPAN_CODE:
        PopFont();
        PopStyleColor();
        ctx.style_depth--;
        break;
    case MD_SPAN_STRONG:
        PopStyleColor();
        ctx.style_depth--;
        break;
    case MD_SPAN_A:
        PopStyleColor();
        ctx.style_depth--;
        ctx.link_href.clear();
        break;
    case MD_SPAN_DEL:
        PopStyleColor();
        ctx.style_depth--;
        break;
    case MD_SPAN_WIKILINK:
        PopStyleColor();
        ctx.style_depth--;
        ctx.wikilink_target.clear();
        break;
    default:
        break;
    }
    return 0;
}

static int text_cb(MD_TEXTTYPE type, const MD_CHAR* text, MD_SIZE size, void* userdata) {
    auto& ctx = *static_cast<RenderCtx*>(userdata);
    auto wrap = [&](const string& t, string_view href) {
        if (!ctx.wikilink_target.empty())
            text_unformatted_inline_wrap(t, {}, ctx.wikilink_target, ctx.wikilink_callback);
        else
            text_unformatted_inline_wrap(t, href);
    };
    switch (type) {
    case MD_TEXT_NORMAL: {
        if (ctx.in_heading)
            ctx.heading_text.append(text, size);
        wrap(string(text, size), ctx.link_href);
        break;
    }
    case MD_TEXT_CODE: {
        if (ctx.in_code_block) {
            ctx.code_buf.append(text, size);
        } else {
            if (ctx.in_heading)
                ctx.heading_text.append(text, size);
            wrap(string(text, size), ctx.link_href);
        }
        break;
    }
    case MD_TEXT_BR:
        ctx.newline(type);
        break;
    case MD_TEXT_SOFTBR:
        wrap(" ", ctx.link_href);
        break;
    case MD_TEXT_ENTITY: {
        if (ctx.in_heading)
            ctx.heading_text.append(text, size);
        wrap(string(text, size), ctx.link_href);
        break;
    }
    case MD_TEXT_NULLCHAR:
        wrap("\xef\xbf\xbd", ctx.link_href);
        break;
    case MD_TEXT_HTML:
    case MD_TEXT_LATEXMATH:
        break;
    }
    return 0;
}

} // anonymous namespace

void render_content(const string& text, WikilinkCallback wikilink_cb, HeaderAnchorMap* anchors_out) {
    string_view trim(text);
    while (trim.size() && std::isspace(trim.back()))
        trim.remove_suffix(1);

    string clean(trim);
    clean.erase(std::remove_if(clean.begin(), clean.end(), [](auto c) { return c == '\r' || c == '\0'; }), clean.end());
    if (clean.empty())
        return;

    ensure_table_blank_lines(clean);

    RenderCtx ctx;
    ctx.mono_font = mono_font;
    ctx.anchors_out = anchors_out;
    if (wikilink_cb)
        ctx.wikilink_callback = std::move(wikilink_cb);

    MD_PARSER parser = {};
    parser.flags = MD_DIALECT_GITHUB | MD_FLAG_COLLAPSEWHITESPACE | MD_FLAG_WIKILINKS;
    parser.enter_block = enter_block_cb;
    parser.leave_block = leave_block_cb;
    parser.enter_span = enter_span_cb;
    parser.leave_span = leave_span_cb;
    parser.text = text_cb;

    PushStyleColor(ImGuiCol_Text, IM_COL32(200, 200, 200, 255));
    md_parse(clean.data(), (MD_SIZE)clean.size(), &parser, &ctx);
    PopStyleColor();

    while (ctx.style_depth > 0) {
        PopStyleColor();
        ctx.style_depth--;
    }
}
