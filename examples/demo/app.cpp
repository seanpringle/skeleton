#include "app.h"
#include "markdown.h"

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
// A short code block with a copy button
int main() {
    return 0;
}
```

```python
# A longer code block to test the copy button with scrolling
import sys
import os
import json
from pathlib import Path

def main():
    """Longer function to test vertical scroll interaction."""
    config = {}
    for arg in sys.argv[1:]:
        if '=' in arg:
            k, v = arg.split('=', 1)
            config[k] = v
    
    base = Path(os.getcwd())
    for item in base.iterdir():
        if item.is_file() and item.suffix in ('.json', '.yaml', '.toml'):
            with open(item) as f:
                data = json.load(f) if item.suffix == '.json' else {}
                print(f"Loaded {item.name}: {len(data)} keys")

if __name__ == '__main__':
    main()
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
