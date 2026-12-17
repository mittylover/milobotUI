// milobot :: internal shared header
#pragma once

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdarg>
#include <cmath>

#include "imgui.h"
#include "anim.hpp"
#include "milobot/milobot.hpp"

namespace mb {

// Portable replacements for the MSVC "secure" CRT helpers so the project also
// builds with MinGW-w64.
inline int mb_snprintf(char* buf, size_t n, const char* fmt, ...) {
    if (!n) return -1;
    va_list ap;
    va_start(ap, fmt);
    int r = _vsnprintf(buf, n, fmt, ap);
    va_end(ap);
    buf[n - 1] = 0;
    return r;
}
inline bool mb_fopen(FILE** out, const char* path, const char* mode) {
    *out = fopen(path, mode);
    return *out != nullptr;
}

State& state_mut();

// ---------------------------------------------------------------------------
//  Design grid. These are the numbers the reference mock-ups were measured at
//  (1x). Everything is multiplied by the runtime scale factor.
// ---------------------------------------------------------------------------
namespace design {
inline constexpr float kWindowMinW   = 560.f;
inline constexpr float kWindowMinH   = 360.f;

// The reference screenshots are 840x560 at 1:1, so every number below is a
// measurement taken straight off them, in pixels.
inline constexpr float kWindowPad    = 8.f;      // content box inset from the frame
inline constexpr float kWindowPadX   = 8.f;
inline constexpr float kWindowPadY   = 0.f;
inline constexpr float kWindowPadB   = 8.f;
inline constexpr float kContainerPad = 8.f;      // panel inset inside the content box
inline constexpr float kHeaderH      = 30.f;
inline constexpr float kHeaderPadX   = 7.f;      // brand text origin
inline constexpr float kSearchW      = 216.f;
inline constexpr float kSearchH      = 20.f;
inline constexpr float kSubBarH      = 21.f;     // sub-tab strip band
inline constexpr float kBarShadowH   = 0.f;
inline constexpr float kGutter       = 8.f;
inline constexpr float kPanelPadX    = 8.f;
inline constexpr float kPanelPadY    = 0.f;
inline constexpr float kPanelPadB    = 7.f;
inline constexpr float kGripSize     = 14.f;
inline constexpr float kBoxGap       = 8.f;      // gap between stacked group boxes
inline constexpr float kRowH         = 24.f;     // every row sits on a 24px pitch
inline constexpr float kIndent       = 10.f;     // nesting step for label rows
inline constexpr float kBoxStep      = 10.f;     // nesting step for checkbox boxes
inline constexpr float kRowInset     = 18.f;     // level-0 label / combo / slider inset
inline constexpr float kBoxInset     = 2.f;      // level-0 checkbox inset
inline constexpr float kCheckSize    = 12.f;
inline constexpr float kSidebarW     = 100.f;
inline constexpr float kSidebarRow   = 22.f;
inline constexpr float kSectionH     = 18.f;
inline constexpr float kSectionGap   = 4.f;      // gap below a section band
inline constexpr float kLabelH       = 24.f;
inline constexpr float kValueH       = 24.f;
inline constexpr float kFontSize     = 12.f;
inline constexpr float kSliderH      = 6.f;
inline constexpr float kComboH       = 20.f;
inline constexpr float kComboGap     = 4.f;
inline constexpr float kRadius       = 4.f;
inline constexpr float kContainerRadius = 3.f;
inline constexpr float kKeybindW     = 52.f;
inline constexpr float kKeybindH     = 18.f;
inline constexpr float kToggleW      = 20.f;
inline constexpr float kToggleH      = 10.f;
inline constexpr float kScrollbarW   = 3.f;
inline constexpr float kSubTabH      = 18.f;
inline constexpr float kTopTabH      = 23.f;
inline constexpr float kTopTabPadX   = 8.5f;
inline constexpr float kTopTabGap    = 3.f;
inline constexpr int   kMaxDepth     = 6;
} // namespace design

// ---------------------------------------------------------------------------
//  Theme access
// ---------------------------------------------------------------------------
inline ImVec4  color4(int id) {
    const Color& c = settings().colors[id];
    return ImVec4(c.r, c.g, c.b, c.a);
}
inline ImU32 col(int id, float alpha_mul = 1.f) {
    const Color& c = settings().colors[id];
    return col_u32(c.r, c.g, c.b, c.a * alpha_mul);
}
inline ImU32 colu(Color c, float alpha_mul = 1.f) {
    return col_u32(c.r, c.g, c.b, c.a * alpha_mul);
}
// Mix two slots (t = 0 -> a, 1 -> b)
inline ImU32 colmix(int a, int b, float t, float alpha_mul = 1.f) {
    const Color& x = settings().colors[a];
    const Color& y = settings().colors[b];
    return col_u32(lerp(x.r, y.r, t), lerp(x.g, y.g, t), lerp(x.b, y.b, t),
                   lerp(x.a, y.a, t) * alpha_mul);
}
inline ImU32 with_alpha(ImU32 u, float mul) {
    unsigned int a = (u >> IM_COL32_A_SHIFT) & 0xFF;
    a = (unsigned int)(a * clampf(mul, 0.f, 1.f));
    return (u & ~IM_COL32_A_MASK) | (a << IM_COL32_A_SHIFT);
}
inline float maxf(float a, float b) { return a > b ? a : b; }
inline float minf(float a, float b) { return a < b ? a : b; }

// Current scale factor (ui_scale * dpi scale), cached once per frame.
float ui_scale();
inline float S(float v) { return v * ui_scale(); }
void  ui_set_dpi_scale(float s);

void colors_orange(Color* dst);
void colors_crimson(Color* dst);
void palette_default_orange();
void palette_default_crimson();

// Stable identifiers used by the INI serialiser.
const char* color_key(int id);
int         color_from_key(const char* key);

// ---------------------------------------------------------------------------
//  Tiny string helpers (avoid the CRT "secure" variants for portability)
// ---------------------------------------------------------------------------
inline void str_copy(char* dst, size_t n, const char* src) {
    if (!n) return;
    if (!src) { dst[0] = 0; return; }
    size_t i = 0;
    for (; i + 1 < n && src[i]; ++i) dst[i] = src[i];
    dst[i] = 0;
}
inline bool str_ieq(const char* a, const char* b) {
    if (!a || !b) return a == b;
    for (; *a && *b; ++a, ++b) {
        char ca = *a, cb = *b;
        if (ca >= 'A' && ca <= 'Z') ca += 32;
        if (cb >= 'A' && cb <= 'Z') cb += 32;
        if (ca != cb) return false;
    }
    return *a == *b;
}
inline bool str_istarts(const char* s, const char* prefix) {
    if (!s || !prefix) return false;
    for (; *prefix; ++s, ++prefix) {
        char ca = *s, cb = *prefix;
        if (ca >= 'A' && ca <= 'Z') ca += 32;
        if (cb >= 'A' && cb <= 'Z') cb += 32;
        if (ca != cb) return false;
        if (!*s) return false;
    }
    return true;
}
// Case-insensitive substring search; returns nullptr when absent.
const char* str_ifind(const char* hay, const char* needle);

// ---------------------------------------------------------------------------
//  Fonts
// ---------------------------------------------------------------------------
bool  font_init();
ImFont* font_regular();
ImFont* font_small();
void  font_shutdown();
void  font_crisp();   // threshold the atlas to 1-bit opacity (call once, after it is built)
void  font_set_dpi(float dpi_scale);
float font_target_px();
float ui_dpi_scale();
int   font_face_count();
const char* font_face_name(int i);

// ---------------------------------------------------------------------------
//  Text helpers (no allocation in the frame loop)
// ---------------------------------------------------------------------------
void text_clipped(ImDrawList* dl, ImVec2 pos, ImU32 c, const char* begin, const char* end, float wrap);
float text_width(const char* s);
float text_width_n(const char* s, size_t n);

enum TextAlign { TA_Left = 0, TA_Center, TA_Right };
void draw_text_aligned(ImDrawList* dl, ImVec2 pos, float box_w, const char* s, ImU32 c, TextAlign align);

// Truncates `s` with an ellipsis into `out` so that it fits `max_w`.
void ellipsize(char* out, size_t out_n, const char* s, float max_w);

// ---------------------------------------------------------------------------
//  Config
// ---------------------------------------------------------------------------
void config_init_paths();
bool config_exists(const char* name);

// cvars
float var_lo(int id);
float var_hi(int id);
int*  var_key_slot(int id);   // stable int storage for Int/Key cvars
int*  var_int_slot(int id);   // same storage, general name

} // namespace mb
