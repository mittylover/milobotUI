// milobot :: animated widget toolkit implementation
//
// Drawing rules that keep the UI sharp:
//   * every rectangle coordinate is snapped to the pixel grid before it is
//     emitted, so fills land on whole pixels and never bleed
//   * 1px outlines are produced by filling a rounded rect with the border
//     colour and then filling the 1px-smaller rounded rect with the fill
//     colour. Straight edges stay perfectly crisp (ImGui only antialiases the
//     short corner arcs), which is what stops borders looking 2-3px thick
#include "widgets.hpp"

namespace mb {
namespace ui {

// ---------------------------------------------------------------------------
//  Pixel helpers
// ---------------------------------------------------------------------------
float  snapf(float v) { return floorf(v + 0.5f); }
ImVec2 snapv(ImVec2 v) { return ImVec2(floorf(v.x + 0.5f), floorf(v.y + 0.5f)); }

void fill_rect(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 c, float radius) {
    a = snapv(a); b = snapv(b);
    if (b.x <= a.x || b.y <= a.y) return;
    dl->AddRectFilled(a, b, c, radius);
}

void frame_rect(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 border, ImU32 fill, float radius) {
    a = snapv(a); b = snapv(b);
    if (b.x - a.x < 1.f || b.y - a.y < 1.f) return;

    float r = radius;
    if (r < 1.f) r = 0.f;
    if (r * 2.f > b.x - a.x - 2.f) r = floorf((b.x - a.x - 2.f) * 0.5f);
    if (r * 2.f > b.y - a.y - 2.f) r = floorf((b.y - a.y - 2.f) * 0.5f);
    if (r < 1.f) r = 0.f;

    if (r > 0.f)
        dl->AddRectFilled(a, b, border, r);
    else {
        hairline_h(dl, a.x, b.x, a.y, border);
        hairline_h(dl, a.x, b.x, b.y - 1.f, border);
        hairline_v(dl, a.x, a.y + 1.f, b.y - 1.f, border);
        hairline_v(dl, b.x - 1.f, a.y + 1.f, b.y - 1.f, border);
    }

    if (fill && b.x - a.x > 2.f && b.y - a.y > 2.f) {
        float ir = r > 1.f ? r - 1.f : 0.f;
        dl->AddRectFilled(ImVec2(a.x + 1.f, a.y + 1.f), ImVec2(b.x - 1.f, b.y - 1.f), fill, ir);
    }
}

void hairline_v(ImDrawList* dl, float x, float y0, float y1, ImU32 c) {
    x = snapf(x); y0 = snapf(y0); y1 = snapf(y1);
    if (y1 <= y0) return;
    dl->AddRectFilled(ImVec2(x, y0), ImVec2(x + 1.f, y1), c);
}
void hairline_h(ImDrawList* dl, float x0, float x1, float y, ImU32 c) {
    x0 = snapf(x0); x1 = snapf(x1); y = snapf(y);
    if (x1 <= x0) return;
    dl->AddRectFilled(ImVec2(x0, y), ImVec2(x1, y + 1.f), c);
}

// local aliases used by the widget code below
static inline void fillr(ImDrawList* d, float x0, float y0, float x1, float y1, ImU32 c, float r) {
    fill_rect(d, ImVec2(x0, y0), ImVec2(x1, y1), c, r);
}
static inline void outliner(ImDrawList* d, float x0, float y0, float x1, float y1,
                            ImU32 border, ImU32 inner, float r) {
    frame_rect(d, ImVec2(x0, y0), ImVec2(x1, y1), border, inner, r);
}
// Lerp two packed colours (0 -> x, 1 -> y).
static inline ImU32 mixu(ImU32 x, ImU32 y, float t) {
    if (t <= 0.f) return x;
    if (t >= 1.f) return y;
    unsigned int xa = (x >> IM_COL32_A_SHIFT) & 0xFF, ya = (y >> IM_COL32_A_SHIFT) & 0xFF;
    unsigned int out = (unsigned int)(xa + ((float)((int)ya - (int)xa)) * t) << IM_COL32_A_SHIFT;
    const int sh[3] = { IM_COL32_R_SHIFT, IM_COL32_G_SHIFT, IM_COL32_B_SHIFT };
    for (int i = 0; i < 3; ++i) {
        unsigned int xc = (x >> sh[i]) & 0xFF, yc = (y >> sh[i]) & 0xFF;
        out |= (unsigned int)((float)xc + ((float)((int)yc - (int)xc)) * t) << sh[i];
    }
    return out;
}

// sprintf a slider value using the type its conversion specifier expects.
static void slider_format(char* out, size_t n, const char* fmt, float v, bool integral) {
    char conv = 0;
    for (const char* p = fmt; *p; ++p) {
        if (*p != '%') continue;
        ++p;
        if (*p == '%') continue;
        while (*p && !strchr("diouxXeEfgGaAcspn", *p)) ++p;
        conv = *p;
        break;
    }
    if (conv && strchr("eEfgG", conv)) mb_snprintf(out, n, fmt, (double)v);
    else                               mb_snprintf(out, n, fmt, (int)floorf(v + 0.5f));
    (void)integral;
}

static inline void vline(ImDrawList* d, float x, float y0, float y1, ImU32 c) { hairline_v(d, x, y0, y1, c); }
static inline void hline(ImDrawList* d, float x0, float x1, float y, ImU32 c) { hairline_h(d, x0, x1, y, c); }

// ---------------------------------------------------------------------------
//  Per-widget animation state (open addressed hash table, zero allocation)
// ---------------------------------------------------------------------------
static const int kWStateSize = 4096;   // power of two
static WState    g_wstate[kWStateSize];

WState& state(ImGuiID id) {
    if (!id) id = 1;
    unsigned int h = (unsigned int)id * 2654435761u;
    unsigned int i = (h >> 12) & (kWStateSize - 1);
    for (int probe = 0; probe < 64; ++probe) {
        WState& s = g_wstate[(i + probe) & (kWStateSize - 1)];
        if (s.id == id) return s;
        if (s.id == 0) { s.id = id; memset(s.v, 0, sizeof(s.v)); return s; }
    }
    static WState dummy;
    memset(dummy.v, 0, sizeof(dummy.v));
    return dummy;
}

static inline float anim_rate(float base) {
    if (settings().reduce_motion) return 1e9f;
    float s = settings().anim_speed;
    if (s < 0.05f) s = 1.f;
    if (s > 5.f) s = 5.f;
    return base * s;
}

static inline float anim_to(float& v, float target, float rate, float dt) {
    float d = target - v;
    if (d < 0.0005f && d > -0.0005f) { v = target; return v; }
    v += d * (1.f - expf(-rate * dt));
    return v;
}

static inline float pulse01() { return 0.5f + 0.5f * sinf((float)ImGui::GetTime() * 6.2f); }

// ---------------------------------------------------------------------------
//  Popup plumbing
// ---------------------------------------------------------------------------
struct PopupState {
    PopupRequest req;
    bool         open        = false;
    float        anim        = 0.f;
    ImGuiID      last        = 0;
    int          open_frame  = -1;
    ImVec2       rect_a, rect_b;
    ImVec2       owner_a, owner_b;
    int          hot         = -1;
    float        dt          = 0.f;
};
static PopupState g_popup;
static ImGuiID     g_commit_owner = 0;
static int         g_commit_value = 0;
static bool        g_commit_valid = false;
static bool       g_popup_blocking = false;
static ImVec2     g_menu_rect_a, g_menu_rect_b;

void ui_set_menu_rect(ImVec2 a, ImVec2 b) { g_menu_rect_a = a; g_menu_rect_b = b; }
void ui_get_menu_rect(ImVec2* a, ImVec2* b) { *a = g_menu_rect_a; *b = g_menu_rect_b; }
void ui_get_popup_rect(ImVec2* a, ImVec2* b) { *a = g_popup.rect_a; *b = g_popup.rect_b; }
bool ui_popup_blocking() { return g_popup_blocking; }

static int count_items(const char* items) {
    if (!items || !*items) return 0;
    int n = 1;
    for (const char* p = items; *p; ++p) if (*p == '|') ++n;
    return n;
}
static const char* item_at(const char* items, int idx) {
    static char buf[224];
    if (!items || idx < 0) return "";
    const char* p = items;
    for (int i = 0; i < idx; ++i) {
        const char* bar = strchr(p, '|');
        if (!bar) return "";
        p = bar + 1;
    }
    const char* end = strchr(p, '|');
    size_t n = end ? (size_t)(end - p) : strlen(p);
    if (n >= sizeof(buf)) n = sizeof(buf) - 1;
    memcpy(buf, p, n);
    buf[n] = 0;
    return buf;
}

void popup_request(const PopupRequest& r) {
    if (!r.items || !*r.items) return;
    if (r.owner != g_popup.req.owner) {
        g_popup.req = r;
        g_popup.open = true;
        g_popup.anim = 0.f;
        g_popup.hot = -1;
        g_popup.open_frame = ImGui::GetFrameCount();
        g_popup.owner_a = g_popup.owner_b = ImVec2(0, 0);
    } else {
        g_popup.req = r;
        g_popup.open = true;
    }
    g_popup.last = r.owner;
}

void popup_owner_rect(ImVec2 a, ImVec2 b) { g_popup.owner_a = a; g_popup.owner_b = b; }
bool popup_active(ImGuiID owner) { return g_popup.req.owner == owner && g_popup.anim > 0.002f; }

bool popup_take_commit(ImGuiID owner, int* out) {
    if (!g_commit_valid || g_commit_owner != owner) return false;
    g_commit_valid = false;
    if (out) *out = g_commit_value;
    return true;
}

static void popup_commit(ImGuiID owner, int value) {
    g_commit_owner = owner;
    g_commit_value = value;
    g_commit_valid = true;
}
void popup_close() { g_popup.open = false; }

// ---------------------------------------------------------------------------
//  Interaction
// ---------------------------------------------------------------------------
Hit hit(ImGuiID id, ImVec2 a, ImVec2 b, bool enabled, const char* tooltip) {
    Hit h;
    if (!enabled || !mb::state().menu_open) return h;
    if (g_popup_blocking) return h;
    float w = b.x - a.x, ht = b.y - a.y;
    if (w <= 0.5f || ht <= 0.5f) return h;

    ImGui::PushID((int)(id & 0x7FFFFFFF));
    ImGui::SetCursorScreenPos(snapv(a));
    ImGui::InvisibleButton("##h", ImVec2(w, ht), ImGuiButtonFlags_MouseButtonLeft);
    h.hovered  = ImGui::IsItemHovered();
    h.held     = ImGui::IsItemActive();
    h.clicked  = ImGui::IsItemClicked(ImGuiMouseButton_Left);
    h.rclicked = ImGui::IsItemClicked(ImGuiMouseButton_Right);
    h.released = ImGui::IsItemDeactivated();
    if (h.hovered && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) h.doubleclick = true;
    ImGui::PopID();

    if (h.hovered && tooltip && *tooltip) ImGui::SetTooltip("%s", tooltip);
    return h;
}

static Hit hit_popup(ImGuiID id, ImVec2 a, ImVec2 b) {
    Hit h;
    float w = b.x - a.x, ht = b.y - a.y;
    if (w <= 0.5f || ht <= 0.5f) return h;
    ImGui::PushID((int)((id & 0x3FFFFFFF) | 0x40000000));
    ImGui::SetCursorScreenPos(snapv(a));
    ImGui::InvisibleButton("##ph", ImVec2(w, ht), ImGuiButtonFlags_MouseButtonLeft);
    h.hovered = ImGui::IsItemHovered();
    h.held    = ImGui::IsItemActive();
    h.clicked = ImGui::IsItemClicked(ImGuiMouseButton_Left);
    h.rclicked = ImGui::IsItemClicked(ImGuiMouseButton_Right);
    ImGui::PopID();
    return h;
}

// ---------------------------------------------------------------------------
//  Public drawing helpers
// ---------------------------------------------------------------------------
void shadow_rect(ImDrawList* dl, ImVec2 a, ImVec2 b, float radius, float alpha) {
    if (alpha <= 0.005f) return;
    for (int i = 3; i >= 1; --i) {
        float o = (float)i * S(1.f);
        unsigned int c = col_u32(0.f, 0.f, 0.f, 0.16f * alpha / (float)i);
        dl->AddRectFilled(ImVec2(a.x - o, a.y - o + 1.f), ImVec2(b.x + o, b.y + o + 1.f), c, radius + o);
    }
}

void gradient_h(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 left, ImU32 right) {
    dl->AddRectFilledMultiColor(a, b, left, right, right, left);
}

// Draggable scrollbar. Returns the (possibly updated) scroll offset.
// `id` must be unique per column so the drag state does not collide.
float scrollbar_drag(ImDrawList* dl, ImGuiID id, ImVec2 a, ImVec2 b, float content_h, float view_h,
                     float scroll, bool hovered, float alpha) {
    if (content_h <= view_h + 0.5f || b.y <= a.y) return scroll;

    const float track_h = b.y - a.y;
    const float max_scroll = content_h - view_h;
    const float frac = view_h / content_h;
    float thumb_h = floorf(track_h * frac);
    if (thumb_h < S(12.f)) thumb_h = S(12.f);
    if (thumb_h > track_h) thumb_h = track_h;
    const float travel = track_h - thumb_h;
    float t = max_scroll > 0.f ? clampf(scroll / max_scroll, 0.f, 1.f) : 0.f;
    float thumb_y = a.y + t * travel;

    // A wider invisible grab strip so the 3px bar is actually hittable.
    ImVec2 ga(a.x - S(5.f), a.y);
    ImVec2 gb(b.x + S(2.f), b.y);
    Hit h = hit(id, ga, gb);
    WState& s = state(id);
    if (h.held && !ImGui::IsMouseDragging(ImGuiMouseButton_Left)) {
        // fresh press inside the strip: grab the thumb, or jump to the click
        float my = ImGui::GetIO().MousePos.y;
        if (my >= thumb_y && my <= thumb_y + thumb_h) {
            s.v[0] = my - thumb_y;          // offset inside the thumb
            s.v[1] = 1.f;                    // dragging the thumb
        } else {
            s.v[0] = thumb_h * 0.5f;
            s.v[1] = 1.f;
            t = clampf((my - a.y - thumb_h * 0.5f) / maxf(1.f, travel), 0.f, 1.f);
            scroll = t * max_scroll;
            thumb_y = a.y + t * travel;
        }
    }
    if (h.held && s.v[1] > 0.5f && travel > 0.f) {
        float my = ImGui::GetIO().MousePos.y;
        t = clampf((my - s.v[0] - a.y) / travel, 0.f, 1.f);
        scroll = t * max_scroll;
        thumb_y = a.y + t * travel;
    }
    if (h.released) s.v[1] = 0.f;

    anim_to(s.v[2], (hovered || h.hovered || h.held) ? 1.f : 0.f, 20.f, ImGui::GetIO().DeltaTime);

    const float w = S(design::kScrollbarW);
    ImU32 c = col(C_ScrollbarThumb, alpha * (0.75f + 0.25f * s.v[2]));
    fill_rect(dl, ImVec2(b.x - w, thumb_y), ImVec2(b.x, thumb_y + thumb_h), c, w * 0.5f);
    return scroll;
}


// ---------------------------------------------------------------------------
//  Layout
// ---------------------------------------------------------------------------
void Ui::reset(ImDrawList* list, float left, float top, float width, float dt_, float alpha) {
    dl = list; x = left; y = top; w = width; dt = dt_; a = alpha;
    indent = 0.f; box_indent = 0.f; depth = 0; interactive = true;
    bg_x0 = left; bg_x1 = left + width;
    for (int i = 0; i < design::kMaxDepth; ++i) {
        guide_on[i] = false; guide_y[i] = 0.f; guide_x[i] = 0.f;
        row_cy[i] = 0.f; row_tail[i] = 0.f;
    }
    row_depth = -1;
}

// x of the vertical tree guide for a given nesting level (absolute)
static inline float guide_x_for(float content_x, int d) {
    return content_x + (float)d * S(design::kBoxStep) - S(4.f);
}

// One call per row, before anything is drawn.
//
//  * guides deeper than this row are dropped -- a line stops at the last child
//    that asked for it instead of running down the whole panel
//  * a guide at this row's level is started under its parent (so the line
//    visibly leaves the parent toggle) and extended down to this row
//  * a short horizontal tick runs from the line towards the row's own content
void Ui::row_begin(int depth_, float cy, float to_x, float tail) {
    for (int i = depth_ + 1; i < design::kMaxDepth; ++i) guide_on[i] = false;

    if (depth_ > 0) {
        const float gx = guide_x_for(x, depth_);
        if (!guide_on[depth_]) {
            guide_on[depth_] = true;
            guide_x[depth_] = gx;
            guide_y[depth_] = (row_depth == depth_ - 1) ? row_tail[depth_ - 1] : cy - S(1.f);
        }
        vline(dl, gx, guide_y[depth_], cy, col(C_SidebarGuide, a));
        guide_y[depth_] = cy;
        hline(dl, gx, minf(to_x - S(2.f), gx + S(18.f)), cy + S(1.f), col(C_SidebarGuide, a));
    }

    if (depth_ >= 0 && depth_ < design::kMaxDepth) {
        row_cy[depth_] = cy;
        row_tail[depth_] = tail;
        row_depth = depth_;
    }
}

void Ui::guide_close_from(int d) {
    for (int i = d; i < design::kMaxDepth; ++i) guide_on[i] = false;
}

// ---------------------------------------------------------------------------
//  Row: section header
// ---------------------------------------------------------------------------
float Ui::section(const char* title, ImGuiID id, bool gap_top) {
    (void)id;
    (void)gap_top;
    const float h = S(design::kSectionH);

    fillr(dl, bg_x0, y, bg_x1, y + h, col(C_SectionBg, a), 0.f);

    // short horizontal gradient rule along the last row, brightest on the left
    ImU32 ln = col(C_SectionLine, a);
    float ly = snapf(y + h);
    dl->AddRectFilledMultiColor(ImVec2(snapf(bg_x0), ly), ImVec2(snapf(bg_x1), ly + 1.f),
                                ln, with_alpha(ln, 0.f), with_alpha(ln, 0.f), ln);

    ImFont* f = font_regular();
    dl->AddText(f, f->FontSize, ImVec2(snapf(x), snapf(y + S(1.f))),
                col(C_SectionText, a), title);
    y += h + S(design::kSectionGap);
    return h + S(design::kSectionGap);
}

// ---------------------------------------------------------------------------
//  Keybind chip
// ---------------------------------------------------------------------------
static ImGuiID g_capturing = 0;
static int*    g_capture_target = nullptr;
static bool    g_capture_wait[256] = { false };   // keys held when capture started

ImGuiID keybind_capturing() { return g_capturing; }

void keybind_begin(ImGuiID id, int* target) {
    g_capturing = id;
    g_capture_target = target;
    // Everything currently down (the mouse button that opened this, modifiers,
    // the key still being held from a previous action) has to be released
    // before it counts, otherwise the binding would latch instantly.
    for (int vk = 1; vk < 256; ++vk) {
        bool down = (vk == VK_LBUTTON || vk == VK_RBUTTON || vk == VK_MBUTTON ||
                     vk == VK_XBUTTON1 || vk == VK_XBUTTON2)
                        ? false
                        : ((GetAsyncKeyState(vk) & 0x8000) != 0);
        g_capture_wait[vk] = down;
    }
    // Mouse buttons are read through the ImGui IO state, which knows exactly
    // which one is still pressed from the click that just happened.
    g_capture_wait[VK_LBUTTON]  = ImGui::IsMouseDown(ImGuiMouseButton_Left);
    g_capture_wait[VK_RBUTTON]  = ImGui::IsMouseDown(ImGuiMouseButton_Right);
    g_capture_wait[VK_MBUTTON]  = ImGui::IsMouseDown(ImGuiMouseButton_Middle);
    g_capture_wait[VK_XBUTTON1] = false;
    g_capture_wait[VK_XBUTTON2] = false;
}

void keybind_cancel() { g_capturing = 0; g_capture_target = nullptr; }

static void keybind_chip(Ui& u, ImGuiID id, int* key, float cy, int* mode_slot = nullptr) {
    const float kh = S(design::kKeybindH);
    const float kw = S(design::kKeybindW);
    float a1x = u.bg_x1 - S(design::kPanelPadX - 1.f);
    float a0x = a1x - kw;
    float a0y = cy - kh * 0.5f + S(1.f);
    float a1y = a0y + kh;

    Hit h = hit(id, ImVec2(a0x, a0y), ImVec2(a1x, a1y));
    WState& s = state(id);
    if (h.clicked) {
        if (g_capturing == id) keybind_cancel();
        else keybind_begin(id, key);
    }
    if (h.rclicked) {
        // Right click on a bind: activation mode for the option it belongs to,
        // plus clearing the bind. This is the one place right click is wanted.
        PopupRequest r;
        r.kind = POPUP_Mode;
        r.owner = id ^ 0x4B455900u;
        r.pos = ImVec2(maxf(u.bg_x0, a1x - S(112.f)), a1y + S(2.f));
        r.width = S(112.f);
        r.items = "toggle|on hold|always on|off hold";
        r.row_h = design::kComboH;
        r.out_mode = mode_slot;
        r.out_key = key;
        r.title = "bind";
        popup_request(r);
    }
    anim_to(s.v[0], h.hovered ? 1.f : 0.f, anim_rate(20.f), u.dt);

    bool cap = (g_capturing == id);
    float pl = cap ? pulse01() : 0.f;

    ImU32 bg = cap ? col(C_KeybindBgActive, u.a)
                   : colmix(C_KeybindBg, C_CheckboxBgHover, s.v[0], u.a);
    ImU32 bd = cap ? with_alpha(col(C_KeybindTextActive, u.a), 0.35f + pl * 0.65f)
                   : colmix(C_KeybindBorder, C_Accent, s.v[0] * 0.55f, u.a);
    outliner(u.dl, a0x, a0y, a1x, a1y, bd, bg, S(2.f));

    char name[32];
    if (cap) str_copy(name, sizeof(name), "...");
    else key_name(*key, name, sizeof(name));
    ImU32 tc = cap ? with_alpha(col(C_KeybindTextActive, u.a), 0.4f + pl * 0.6f) : col(C_KeybindText, u.a);
    ImFont* f = font_regular();
    draw_text_aligned(u.dl, ImVec2(a0x, snapf(a0y + (kh - f->FontSize) * 0.5f - 2.f)), kw, name, tc, TA_Center);
}

void keybind_row(Ui& u, const char* label, ImGuiID id, int* key) {
    const float row = S(design::kRowH);
    ImFont* f = font_regular();
    float cy = row * 0.5f;
    u.dl->AddText(f, f->FontSize, ImVec2(snapf(u.x + u.indent), snapf(u.y + cy - f->FontSize * 0.5f)),
                  col(C_Text, u.a), label);
    keybind_chip(u, id, key, u.y + cy);
    u.y += row;
}

// ---------------------------------------------------------------------------
//  Row: checkbox
// ---------------------------------------------------------------------------
// The reference checkbox is a 12x12 rounded square whose border and fill are
// rasterised into a fixed pixel pattern. Drawing that pattern one pixel at a
// time reproduces the AA exactly instead of relying on ImGui's arc tessellation.
static const unsigned char kMarkAlpha[12][12] = {
    {   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0 },
    {   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0 },
    {   0,   0,   0,   0,   0,   0,   0,   0,  40, 255,   0,   0 },
    {   0,   0,   0,   0,   0,   0,   0,  25, 240, 255, 253,   0 },
    {   0,   0, 121,   0,   0,   0,   9, 216, 255, 255,  50,   0 },
    {   0, 180, 255, 139,   0,   0, 192, 255, 255, 101,   0,   0 },
    {   0, 174, 255, 255, 104, 168, 255, 255, 125,   0,   0,   0 },
    {   0,   0, 209, 255, 255, 255, 255, 149,   0,   0,   0,   0 },
    {   0,   0,  40, 244, 255, 255, 174,   0,   0,   0,   0,   0 },
    {   0,   0,   0,  74, 255, 198,   0,   0,   0,   0,   0,   0 },
    {   0,   0,   0,   0, 110,  12,   0,   0,   0,   0,   0,   0 },
    {   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0 },
};

static void checkbox_grid(ImDrawList* dl, float x, float y, ImU32 bg, ImU32 bd,
                          bool checked, float mark_t, float alpha) {
    const ImU32 c1 = mixu(bg, bd, 0.45f);
    const ImU32 c2 = mixu(bg, bd, 0.80f);
    const float p = S(1.f);
    for (int j = 0; j < 12; ++j) {
        for (int i = 0; i < 12; ++i) {
            int role;
            if (j == 0 || j == 11) {
                if (i == 0 || i == 11) continue;
                role = (i == 1 || i == 10) ? 1 : 2;
            } else if (j == 1 || j == 10) {
                role = (i == 0 || i == 11) ? 1 : ((i == 1 || i == 10) ? 3 : 4);
            } else {
                role = (i == 0 || i == 11) ? 2 : 4;
            }
            ImU32 c = (role == 1) ? c1 : (role == 2 ? bd : (role == 3 ? c2 : bg));
            fill_rect(dl, ImVec2(x + p * (float)i, y + p * (float)j),
                      ImVec2(x + p * (float)(i + 1), y + p * (float)(j + 1)), c, 0.f);
        }
    }
    if (checked && mark_t > 0.01f) {
        ImU32 mk = col(C_CheckboxMark, alpha);
        for (int j = 0; j < 12; ++j) {
            for (int i = 0; i < 12; ++i) {
                unsigned char a = kMarkAlpha[j][i];
                if (!a) continue;
                float f = (float)a / 255.f * clampf(mark_t, 0.f, 1.f);
                fill_rect(dl, ImVec2(x + p * (float)i, y + p * (float)j),
                          ImVec2(x + p * (float)(i + 1), y + p * (float)(j + 1)),
                          with_alpha(mk, f), 0.f);
            }
        }
    }
}

float Ui::check(const char* label, ImGuiID id, bool* value, int* key, const char* hint,
                int* mode, bool active_now) {
    const float h   = S(design::kRowH);
    const float box = S(design::kCheckSize);

    float  cy    = y + h * 0.5f;
    float  box_x = x + box_indent;
    float  box_y = cy - box * 0.5f + S(1.f);

    // a child line leaves this row just under the checkbox
    row_begin(depth, cy, box_x, cy + box * 0.5f + S(2.f));

    // The keybind chip owns the right-hand strip; the row clickable area stops
    // short of it so clicking a keybind never also flips the option.
    const float chip_w = key ? (S(design::kKeybindW) + S(4.f)) : 0.f;
    const float row_right = bg_x1 - S(design::kPanelPadX) - chip_w;

    WState& s = state(id);

    // menu::keybinds_tick() drives the stored value every frame (it has to run
    // whether or not the menu is visible), so the row just mirrors it here.
    bool show = *value;

    Hit box_hit = hit(id, ImVec2(box_x, box_y), ImVec2(box_x + box, box_y + box));
    Hit row_hit = hit(id ^ 0x5A5A5A5Au, ImVec2(box_x, y), ImVec2(row_right, y + h));
    bool hovered = box_hit.hovered || row_hit.hovered;
    bool clicked = box_hit.clicked || row_hit.clicked;
    bool rclick  = box_hit.rclicked || row_hit.rclicked;

    bool locked = mode && (*mode == TM_AlwaysOn);
    if (clicked && !locked) {
        if (mode && (*mode == TM_Hold || *mode == TM_OffHold) && key && *key) {
            // a bind drives the state: the click is a no-op
        } else {
            *value = !*value;
            if (mode && (*mode == TM_Hold || *mode == TM_OffHold)) *mode = TM_Toggle;
        }
    }
    if (rclick && mode && key && *key) {
        PopupRequest r;
        r.kind = POPUP_Mode;
        r.owner = id ^ 0x4D4F4445u;
        r.pos = ImVec2(box_x, y + h + S(2.f));
        r.width = S(112.f);
        r.items = "toggle|on hold|always on|off hold";
        r.row_h = design::kComboH;
        r.out_mode = mode;
        r.title = label;
        popup_request(r);
    }

    anim_to(s.v[0], show ? 1.f : 0.f, anim_rate(22.f), dt);
    anim_to(s.v[1], hovered ? 1.f : 0.f, anim_rate(18.f), dt);

    ImU32 bg = colmix(C_CheckboxBg, C_CheckboxBgHover, s.v[1], a);
    ImU32 bd = mixu(colmix(C_CheckboxBorder, C_Accent, s.v[1] * 0.35f, a),
                    colmix(C_CheckboxBorderOn, C_Accent, s.v[1] * 0.35f, a), s.v[0]);
    if (locked) bd = colmix(C_CheckboxBorder, C_TextMuted, 0.5f, a);
    checkbox_grid(dl, box_x, box_y, bg, bd, s.v[0] > 0.5f, s.v[0], a);

    float tx = box_x + box + S(4.f);
    float avail = row_right - tx - (hint && *hint ? text_width(hint) + S(6.f) : 0.f);
    if (avail < S(10.f)) avail = S(10.f);

    ImFont* f = font_regular();
    ImU32 tc_off = (depth == 0)
                       ? col_u32(171.f / 255.f, 171.f / 255.f, 171.f / 255.f, a)
                       : col_u32(148.f / 255.f, 148.f / 255.f, 148.f / 255.f, a);
    ImU32 tc_on  = (depth == 0) ? col(C_TextBright, a) : col(C_Text, a);
    ImU32 tc = mixu(tc_off, tc_on, s.v[0]);
    if (hint && *hint) {
        float hw = text_width(hint);
        dl->AddText(f, f->FontSize, ImVec2(snapf(row_right - hw), snapf(cy - f->FontSize * 0.5f - 1.f)),
                    col(C_TextMuted, a), hint);
    }
    char buf[192];
    ellipsize(buf, sizeof(buf), label, avail);
    dl->AddText(f, f->FontSize, ImVec2(snapf(tx), snapf(cy - f->FontSize * 0.5f - 1.f)), tc, buf);

    // mode badge, so a forced/hold option is recognisable at a glance
    if (mode && *mode != TM_Toggle) {
        const char* tag = (*mode == TM_Hold) ? "hold"
                        : (*mode == TM_AlwaysOn ? "on" : "off hold");
        float bw2 = text_width(tag) + S(8.f);
        float bx = row_right - bw2;
        fill_rect(dl, ImVec2(bx, cy - S(5.f)), ImVec2(bx + bw2, cy + S(5.f)),
                  with_alpha(col(C_Accent, a), 0.16f), S(2.f));
        draw_text_aligned(dl, ImVec2(bx, snapf(cy - f->FontSize * 0.5f)), bw2, tag,
                          col(C_Accent, a), TA_Center);
    }

    if (key) keybind_chip(*this, id ^ 0x9E3779B9u, key, cy, mode);
    (void)active_now;

    y += h;
    return h;
}

// ---------------------------------------------------------------------------
//  Row: label
// ---------------------------------------------------------------------------
float Ui::label(const char* text, ImU32 override_col) {
    const float h = S(design::kLabelH);
    float  cy = y + h * 0.5f;
    row_begin(depth, cy, x + indent, cy + S(4.f));

    ImFont* f = font_regular();
    ImU32 tc = override_col ? override_col : col(C_TextDim, a);
    dl->AddText(f, f->FontSize, ImVec2(snapf(x + indent), snapf(cy - f->FontSize * 0.5f - 1.f)), tc, text);
    y += h;
    return h;
}

// ---------------------------------------------------------------------------
//  Row: combobox
// ---------------------------------------------------------------------------
static void combo_box_draw(ImDrawList* dl, float a0x, float a0y, float a1x, float a1y,
                           float hover, float popup_t, float alpha, const char* text) {
    ImU32 bg = colmix(C_ComboBg, C_ComboBgHover, hover, alpha);
    ImU32 bd = colmix(C_ComboBorder, C_Accent, popup_t * 0.7f, alpha);
    outliner(dl, a0x, a0y, a1x, a1y, bd, bg, S(2.f));

    ImFont* f = font_regular();
    float ty = snapf(a0y + (a1y - a0y - f->FontSize) * 0.5f - 2.f);
    char clipped[224];
    ellipsize(clipped, sizeof(clipped), text, (a1x - a0x) - S(26.f));
    dl->AddText(f, f->FontSize, ImVec2(snapf(a0x + S(9.f)), ty), col(C_ComboText, alpha), clipped);

    // chevron, rotates while the list is open
    ImU32 ac = col(C_ComboArrow, alpha);
    if (popup_t <= 0.001f) {
        // 4-row stepped triangle, 50%-alpha fringe on the sloped edges
        int cx0 = (int)ceilf(a1x - S(12.5f));
        int ty0 = (int)snapf(a0y) + (int)floorf(S(8.f));
        static const int row_w[4] = { 8, 6, 4, 2 };
        for (int r = 0; r < 4; ++r) {
            int lw = row_w[r];
            int lx = (int)floorf((float)cx0 - (float)lw * 0.5f + 0.5f);
            float yy = (float)(ty0 + r);
            if (r == 0 || r == 3) {
                hairline_h(dl, (float)lx, (float)(lx + lw), yy, with_alpha(ac, 0.5f));
            } else {
                hairline_h(dl, (float)lx, (float)(lx + 1), yy, with_alpha(ac, 0.5f));
                hairline_h(dl, (float)(lx + lw - 1), (float)(lx + lw), yy, with_alpha(ac, 0.5f));
                hairline_h(dl, (float)(lx + 1), (float)(lx + lw - 1), yy, ac);
            }
        }
    } else {
        float cx = snapf(a1x - S(12.f)) + 0.5f;
        float cy = floorf((a0y + a1y) * 0.5f) + 0.5f;
        float w = S(2.8f), hh = S(1.8f);
        float ang = popup_t * 3.14159265f;
        float sn = sinf(ang), cs = cosf(ang);
        ImVec2 u0(-w, -hh), u1(w, -hh), u2(0.f, hh);
        ImVec2 q0(u0.x * cs - u0.y * sn + cx, u0.x * sn + u0.y * cs + cy);
        ImVec2 q1(u1.x * cs - u1.y * sn + cx, u1.x * sn + u1.y * cs + cy);
        ImVec2 q2(u2.x * cs - u2.y * sn + cx, u2.x * sn + u2.y * cs + cy);
        dl->AddTriangleFilled(q0, q1, q2, ac);
    }
}

static void combo_label(Ui& u, const char* label, float lh) {
    // The guide reaches the label row of a combo/slider item and stops there:
    // it never trails down the control below it.
    float cy = u.y + lh * 0.5f;
    u.row_begin(u.depth, cy, u.x + u.indent, cy + S(4.f));
    ImFont* f = font_regular();
    ImU32 lc = (u.depth == 0) ? col(C_TextBright, u.a) : col(C_Text, u.a);
    u.dl->AddText(f, f->FontSize, ImVec2(snapf(u.x + u.indent), snapf(cy - f->FontSize * 0.5f - 1.f)),
                  lc, label);
    u.y += lh;
}

float Ui::combo(const char* label, ImGuiID id, int* value, const char* items) {
    int latched = 0;
    if (popup_take_commit(id, &latched)) *value = latched;
    const float lh = S(design::kLabelH);
    combo_label(*this, label, lh);

    float a0x = x + indent, a0y = y;
    float a1x = bg_x1 - S(design::kPanelPadX - 1.f), a1y = y + S(design::kComboH);

    Hit h = hit(id, ImVec2(a0x, a0y), ImVec2(a1x, a1y));
    WState& s = state(id);

    bool owned = (g_popup.req.owner == id);
    if (owned) popup_owner_rect(ImVec2(a0x - S(2.f), a0y - S(2.f)), ImVec2(a1x + S(2.f), a1y + S(2.f)));

    if (h.clicked) {
        if (owned && g_popup.open) {
            popup_close();
        } else {
            PopupRequest r;
            r.kind = POPUP_List;
            r.owner = id;
            r.pos = ImVec2(a0x, a1y + S(2.f));
            r.width = a1x - a0x;
            r.selected = *value;
            r.items = items;
            r.out_int = value;
            popup_request(r);
        }
    }
    anim_to(s.v[0], h.hovered ? 1.f : 0.f, anim_rate(20.f), dt);

    char cur[224];
    int n = count_items(items);
    if (*value >= 0 && *value < n) str_copy(cur, sizeof(cur), item_at(items, *value));
    else cur[0] = 0;
    if (!cur[0]) str_copy(cur, sizeof(cur), "(none)");

    combo_box_draw(dl, a0x, a0y, a1x, a1y, s.v[0] * 0.85f, owned ? g_popup.anim : 0.f, a, cur);

    y += S(design::kComboH) + S(design::kComboGap);
    return lh + S(design::kComboH) + S(design::kComboGap);
}

float Ui::combo_multi(const char* label, ImGuiID id, int* mask, const char* items) {
    int latched = 0;
    if (popup_take_commit(id, &latched)) *mask = latched;
    const float lh = S(design::kLabelH);
    combo_label(*this, label, lh);

    float a0x = x + indent, a0y = y;
    float a1x = bg_x1 - S(design::kPanelPadX - 1.f), a1y = y + S(design::kComboH);

    Hit h = hit(id, ImVec2(a0x, a0y), ImVec2(a1x, a1y));
    WState& s = state(id);

    bool owned = (g_popup.req.owner == id);
    if (owned) popup_owner_rect(ImVec2(a0x - S(2.f), a0y - S(2.f)), ImVec2(a1x + S(2.f), a1y + S(2.f)));

    if (h.clicked) {
        if (owned && g_popup.open) {
            popup_close();
        } else {
            PopupRequest r;
            r.kind = POPUP_Multi;
            r.owner = id;
            r.pos = ImVec2(a0x, a1y + S(2.f));
            r.width = a1x - a0x;
            r.mask = *mask;
            r.items = items;
            r.out_int = mask;
            popup_request(r);
        }
    }
    anim_to(s.v[0], h.hovered ? 1.f : 0.f, anim_rate(20.f), dt);

    char cur[256];
    cur[0] = 0;
    int n = count_items(items);
    for (int i = 0; i < n; ++i) {
        if (!(*mask & (1 << i))) continue;
        size_t used = strlen(cur);
        if (used) { str_copy(cur + used, sizeof(cur) - used, ", "); used = strlen(cur); }
        str_copy(cur + used, sizeof(cur) - used, item_at(items, i));
    }
    if (!cur[0]) str_copy(cur, sizeof(cur), "(none)");

    combo_box_draw(dl, a0x, a0y, a1x, a1y, s.v[0] * 0.85f, owned ? g_popup.anim : 0.f, a, cur);

    y += S(design::kComboH) + S(design::kComboGap);
    return lh + S(design::kComboH) + S(design::kComboGap);
}

// ---------------------------------------------------------------------------
//  Row: slider (label / track / value)
// ---------------------------------------------------------------------------
static inline ImU32 grey32(float v, float a) {
    float c = v / 255.f;
    return col_u32(c, c, c, a);
}

// Six-row bevelled groove: a dark top/bottom edge, a lighter second row and
// bright rounded end caps. Reproduces the reference pixel for pixel.
static void slider_track_draw(ImDrawList* dl, float x0, float y, float x1, float alpha) {
    const float p = S(1.f);
    // top row: the outer cap pixel stays empty
    fill_rect(dl, ImVec2(x0 + p, y), ImVec2(x1, y + p), grey32(25.f, alpha), 0.f);
    // second row
    fill_rect(dl, ImVec2(x0, y + p), ImVec2(x1, y + p * 2.f), grey32(28.f, alpha), 0.f);
    fill_rect(dl, ImVec2(x0, y + p), ImVec2(x0 + p, y + p * 2.f), grey32(25.f, alpha), 0.f);
    fill_rect(dl, ImVec2(x1 - p, y + p), ImVec2(x1, y + p * 2.f), grey32(25.f, alpha), 0.f);
    // middle rows
    for (int r = 2; r <= 3; ++r) {
        float yy = y + p * (float)r;
        fill_rect(dl, ImVec2(x0 + p, yy), ImVec2(x1 - p, yy + p), grey32(27.f, alpha), 0.f);
        fill_rect(dl, ImVec2(x0, yy), ImVec2(x0 + p, yy + p), grey32(30.f, alpha), 0.f);
        fill_rect(dl, ImVec2(x1 - p, yy), ImVec2(x1, yy + p), grey32(30.f, alpha), 0.f);
    }
    // fourth row
    fill_rect(dl, ImVec2(x0 + p, y + p * 4.f), ImVec2(x1 - p, y + p * 5.f), grey32(28.f, alpha), 0.f);
    fill_rect(dl, ImVec2(x0, y + p * 4.f), ImVec2(x0 + p, y + p * 5.f), grey32(25.f, alpha), 0.f);
    fill_rect(dl, ImVec2(x1 - p, y + p * 4.f), ImVec2(x1, y + p * 5.f), grey32(24.f, alpha), 0.f);
    // bottom row
    fill_rect(dl, ImVec2(x0 + p, y + p * 5.f), ImVec2(x1 - p, y + p * 6.f), grey32(25.f, alpha), 0.f);
    fill_rect(dl, ImVec2(x1 - p, y + p * 5.f), ImVec2(x1, y + p * 6.f), grey32(24.f, alpha), 0.f);
}

// Filled portion: five rows of the accent at varying strength (the outer row
// of the groove is left visible), with a half-covered rounded left cap.
static void slider_fill_draw(ImDrawList* dl, float x0, float y, float x1, float frac,
                             ImU32 color, float alpha) {
    if (frac <= 0.f) return;
    const float p = S(1.f);
    float fw = floorf((x1 - x0) * frac);
    if (fw < S(3.f)) return;
    float fx = x0 + fw;
    static const float body_a[5] = { 0.3529f, 0.7098f, 1.f, 1.f, 0.7098f };
    static const float cap_a[5]  = { 0.3529f, 0.3529f, 0.4044f, 0.4044f, 0.3529f };
    fill_rect(dl, ImVec2(x0 + p, y), ImVec2(fx, y + p), with_alpha(color, body_a[0] * alpha), 0.f);
    fill_rect(dl, ImVec2(x0 + p, y + p), ImVec2(fx, y + p * 2.f), with_alpha(color, body_a[1] * alpha), 0.f);
    fill_rect(dl, ImVec2(x0, y + p), ImVec2(x0 + p, y + p * 2.f), with_alpha(color, cap_a[1] * alpha), 0.f);
    for (int r = 2; r <= 3; ++r) {
        float yy = y + p * (float)r;
        fill_rect(dl, ImVec2(x0 + p, yy), ImVec2(fx, yy + p), with_alpha(color, alpha), 0.f);
        fill_rect(dl, ImVec2(x0, yy), ImVec2(x0 + p, yy + p), with_alpha(color, cap_a[r] * alpha), 0.f);
    }
    fill_rect(dl, ImVec2(x0 + p, y + p * 4.f), ImVec2(fx, y + p * 5.f),
              with_alpha(color, body_a[4] * alpha), 0.f);
    fill_rect(dl, ImVec2(x0, y + p * 4.f), ImVec2(x0 + p, y + p * 5.f),
              with_alpha(color, cap_a[4] * alpha), 0.f);
}

static float slider_impl(Ui& u, const char* label, ImGuiID id, float* value, float lo, float hi,
                         const char* fmt, bool integral) {
    const float lh = S(design::kLabelH);
    combo_label(u, label, lh);

    const float th = S(design::kSliderH);
    float t0x = snapf(u.x + u.indent);
    float t0y = snapf(u.y);
    const float rpad = S(design::kPanelPadX - 1.f);
    float t1x = snapf(u.bg_x1 - rpad);
    float t1y = t0y + th;

    Hit h = hit(id, ImVec2(t0x, t0y - S(5.f)), ImVec2(t1x, t1y + S(5.f)));
    WState& s = state(id);

    float span = (hi - lo) == 0.f ? 1.f : (hi - lo);
    if (h.held) {
        float tx = clampf((ImGui::GetIO().MousePos.x - t0x) / maxf(1.f, t1x - t0x), 0.f, 1.f);
        float nv = lo + tx * span;
        if (integral) nv = floorf(nv + 0.5f);
        if (ImGui::GetIO().KeyShift) {
            float step = integral ? 1.f : span / 200.f;
            nv = *value + ((nv - *value) > 0.f ? step : -step);
        }
        *value = clampf(nv, lo, hi);
    }

    float target = clampf((*value - lo) / span, 0.f, 1.f);
    if (h.held) s.v[0] = target;
    else        anim_to(s.v[0], target, anim_rate(26.f), u.dt);
    anim_to(s.v[1], h.hovered ? 1.f : 0.f, anim_rate(20.f), u.dt);
    anim_to(s.v[2], h.held ? 1.f : 0.f, anim_rate(26.f), u.dt);

    slider_track_draw(u.dl, t0x, t0y, t1x, u.a);

    if (s.v[0] > 0.f) {
        ImU32 fc = colmix(C_SliderFill, C_SliderFillHover,
                          clampf(s.v[1] * 0.55f + s.v[2] * 0.45f, 0.f, 1.f), u.a);
        slider_fill_draw(u.dl, t0x, t0y, t1x, s.v[0], fc, u.a);
        if (s.v[2] > 0.01f) {
            float fx = t0x + (t1x - t0x) * s.v[0];
            u.dl->AddCircleFilled(ImVec2(fx, (t0y + t1y) * 0.5f), th * 0.55f + S(1.2f) * s.v[2],
                                  col(C_SliderKnob, u.a * s.v[2] * 0.5f), 10);
        }
    }

    char buf[64];
    const char* bar = strchr(fmt, '|');
    const float shown_value = integral ? floorf(*value + 0.5f) : *value;
    if (bar && shown_value <= lo) {
        // "off|%.0f%%" style: the left half replaces the value at the low stop
        size_t n = (size_t)(bar - fmt);
        if (n > sizeof(buf) - 1) n = sizeof(buf) - 1;
        memcpy(buf, fmt, n);
        buf[n] = 0;
    } else {
        slider_format(buf, sizeof(buf), bar ? bar + 1 : fmt, shown_value, integral);
    }

    ImFont* f = font_regular();
    u.dl->AddText(f, f->FontSize, ImVec2(t0x, snapf(u.y + S(6.f))),
                  col_u32(176.f / 255.f, 176.f / 255.f, 176.f / 255.f, u.a), buf);
    u.y += S(design::kRowH + 1.f);
    return lh + S(design::kRowH + 1.f);
}

float Ui::slider_float(const char* label, ImGuiID id, float* value, float lo, float hi, const char* fmt) {
    return slider_impl(*this, label, id, value, lo, hi, fmt, false);
}
float Ui::slider_int(const char* label, ImGuiID id, int* value, int lo, int hi, const char* fmt) {
    float fv = (float)*value;
    float r = slider_impl(*this, label, id, &fv, (float)lo, (float)hi, fmt, true);
    *value = (int)floorf(fv + 0.5f);
    return r;
}

// ---------------------------------------------------------------------------
//  Row: toggle
// ---------------------------------------------------------------------------
float Ui::toggle(const char* label, ImGuiID id, bool* value, const char* note) {
    const float h = S(design::kRowH);
    float  cy = y + h * 0.5f;
    row_begin(depth, cy, x + box_indent, cy + S(5.f));

    float tw = S(design::kToggleW), th = S(design::kToggleH);
    float tx = snapf(bg_x1 - S(design::kPanelPadX) - tw);
    float ty = snapf(cy - th * 0.5f);

    Hit hh = hit(id, ImVec2(x + box_indent, y), ImVec2(bg_x1 - S(design::kPanelPadX), y + h));
    if (hh.clicked) *value = !*value;

    WState& s = state(id);
    anim_to(s.v[0], *value ? 1.f : 0.f, anim_rate(24.f), dt);
    anim_to(s.v[1], hh.hovered ? 1.f : 0.f, anim_rate(18.f), dt);

    ImU32 bg = colmix(C_ToggleOffBg, C_ToggleOnBg, s.v[0], a);
    ImU32 bd = colmix(C_ToggleBorder, C_Accent, s.v[0] * 0.8f, a * (0.7f + 0.3f * s.v[1]));
    outliner(dl, tx, ty, tx + tw, ty + th, bd, bg, th * 0.5f);
    float kr = th * 0.5f - S(2.f);
    float kx = tx + S(2.f) + kr + s.v[0] * (tw - S(4.f) - kr * 2.f);
    dl->AddCircleFilled(ImVec2(kx, ty + th * 0.5f), kr, col(C_ToggleKnob, a), 12);

    ImFont* f = font_regular();
    dl->AddText(f, f->FontSize, ImVec2(snapf(x + indent), snapf(cy - f->FontSize * 0.5f)), col(C_Text, a), label);
    if (note && *note) {
        float nw = text_width(note);
        dl->AddText(f, f->FontSize, ImVec2(snapf(tx - S(8.f) - nw), snapf(cy - f->FontSize * 0.5f)),
                    col(C_TextMuted, a), note);
    }
    y += h;
    return h;
}

// ---------------------------------------------------------------------------
//  Row: text input
// ---------------------------------------------------------------------------
float Ui::text_input(const char* label, ImGuiID id, char* buf, size_t n, float label_w) {
    ImFont* lf = font_regular();
    if (label && *label && label_w <= 0.f) {
        const float lh = S(design::kLabelH);
        dl->AddText(lf, lf->FontSize, ImVec2(snapf(x + indent), snapf(y + (lh - lf->FontSize) * 0.5f)),
                    col(C_Text, a), label);
        y += lh;
    }
    const float h  = S(design::kComboH + 1.f);
    float lw = label_w > 0.f ? S(label_w) : 0.f;
    float a0x = snapf(x + indent + lw);
    float a0y = snapf(y);
    float a1x = snapf(bg_x1 - S(design::kPanelPadX));
    float a1y = a0y + h;

    if (label && *label && label_w > 0.f) {
        dl->AddText(lf, lf->FontSize, ImVec2(snapf(x + indent), snapf(a0y + (h - lf->FontSize) * 0.5f)),
                    col(C_Text, a), label);
    }

    WState& s = state(id);

    // Focus only adds a very slight accent wash to the background; the text
    // stays fully readable and the animated accent border carries the state.
    const ImU32 bg = colmix(C_InputBg, C_Accent, s.v[0] * 0.08f, a);
    const ImU32 bd = colmix(C_InputBorder, C_InputBorderFocus, s.v[0], a);
    outliner(dl, a0x, a0y, a1x, a1y, bd, bg, S(2.f));

    ImGui::PushID((int)(id & 0x7FFFFFFF));
    ImGui::SetCursorScreenPos(ImVec2(a0x + S(1.f), a0y + S(1.f)));
    ImGui::SetNextItemWidth((a1x - a0x) - S(2.f));
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(S(5.f), S(1.f)));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 0.f);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.f);
    ImGui::PushStyleColor(ImGuiCol_FrameBg, IM_COL32(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, IM_COL32(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_FrameBgActive, IM_COL32(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_Text, col(C_InputText, a));
    ImGui::PushStyleColor(ImGuiCol_TextSelectedBg, col(C_Accent, a * 0.32f));
    ImGui::InputText("##t", buf, n);
    bool focused = ImGui::IsItemActive();
    bool hovered = ImGui::IsItemHovered();
    ImGui::PopStyleColor(5);
    ImGui::PopStyleVar(3);
    ImGui::PopID();

    anim_to(s.v[0], focused ? 1.f : 0.f, anim_rate(22.f), dt);
    anim_to(s.v[1], (hovered && !focused) ? 1.f : 0.f, anim_rate(20.f), dt);
    y += h + S(3.f);
    return h + S(3.f);
}

// ---------------------------------------------------------------------------
//  Row: button
// ---------------------------------------------------------------------------
bool Ui::button(const char* label, ImGuiID id, ImVec2 size) {
    float bw = size.x > 0.f ? size.x : avail();
    float bh = size.y > 0.f ? size.y : S(design::kComboH + 1.f);
    float a0x = snapf(x + indent), a0y = snapf(y);
    float a1x = a0x + snapf(bw), a1y = a0y + snapf(bh);

    Hit h = hit(id, ImVec2(a0x, a0y), ImVec2(a1x, a1y));
    WState& s = state(id);
    anim_to(s.v[0], h.hovered ? 1.f : 0.f, anim_rate(20.f), dt);
    anim_to(s.v[1], h.held ? 1.f : 0.f, anim_rate(30.f), dt);

    ImU32 bg = colmix(C_ButtonBg, C_ButtonBgHover, maxf(s.v[0], s.v[1]), a);
    ImU32 bd = colmix(C_ButtonBorder, C_Accent, s.v[1] * 0.7f, a);
    outliner(dl, a0x, a0y, a1x, a1y, bd, bg, S(2.f));
    ImFont* f = font_regular();
    draw_text_aligned(dl, ImVec2(a0x, snapf(a0y + (bh - f->FontSize) * 0.5f)), bw, label,
                      col(C_ButtonText, a), TA_Center);

    y += bh + S(4.f);
    return h.clicked;
}

// ---------------------------------------------------------------------------
//  Row: colour slot
// ---------------------------------------------------------------------------
bool Ui::color_slot(const char* label, ImGuiID id, Color* c) {
    const float h = S(design::kRowH);
    float  cy = y + h * 0.5f;
    row_begin(depth, cy, x + box_indent, cy + S(5.f));

    float sw = S(11.f);
    float s0x = snapf(bg_x1 - S(design::kPanelPadX) - sw);
    float s0y = snapf(cy - sw * 0.5f);

    Hit hh = hit(id, ImVec2(x + box_indent, y), ImVec2(bg_x1 - S(design::kPanelPadX), y + h));
    WState& s = state(id);
    anim_to(s.v[0], hh.hovered ? 1.f : 0.f, anim_rate(20.f), dt);

    bool owned = (g_popup.req.owner == id);
    if (owned) popup_owner_rect(ImVec2(x + box_indent, y), ImVec2(bg_x1 - S(design::kPanelPadX), y + h));

    ImFont* f = font_regular();
    char buf[128];
    ellipsize(buf, sizeof(buf), label, avail() - sw - S(12.f));
    dl->AddText(f, f->FontSize, ImVec2(snapf(x + indent), snapf(cy - f->FontSize * 0.5f)),
                colmix(C_Text, C_TextBright, s.v[0], a), buf);

    outliner(dl, s0x - 1.f, s0y - 1.f, s0x + sw + 1.f, s0y + sw + 1.f,
             col(C_Border, a), colu(*c, a), S(1.f));
    if (hh.hovered)
        outliner(dl, s0x - 2.f, s0y - 2.f, s0x + sw + 2.f, s0y + sw + 2.f,
                 col(C_Accent, a * 0.8f), IM_COL32(0, 0, 0, 0), S(2.f));

    if (hh.rclicked) {
        char clip[16];
        mb_snprintf(clip, sizeof(clip), "#%02X%02X%02X",
                    (int)floorf(clampf(c->r, 0.f, 1.f) * 255.f + 0.5f),
                    (int)floorf(clampf(c->g, 0.f, 1.f) * 255.f + 0.5f),
                    (int)floorf(clampf(c->b, 0.f, 1.f) * 255.f + 0.5f));
        ImGui::SetClipboardText(clip);
    }
    if (hh.clicked) {
        if (owned && g_popup.open) {
            popup_close();
        } else {
            PopupRequest r;
            r.kind = POPUP_Color;
            r.owner = id;
            r.pos = ImVec2(maxf(x, bg_x1 - S(196.f)), y + h + S(2.f));
            r.width = S(190.f);
            r.out_color = c;
            r.title = label;
            r.items = "x";
            popup_request(r);
        }
    }
    y += h;
    return hh.clicked;
}

// ---------------------------------------------------------------------------
//  Row: selectable
// ---------------------------------------------------------------------------
float Ui::selectable(const char* label, ImGuiID id, bool selected, float hh) {
    const float h = S(hh);
    float a0x = snapf(bg_x0 + S(2.f)), a0y = snapf(y);
    float a1x = snapf(bg_x1 - S(2.f)), a1y = a0y + snapf(h);
    Hit h2 = hit(id, ImVec2(a0x, a0y), ImVec2(a1x, a1y));
    WState& s = state(id);
    anim_to(s.v[0], (h2.hovered || selected) ? 1.f : 0.f, anim_rate(22.f), dt);

    if (s.v[0] > 0.004f)
        fillr(dl, a0x, a0y, a1x, a1y, with_alpha(col(C_ItemBgHover, a), s.v[0]), S(2.f));
    if (selected) fillr(dl, a0x, a0y, a0x + S(2.f), a1y, col(C_Accent, a), 0.f);

    ImFont* f = font_regular();
    char buf[160];
    ellipsize(buf, sizeof(buf), label, (a1x - a0x) - S(16.f));
    dl->AddText(f, f->FontSize, ImVec2(snapf(a0x + S(7.f)), snapf(a0y + (h - f->FontSize) * 0.5f)),
                selected ? col(C_TextBright, a) : col(C_Text, a * (0.75f + 0.25f * s.v[0])), buf);
    y += h;
    return h;
}

float Ui::separator(float gap) {
    float g = S(gap);
    hline(dl, bg_x0 + S(2.f), bg_x1 - S(2.f), snapf(y + g * 0.5f), col(C_Border, a * 0.85f));
    y += g;
    return g;
}

// ---------------------------------------------------------------------------
//  Key names
// ---------------------------------------------------------------------------
void key_name(int vk, char* out, size_t n) {
    if (!out || !n) return;
    if (vk == 0) { str_copy(out, n, "none"); return; }
    switch (vk) {
        case VK_LBUTTON:  str_copy(out, n, "mouse1"); return;
        case VK_RBUTTON:  str_copy(out, n, "mouse2"); return;
        case VK_MBUTTON:  str_copy(out, n, "mouse3"); return;
        case VK_XBUTTON1: str_copy(out, n, "mouse4"); return;
        case VK_XBUTTON2: str_copy(out, n, "mouse5"); return;
        case VK_INSERT:   str_copy(out, n, "insert"); return;
        case VK_DELETE:   str_copy(out, n, "delete"); return;
        case VK_HOME:     str_copy(out, n, "home"); return;
        case VK_END:      str_copy(out, n, "end"); return;
        case VK_PRIOR:    str_copy(out, n, "pgup"); return;
        case VK_NEXT:     str_copy(out, n, "pgdn"); return;
        case VK_SPACE:    str_copy(out, n, "space"); return;
        case VK_TAB:      str_copy(out, n, "tab"); return;
        case VK_RETURN:   str_copy(out, n, "enter"); return;
        case VK_ESCAPE:   str_copy(out, n, "escape"); return;
        case VK_BACK:     str_copy(out, n, "backspace"); return;
        case VK_CAPITAL:  str_copy(out, n, "capslock"); return;
        case VK_LSHIFT: case VK_SHIFT:     str_copy(out, n, "shift"); return;
        case VK_RSHIFT:   str_copy(out, n, "rshift"); return;
        case VK_LCONTROL: case VK_CONTROL: str_copy(out, n, "ctrl"); return;
        case VK_RCONTROL: str_copy(out, n, "rctrl"); return;
        case VK_LMENU: case VK_MENU:       str_copy(out, n, "alt"); return;
        case VK_RMENU:    str_copy(out, n, "ralt"); return;
        case VK_LWIN:     str_copy(out, n, "lwin"); return;
        case VK_RWIN:     str_copy(out, n, "rwin"); return;
        case VK_UP:       str_copy(out, n, "up"); return;
        case VK_DOWN:     str_copy(out, n, "down"); return;
        case VK_LEFT:     str_copy(out, n, "left"); return;
        case VK_RIGHT:    str_copy(out, n, "right"); return;
        case VK_OEM_3:    str_copy(out, n, "tilde"); return;
        case VK_OEM_MINUS: str_copy(out, n, "minus"); return;
        case VK_OEM_PLUS:  str_copy(out, n, "plus"); return;
        case VK_SCROLL:   str_copy(out, n, "scroll"); return;
        case VK_PAUSE:    str_copy(out, n, "pause"); return;
        default: break;
    }
    if (vk >= VK_F1 && vk <= VK_F24) { mb_snprintf(out, n, "f%d", vk - VK_F1 + 1); return; }
    if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9) { mb_snprintf(out, n, "num%d", vk - VK_NUMPAD0); return; }
    if ((vk >= '0' && vk <= '9') || (vk >= 'A' && vk <= 'Z')) { out[0] = (char)vk; out[1] = 0; return; }
    mb_snprintf(out, n, "0x%02X", vk);
}

// ---------------------------------------------------------------------------
//  Key capture (edge detected once per frame while a chip is listening)
// ---------------------------------------------------------------------------
// Mouse buttons come from the input framework (GetAsyncKeyState is unreliable
// for X buttons), everything else from the OS.
static bool vk_down(int vk) {
    switch (vk) {
        case VK_LBUTTON:  return ImGui::IsMouseDown(ImGuiMouseButton_Left);
        case VK_RBUTTON:  return ImGui::IsMouseDown(ImGuiMouseButton_Right);
        case VK_MBUTTON:  return ImGui::IsMouseDown(ImGuiMouseButton_Middle);
        default:          return (GetAsyncKeyState(vk) & 0x8000) != 0;
    }
}

int keybind_capture_result(int* out_key) {
    if (!g_capturing) return 0;

    // 1) wait for the "opening" inputs to be released
    bool waiting = false;
    for (int vk = 1; vk < 256; ++vk) {
        if (!g_capture_wait[vk]) continue;
        if (vk_down(vk)) waiting = true;
        else             g_capture_wait[vk] = false;
    }
    if (waiting) return 0;

    if (GetAsyncKeyState(VK_ESCAPE) & 0x8000) {
        if (g_capture_target) *g_capture_target = 0;   // esc clears the bind
        if (out_key) *out_key = 0;
        keybind_cancel();
        return -1;
    }

    // 2) take the first fresh press
    for (int vk = 1; vk < 256; ++vk) {
        if (vk == VK_ESCAPE) continue;
        if (!vk_down(vk)) { g_capture_wait[vk] = false; continue; }
        if (g_capture_wait[vk]) continue;
        if (g_capture_target) *g_capture_target = vk;
        if (out_key) *out_key = vk;
        keybind_cancel();
        return 1;
    }
    return 0;
}

// ---------------------------------------------------------------------------
//  Deferred popup
// ---------------------------------------------------------------------------
static void popup_handle_dismiss() {
    if (!g_popup.open) return;
    ImGuiIO& io = ImGui::GetIO();
    ImVec2 m = io.MousePos;
    if (ImGui::IsKeyDown(ImGuiKey_Escape)) { g_popup.open = false; return; }
    if (ImGui::GetFrameCount() <= g_popup.open_frame) return;

    bool in_popup = m.x >= g_popup.rect_a.x && m.x <= g_popup.rect_b.x &&
                    m.y >= g_popup.rect_a.y && m.y <= g_popup.rect_b.y;
    bool in_owner = m.x >= g_popup.owner_a.x && m.x <= g_popup.owner_b.x &&
                    m.y >= g_popup.owner_a.y && m.y <= g_popup.owner_b.y;
    if (ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !in_popup && !in_owner)
        g_popup.open = false;
    if (ImGui::IsMouseClicked(ImGuiMouseButton_Right) && !in_popup)
        g_popup.open = false;
}

static void popup_frame_begin(ImDrawList* dl, ImVec2 a, ImVec2 b, float t) {
    a = snapv(a); b = snapv(b);
    g_popup.rect_a = ImVec2(a.x - 3.f, a.y - 3.f);
    g_popup.rect_b = ImVec2(b.x + 3.f, b.y + 3.f);
    shadow_rect(dl, a, b, S(2.f), t * 0.8f);
    outliner(dl, a.x, a.y, b.x, b.y, col(C_PopupBorder, t), col(C_PopupBg, t), S(2.f));
}

static void popup_list(ImDrawList* dl, float t) {
    const char* items = g_popup.req.items;
    int n = count_items(items);
    float rh = S(g_popup.req.row_h);
    float pad = S(3.f);
    float h = n * rh + pad * 2.f;
    ImVec2 a = g_popup.req.pos;
    a.x = snapf(a.x);
    a.y = snapf(a.y + (1.f - t) * S(5.f));
    ImVec2 b(a.x + snapf(g_popup.req.width), a.y + snapf(h));

    int hovered = -1;
    for (int i = 0; i < n; ++i) {
        ImVec2 ia(a.x + pad, a.y + pad + i * rh);
        ImVec2 ib(b.x - pad, ia.y + rh);
        Hit hh = hit_popup(g_popup.req.owner ^ (ImGuiID)(0xC0FFEE00u + i), ia, ib);
        if (hh.hovered) hovered = i;
        if (hh.clicked) {
            if (g_popup.req.out_int) *g_popup.req.out_int = i;
            popup_commit(g_popup.req.owner, i);
            g_popup.open = false;
        }
    }
    g_popup.hot = hovered;
    popup_frame_begin(dl, a, b, t);

    ImFont* f = font_regular();
    for (int i = 0; i < n; ++i) {
        ImVec2 ia(a.x + pad, a.y + pad + i * rh);
        ImVec2 ib(b.x - pad, ia.y + rh);
        bool sel = (i == g_popup.req.selected);
        float hv = (i == hovered) ? 1.f : 0.f;
        if (hv > 0.004f) fillr(dl, ia.x, ia.y, ib.x, ib.y, col(C_PopupItemBgHover, t * hv), S(1.f));
        if (sel) fillr(dl, ia.x + S(1.5f), ia.y + S(3.f), ia.x + S(3.f), ib.y - S(3.f), col(C_Accent, t), 0.f);
        char buf[192];
        ellipsize(buf, sizeof(buf), item_at(items, i), (ib.x - ia.x) - S(14.f));
        ImU32 tc = (hv > 0.5f || sel) ? col(C_PopupTextHover, t) : col(C_PopupText, t);
        dl->AddText(f, f->FontSize, ImVec2(snapf(ia.x + S(7.f)), snapf(ia.y + (rh - f->FontSize) * 0.5f)), tc, buf);
    }
}

static void popup_multi(ImDrawList* dl, float t) {
    const char* items = g_popup.req.items;
    int n = count_items(items);
    if (n > 64) n = 64;
    float rh = S(g_popup.req.row_h);
    float pad = S(3.f);
    float h = n * rh + pad * 2.f;
    ImVec2 a = g_popup.req.pos;
    a.x = snapf(a.x);
    a.y = snapf(a.y + (1.f - t) * S(5.f));
    ImVec2 b(a.x + snapf(g_popup.req.width), a.y + snapf(h));

    struct Row { Hit h; WState* s; float on, hv; ImVec2 a0, a1; };
    static Row rows[64];

    for (int i = 0; i < n; ++i) {
        ImVec2 ia(a.x + pad + S(6.f), a.y + pad + i * rh);
        ImVec2 ib(b.x - pad, ia.y + rh);
        ImGuiID rid = g_popup.req.owner ^ (ImGuiID)(0xBEEF0000u + i);
        rows[i].h  = hit_popup(rid, ia, ib);
        rows[i].s  = &state(rid);
        rows[i].a0 = ia; rows[i].a1 = ib;
        bool on = g_popup.req.out_int && (*g_popup.req.out_int & (1 << i));
        if (rows[i].h.clicked && g_popup.req.out_int) {
            *g_popup.req.out_int ^= (1 << i);
            popup_commit(g_popup.req.owner, *g_popup.req.out_int);
            on = (*g_popup.req.out_int & (1 << i)) != 0;
        }
        anim_to(rows[i].s->v[0], on ? 1.f : 0.f, anim_rate(24.f), g_popup.dt);
        anim_to(rows[i].s->v[1], rows[i].h.hovered ? 1.f : 0.f, anim_rate(20.f), g_popup.dt);
        rows[i].on = rows[i].s->v[0];
        rows[i].hv = rows[i].s->v[1];
    }
    popup_frame_begin(dl, a, b, t);

    ImFont* f = font_regular();
    for (int i = 0; i < n; ++i) {
        ImVec2 ia = rows[i].a0, ib = rows[i].a1;
        if (rows[i].hv > 0.004f)
            fillr(dl, ia.x, ia.y, ib.x, ib.y, col(C_PopupItemBgHover, t * rows[i].hv), S(1.f));

        float box = S(10.f);
        float c0x = snapf(ia.x + S(2.f));
        float c0y = snapf(ia.y + (rh - box) * 0.5f);
        ImU32 cbg = colmix(C_CheckboxBg, C_CheckboxBgHover, rows[i].hv, t);
        ImU32 cbd = colmix(C_CheckboxBorder, C_Accent, rows[i].on * 0.55f, t);
        outliner(dl, c0x, c0y, c0x + box, c0y + box, cbd, cbg, S(2.f));

        float tt = rows[i].on;
        if (tt > 0.02f) {
            ImU32 mk = col(C_CheckboxMark, t * clampf(tt * 1.5f, 0.f, 1.f));
            ImVec2 p1(c0x + box * 0.10f, c0y + box * 0.42f);
            ImVec2 p2(c0x + box * 0.50f, c0y + box * 0.72f);
            ImVec2 p3(c0x + box * 0.82f, c0y + box * 0.14f);
            if (tt < 0.5f) {
                float u = tt / 0.5f;
                dl->AddLine(p1, ImVec2(lerp(p1.x, p2.x, u), lerp(p1.y, p2.y, u)), mk, S(1.8f));
            } else {
                dl->AddLine(p1, p2, mk, S(1.8f));
                float u = (tt - 0.5f) / 0.5f;
                dl->AddLine(p2, ImVec2(lerp(p2.x, p3.x, u), lerp(p2.y, p3.y, u)), mk, S(1.8f));
            }
        }
        char buf[192];
        ellipsize(buf, sizeof(buf), item_at(items, i), (ib.x - (c0x + box)) - S(16.f));
        ImU32 tc = rows[i].hv > 0.5f ? col(C_PopupTextHover, t) : col(C_PopupText, t);
        dl->AddText(f, f->FontSize, ImVec2(snapf(c0x + box + S(7.f)), snapf(ia.y + (rh - f->FontSize) * 0.5f)), tc, buf);
    }
}

static void popup_color(ImDrawList* dl, float t) {
    Color* c = g_popup.req.out_color;
    if (!c) { g_popup.open = false; return; }
    float w = S(g_popup.req.width);
    float pad = S(8.f);
    float row = S(15.f);
    float h = pad * 2.f + row * 4.f + S(22.f);
    ImVec2 a = g_popup.req.pos;
    a.x = snapf(a.x);
    a.y = snapf(a.y + (1.f - t) * S(5.f));
    if (a.y + h > ImGui::GetIO().DisplaySize.y - S(4.f)) a.y = ImGui::GetIO().DisplaySize.y - S(4.f) - h;
    ImVec2 b(a.x + snapf(w), a.y + snapf(h));
    popup_frame_begin(dl, a, b, t);

    ImFont* f = font_regular();
    float ty = snapf(a.y + pad * 0.5f);
    dl->AddText(f, f->FontSize, ImVec2(snapf(a.x + pad), ty), col(C_TextBright, t),
                g_popup.req.title ? g_popup.req.title : "colour");

    float sw = S(11.f);
    float s0x = snapf(b.x - pad - sw);
    outliner(dl, s0x - 1.f, ty - 1.f, s0x + sw + 1.f, ty + sw + 1.f, col(C_Border, t), colu(*c, t), S(1.f));

    float y0 = a.y + pad + S(10.f);
    static const char* labels[4] = { "R", "G", "B", "A" };
    float* comp[4] = { &c->r, &c->g, &c->b, &c->a };
    for (int i = 0; i < 4; ++i) {
        float yy = y0 + i * row;
        dl->AddText(f, f->FontSize, ImVec2(snapf(a.x + pad), snapf(yy + (row - f->FontSize) * 0.5f)),
                    col(C_TextDim, t), labels[i]);
        float t0x = snapf(a.x + pad + S(13.f));
        float t1x = snapf(b.x - pad - S(30.f));
        float t0y = snapf(yy + row * 0.5f - S(2.f));
        float t1y = t0y + S(4.f);
        ImGuiID id = g_popup.req.owner ^ (ImGuiID)(0x11110000u + i);
        Hit hh = hit_popup(id, ImVec2(t0x, t0y - S(6.f)), ImVec2(t1x, t1y + S(6.f)));
        if (hh.held) {
            float tv = clampf((ImGui::GetIO().MousePos.x - t0x) / maxf(1.f, t1x - t0x), 0.f, 1.f);
            *comp[i] = tv;
        }
        float hv = (hh.hovered || hh.held) ? 1.f : 0.f;
        fillr(dl, t0x, t0y, t1x, t1y, col(C_SliderTrack, t * 0.62f), S(2.f));
        fillr(dl, t0x, t0y + 1.f, t1x, t1y - 1.f, col(C_SliderTrack, t), 0.f);
        float fx = snapf(t0x + (t1x - t0x) * clampf(*comp[i], 0.f, 1.f));
        if (fx > t0x)
            fillr(dl, t0x, t0y + 1.f, fx, t1y - 1.f, colmix(C_SliderFill, C_SliderFillHover, hv, t), 0.f);
        char buf[16];
        mb_snprintf(buf, sizeof(buf), "%d", (int)floorf(clampf(*comp[i], 0.f, 1.f) * 255.f + 0.5f));
        draw_text_aligned(dl, ImVec2(snapf(b.x - pad - S(26.f)), snapf(yy + (row - f->FontSize) * 0.5f)),
                          S(26.f), buf, col(C_Text, t), TA_Right);
    }

    float by = y0 + 4.f * row + S(4.f);
    float ba0x = snapf(a.x + pad), ba0y = snapf(by);
    float ba1x = snapf(b.x - pad), ba1y = ba0y + S(15.f);
    ImGuiID hid = g_popup.req.owner ^ (ImGuiID)0x77770000u;
    Hit hb = hit_popup(hid, ImVec2(ba0x, ba0y), ImVec2(ba1x, ba1y));
    WState& s = state(hid);
    anim_to(s.v[0], hb.hovered ? 1.f : 0.f, anim_rate(20.f), g_popup.dt);

    int R = (int)floorf(clampf(c->r, 0.f, 1.f) * 255.f + 0.5f);
    int G = (int)floorf(clampf(c->g, 0.f, 1.f) * 255.f + 0.5f);
    int B = (int)floorf(clampf(c->b, 0.f, 1.f) * 255.f + 0.5f);
    char hex[32];
    mb_snprintf(hex, sizeof(hex), "#%02X%02X%02X   %d%%", R, G, B,
                (int)floorf(clampf(c->a, 0.f, 1.f) * 100.f + 0.5f));

    outliner(dl, ba0x, ba0y, ba1x, ba1y, col(C_ButtonBorder, t),
             colmix(C_ButtonBg, C_ButtonBgHover, s.v[0], t), S(2.f));
    draw_text_aligned(dl, ImVec2(ba0x, snapf(ba0y + (ba1y - ba0y - f->FontSize) * 0.5f)),
                      ba1x - ba0x, hex, col(C_ButtonText, t), TA_Center);
    if (hb.clicked) {
        char clip[16];
        mb_snprintf(clip, sizeof(clip), "#%02X%02X%02X", R, G, B);
        ImGui::SetClipboardText(clip);
    }
}

static void popup_mode(ImDrawList* dl, float t) {
    int* mode = g_popup.req.out_mode;
    int* keyt = g_popup.req.out_key;
    if (!mode && !keyt) { g_popup.open = false; return; }
    (void)keyt;
    int n = 4;
    float rh = S(g_popup.req.row_h);
    float pad = S(3.f);
    ImVec2 a = g_popup.req.pos;
    a.x = snapf(a.x);
    a.y = snapf(a.y + (1.f - t) * S(5.f));
    a.y = minf(a.y, ImGui::GetIO().DisplaySize.y - S(4.f) - (n * rh + pad * 2.f));
    ImVec2 b(a.x + snapf(g_popup.req.width), a.y + n * rh + pad * 2.f);

    int hovered = -1;
    for (int i = 0; i < n; ++i) {
        ImVec2 ia(a.x + pad, a.y + pad + i * rh);
        ImVec2 ib(b.x - pad, ia.y + rh);
        Hit hh = hit_popup(g_popup.req.owner ^ (ImGuiID)(0xF00D0000u + i), ia, ib);
        if (hh.hovered) hovered = i;
        if (hh.clicked) {
            if (mode) { *mode = i; popup_commit(g_popup.req.owner, i); }
            g_popup.open = false;
        }
    }
    popup_frame_begin(dl, a, b, t);

    static const char* kNames[4] = { "toggle", "on hold", "always on", "off hold" };
    ImFont* f = font_regular();
    for (int i = 0; i < n; ++i) {
        ImVec2 ia(a.x + pad, a.y + pad + i * rh);
        ImVec2 ib(b.x - pad, ia.y + rh);
        bool sel = (mode && i == *mode);
        float hv = (i == hovered) ? 1.f : 0.f;
        if (hv > 0.004f) fill_rect(dl, ImVec2(ia.x, ia.y), ImVec2(ib.x, ib.y), col(C_PopupItemBgHover, t * hv), S(1.f));
        if (sel) fill_rect(dl, ImVec2(ia.x + S(1.5f), ia.y + S(3.f)), ImVec2(ia.x + S(3.f), ib.y - S(3.f)), col(C_Accent, t), 0.f);
        ImU32 tc = (hv > 0.5f || sel) ? col(C_PopupTextHover, t) : col(C_PopupText, t);
        dl->AddText(f, f->FontSize, ImVec2(snapf(ia.x + S(7.f)), snapf(ia.y + (rh - f->FontSize) * 0.5f)),
                    tc, kNames[i]);
    }
}

void popup_render(ImDrawList* dl, float dt, float alpha) {
    (void)alpha;
    g_popup.dt = dt;
    if (g_popup.req.owner == 0 && g_popup.anim <= 0.002f) {
        g_popup_blocking = false;
        return;
    }
    float rate = settings().reduce_motion ? 1e9f : 26.f * clampf(settings().anim_speed, 0.05f, 5.f);
    float target = g_popup.open ? 1.f : 0.f;
    float d = target - g_popup.anim;
    if (d < 0.0006f && d > -0.0006f) g_popup.anim = target;
    else g_popup.anim += d * (1.f - expf(-rate * dt));

    if (target == 0.f && g_popup.anim < 0.004f) {
        g_popup.anim = 0.f;
        g_popup.req.owner = 0;
        g_popup.req.kind = POPUP_None;
        g_popup.rect_a = g_popup.rect_b = ImVec2(0, 0);
        g_popup_blocking = false;
        return;
    }
    g_popup_blocking = true;
    popup_handle_dismiss();

    switch (g_popup.req.kind) {
        case POPUP_List:  popup_list(dl, g_popup.anim); break;
        case POPUP_Multi: popup_multi(dl, g_popup.anim); break;
        case POPUP_Color: popup_color(dl, g_popup.anim); break;
        case POPUP_Mode:  popup_mode(dl, g_popup.anim); break;
        default: break;
    }
}

} // namespace ui
} // namespace mb
