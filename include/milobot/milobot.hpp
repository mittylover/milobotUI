// -----------------------------------------------------------------------------
//  milobot :: in-process overlay UI
// -----------------------------------------------------------------------------
//  A self-contained, injectable game overlay menu that renders on top of the
//  host process through its present chain (D3D11 / D3D9 / OpenGL).
//
//  Design goals
//    * pixel-faithful to the reference mock-ups (dark flat theme, 11px UI font,
//      tree-guided option list, horizontal or nested tab navigation)
//    * every colour is a runtime-editable slot (C_* enum below)
//    * every widget animates (check marks, slider fills, combo popups, tab
//      indicators, sidebar selection, menu open/close, toggles, text focus)
//    * effectively free when closed: the renderer is skipped entirely, leaving
//      only a vtable trampoline on Present
//
//  Usage (see src/dllmain.cpp)
//      mb::Install();     // hook the present chain, from a worker thread
//      ...
//      mb::Uninstall();
//
//  Everything is configured from the in-menu "settings" tab; settings are
//  persisted as plain-text INI files under %APPDATA%/milobot/configs.
// -----------------------------------------------------------------------------
#pragma once

#ifndef MILOBOT_VERSION_MAJOR
#define MILOBOT_VERSION_MAJOR 1
#define MILOBOT_VERSION_MINOR 0
#define MILOBOT_VERSION_PATCH 0
#endif

#include <cstdint>
#include <cstddef>

#if defined(_WIN32)
#  define MB_EXPORT extern "C" __declspec(dllexport)
#else
#  define MB_EXPORT extern "C"
#endif

namespace mb {

inline constexpr int kMaxConfigs      = 48;
inline constexpr int kMaxConfigName   = 48;
inline constexpr int kMaxTextLen      = 64;
inline constexpr int kMaxNameLen      = 64;

// -----------------------------------------------------------------------------
//  Colour slots.  Every visual element reads one of these; the settings tab
//  exposes all of them through the "ui colouring" page.
// -----------------------------------------------------------------------------
enum ColorId : int {
    C_WindowBg, C_WindowBorder, C_WindowShadow,
    C_ContainerBg, C_ContainerBorder,
    C_BarBg, C_BarShadow,
    C_PanelBg, C_PanelBorder,
    C_SectionBg, C_SectionLine, C_SectionText,

    C_Border, C_BorderLight, C_Shadow,
    C_ItemBg, C_ItemBgHover, C_ItemBgActive,

    C_Accent, C_AccentHover, C_AccentDim,
    C_Text, C_TextBright, C_TextDim, C_TextMuted, C_TextDisabled,

    C_TabText, C_TabTextHover, C_TabTextActive, C_TabIndicator, C_TabBgActive,
    C_SubTabBarBg, C_SubTabBgActive, C_SubTabText, C_SubTabTextActive, C_SubTabIndicator,

    C_CheckboxBg, C_CheckboxBgHover, C_CheckboxBorder, C_CheckboxBorderOn, C_CheckboxMark,
    C_SliderTrack, C_SliderFill, C_SliderFillHover, C_SliderKnob,
    C_ComboBg, C_ComboBgHover, C_ComboBorder, C_ComboArrow, C_ComboText,

    C_PopupBg, C_PopupBorder, C_PopupItemBg, C_PopupItemBgHover, C_PopupText, C_PopupTextHover,

    C_SidebarBg, C_SidebarGroupText, C_SidebarItemText, C_SidebarItemHover,
    C_SidebarSelBg, C_SidebarSelBorder, C_SidebarSelText, C_SidebarGuide,

    C_KeybindBg, C_KeybindBgActive, C_KeybindBorder, C_KeybindText, C_KeybindTextActive,

    C_SearchBg, C_SearchBorder, C_SearchText, C_SearchPlaceholder,

    C_InputBg, C_InputBorder, C_InputBorderFocus, C_InputText, C_InputCaret,

    C_ToggleOffBg, C_ToggleOnBg, C_ToggleKnob, C_ToggleBorder,

    C_OverlayBg, C_OverlayBorder, C_OverlayText, C_OverlayAccent,

    C_ButtonBg, C_ButtonBgHover, C_ButtonBorder, C_ButtonText,
    C_ScrollbarTrack, C_ScrollbarThumb,

    C_COUNT
};

struct Color { float r, g, b, a; };

// Friendly metadata for the colour editor (defined in theme.cpp).
struct ColorInfo { const char* name; const char* group; };
ColorInfo color_info(int id);

// -----------------------------------------------------------------------------
//  UI style / layout constants that are user visible
// -----------------------------------------------------------------------------
enum UiStyle : int {
    Style_Default = 0,   // horizontal sub-tab strip under the top tab bar
    Style_Nested  = 1,   // vertical, tree-guided sidebar (reference: nestedVer)
};

enum WatermarkCorner : int {
    WM_TopLeft = 0, WM_TopRight, WM_BottomLeft, WM_BottomRight,
};

// How a checkbox reacts. Right-clicking one opens this list.
enum ToggleMode : int {
    TM_Toggle    = 0,   // click flips the stored value
    TM_Hold      = 1,   // active while the bound key is held
    TM_AlwaysOn  = 2,
    TM_OffHold   = 3,   // on until the bound key is pressed down
    TM_COUNT     = 4,
};

// -----------------------------------------------------------------------------
//  Persistent settings.  Serialised to INI; also editable live from the
//  settings tab.
// -----------------------------------------------------------------------------
struct Settings {
    char ui_name[kMaxNameLen];      // brand text in the header      ("milobot")
    char logo[kMaxTextLen];         // decorative prefix, default "₍^. .^₎⟆"
    char game_name[kMaxTextLen];    // small text next to it         (auto filled)
    int  style;                     // UiStyle
    int  toggle_key;                // virtual key code (VK_INSERT default)
    bool watermark;
    bool keybind_list;
    bool config_autoload;
    char autoload_config[kMaxConfigName];
    int  watermark_corner;
    float menu_w, menu_h;           // logical menu size in design px (dragged)
    float font_size;                // UI font size in design px
    int  ui_opacity;                // 0..255, whole-menu alpha
    float anim_speed;               // multiplier on animation rates
    bool block_input;               // swallow game input while open
    bool draw_cursor;
    bool reduce_motion;             // accessibility: snap animations
    float menu_x, menu_y;           // -1 => centred on first open
    float watermark_x, watermark_y; // -1 => corner anchor
    float keybind_x, keybind_y;     // -1 => top-right anchor
    char palette[kMaxConfigName];

    Color colors[C_COUNT];
};

// -----------------------------------------------------------------------------
//  Runtime state (read-only for consumers)
// -----------------------------------------------------------------------------
struct State {
    bool installed;
    bool menu_open;
    float menu_anim;        // 0..1 open progress
    int   width, height;    // swapchain dimensions
    int   tab;              // active top-level tab
    int   sub;              // active sub tab
};

// -----------------------------------------------------------------------------
//  Public API
// -----------------------------------------------------------------------------
Settings& settings();                 // live settings, safe to tweak from any thread
const State& state();

// Hooks the present chain and spins up the overlay. Idempotent. Must be called
// from a worker thread (never from DllMain).
bool Install();
// Removes hooks and releases all graphics resources.
void Uninstall();

// Built-in palettes. `palette_apply` copies colours + leaves layout untouched.
void palette_apply(const char* name);

// Configuration files live in %APPDATA%/milobot/configs.
void config_dir(char* out, size_t n);
int  config_list(char names[][kMaxConfigName], int max);   // returns count
bool config_save(const char* name);
bool config_load(const char* name);
bool config_delete(const char* name);
void config_autoload();               // loads settings().autoload_config if enabled

// UI presets (appearance-only snapshots) live in %APPDATA%/milobot/presets.
void preset_dir(char* out, size_t n);
int  preset_list(char names[][kMaxConfigName], int max);
bool preset_save(const char* name);
bool preset_load(const char* name);
bool preset_delete(const char* name);

// Font handling: the UI ships with an embedded font so it renders identically
// everywhere, and can optionally use a system font instead.
enum FontSource : int { Font_Builtin = 0, Font_System = 1 };
void  font_pick(int source, const char* face);   // face: "" = first available
int   font_source();
const char* font_loaded_name();                  // human readable, for the UI
bool  font_needs_rebuild();                      // atlas must be regenerated
void  font_rebuild_begin();                      // clear + re-add at the new size

// Game name detection (display name of the host process), used for the small
// text next to the watermark/header brand.
void game_name(char* out, size_t n);

// Renders one frame into the current back buffer. Called by the hooks.
void frame();

// Clean UI mode exposes only the settings tab (theme / ui settings and
// settings) and hides the built-in feature tabs, sidebar groups and search.
// Settings is always present in both modes. The clean build defaults to true.
bool clean_ui();
void set_clean_ui(bool enabled);

// -----------------------------------------------------------------------------
//  Option variables ("cvars")
//  Menu rows bind to a cvar by name; values persist with the config file.
// -----------------------------------------------------------------------------
enum class VarType : int { Bool, Int, Float, Text, Key };

int          var_find(const char* name);                  // -1 when unknown
int          var_declare(const char* name, VarType t, float def, float lo = 0.f, float hi = 1.f);
int          var_mode(int id);                    // ToggleMode
void         var_mode_set(int id, int mode);
int*         var_mode_slot(int id);
VarType      var_type(int id);
const char*  var_name(int id);

bool  var_bool(int id);   int   var_int(int id);   float var_float(int id);
const char* var_text(int id);
void  var_set_bool(int id, bool v);
void  var_set_int(int id, int v);
void  var_set_float(int id, float v);
void  var_set_text(int id, const char* v);
int   var_count();

} // namespace mb
