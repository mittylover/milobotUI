// milobot :: theme slots and built-in palettes
#include "common.hpp"

namespace mb {

#define MB_COLORS(X)                                                                             \
    /*  id                    display name                  group            orange r,g,b,a                 crimson r,g,b,a */ \
    X(C_WindowBg,            "Window background",        "Window",  0.067f,0.075f,0.078f,1.00f,   0.031f,0.031f,0.035f,1.00f) \
    X(C_WindowBorder,        "Window border",            "Window",      0.125f,0.125f,0.129f,1.00f,   0.067f,0.067f,0.071f,1.00f) \
    X(C_WindowShadow,        "Window drop shadow",       "Window",      0.000f,0.000f,0.000f,0.55f,   0.000f,0.000f,0.000f,0.55f) \
    X(C_ContainerBg,         "Content background",       "Window",      0.051f,0.051f,0.051f,1.00f,   0.024f,0.024f,0.024f,1.00f) \
    X(C_ContainerBorder,     "Content border",           "Window",      0.125f,0.125f,0.129f,1.00f,   0.067f,0.067f,0.071f,1.00f) \
    X(C_BarBg,               "Tab bar background",       "Tab bar",     0.075f,0.075f,0.078f,1.00f,   0.039f,0.039f,0.039f,1.00f) \
    X(C_BarShadow,           "Tab bar shadow",           "Tab bar",     0.051f,0.051f,0.051f,1.00f,   0.024f,0.024f,0.024f,1.00f) \
    X(C_PanelBg,             "Panel background",         "Panel",       0.067f,0.067f,0.071f,1.00f,   0.031f,0.031f,0.031f,1.00f) \
    X(C_PanelBorder,         "Panel border",             "Panel",  0.125f,0.125f,0.129f,1.00f,   0.067f,0.067f,0.071f,1.00f) \
    X(C_SectionBg,           "Section background",       "Section",     0.086f,0.086f,0.090f,1.00f,   0.039f,0.039f,0.043f,1.00f) \
    X(C_SectionLine,         "Section underline",        "Section",     0.247f,0.247f,0.251f,1.00f,   0.200f,0.200f,0.200f,1.00f) \
    X(C_SectionText,         "Section title",            "Section",     0.569f,0.569f,0.569f,1.00f,   0.455f,0.455f,0.455f,1.00f) \
    X(C_Border,              "Widget border",            "Widgets",  0.125f,0.125f,0.129f,1.00f,   0.086f,0.086f,0.090f,1.00f) \
    X(C_BorderLight,         "Widget border (light)",    "Widgets",     0.165f,0.165f,0.169f,1.00f,   0.125f,0.125f,0.125f,1.00f) \
    X(C_Shadow,              "Widget shadow",            "Widgets",     0.020f,0.020f,0.024f,1.00f,   0.012f,0.012f,0.012f,1.00f) \
    X(C_ItemBg,              "Row background",           "Widgets",     0.067f,0.067f,0.071f,1.00f,   0.031f,0.031f,0.031f,1.00f) \
    X(C_ItemBgHover,         "Row background (hover)",   "Widgets",     0.086f,0.086f,0.090f,1.00f,   0.051f,0.051f,0.051f,1.00f) \
    X(C_ItemBgActive,        "Row background (active)",  "Widgets",     0.106f,0.106f,0.106f,1.00f,   0.067f,0.067f,0.067f,1.00f) \
    X(C_Accent,              "Accent",                   "Accent",      1.000f,0.518f,0.137f,1.00f,   1.000f,0.137f,0.298f,1.00f) \
    X(C_AccentHover,         "Accent (hover)",           "Accent",      1.000f,0.627f,0.302f,1.00f,   1.000f,0.314f,0.459f,1.00f) \
    X(C_AccentDim,           "Accent (dim)",             "Accent",      0.710f,0.380f,0.122f,1.00f,   0.533f,0.102f,0.184f,1.00f) \
    X(C_Text,                "Text",                     "Text",        0.796f,0.796f,0.796f,1.00f,   0.722f,0.722f,0.722f,1.00f) \
    X(C_TextBright,          "Text (bright)",            "Text",        0.925f,0.925f,0.925f,1.00f,   0.878f,0.878f,0.878f,1.00f) \
    X(C_TextDim,             "Text (dim)",               "Text",        0.569f,0.569f,0.569f,1.00f,   0.498f,0.498f,0.498f,1.00f) \
    X(C_TextMuted,           "Text (muted)",             "Text",        0.435f,0.435f,0.435f,1.00f,   0.373f,0.373f,0.373f,1.00f) \
    X(C_TextDisabled,        "Text (disabled)",          "Text",        0.290f,0.290f,0.290f,1.00f,   0.227f,0.227f,0.227f,1.00f) \
    X(C_TabText,             "Tab text",                 "Top tabs",    0.569f,0.569f,0.569f,1.00f,   0.498f,0.498f,0.498f,1.00f) \
    X(C_TabTextHover,        "Tab text (hover)",         "Top tabs",    0.722f,0.722f,0.722f,1.00f,   0.667f,0.667f,0.667f,1.00f) \
    X(C_TabTextActive,       "Tab text (active)",        "Top tabs",  1.000f,0.682f,0.424f,1.00f,   1.000f,0.424f,0.522f,1.00f) \
    X(C_TabIndicator,        "Tab indicator",            "Top tabs",    1.000f,0.518f,0.137f,1.00f,   1.000f,0.137f,0.298f,1.00f) \
    X(C_TabBgActive,         "Tab background (active)",  "Top tabs",  0.051f,0.051f,0.051f,1.00f,   0.024f,0.024f,0.024f,1.00f) \
    X(C_SubTabBarBg,         "Sub-tab bar",              "Sub tabs",    0.075f,0.075f,0.078f,1.00f,   0.039f,0.039f,0.039f,1.00f) \
    X(C_SubTabBgActive,      "Sub-tab background",       "Sub tabs",    0.051f,0.051f,0.051f,1.00f,   0.024f,0.024f,0.024f,1.00f) \
    X(C_SubTabText,          "Sub-tab text",             "Sub tabs",    0.569f,0.569f,0.569f,1.00f,   0.498f,0.498f,0.498f,1.00f) \
    X(C_SubTabTextActive,    "Sub-tab text (active)",    "Sub tabs",  1.000f,0.682f,0.424f,1.00f,   1.000f,0.424f,0.522f,1.00f) \
    X(C_SubTabIndicator,     "Sub-tab indicator",        "Sub tabs",    1.000f,0.518f,0.137f,1.00f,   1.000f,0.137f,0.298f,1.00f) \
    X(C_CheckboxBg,          "Checkbox background",      "Checkbox",  0.106f,0.106f,0.106f,1.00f,   0.063f,0.063f,0.063f,1.00f) \
    X(C_CheckboxBgHover,     "Checkbox background hover","Checkbox",  0.125f,0.125f,0.125f,1.00f,   0.086f,0.086f,0.086f,1.00f) \
    X(C_CheckboxBorder,      "Checkbox border",          "Checkbox",  0.125f,0.125f,0.129f,1.00f,   0.075f,0.075f,0.079f,1.00f) \
    X(C_CheckboxBorderOn,    "Checkbox border (checked)", "Checkbox",  0.282f,0.282f,0.282f,1.00f,   0.196f,0.196f,0.196f,1.00f) \
    X(C_CheckboxMark,        "Checkbox tick",            "Checkbox",    1.000f,0.518f,0.137f,1.00f,   1.000f,0.137f,0.298f,1.00f) \
    X(C_SliderTrack,         "Slider track",             "Slider",  0.106f,0.106f,0.106f,1.00f,   0.063f,0.063f,0.063f,1.00f) \
    X(C_SliderFill,          "Slider fill",              "Slider",      1.000f,0.518f,0.137f,1.00f,   1.000f,0.137f,0.298f,1.00f) \
    X(C_SliderFillHover,     "Slider fill (hover)",      "Slider",      1.000f,0.627f,0.302f,1.00f,   1.000f,0.314f,0.459f,1.00f) \
    X(C_SliderKnob,          "Slider knob",              "Slider",      1.000f,1.000f,1.000f,1.00f,   1.000f,1.000f,1.000f,1.00f) \
    X(C_ComboBg,             "Combo background",         "Combobox",    0.106f,0.106f,0.106f,1.00f,   0.063f,0.063f,0.063f,1.00f) \
    X(C_ComboBgHover,        "Combo background (hover)", "Combobox",    0.125f,0.125f,0.125f,1.00f,   0.086f,0.086f,0.086f,1.00f) \
    X(C_ComboBorder,         "Combo border",             "Combobox",  0.125f,0.125f,0.129f,1.00f,   0.086f,0.086f,0.090f,1.00f) \
    X(C_ComboArrow,          "Combo arrow",              "Combobox",    0.780f,0.780f,0.780f,1.00f,   0.702f,0.702f,0.702f,1.00f) \
    X(C_ComboText,           "Combo text",               "Combobox",    0.780f,0.780f,0.780f,1.00f,   0.722f,0.722f,0.722f,1.00f) \
    X(C_PopupBg,             "Popup background",         "Popup",       0.078f,0.078f,0.082f,1.00f,   0.043f,0.043f,0.043f,1.00f) \
    X(C_PopupBorder,         "Popup border",             "Popup",  0.125f,0.125f,0.129f,1.00f,   0.086f,0.086f,0.090f,1.00f) \
    X(C_PopupItemBg,         "Popup item background",    "Popup",       0.000f,0.000f,0.000f,0.00f,   0.000f,0.000f,0.000f,0.00f) \
    X(C_PopupItemBgHover,    "Popup item hover",         "Popup",       0.122f,0.122f,0.125f,1.00f,   0.086f,0.086f,0.086f,1.00f) \
    X(C_PopupText,           "Popup text",               "Popup",       0.627f,0.627f,0.627f,1.00f,   0.565f,0.565f,0.565f,1.00f) \
    X(C_PopupTextHover,      "Popup text (hover)",       "Popup",       0.910f,0.910f,0.910f,1.00f,   0.878f,0.878f,0.878f,1.00f) \
    X(C_SidebarBg,           "Sidebar background",       "Sidebar",     0.067f,0.075f,0.078f,1.00f,   0.027f,0.027f,0.031f,1.00f) \
    X(C_SidebarGroupText,    "Sidebar group text",       "Sidebar",     0.506f,0.506f,0.506f,1.00f,   0.506f,0.506f,0.506f,1.00f) \
    X(C_SidebarItemText,     "Sidebar item text",        "Sidebar",     0.569f,0.569f,0.569f,1.00f,   0.498f,0.498f,0.498f,1.00f) \
    X(C_SidebarItemHover,    "Sidebar item hover",       "Sidebar",     0.086f,0.086f,0.090f,1.00f,   0.051f,0.051f,0.051f,1.00f) \
    X(C_SidebarSelBg,        "Sidebar selection bg",     "Sidebar",  1.000f,0.518f,0.137f,0.16f,   1.000f,0.137f,0.298f,0.16f) \
    X(C_SidebarSelBorder,    "Sidebar selection border", "Sidebar",  1.000f,0.518f,0.137f,0.44f,   1.000f,0.137f,0.298f,0.44f) \
    X(C_SidebarSelText,      "Sidebar selection text",   "Sidebar",     0.910f,0.910f,0.910f,1.00f,   0.878f,0.878f,0.878f,1.00f) \
    X(C_SidebarGuide,        "Sidebar tree guide",       "Sidebar",     0.192f,0.153f,0.114f,1.00f,   0.190f,0.090f,0.110f,1.00f) \
    X(C_KeybindBg,           "Keybind background",       "Keybind",  0.106f,0.106f,0.106f,1.00f,   0.063f,0.063f,0.063f,1.00f) \
    X(C_KeybindBgActive,     "Keybind bg (listening)",   "Keybind",     0.137f,0.137f,0.141f,1.00f,   0.086f,0.086f,0.086f,1.00f) \
    X(C_KeybindBorder,       "Keybind border",           "Keybind",  0.125f,0.125f,0.129f,1.00f,   0.086f,0.086f,0.090f,1.00f) \
    X(C_KeybindText,         "Keybind text",             "Keybind",     0.569f,0.569f,0.569f,1.00f,   0.498f,0.498f,0.498f,1.00f) \
    X(C_KeybindTextActive,   "Keybind text (listening)", "Keybind",     1.000f,0.518f,0.137f,1.00f,   1.000f,0.137f,0.298f,1.00f) \
    X(C_SearchBg,            "Search background",        "Search",      0.059f,0.059f,0.063f,1.00f,   0.024f,0.024f,0.024f,1.00f) \
    X(C_SearchBorder,        "Search border",            "Search",  0.125f,0.125f,0.129f,1.00f,   0.075f,0.075f,0.075f,1.00f) \
    X(C_SearchText,          "Search text",              "Search",      0.796f,0.796f,0.796f,1.00f,   0.722f,0.722f,0.722f,1.00f) \
    X(C_SearchPlaceholder,   "Search placeholder",       "Search",      0.569f,0.569f,0.569f,1.00f,   0.498f,0.498f,0.498f,1.00f) \
    X(C_InputBg,             "Text input background",    "Text input",  0.106f,0.106f,0.106f,1.00f,   0.063f,0.063f,0.063f,1.00f) \
    X(C_InputBorder,         "Text input border",        "Text input",  0.114f,0.114f,0.114f,1.00f,   0.086f,0.086f,0.086f,1.00f) \
    X(C_InputBorderFocus,    "Text input border (focus)","Text input",  1.000f,0.537f,0.137f,1.00f,   1.000f,0.141f,0.302f,1.00f) \
    X(C_InputText,           "Text input text",          "Text input",  0.784f,0.784f,0.784f,1.00f,   0.722f,0.722f,0.722f,1.00f) \
    X(C_InputCaret,          "Text input caret",         "Text input",  1.000f,0.537f,0.137f,1.00f,   1.000f,0.141f,0.302f,1.00f) \
    X(C_ToggleOffBg,         "Toggle off",               "Toggle",  0.106f,0.106f,0.106f,1.00f,   0.063f,0.063f,0.063f,1.00f) \
    X(C_ToggleOnBg,          "Toggle on",                "Toggle",      1.000f,0.537f,0.137f,1.00f,   1.000f,0.141f,0.302f,1.00f) \
    X(C_ToggleKnob,          "Toggle knob",              "Toggle",      0.816f,0.816f,0.816f,1.00f,   0.753f,0.753f,0.753f,1.00f) \
    X(C_ToggleBorder,        "Toggle border",            "Toggle",      0.165f,0.165f,0.169f,1.00f,   0.125f,0.125f,0.125f,1.00f) \
    X(C_OverlayBg,           "Overlay background",       "Overlays",    0.039f,0.039f,0.039f,0.85f,   0.024f,0.024f,0.024f,0.85f) \
    X(C_OverlayBorder,       "Overlay border",           "Overlays",  0.106f,0.106f,0.110f,1.00f,   0.075f,0.075f,0.075f,1.00f) \
    X(C_OverlayText,         "Overlay text",             "Overlays",    0.784f,0.784f,0.784f,1.00f,   0.722f,0.722f,0.722f,1.00f) \
    X(C_OverlayAccent,       "Overlay accent",           "Overlays",    1.000f,0.537f,0.137f,1.00f,   1.000f,0.141f,0.302f,1.00f) \
    X(C_ButtonBg,            "Button background",        "Button",      0.106f,0.106f,0.106f,1.00f,   0.063f,0.063f,0.063f,1.00f) \
    X(C_ButtonBgHover,       "Button background (hover)", "Button",     0.137f,0.137f,0.141f,1.00f,   0.102f,0.102f,0.102f,1.00f) \
    X(C_ButtonBorder,        "Button border",            "Button",  0.137f,0.137f,0.141f,1.00f,   0.102f,0.102f,0.102f,1.00f) \
    X(C_ButtonText,          "Button text",              "Button",      0.722f,0.722f,0.722f,1.00f,   0.659f,0.659f,0.659f,1.00f) \
    X(C_ScrollbarTrack,      "Scrollbar track",          "Scrollbar",   0.051f,0.051f,0.051f,1.00f,   0.024f,0.024f,0.024f,1.00f) \
    X(C_ScrollbarThumb,      "Scrollbar thumb",          "Scrollbar",  0.137f,0.137f,0.141f,1.00f,   0.102f,0.102f,0.102f,1.00f) \

namespace {
struct Entry { const char* name; const char* group; Color orange; Color crimson; };
const Entry kTable[C_COUNT] = {
#define X(id, name, group, r, g, b, a, r2, g2, b2, a2) { name, group, { r, g, b, a }, { r2, g2, b2, a2 } },
    MB_COLORS(X)
#undef X
};
const char* const kNames[C_COUNT] = {
#define X(id, name, group, r, g, b, a, r2, g2, b2, a2) name,
    MB_COLORS(X)
#undef X
};
const char* const kGroups[C_COUNT] = {
#define X(id, name, group, r, g, b, a, r2, g2, b2, a2) group,
    MB_COLORS(X)
#undef X
};
const char* const kKeys[C_COUNT] = {
#define X(id, name, group, r, g, b, a, r2, g2, b2, a2) #id,
    MB_COLORS(X)
#undef X
};
} // namespace

ColorInfo color_info(int id) {
    if (id < 0 || id >= C_COUNT) return ColorInfo{ "unknown", "Misc" };
    return ColorInfo{ kNames[id], kGroups[id] };
}

const char* color_key(int id) {
    return (id >= 0 && id < C_COUNT) ? kKeys[id] : "";
}

int color_from_key(const char* key) {
    if (!key) return -1;
    for (int i = 0; i < C_COUNT; ++i)
        if (str_ieq(key, kKeys[i])) return i;
    return -1;
}

void colors_orange(Color* dst) {
    for (int i = 0; i < C_COUNT; ++i) dst[i] = kTable[i].orange;
}
void colors_crimson(Color* dst) {
    for (int i = 0; i < C_COUNT; ++i) dst[i] = kTable[i].crimson;
}

void palette_default_orange() {
    Settings& s = settings();
    colors_orange(s.colors);
    str_copy(s.palette, kMaxConfigName, "orange");
}

void palette_default_crimson() {
    Settings& s = settings();
    colors_crimson(s.colors);
    str_copy(s.palette, kMaxConfigName, "crimson");
}

void palette_apply(const char* name) {
    if (!name) return;
    if (str_ieq(name, "crimson") || str_ieq(name, "alt") || str_ieq(name, "crimson dark"))
        palette_default_crimson();
    else
        palette_default_orange();
}

} // namespace mb
