// milobot :: in-game overlays (watermark, notifications, keybind list)
//
// All three follow the layout in the reference capture:
//   * watermark  - a compact corner box with an accent rule along its top
//   * notifications - a stack directly under the watermark, each entry with an
//     accent bar down its left edge, ageing out of the bottom of the stack
//   * keybind list  - a panel on the opposite side, one accent-ruled section
//     header per group of binds
#include "widgets.hpp"
#include "menu_data.hpp"
#include "menu.hpp"

namespace mb {
namespace menu {

using namespace ::mb::ui;

// ---------------------------------------------------------------------------
//  Watermark / keybind list animation
// ---------------------------------------------------------------------------
static Anim g_wm_anim;
static Anim g_kb_anim;
static int  g_overlay_drag = 0;   // 0 none, 1 watermark, 2 keybind list
static float g_overlay_hit_x = -1.f, g_overlay_hit_y = -1.f;
static bool  g_overlay_hit = false;
static bool  g_overlay_press = false;
static bool  g_overlay_release = false;

// Overlays stay draggable while the menu itself is closed, so pointer input
// is polled directly instead of through the menu widget hit-test helpers.
static void overlay_input_sample() {
    ImGuiIO& io = ImGui::GetIO();
    g_overlay_hit_x = io.MousePos.x;
    g_overlay_hit_y = io.MousePos.y;
    g_overlay_hit = g_overlay_hit_x > -1.0e30f;
    g_overlay_press = ImGui::IsMouseClicked(ImGuiMouseButton_Left);
    g_overlay_release = ImGui::IsMouseReleased(ImGuiMouseButton_Left);
}
static bool overlay_hovered(ImVec2 a, ImVec2 b) {
    return g_overlay_hit && g_overlay_hit_x >= a.x && g_overlay_hit_x <= b.x &&
           g_overlay_hit_y >= a.y && g_overlay_hit_y <= b.y;
}
// Dragged overlay positions persist to the autoloaded config straight away so
// a restart puts them back where the user left them.
static void overlay_positions_save() {
    Settings& s = settings();
    if (s.config_autoload && s.autoload_config[0]) config_save(s.autoload_config);
}

// ---------------------------------------------------------------------------
//  Notifications
// ---------------------------------------------------------------------------
// ---------------------------------------------------------------------------
struct Note {
    char  text[128];
    float age;        // seconds since it was posted
    float life;       // seconds it stays up before it starts fading
    Anim  anim;
    bool  used;
};
static Note  g_notes[8];
static int   g_note_next = 0;

void notify(const char* text) {
    if (!text || !*text) return;
    Note& n = g_notes[g_note_next];
    g_note_next = (g_note_next + 1) % 8;
    str_copy(n.text, sizeof(n.text), text);
    n.age = 0.f;
    n.life = 6.f;
    n.used = true;
    n.anim.cur = 0.f;
}

void notifyf(const char* fmt, ...) {
    char buf[128];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    notify(buf);
}

void notify_tick(float dt) {
    for (int i = 0; i < 8; ++i) {
        if (!g_notes[i].used) continue;
        g_notes[i].age += dt;
        if (g_notes[i].age > g_notes[i].life * 2.f) g_notes[i].used = false;
    }
}

void notify_clear() {
    for (int i = 0; i < 8; ++i) g_notes[i].used = false;
}

// ---------------------------------------------------------------------------
//  Helpers
// ---------------------------------------------------------------------------
// One section of the keybind panel: a rule, a title, then "o label [key]" rows.
struct KbRow { char label[64]; char key[32]; bool on; };

static const char* mode_suffix(int mode) {
    switch (mode) {
        case TM_Hold:    return ", hold";
        case TM_AlwaysOn:return ", always";
        case TM_OffHold: return ", off hold";
        default:         return "";
    }
}

static void format_clock(char* out, size_t n, float seconds) {
    int t = (int)seconds;
    int mm = (t / 60) % 100;
    int ss = t % 60;
    mb_snprintf(out, n, "%02d:%02d", mm, ss);
}

void overlays_draw(ImDrawList* dl, float dt) {
    Settings& s = settings();
    ImGuiIO& io = ImGui::GetIO();
    ImVec2 disp = io.DisplaySize;
    ImFont* f = font_regular();
    if (!f) return;

    const float rate = s.reduce_motion ? 1e9f : 16.f * clampf(s.anim_speed, 0.2f, 3.f);
    notify_tick(dt);

    // Overlays step aside while the menu is on screen so they never fight it
    // for the same pixels.
    float menu_hide = 1.f - menu::open_anim();
    const float m = S(6.f);
    const float pad_x = S(5.f);
    const float line_h = f->FontSize;

    // ---------------------------------------------------------------- watermark
    float wm_target = (s.watermark ? 1.f : 0.f) * menu_hide;
    float d = wm_target - g_wm_anim.cur;
    if (d < 0.0005f && d > -0.0005f) g_wm_anim.cur = wm_target;
    else g_wm_anim.cur += d * (1.f - expf(-rate * dt));
    float wa = g_wm_anim.cur;

    // "miku | tf2 | 309 fps | 04:02"
    char part[4][64];
    str_copy(part[0], sizeof(part[0]), s.ui_name[0] ? s.ui_name : "milobot");
    str_copy(part[1], sizeof(part[1]), s.game_name[0] ? s.game_name : "unknown");
    mb_snprintf(part[2], sizeof(part[2]), "%d fps", (int)(io.Framerate + 0.5f));
    format_clock(part[3], sizeof(part[3]), (float)ImGui::GetTime());

    char wm_text[256];
    mb_snprintf(wm_text, sizeof(wm_text), "%s | %s | %s | %s", part[0], part[1], part[2], part[3]);

    const float rule_h = S(2.f);
    const float wm_h = rule_h + S(4.f) + line_h + S(3.f);
    const float wm_w = text_width(wm_text) + pad_x * 2.f;

    float wm_max_x = maxf(0.f, disp.x - wm_w);
    float wm_max_y = maxf(0.f, disp.y - wm_h);
    float wm_x = m, wm_y = m;
    if (s.watermark_x >= 0.f && s.watermark_y >= 0.f) {
        wm_x = s.watermark_x; wm_y = s.watermark_y;
    } else {
        switch (s.watermark_corner) {
            case WM_TopRight:    wm_x = wm_max_x; wm_y = 0.f;            break;
            case WM_BottomLeft:  wm_x = 0.f;      wm_y = wm_max_y;       break;
            case WM_BottomRight: wm_x = wm_max_x; wm_y = wm_max_y;       break;
            default: break;
        }
    }
    wm_x = clampf(wm_x, 0.f, wm_max_x);
    wm_y = clampf(wm_y, 0.f, wm_max_y);

    overlay_input_sample();
    if (g_overlay_drag == 1) {
        if (!g_overlay_release && menu_hide > 0.5f) {
            wm_x = clampf(wm_x + io.MouseDelta.x, 0.f, wm_max_x);
            wm_y = clampf(wm_y + io.MouseDelta.y, 0.f, wm_max_y);
            s.watermark_x = wm_x;
            s.watermark_y = wm_y;
        } else {
            g_overlay_drag = 0;
            overlay_positions_save();
        }
    } else if (g_overlay_drag == 0 && g_overlay_press && wa > 0.5f && menu_hide > 0.5f &&
               overlay_hovered(ImVec2(wm_x, wm_y), ImVec2(wm_x + wm_w, wm_y + wm_h))) {
        g_overlay_drag = 1;
    }

    // the notification stack hangs directly under the watermark wherever it is
    float note_y = wm_y + wm_h + S(3.f);
    float note_x = wm_x;
    const bool note_right = (wm_x > disp.x * 0.5f);

    if (wa > 0.004f) {
        float slide = (1.f - wa) * S(6.f);
        ImVec2 a(wm_x, wm_y - slide), b(wm_x + wm_w, wm_y + wm_h - slide);
        fill_rect(dl, a, b, col(C_OverlayBg, wa), 0.f);
        hairline_h(dl, a.x, b.x, a.y, col(C_OverlayAccent, wa));
        hairline_h(dl, a.x, b.x, a.y + 1.f, col(C_OverlayAccent, wa));
        dl->AddText(f, f->FontSize, ImVec2(snapf(a.x + pad_x), snapf(a.y + rule_h + S(3.f))),
                    col(C_OverlayText, wa), wm_text);
    }

    // ------------------------------------------------------------ notifications
    // Newest first; the rest of the stack slides down to make room.
    float slot = 0.f;
    const float note_h = line_h + S(8.f);
    const float note_gap = S(5.f);
    for (int k = 0; k < 8; ++k) {
        int i = (g_note_next - 1 - k + 16) % 8;
        Note& n = g_notes[i];
        if (!n.used) continue;

        float want = (n.age < n.life) ? 1.f : 0.f;
        if (n.age > n.life * 2.f) want = 0.f;
        float dd = want - n.anim.cur;
        if (dd < 0.0005f && dd > -0.0005f) n.anim.cur = want;
        else n.anim.cur += dd * (1.f - expf(-rate * dt));
        float na = n.anim.cur * menu_hide;
        if (na <= 0.004f) { slot += note_h + note_gap; continue; }

        float w = text_width(n.text) + pad_x * 2.f + S(4.f);
        float x = note_right ? (note_x - w) : note_x;
        float y = note_y + slot - (1.f - na) * S(5.f);
        ImVec2 a(x, y), b(x + w, y + note_h);

        fill_rect(dl, a, b, col(C_OverlayBg, na), 0.f);
        fill_rect(dl, ImVec2(a.x, a.y), ImVec2(a.x + S(2.f), b.y), col(C_OverlayAccent, na), 0.f);
        dl->AddText(f, f->FontSize, ImVec2(snapf(a.x + pad_x + S(2.f)), snapf(a.y + S(4.f))),
                    col(C_OverlayText, na), n.text);
        slot += note_h + note_gap;
    }

    // -------------------------------------------------------------- keybinds
    // The clean UI has no feature pages, so there are no feature binds to list.
    float kb_target = ((!clean_ui() && s.keybind_list) ? 1.f : 0.f) * menu_hide;
    d = kb_target - g_kb_anim.cur;
    if (d < 0.0005f && d > -0.0005f) g_kb_anim.cur = kb_target;
    else g_kb_anim.cur += d * (1.f - expf(-rate * dt));
    float ka = g_kb_anim.cur;
    if (ka <= 0.004f) return;

    // Every bind in the tree, not just the page that happens to be open.
    struct KbRow { char label[64]; char key[40]; bool on; };
    static KbRow rows[64];
    static char seen[64][40];
    int n = 0;
    for (int t = 0; t < 3 && n < 63 && !clean_ui(); ++t) {
        const MPage* pages = kTops[t].pages;
        for (int pi = 0; pi < kTops[t].npages && n < 63; ++pi) {
            const MPage& p = pages[pi];
            for (int side = 0; side < 2 && n < 63; ++side) {
              const MGroup* grp = side ? p.right : p.left;
              const int ngrp = side ? p.nright : p.nleft;
              for (int gi = 0; gi < ngrp && n < 63; ++gi) {
                const MGroup& g = grp[gi];
                for (int ii = 0; ii < g.n && n < 63; ++ii) {
                    const MItem& it = g.items[ii];
                    if (it.kind != W::Check || !it.keyvar || !*it.keyvar) continue;
                    int kv = var_find(it.keyvar);
                    if (kv < 0) continue;
                    int vk = var_int(kv);
                    if (vk == 0) continue;
                    // several features can share a label ("aimbot"), so
                    // duplicate detection has to key off the bind cvar
                    bool dup = false;
                    for (int k2 = 0; k2 < n; ++k2)
                        if (str_ieq(seen[k2], it.keyvar)) { dup = true; break; }
                    if (dup) continue;
                    if (n < 63) str_copy(seen[n], sizeof(seen[n]), it.keyvar);
                    str_copy(rows[n].label, sizeof(rows[n].label), it.label);
                    ui::key_name(vk, rows[n].key, sizeof(rows[n].key));
                    size_t kl = strlen(rows[n].key);
                    str_copy(rows[n].key + kl, sizeof(rows[n].key) - kl, mode_suffix(var_mode(kv)));
                    int vid = item_var(it);
                    rows[n].on = var_bool(vid) || (var_mode(vid) == TM_AlwaysOn);
                    ++n;
                }
              }
            }
        }
    }

    const float row_h  = S(17.f);
    const float kpad   = S(6.f);
    const float title_h = line_h + S(4.f);
    const float gap1   = S(4.f);      // rule -> title
    const float gap2   = S(6.f);      // title -> first row
    const float bullet = S(10.f);

    float label_w = text_width("keybinds");
    float key_w = 0.f;
    for (int i = 0; i < n; ++i) {
        label_w = maxf(label_w, text_width(rows[i].label));
        char kb[48];
        mb_snprintf(kb, sizeof(kb), "[%s]", rows[i].key);
        key_w = maxf(key_w, text_width(kb));
    }
    const float kb_w = kpad * 2.f + bullet + label_w + S(10.f) + key_w;
    const float kb_h = kpad * 2.f + rule_h + gap1 + title_h + gap2 + (float)n * row_h;

    float kb_max_x = maxf(0.f, disp.x - kb_w);
    float kb_max_y = maxf(0.f, disp.y - kb_h);
    float kb_x = (s.keybind_x >= 0.f && s.keybind_y >= 0.f) ? s.keybind_x : kb_max_x;
    float kb_y = (s.keybind_x >= 0.f && s.keybind_y >= 0.f) ? s.keybind_y : m;
    kb_x = clampf(kb_x, 0.f, kb_max_x);
    kb_y = clampf(kb_y, 0.f, kb_max_y);

    if (g_overlay_drag == 2) {
        if (!g_overlay_release && menu_hide > 0.5f) {
            kb_x = clampf(kb_x + io.MouseDelta.x, 0.f, kb_max_x);
            kb_y = clampf(kb_y + io.MouseDelta.y, 0.f, kb_max_y);
            s.keybind_x = kb_x;
            s.keybind_y = kb_y;
        } else {
            g_overlay_drag = 0;
            overlay_positions_save();
        }
    } else if (g_overlay_drag == 0 && g_overlay_press && ka > 0.5f && menu_hide > 0.5f &&
               overlay_hovered(ImVec2(kb_x, kb_y), ImVec2(kb_x + kb_w, kb_y + kb_h))) {
        g_overlay_drag = 2;
    }

    float slide = (1.f - ka) * S(6.f);
    ImVec2 a(kb_x, kb_y + slide), b(kb_x + kb_w, kb_y + kb_h + slide);

    fill_rect(dl, a, b, col(C_OverlayBg, ka), 0.f);

    float y = a.y + kpad;
    hairline_h(dl, a.x, b.x, snapf(y), col(C_OverlayAccent, ka));
    hairline_h(dl, a.x, b.x, snapf(y + 1.f), col(C_OverlayAccent, ka));
    y += rule_h + gap1;
    dl->AddText(f, f->FontSize, ImVec2(snapf(a.x + kpad), snapf(y)),
                col(C_TextBright, ka), "keybinds");
    y += title_h + gap2;

    for (int i = 0; i < n; ++i) {
        ImU32 tc = rows[i].on ? col(C_OverlayText, ka) : col(C_TextDim, ka);
        // hollow 3x3 ring marker
        float bx = a.x + kpad, by = y + floorf((line_h - S(3.f)) * 0.5f);
        fill_rect(dl, ImVec2(bx + S(1.f), by), ImVec2(bx + S(2.f), by + S(1.f)), tc, 0.f);
        fill_rect(dl, ImVec2(bx, by + S(1.f)), ImVec2(bx + S(1.f), by + S(2.f)), tc, 0.f);
        fill_rect(dl, ImVec2(bx + S(2.f), by + S(1.f)), ImVec2(bx + S(3.f), by + S(2.f)), tc, 0.f);
        fill_rect(dl, ImVec2(bx + S(1.f), by + S(2.f)), ImVec2(bx + S(2.f), by + S(3.f)), tc, 0.f);

        dl->AddText(f, f->FontSize, ImVec2(snapf(a.x + kpad + bullet), snapf(y)), tc, rows[i].label);
        char kb[48];
        mb_snprintf(kb, sizeof(kb), "[%s]", rows[i].key);
        draw_text_aligned(dl, ImVec2(b.x - kpad - key_w, snapf(y)), key_w, kb, tc, TA_Right);
        y += row_h;
    }
}

} // namespace menu
} // namespace mb
