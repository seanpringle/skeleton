#include "app.h"
#include "gui_markdown.h"

#include "imgui.h"

using namespace ImGui;

static const char* kTestMarkdown = R"(
# Heading 1

A paragraph with **bold**, *italic*, ~~strikethrough~~, `inline code`, and a [link](https://example.com).

## Heading 2

> A blockquote with multiple lines.
> Second line of the quote.

### Heading 3

- Unordered list item 1
- Unordered list item 2
  - Nested unordered item

#### Heading 4

1. Ordered list item 1
2. Ordered list item 2

```cpp
// Code block
int main() {
    return 0;
}
```

| Column A | Column B | Column C |
|----------|----------|----------|
| Cell 1   | Cell 2   | Cell 3   |
| Cell 4   | Cell 5   | Cell 6   |

---

Horizontal rule above.

A final paragraph with `inline code`, **bold text**, and _emphasised text_.
)";

void DemoApp::render() {
    ImGui::ShowDemoWindow();

    // Markdown test window
    SetNextWindowSize(ImVec2(600, 500), ImGuiCond_FirstUseEver);
    if (Begin("Markdown Test", nullptr, ImGuiWindowFlags_None)) {
        if (CollapsingHeader("Test Markdown", ImGuiTreeNodeFlags_DefaultOpen)) {
            render_content(kTestMarkdown);
        }
        if (CollapsingHeader("Raw Source")) {
            PushFont(g_mono_font);
            TextUnformatted(kTestMarkdown);
            PopFont();
        }
    }
    End();
}
