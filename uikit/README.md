# uikit

`uikit` is a small, renderer-neutral menu model and automatic layout engine.
Features are described once as tabs, pages, groups and controls; the UI backend
turns that description into widgets. No feature definition contains x/y
coordinates.

The same definition can be rendered by:

- **milobot**'s custom ImGui draw-list UI
- **bbotui** through the bundled `MenuSpec` adapter
- any other UI that can consume the layout rectangles or map controls to its
  own widgets

The core is header-only C++17 with no ImGui, Windows or third-party dependency.

## Files

```
uikit/
  include/uikit/uikit.hpp            model, fluent builder, layout engine, hit testing
  include/uikit/backends/bbotui.hpp  MenuSpec conversion for bbotui
  examples/cheat_menu.cpp            complete example using every control kind
  tests/uikit_test.cpp               layout + adapter tests
```

Add `-I/path/to/uikit/include` to the project that uses it. For bbotui also
keep its own `include/` on the include path.

## Quick start

```cpp
#include "uikit/uikit.hpp"

uikit::MenuBuilder ui("milobot");

auto combat = ui.tab("combat");
{
    auto page = combat.page("hitscan");

    auto left = page.left("hitscan aimbot");
    left.section("hitscan aimbot")
        .check("aimbot.enabled", "aimbot", true, "aimbot.key")
        .combo("aimbot.mode", "aim mode", {"on key", "always on", "on shoot"}, 0)
        .slider_float("aimbot.fov", "fov", 1.0, 0.0, 180.0, "%.0f deg")
        .slider_int("triggerbot.delay", "delay", 60, 0, 300, "%d ms", 1);

    auto right = page.right("hitscan targets");
    right.section("hitscan targets")
        .multi("aimbot.targets", "aim at",
               {"players", "sentries", "dispensers", "teleporters"}, 7)
        .check("aimbot.multi_hitbox", "multi hitbox", true);
}

uikit::Menu menu = ui.take();
```

The `key` string is stable and is what a backend uses for persistence
(milobot cvar name, bbotui option lookup, config file, etc.).

### Control kinds

| Builder | Kind | Notes |
|---|---|---|
| `section(title)` | Section | full-width section band |
| `label(text, depth)` | Label | decorative text row |
| `check(key, label, def, bind_key, depth, hint)` | Check | checkbox, optional keybind |
| `toggle(key, label, def, depth, hint)` | Toggle | switch |
| `slider_float(key, label, def, lo, hi, format, depth, step)` | SliderFloat | label + track + value |
| `slider_int(key, label, def, lo, hi, format, depth)` | SliderInt | integer slider |
| `combo(key, label, items, selected, depth, nudge)` | Combo | single choice |
| `multi(key, label, items, mask, depth, nudge)` | MultiCombo | bitmask choices |
| `text(key, label, def, max_len, depth)` | Text | single-line input |
| `button(label, key, toggle, unsafe)` | Button / Toggle | action button |
| `color(key, label, def)` | Color | RGBA colour slot |
| `keybind(key, label, def_key)` | Keybind | standalone keybind row |
| `gap()` | Gap | vertical spacer |

Groups live in a page's `left` or `right` column. A tab can have one or more
pages; the first page is the default. Columns, boxes, row heights, nesting
indents and section gaps are computed by the layout engine.

## Automatic layout

```cpp
uikit::LayoutState state;
state.tab = 0;                    // active top tab
state.page = 0;                   // active page inside that tab
state.nav = uikit::NavStyle::TopTabs;  // or NavStyle::Sidebar

uikit::MenuLayout layout =
    uikit::layoutMenu(menu, uikit::Rect{0, 0, 840, 560}, state);
```

`layout` contains:

- `window`, `header`, `brand`, `search`
- `top_tabs` and `sub_tabs` rectangles
- `sidebar` and `sidebar_rows` for the nested/sidebar navigation style
- `page.left` / `page.right` column layouts
- for every group: `box`, optional `title`, `content`, `rows`
- for every row: `row`, `label`, `input`, `value` rectangles and its `Control*`

It also computes `content_height` per column and accepts `page_scroll` /
`sidebar_scroll`. `hitTest(layout, x, y)` resolves clicks back to a tab, page,
sidebar row or control.

`Metrics` holds all style-dependent numbers (row height, paddings, column
gutter, font height, tab sizes, ...). Supply `Metrics::measure_text` to use the
backend's real font measurement; without it a deterministic estimate is used,
which keeps headless layout tests stable. To change the look of a cheat, swap
the metrics instead of editing feature code.

## Backends

### bbotui

```cpp
#include "uikit/backends/bbotui.hpp"

uikit::Menu menu = buildMyMenu();
bbotui::MenuSpec spec =
    uikit::bbotui_backend::makeMenuSpec(menu, "configs");
bbotui::Menu ui;
ui.setSpec(std::move(spec));
```

The adapter:

- turns tabs into `bbotui::TabSpec`
- uses only `AutoLeft` / `AutoRight` groups (no manual x/y coordinates)
- splits uikit sections into bbotui group boxes
- maps Check/Toggle, Slider, Dropdown, Combobox, Textbox, Button, Keybind and
  Color to the matching `OptionSpec`
- maps multi-page tabs to paired multi-tab groups (left and right columns)

If a bbotui fork adds fields such as `OptionSpec::visible`, the adapter keeps
using the common subset and still compiles against both headers.

### milobot / custom renderer

A custom renderer only needs to consume `MenuLayout` and draw the rows. The
`RowLayout` carries the `Control*` and the label/input/value rectangles, so
adding a new control kind means teaching the renderer one new primitive rather
than updating every feature page.

For immediate-mode backends the usual loop is:

1. call `layoutMenu()` with the current tab/page/scroll state
2. draw navigation from `top_tabs` / `sub_tabs` / `sidebar_rows`
3. for each column group draw the box, then each row using `row.label`,
   `row.input` and `control->kind`
4. route the click through `hitTest()` and update the active tab/page/control
5. scroll by adding the wheel delta to `page_scroll` and clamping to
   `column.content_height - column.rect.h`

Feature values stay owned by the host (milobot cvars, bbotui options, a game
config struct). The model only defines presentation, defaults and stable keys.
For feature code that should not care which UI is attached, `ValueStore`
exposes the same keys through one interface; `MemoryStore` is a ready-made
implementation for standalone tools and tests.

## Tests

The test builds the example menu, verifies all control kinds are present,
checks that automatic layout produces non-overlapping rows and ordered columns,
checks hit testing and scrolling, and validates the bbotui conversion:

```sh
zig c++ -std=c++17 -O2 -Wall -Wextra -Iinclude \
    -o /tmp/uikit_test tests/uikit_test.cpp examples/cheat_menu.cpp
/tmp/uikit_test
```

When a bbotui checkout is available, add `-I/path/to/bbotui/include` to also
run the `MenuSpec` conversion checks. The test auto-detects the header; it also
compiles against a bbotui fork such as SilverBot's copy (which adds
`OptionSpec::visible`).