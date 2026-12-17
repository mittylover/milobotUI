// milobot :: animated widget toolkit
//
// Every widget is drawn by hand into an ImDrawList and animated through a
// per-ID state slot. Interaction uses ImGui's InvisibleButton so hit testing,
// window ordering, clipping and input capture all come from the framework,
// while the pixels stay completely under our control.
#pragma once
#include "common.hpp"

namespace mb {
namespace ui {

// ---------------------------------------------------------------------------
//  Per-widget animation state (fixed hash table: no per-frame allocation)
// ---------------------------------------------------------------------------
struct WState { ImGuiID id; float v[6]; };
WState& state(ImGuiID id);

// ---------------------------------------------------------------------------
//  Interaction result
// ---------------------------------------------------------------------------
struct Hit {
    bool hovered   = false;
    bool held      = false;
    bool clicked   = false;   // left button
    bool rclicked  = false;   // right button -- only acted on where it means something
    bool released  = false;
    bool doubleclick = false;
};
Hit hit(ImGuiID id, ImVec2 a, ImVec2 b, bool enabled = true, const char* tooltip = nullptr);

// ---------------------------------------------------------------------------
//  Popups (combobox dropdowns, colour picker, list pickers)
//  Rendered deferred, after all panels, so they are never clipped.
// ---------------------------------------------------------------------------
enum PopupKind { POPUP_None = 0, POPUP_List, POPUP_Multi, POPUP_Color, POPUP_Mode };

struct PopupRequest {
    PopupKind kind   = POPUP_None;
    ImGuiID   owner  = 0;
    ImVec2    pos;              // screen space, top-left of the list
    float     width  = 100.f;
    int       selected = 0;
    int       mask   = 0;
    const char* items = nullptr;   // '|' separated
    int*      out_int = nullptr;
    Color*    out_color = nullptr;
    int*      out_mode = nullptr;
    int*      out_key  = nullptr;   // POPUP_Mode: adds a "clear bind" entry when set
    float     row_h  = design::kComboH;
    const char* title = nullptr;
    bool      allow_cancel = true;
};

// Called by a widget when it wants a dropdown. Only the first request in a
// frame wins, which keeps the code simple and prevents stacked popups.
void popup_request(const PopupRequest& r);
// Keeps the popup informed about its owning chip so a click on the chip does
// not immediately dismiss the list. Call every frame while owning.
void popup_owner_rect(ImVec2 a, ImVec2 b);
// True while *any* popup owned by `owner` is visible (including its close
// animation), used to keep the owning widget highlighted.
bool popup_active(ImGuiID owner);

// A popup item selection is also latched against the owning widget's id, so a
// caller whose storage is transient cannot lose the value. Returns true once,
// on the frame after the pick.
bool popup_take_commit(ImGuiID owner, int* out);
void popup_close();

// Renders the deferred popup. Must be called once at the end of the frame,
// after every panel, with an unclipped draw list.
void popup_render(ImDrawList* dl, float dt, float alpha);

// Menu / popup rectangles, used by the input hook to decide whether game input
// should be swallowed while the overlay is open.
void ui_set_menu_rect(ImVec2 a, ImVec2 b);
void ui_get_menu_rect(ImVec2* a, ImVec2* b);
void ui_get_popup_rect(ImVec2* a, ImVec2* b);
bool ui_popup_blocking();

// Keybind capture. `target` must point at stable storage held by the caller.
void keybind_begin(ImGuiID id, int* target);
void keybind_cancel();
ImGuiID keybind_capturing();
// 0 = nothing, 1 = captured (written to *out_key), -1 = cancelled
int  keybind_capture_result(int* out_key);

// ---------------------------------------------------------------------------
//  Layout cursor
// ---------------------------------------------------------------------------
struct Ui {
    ImDrawList* dl   = nullptr;
    float x          = 0.f;    // absolute content left
    float y          = 0.f;    // absolute cursor top
    float w          = 0.f;    // content width (before indent)
    float dt         = 0.f;
    float a          = 1.f;    // accumulated alpha (menu open animation)
    float indent     = 0.f;    // label / combo / slider x offset
    float box_indent = 0.f;    // checkbox / leading box x offset
    int   depth      = 0;
    bool  interactive = true;
    float bg_x0      = 0.f;    // full-bleed background span (section headers)
    float bg_x1      = 0.f;

    // tree guide bookkeeping
    float guide_y[design::kMaxDepth];
    bool  guide_on[design::kMaxDepth];
    float guide_x[design::kMaxDepth];
    float row_cy[design::kMaxDepth];   // centre of the last row at each level
    float row_tail[design::kMaxDepth]; // where a child's guide should start below it
    int   row_depth = -1;

    void reset(ImDrawList* list, float left, float top, float width, float dt_, float alpha);

    ImVec2 at() const { return ImVec2(x + indent, y); }
    float  avail() const { return w - indent; }
    void   skip(float h) { y += h; }

    // ---- rows. All return the consumed height.
    float section(const char* title, ImGuiID id, bool gap_top = true);
    // `mode` enables the right-click toggle-mode menu (ToggleMode*).
    float check(const char* label, ImGuiID id, bool* value,
                int* key = nullptr, const char* hint = nullptr, int* mode = nullptr,
                bool active_now = true);
    float label(const char* text, ImU32 override_col = 0);
    float combo(const char* label, ImGuiID id, int* value, const char* items);
    float combo_multi(const char* label, ImGuiID id, int* mask, const char* items);
    float slider_float(const char* label, ImGuiID id, float* value, float lo, float hi, const char* fmt);
    float slider_int(const char* label, ImGuiID id, int* value, int lo, int hi, const char* fmt);
    float toggle(const char* label, ImGuiID id, bool* value, const char* note = nullptr);
    float text_input(const char* label, ImGuiID id, char* buf, size_t n, float label_w = 0.f);
    bool  button(const char* label, ImGuiID id, ImVec2 size = ImVec2(0, 0));
    bool  color_slot(const char* label, ImGuiID id, Color* c);
    float selectable(const char* label, ImGuiID id, bool selected, float h = 18.f);
    float separator(float gap = 6.f);

    // ---- helpers
    // Call once at the top of every row: maintains the tree guide so a line
    // starts under its parent row and is extended to each child in turn.
    void row_begin(int depth_, float cy, float to_x, float tail);
    void guide_close_from(int d);
};

// ---------------------------------------------------------------------------
//  Misc drawing helpers shared by the menu and the overlays
// ---------------------------------------------------------------------------
void keybind_row(Ui& u, const char* label, ImGuiID id, int* key);

// ---------------------------------------------------------------------------
//  Crisp primitives. Every coordinate is snapped to the pixel grid before it
//  is emitted, and 1px outlines are produced by punching a fill out of a
//  border-coloured rounded rect so the straight edges never get antialiased
//  (which is what makes naively drawn borders look 2-3px thick).
// ---------------------------------------------------------------------------
float   snapf(float v);
ImVec2  snapv(ImVec2 v);
void    fill_rect(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 c, float radius);
void    frame_rect(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 border, ImU32 fill, float radius);
void    hairline_v(ImDrawList* dl, float x, float y0, float y1, ImU32 c);
void    hairline_h(ImDrawList* dl, float x0, float x1, float y, ImU32 c);

void shadow_rect(ImDrawList* dl, ImVec2 a, ImVec2 b, float radius, float alpha);
void gradient_h(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 left, ImU32 right);
// Interactive scrollbar: returns the updated scroll offset.
float scrollbar_drag(ImDrawList* dl, ImGuiID id, ImVec2 a, ImVec2 b, float content_h, float view_h,
                     float scroll, bool hovered, float alpha);

// Key name helpers (shared with the keybind list overlay)
void key_name(int vk, char* out, size_t n);

} // namespace ui
} // namespace mb
