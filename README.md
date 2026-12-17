# milobotUI

An in-process overlay menu for Windows games, rebuilt 1:1 from the reference
mock-ups (`defaultVer.png`, `nestedVer.png` and their colour variants).

It is a self-contained DLL: hook the present chain, draw the menu, done. The
same UI code also builds as a standalone preview window and as a head-less
render harness for pixel-diffing.

![default](docs/preview-default.png)

---

## Features

| | |
|---|---|
| Render path | Direct3D 11 `Present`, Direct3D 9 `EndScene`, OpenGL swap (IAT) |
| Drawing | ImGui 1.91.5 (vendored) for draw lists + input; every pixel drawn by hand |
| Font | Segoe UI 12 px embedded in `src/font_data.hpp`, rasterised by vendored FreeType 2.13.3 in monochrome mode |
| Views | `default` (horizontal sub-tabs) and `nested` (tree sidebar), switchable live |
| Variants | full UI plus a clean settings-only build (settings tab is always present) |
| Colours | 98 named slots, all editable at runtime, built-in orange / crimson themes |
| Presets | UI appearance presets + full behaviour configs, saved as plain-text INI |
| Motion | Frame-rate independent exponential smoothing; optional reduce-motion |
| Overlays | Draggable watermark, notification stack, keybind HUD |
| Idle cost | Zero while closed — no ImGui frame or draw list is built |
| Feature model | Vendored `uikit` library for renderer-neutral, coordinate-free menu definitions |

![nested](docs/preview-nested.png)

---

## Requirements and build

Requirements:

* Windows 10/11 (x64)
* CMake 3.20+
* Visual Studio 2019/2022 with the Desktop C++ workload, **or** MinGW-w64
  (GCC or LLVM/clang)

Everything else is vendored under `third_party/` (Dear ImGui and FreeType), so
there is no package download step.

### Visual Studio

```bat
cmake -B build -A x64
cmake --build build --config Release
```

### MinGW-w64 / Ninja

```sh
cmake -B build -G Ninja -DCMAKE_CXX_COMPILER=x86_64-w64-mingw32-clang++
cmake --build build
```

Outputs:

* `build/milobot.dll` — injectable overlay DLL (~3.1 MB, static CRT, no runtime
  DLL dependencies beyond Windows system libraries)
* `build/milobot_clean.dll` — the clean settings-only overlay
* `build/milobot_preview.exe` — standalone preview window using the same UI
  code, with no hooks or injection
* `build/milobot_preview_clean.exe` — clean settings-only preview

CMake options:

| Option | Default | Meaning |
|---|---|---|
| `MB_WITH_DX11` | `ON` | Hook Direct3D 11 `Present` |
| `MB_WITH_DX9` | `ON` | Hook Direct3D 9 `EndScene` |
| `MB_WITH_GL` | `ON` | Hook OpenGL swap buffers |
| `MB_BUILD_PREVIEW` | `ON` | Build `milobot_preview.exe` |
| `MB_BUILD_CLEAN` | `ON` | Also build `milobot_clean.dll` / `milobot_preview_clean.exe` |
| `MB_BUILD_HARNESS` | `OFF` | Build the head-less test harness |

Build outputs are ignored by git; build them locally.

---

## Full and clean UI

The project builds two variants from the same source:

* **full** — combat, visuals, misc, players, settings and search.
* **clean** — only the **settings** tab. It is the drop-in menu shell for a
  cheat that supplies its own feature tabs later.

The settings tab is **always present in both variants**. Clean mode hides the
feature tabs, their sidebar entries and the header search box; it does not
remove the settings pages, colour editor, presets, configuration list or
overlays.

![clean](docs/preview-clean.png)
![clean nested](docs/preview-clean-nested.png)

Clean mode is selected at compile time with `-DMB_CLEAN_UI=1` (the
`milobot_clean` targets do this) and can also be toggled at runtime:

```cpp
mb::set_clean_ui(true);    // settings-only shell
mb::set_clean_ui(false);   // expose the full built-in tabs again
bool clean = mb::clean_ui();
```

The preview accepts `--clean` without needing a separate executable.

---

## Importing into your cheat

There are two ways to use the UI: inject the DLL, or compile the sources into
your project and call the C++ API.

### Option A — inject `milobot.dll`

1. Build `build/milobot.dll`.
2. Inject it into the target process with any Windows DLL injector (or
   `LoadLibrary` from your own loader).
3. `DllMain` starts a short worker thread, waits for the host window/renderer,
   and calls `mb::Install()`.
4. Press **Insert** to open the menu (configurable in Settings).

`src/dllmain.cpp` exports three C-ABI helpers for manual loaders:

```cpp
milobot_install();     // installs the present hooks; idempotent
milobot_uninstall();   // removes hooks and frees GPU/ImGui state
milobot_toggle();      // opens/closes the menu, returns the new state
```

The exported names are unmangled (`extern "C"`):

```cpp
#include <windows.h>
using install_fn = bool (*)();
using void_fn = void (*)();
using toggle_fn = bool (*)();
```

Call `milobot_uninstall()` before unloading the DLL explicitly. During normal
process exit the detach path intentionally skips teardown because the renderer
may already be gone.

> `mb::Install()` must run on a worker thread, never directly from `DllMain`:
> creating devices and ImGui state while the loader lock is held deadlocks many
> hosts.

### Option B — compile the UI into your project

The public API is in `include/milobot/milobot.hpp`. Add `include/` and the
sources under `src/` to your project, link the Windows/Direct3D libraries used
by the enabled backends, and call the API from your overlay:

```cpp
#include <milobot/milobot.hpp>

// From a worker thread after the game renderer exists:
mb::Install();

// Optional: tweak settings directly
mb::settings().toggle_key = VK_INSERT;
mb::palette_apply("crimson");

// When your overlay/cheat shuts down:
mb::Uninstall();
```

If you use CMake, `CMakeLists.txt` already defines the `milobot` shared target
and its `imgui`, `imgui_backends` and `freetype` dependencies. Define the
`MB_WITH_DX11` / `MB_WITH_DX9` / `MB_WITH_GL` flags to match the backends you
want. The DLL is built with `/GS-` / static CRT on MSVC and `-static` on MinGW
so it can be dropped into any host process.

Important integration notes:

* **Threading** — install/uninstall from a worker thread. The frame hooks run
  on the render thread and only touch ImGui/GPU state while the menu or an
  overlay is active.
* **Input** — the overlay chains `WndProc`; when the menu is open and
  `block_input` is on, game input is swallowed. The OS cursor is shown while
  open (`draw_cursor`).
* **DPI** — the menu measures the host window DPI and rasterises the font atlas
  at physical pixel size. The design grid is 840×560 at 100% scale; the corner
  grip resizes the logical window instead of stretching the atlas.
* **Game name** — on inject, the small text next to the brand is read from the
  host executable's version resource (`FileDescription`, then `ProductName`),
  falling back to the file stem only if no display name exists.
* **Config location** — `%APPDATA%\milobot\configs\*.ini` and
  `%APPDATA%\milobot\presets\*.ini`. `config_init_paths()` creates the folders.
* **No callbacks required** — the UI is driven by named cvars; read the values
  from your cheat code (below).

---

## Adding features

There are two supported ways to define menu content. Existing milobot pages use
the table format in `src/menu_data.cpp`; new pages can also be described once
with the vendored `uikit` model and rendered by milobot or bbotui.

### A. milobot menu tables

Everything the built-in menu shows is declared in `src/menu_data.cpp` as plain
tables:

```cpp
ITEM_SEC("hitscan aimbot"),
ITEM_CHECK_KEY("aimbot", "aimbot.enabled", "aimbot.key", 0, 1.f),
ITEM_COMBO("aim mode",  "aimbot.mode",  "on key|always on|on shoot", 1, 0.f),
ITEM_SLIDF("fov",       "aimbot.fov",   "%.0f deg", 0.f, 180.f, 0, 1.f),
```

Layout is automatic: rows sit on the design grid, columns split left/right,
sections start new bordered boxes, and nesting depth draws the tree guides. You
only provide labels, cvar names, widget kind, range/default and indentation.

Each row binds to a named cvar. Read or write it from your cheat code with the
same API the UI uses:

```cpp
int id = mb::var_find("aimbot.enabled");
if (id >= 0 && mb::var_bool(id)) {
    // feature is active
}

// Or write a value from game code / a command system:
mb::var_set_bool(id, true);
mb::var_set_float(mb::var_find("aimbot.fov"), 45.f);
```

Available row macros: `ITEM_SEC`, `ITEM_LABEL`, `ITEM_CHECK`,
`ITEM_CHECK_KEY`, `ITEM_CHECK_HINT`, `ITEM_COMBO`, `ITEM_MULTI`, `ITEM_SLIDF`,
`ITEM_SLIDI`, `ITEM_TOGGLE`, `ITEM_GAP` (plus `_X` variants for a horizontal
nudge). Values persist in the selected config automatically.

The player list is the only piece with placeholder data — replace
`kDemoPlayers` in `src/menu.cpp` (or `draw_players`) with your entity loop.

### B. Shared `uikit` feature model

[`uikit/`](uikit/README.md) is a header-only C++17 library included in this
repo. Feature definitions live outside any renderer: tabs, pages, left/right
groups and controls are described once, and the layout engine computes all
rectangles from a `Metrics` object. No feature x/y coordinates are needed.

It covers sections, labels, checkboxes with optional keybinds, toggles,
float/int sliders, combos, multi-selects, text inputs, buttons, colour slots,
standalone keybinds and gaps, plus top-tab and sidebar navigation.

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
        .slider_float("aimbot.fov", "fov", 1.0, 0.0, 180.0, "%.0f deg");
    auto right = page.right("hitscan targets");
    right.section("hitscan targets")
        .multi("aimbot.targets", "aim at",
               {"players", "sentries", "dispensers", "teleporters"}, 7);
}
uikit::Menu menu = ui.take();
```

Layout and hit-testing:

```cpp
uikit::LayoutState state;
state.tab = 0;
state.page = 0;
state.nav = uikit::NavStyle::TopTabs;   // or NavStyle::Sidebar
uikit::MenuLayout layout =
    uikit::layoutMenu(menu, uikit::Rect{0, 0, 840, 560}, state);

uikit::HitResult hit = uikit::hitTest(layout, mouse_x, mouse_y);
if (hit.kind == uikit::HitKind::Control && hit.control) {
    // hit.control->key identifies the option
}
```

`MenuLayout` gives every navigation/tab/group/row rectangle, column content
heights for scrolling, and label/input/value rects per row. `ValueStore`
provides backend-neutral get/set by the same stable key (`MemoryStore` is a
ready-made implementation).

Porting to **bbotui**:

```cpp
#include "uikit/backends/bbotui.hpp"

bbotui::MenuSpec spec =
    uikit::bbotui_backend::makeMenuSpec(menu, "configs");
bbotui::Menu bbot;
bbot.setSpec(std::move(spec));
```

The adapter emits only `AutoLeft` / `AutoRight` groups, maps every uikit control
to the matching bbotui `OptionSpec`, splits sections into group boxes, and
compiles against both the `bbotui` project header and the SilverBot copy.

See [`uikit/README.md`](uikit/README.md) for the full API, layout output,
metrics, hit-testing, and porting notes.

---

## Preview

`milobot_preview.exe` hosts the identical UI code in an ordinary window — no
hooks, no injection, no game. It is the fastest way to look at a change.

```bat
build\milobot_preview.exe
build\milobot_preview.exe --nested
build\milobot_preview.exe --clean                       :: settings-only shell
build\milobot_preview.exe --tab 4                       :: 4 = settings
build\milobot_preview.exe --style crimson
build\milobot_preview.exe --shot out.bmp --frames 180   :: capture and exit
```

| Flag | Meaning |
|---|---|
| `--w N --h N` | window size (default 1280×800) |
| `--nested` | start in the nested UI style |
| `--clean` | settings-only clean UI |
| `--tab N --sub N` | start on a specific page |
| `--style orange\|crimson` | colour theme |
| `--font N` | UI font size in design pixels |
| `--size W H` | logical menu size |
| `--name TEXT` | override the UI brand name |
| `--shot FILE.bmp` | render, save a screenshot and exit |
| `--frames N` | frames to settle before the capture (default 180) |

Keys: **Insert** toggles the menu (so the watermark and keybind list show up),
**F2** switches UI style, **F5** reloads the autoload config, **Esc** quits. A
console window is attached for flags and screenshot output.

![players](docs/preview-players.png)

---

## Using the UI

### Settings tab

The settings tab is split into two sub-tabs so appearance and behaviour do not
compete for the same column:

* **theme / ui settings** — UI style, menu opacity, brand / logo / game name,
  saved UI presets, and the full colour editor.
* **settings** — UI toggle key, block game input, draw cursor, watermark and
  its corner, keybind list, overlay position reset, and the configuration list
  (load / overwrite / create / delete / autoload-on-inject).

![theme](docs/preview-theme.png)
![settings](docs/preview-settings.png)

| Setting | Sub-tab | Notes |
|---|---|---|
| **Layout** | theme | `default` / `nested`, applied instantly |
| **Menu opacity** | theme | 80 – 255 |
| **UI name** | theme | brand text, default `milobot` |
| **Logo** | theme | decorative prefix, default `₍^. .^₎⟆` |
| **Game name** | theme | muted text next to the brand; auto-detected from the host executable display name |
| **UI presets** | theme | built-in orange / crimson + user presets: load, overwrite, create, delete |
| **UI colouring** | theme | all 98 colour slots, grouped, with per-slot RGBA picker |
| **UI toggle key** | settings | click the chip, press a key, Esc cancels |
| **Block game input** | settings | swallow mouse/keyboard while open |
| **Draw cursor** | settings | show the OS cursor while open |
| **Watermark** | settings | enable + corner selection |
| **Keybind list** | settings | live list of every bound key |
| **Reset overlay positions** | settings | puts the watermark and keybind list back to their corners |
| **Configuration** | settings | list, load, overwrite, create, delete, autoload-on-inject |

The menu font is Segoe UI 12 px, embedded in the DLL and rasterised by FreeType
in monochrome mode so it renders identically on every host. A tiny subsetted
DejaVu glyph is merged in for `⟆` (U+27C6), which Segoe UI lacks, so the default
cat logo renders instead of a missing-glyph `?`.

Clicking a text box only adds a subtle accent wash behind the text; the border
brightens to the focus colour and text stays fully legible.

`UI colouring` lists all 98 slots grouped by `Window`, `Header`, `Tab bar`,
`Panel`, `Section`, `Widgets`, `Accent`, `Text`, `Top tabs`, `Sub tabs`,
`Checkbox`, `Slider`, `Combobox`, `Popup`, `Sidebar`, `Keybind`, `Search`,
`Text input`, `Toggle`, `Overlays`, `Button`, `Scrollbar`. Click a swatch to
open an R/G/B/A picker; the hex readout is click-to-copy.

Two colour themes are built into the UI preset list:

* **orange (default)** — the `defaultVer.png` / `nestedVer.png` palette
* **crimson (alt)** — the `defaultVerAltColor.png` / `nestedVerAltColor.png` palette

![colour picker](docs/preview-colour-picker.png)

Comboboxes support both single-select and bitmask multi-select
(`aim at`, `ignore`), each item with its own animated tick:

![multi select](docs/preview-multiselect.png)

### Interaction

**Dragging.** The whole header strip moves the window — the brand, the empty
space and the gaps between tabs all work. The strip stops *before* the first tab
and before the search box, so those still receive their own clicks.

**Overlay dragging.** The watermark and the keybind list can be dragged to any
position while the menu is closed. Positions are written back to the autoloaded
configuration, so they return after a restart. Picking a watermark corner, or
pressing **reset overlay positions** in Settings, restores automatic placement.

**Resizing.** Drag the grip in the bottom-right corner. This changes the logical
window size (more rows visible, wider columns) instead of scaling the whole UI.
Right-click the grip to snap back to the design size.

**Scrolling.** Columns with more content than fits show a small centred chevron;
drag it or use the mouse wheel. Scroll state resets when switching pages.

**Left click** is the only button that activates anything. **Right click** does
something only where it has a defined meaning:

* on a checkbox **that has a bind** — opens the toggle-mode menu
* on a keybind chip — opens the same mode menu
* on a colour swatch — copies the hex
* on the corner resize grip — snaps the window back to its design size

Everything else ignores the right button, including options without a bind.

![keybind options](docs/preview-keybind-options.png)

### Toggle modes

Every checkbox can be in one of four modes, chosen by right-clicking it:

| Mode | Behaviour |
|---|---|
| **toggle** | click flips the stored value (default) |
| **on hold** | active only while the bound key is held |
| **always on** | forced on, click does nothing |
| **off hold** | on by default, suppressed while the bound key is held |

A non-default mode shows a small badge (`hold` / `on` / `off hold`) next to the
row. Modes are saved with the config as `<cvar>.mode = <n>`.

Pressing **Esc** while a chip is listening clears the bind instead of only
cancelling the capture.

![toggle modes](docs/preview-toggle-modes.png)

**Keybinds** work while the menu is closed. Click the chip, press a key, done —
Esc cancels. The chip turns into `...` while listening. Two details matter:

* the chip owns its own click region, so binding a key never also flips the
  option it belongs to
* keys/buttons already held when the capture starts are ignored until released,
  otherwise the bind latches onto `mouse1` instantly

Keybinds are resolved every frame in `menu::keybinds_tick()` via
`menu_tick()`, independent of whether the menu is being drawn.

A dropdown selection is latched against the owning widget's id as well as
written through the caller's pointer (`ui::popup_take_commit`), so a pick can
never be lost if the row that opened the popup is gone by the time the list
renders.

### Config and preset files

Full behaviour configs are plain-text INI at
`%APPDATA%\milobot\configs\<name>.ini`:

```ini
[settings]
ui_name = milobot
style = 1
toggle_key = 45
watermark = 1

[colors]
C_Accent = 1 0.537 0.137 1
C_PanelBg = 0.067 0.067 0.071 1

[vars]
aimbot.enabled = 1
aimbot.fov = 1
aimbot.targets = 127
```

With **autoload on inject** enabled and a config selected, the DLL loads it
during `Install()`.

UI presets snapshot the appearance side of settings — UI name, logo, layout
style, font size, opacity, animation speed, reduce motion, palette name and
every colour slot — in `%APPDATA%\milobot\presets\<name>.ini`:

```ini
[preset]
ui_name = milobot
logo = ₍^. .^₎⟆
style = 0
font_size = 12
ui_opacity = 255
anim_speed = 1
reduce_motion = 0
palette = orange

[colors]
C_Accent = 1 0.518 0.137 1
...
```

The preset list always starts with the built-in **orange** and **crimson**
themes; user presets follow them. Double-click a row or use **load**;
**overwrite** replaces the selected user preset, **create** saves a new one
under the typed name, and **delete** removes it. Built-in entries cannot be
overwritten or deleted. The colouring column lists individual colour slots
directly.

The public C++ API exposes the same files:

```cpp
char dir[MAX_PATH];
mb::config_dir(dir, sizeof(dir));
mb::config_save("legit");
mb::config_load("legit");
mb::config_delete("legit");

mb::preset_dir(dir, sizeof(dir));
mb::preset_save("minimal");
mb::preset_load("minimal");
mb::preset_delete("minimal");
```

---

## Architecture

```
include/milobot/milobot.hpp   public API: Settings, State, colour slots, cvars,
                              configs, presets, palettes
src/common.hpp                design grid, theme access, string helpers
src/anim.hpp                  Anim / Spring, frame-rate independent smoothing
src/theme.cpp                 orange / crimson palettes + colour metadata
src/config.cpp                settings, cvars, INI save/load, configs, presets,
                              display-name detection
src/fonts.cpp                 embedded Segoe UI + U+27C6 fallback loading
src/font_data.hpp             embedded Segoe UI (base64 chunks)
src/symbol_data.hpp           tiny DejaVu fallback subset for U+27C6
src/text.cpp                  measurement, clipping, ellipsis
src/widgets.cpp               animated widget toolkit + deferred popups
src/menu.cpp                  layout: header, tabs, sidebar, panels, pages,
                              settings, colour editor, preset/config lists
src/menu_data.cpp             declarative option tables for feature pages
src/overlays.cpp              watermark, notifications, keybind HUD
src/overlay.cpp               frame orchestration, input routing, toggle key
src/dx11.cpp / dx9.cpp / gl.cpp   present-chain hooks
src/install.cpp               mb::Install / mb::Uninstall
src/dllmain.cpp               injectable entry point + C exports
preview/main.cpp              standalone preview host
uikit/                        renderer-neutral feature model + auto layout
                              (includes bbotui adapter, example, tests)
test/                         head-less render harness (dev only)
tools/                        font embedder + reference diff tools
docs/                         rendered previews and comparisons
third_party/                  vendored Dear ImGui 1.91.5 + FreeType 2.13.3
assets/SegoeUI.ttf            source font for the embedded UI face
```

### Design grid

The reference screenshots were measured pixel by pixel; the numbers live in
`src/common.hpp` under `namespace design`:

```
window 840 x 560*      row 24        indent 10     checkbox 12
header 30              label 24      combo 20+4    slider 6
sub bar 21 + border    section 18+4  gutter 8      sidebar 100
container inset 8      box gap 8     keybind 52x18 panel padding 8 / 7

* default; the window size is a setting and is dragged by the corner grip.
```

The header and page body are two separate surfaces: the header is the full
width of the frame, and everything below it sits inside a content box inset by
8 px with its own background and 1 px border. The tab strip lives at the top
inside that box, which makes the selected tab read as continuous with the page
under it.

Everything is multiplied by `S(x)` which applies `ui_scale * dpi`.

### Font

The UI embeds **Segoe UI** as base64 in `src/font_data.hpp` and decodes it once
at startup. It is rasterised through FreeType in monochrome mode (hard 1-bit
glyphs) so the rendering is crisp and identical on every host.

`assets/SegoeUI.ttf` is the source face. Regenerate after swapping it:

```sh
python3 tools/embed_font.py assets/SegoeUI.ttf
```

`MILOBOT_FONT=<path to ttf>` overrides the embedded face at launch for testing.
The atlas is rasterised at the exact physical pixel size and thresholded to
1-bit opacity.

Segoe UI lacks U+27C6 (`⟆`) used by the default logo. A tiny subsetted DejaVu
Sans face in `src/symbol_data.hpp` is merged into the atlas for U+27C5/U+27C6
so the logo renders correctly instead of `?`.

### Sharp drawing

Naively drawing a 1 px border with `AddRect` antialiases it across 2–3 pixels.
Every rectangle goes through `fill_rect` / `frame_rect` / `hairline_v` /
`hairline_h` in `src/widgets.cpp`: coordinates are snapped to the pixel grid,
and a 1 px outline is produced by filling a border-coloured rounded rect and
punching the 1 px-smaller fill out of it. Straight edges land on whole pixels;
only short corner arcs are antialiased.

### Tree guides

A guide belongs to one block of children. `Ui::row_begin` runs at the top of
every row: it drops any deeper guide, starts this row's guide at the bottom of
its parent row, and draws a short horizontal tick from the line toward the
row's content.

### Sub-tab strip

Measured from the reference: a 2 px lighter bevel along the top of the strip, a
1 px rule near the bottom, and the active button inset 2 px from the top and
running to the strip's bottom edge so it reads as one piece with the container.
The rule is drawn first so the button covers it; a 2 px accent indicator sits
at the top of the active button.

### Column layout

Each column is a stack of independently bordered boxes, one per section,
separated by an 8 px gap. The stack scrolls as a whole.

### Popups

Dropdowns and the colour picker are drawn deferred, after every panel, into an
unclipped draw list so they can never be cut off by a panel clip rect. They
animate in/out on their own clock and take input priority because they are
submitted last.

---

## Performance

What matters for an injected overlay is the cost when you are *not* looking at
it:

* **Menu closed, no overlays** — the hooked `Present` checks one
  `GetAsyncKeyState` and returns. No ImGui frame, no draw list, no GPU work.
* **Menu open** — one fullscreen transparent ImGui window, roughly 250
  custom-drawn rows worst case (full colour list), about 2–3 k triangles and a
  single draw batch.
* **Off-screen rows are culled** before widget code runs.
* **Animations stop computing** once their value settles (`anim_to` returns
  immediately when `|target - cur| < 5e-4`).
* **No per-frame allocation** in the UI loop: widget state lives in a fixed
  4096-entry open-addressed table and strings use fixed `char` buffers.
* **Font atlas** is rasterised once at the physical DPI; font-size changes
  rebuild it on the render thread.

---

## Verifying the look

`test/` contains a head-less renderer that drives the real menu code with a
software rasteriser and dumps a raw RGBA frame, so layout can be diffed against
reference PNGs without a GPU or Windows host.

Comparison tools all take a raw frame plus a reference screenshot:

**`tools/overlay.py`** draws the reference into red and the build into green/blue.
Agreeing pixels are grey; red means the reference has something the build does
not; cyan means the build has something extra.

```sh
python3 tools/overlay.py --ref defaultVer.png --raw /tmp/mb_default.raw \
        --out /tmp/ov.png --scale 2 --gain 3.2
```

`--gain` amplifies dark tones; `--mode side` alternates reference/build columns.

**`tools/diff.py`** finds the window rect in the reference and reports row/column
tone profiles and text-ink runs:

```sh
python3 tools/diff.py --ref defaultVer.png --raw /tmp/mb_default.raw --all
```

**`tools/compare.py`** prints one row per UI element, reference left/build right.

### Reference images

`defaultVer.png` and `nestedVer.png` are compressed reference screenshots.
`full.png` is the lossless 2×2 reference grid of four 1:1 captures at 840×560:
origins `(13,17)`, `(883,11)`, `(18,598)` and `(892,593)`. Render the harness at
840×560 and a panel overlays pixel-for-pixel.

Do not derive the origin from `defaultVer.png` and reuse it with `full.png`:
`defaultVer.png` is ~0.73× of these captures. Let `tools/diff.py` or
`tools/overlay.py` find the origin.

### Building the harness

```sh
cmake -B build-dev -DMB_BUILD_HARNESS=ON -DCMAKE_CXX_COMPILER=$(which clang++)
cmake --build build-dev --target milobot_harness
./build-dev/milobot_harness --out frame.raw
./build-dev/milobot_harness --nested --out nested.raw
./build-dev/milobot_harness --tab 4 --out settings.raw
```

Harness flags: `--nested`, `--tab N`, `--sub N`, `--closed`, `--font N`,
`--size W H`, `--click X Y`, `--click2 X Y`, `--rclick X Y`, `--hover X Y`,
`--out PATH`, `--kb-test`, `--drag-wm`, `--drag-kb`, `--notify`.

`docs/preview-compare-default.png` and `docs/preview-compare-nested.png` stack
the reference directly above the harness output. `docs/compare-sheet.png` is the
element-by-element sheet.

---

## Notes and troubleshooting

* **Hooking `Present` on a throw-away swapchain patches the shared vtable**, so
  one install covers every swapchain the host creates.
* **`ResizeBuffers` / `Reset`** release and recreate the render target and ImGui
  device objects, so fullscreen toggles and resolution changes are safe.
* **State restoration** — the original render target, viewport and pipeline
  state are restored after the overlay draws.
* **`WndProc`** is chained with `SetWindowLongPtrW`; the game sees the message
  first unless the menu is open and `block game input` is on.
* **Process exit** never calls `Uninstall()` from detach because the renderer
  may already be gone; an explicit `FreeLibrary` / `milobot_uninstall()` does.
* **Menu does not appear** — make sure the host creates a D3D11/D3D9/OpenGL
  swap chain after install; the hook only draws on a supported present path.
* **Keybind not firing** — keybinds are resolved in `menu_tick()` every frame
  even while the menu is closed; check the key is bound (chip shows the key,
  not `...`) and the toggle mode is what you expect.
* **Config/preset not saving** — the process needs write access to
  `%APPDATA%\milobot`; if that fails the UI falls back to a temp directory.

## Third-party

* Dear ImGui 1.91.5 — MIT (`third_party/imgui`)
* FreeType 2.13.3 — FreeType License / GPLv2 (`third_party/freetype`)
* DejaVu Sans subset for U+27C6 — Bitstream Vera / DejaVu license
* Segoe UI is a Microsoft font; it is embedded in `assets/SegoeUI.ttf` /
  `src/font_data.hpp` for UI rendering.
