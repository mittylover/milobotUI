// milobot :: menu layout and rendering
#include "menu.hpp"
#include "widgets.hpp"
#include "menu_data.hpp"

namespace mb {
namespace menu {

using namespace ::mb::ui;

// ---------------------------------------------------------------------------
//  Demo player rows. Feed real data here (or replace draw_player_list) when
//  wiring the UI into an actual game.
// ---------------------------------------------------------------------------
struct DemoPlayer { const char* name; const char* cls; const char* sid; };
static const DemoPlayer kDemoPlayers[] = {
    { "miku",           "scout",    "STEAM_0:1:41022419" },
    { "hatsune",        "soldier",  "STEAM_0:0:11820744" },
    { "leek spin",      "pyro",     "STEAM_0:1:55231904" },
    { "vocaloid",       "demoman",  "STEAM_0:0:90112337" },
    { "world is mine",  "medic",    "STEAM_0:1:23940118" },
    { "tell your world", "sniper",  "STEAM_0:0:77451290" },
    { "triple baka",    "heavy",    "STEAM_0:1:66309217" },
    { "rolling girl",   "engineer", "STEAM_0:0:44901283" },
};
static const int kDemoPlayerCount = (int)(sizeof(kDemoPlayers) / sizeof(kDemoPlayers[0]));
static int g_player_action[16] = { 0 };

// ---------------------------------------------------------------------------
//  Module state
// ---------------------------------------------------------------------------
static float  g_open_anim   = 1.f;
static float  g_scroll[8]   = { 0.f };
static float  g_content_h[8] = { 0.f };
static char   g_search[64]  = { 0 };
#ifdef MB_CLEAN_UI
static bool   g_clean_ui    = true;
#else
static bool   g_clean_ui    = false;
#endif
// Stable backing for settings combos (the popup writes to them a frame later).
static int    g_slot_style = 0;
static int    g_slot_corner = 0;

static char   g_config_names[kMaxConfigs][kMaxConfigName];
static int    g_config_count = 0;
static bool   g_configs_loaded = false;
static int    g_config_sel = 0;
static char   g_new_config[kMaxConfigName] = "new config";
static float  g_cfg_msg_t = 0.f;
static char   g_cfg_msg[96] = { 0 };

static char   g_preset_names[kMaxConfigs][kMaxConfigName];
static int    g_preset_count = 0;
static bool   g_presets_loaded = false;
static int    g_preset_sel = 0;
static char   g_new_preset[kMaxConfigName] = "new preset";
static float  g_preset_msg_t = 0.f;
static char   g_preset_msg[96] = { 0 };

enum {
    ID_MENU   = 0x4D420000,
    ID_DRAG   = 0x4D420001,
    ID_TAB    = 0x4D430000,
    ID_SUB    = 0x4D440000,
    ID_SIDE   = 0x4D450000,
    ID_ITEM   = 0x4D460000,
    ID_SET    = 0x4D470000,
    ID_COLOR  = 0x4D480000,
    ID_SEARCH = 0x4D490000,
    ID_CFG    = 0x4D4A0000,
    ID_HDR    = 0x4D4B0000,
    ID_GRIP   = 0x4D4C0000,
    ID_SCROLL = 0x4D4D0000,
    ID_PRESET = 0x4D4E0000,
};

float open_anim() { return g_open_anim; }
const char* search_text() { return g_search; }

bool clean_ui() { return g_clean_ui; }
void set_clean_ui(bool enabled) {
    if (g_clean_ui == enabled) return;
    g_clean_ui = enabled;
    if (enabled) {
        State& st = state_mut();
        st.tab = TOP_Settings;
        if (st.sub < 0 || st.sub > 1) st.sub = 0;
    }
    for (int i = 0; i < 8; ++i) { g_scroll[i] = 0.f; g_content_h[i] = 0.f; }
}

// Visible top-tab slots. In full mode slots map to combat, visuals, misc,
// players and settings; in clean mode the only slot is always settings.
static int nav_tab_count() { return g_clean_ui ? 1 : 5; }
static int nav_tab_id(int slot) { return g_clean_ui ? TOP_Settings : slot; }

// ---------------------------------------------------------------------------
//  Height model (must match the Ui row implementations exactly)
// ---------------------------------------------------------------------------
static float item_height(const MItem& it) {
    switch (it.kind) {
        case W::Section:    return S(design::kSectionH) + S(design::kSectionGap);
        case W::Check:
        case W::Toggle:     return S(design::kRowH);
        case W::Label:      return S(design::kLabelH);
        case W::Combo:
        case W::ComboMulti: return S(design::kLabelH) + S(design::kComboH) + S(design::kComboGap);
        case W::SliderF:
        case W::SliderI:    return S(design::kLabelH) + S(design::kRowH + 1.f);
        case W::Gap:        return S(8.f);
        default:            return S(design::kRowH);
    }
}

// ---------------------------------------------------------------------------
//  Item rendering
// ---------------------------------------------------------------------------
static void draw_item(Ui& u, const MItem& it, ImGuiID base, int id_index, bool first_in_column) {
    ImGuiID id = base + (ImGuiID)(unsigned)id_index * 0x9E3779B9u;
    // A guide belongs to one block of children only. Closing deeper guides at
    // the start of a shallower row keeps the line from running down the whole
    // panel instead of stopping where the block ends.
    u.guide_close_from(it.depth + 1);
    u.depth = it.depth;
    float extra = S((float)it.xoff);
    u.indent     = S(design::kRowInset) + (float)it.depth * S(design::kIndent) + extra;
    u.box_indent = S(design::kBoxInset) + (float)it.depth * S(design::kBoxStep) + extra;

    switch (it.kind) {
        case W::Section:
            u.section(it.label, id, !first_in_column);
            break;

        case W::Check: {
            int vid = item_var(it);
            bool v = var_bool(vid);
            int* key_slot = nullptr;
            if (it.keyvar && *it.keyvar) {
                int kv = var_find(it.keyvar);
                if (kv < 0) kv = var_declare(it.keyvar, VarType::Key, 0.f, 0.f, 255.f);
                key_slot = var_key_slot(kv);
            }
            int* mode = var_mode_slot(vid);
            u.check(it.label, id, &v, key_slot, it.hint, mode);
            var_set_bool(vid, v);
            break;
        }

        case W::Toggle: {
            int vid = item_var(it);
            bool v = var_bool(vid);
            u.toggle(it.label, id, &v, it.hint);
            var_set_bool(vid, v);
            break;
        }

        case W::Label:
            u.label(it.label);
            break;

        case W::Combo: {
            // The dropdown lives in a deferred popup that renders after this
            // row is gone, so bind it to the cvar's permanent storage rather
            // than to a stack temporary.
            int* slot = var_int_slot(item_var(it));
            if (slot) u.combo(it.label, id, slot, it.arg);
            break;
        }

        case W::ComboMulti: {
            int* slot = var_int_slot(item_var(it));
            if (slot) u.combo_multi(it.label, id, slot, it.arg);
            break;
        }

        case W::SliderF: {
            int vid = item_var(it);
            float v = var_float(vid);
            u.slider_float(it.label, id, &v, it.lo, it.hi, it.arg);
            var_set_float(vid, v);
            break;
        }

        case W::SliderI: {
            int vid = item_var(it);
            int v = var_int(vid);
            u.slider_int(it.label, id, &v, (int)it.lo, (int)it.hi, it.arg);
            var_set_int(vid, v);
            break;
        }

        case W::Gap:
            u.skip(S(8.f));
            break;

        default:
            break;
    }
}

// ---------------------------------------------------------------------------
//  Panel chrome
// ---------------------------------------------------------------------------
//  Header: top tabs
// ---------------------------------------------------------------------------
// Width of the top tab strip (used to reserve room for the header brand).
static float top_tabs_width() {
    const float pad_x = S(design::kTopTabPadX);
    const int n = nav_tab_count();
    float total = 0.f;
    for (int i = 0; i < n; ++i) total += text_width(kTops[nav_tab_id(i)].name) + pad_x * 2.f;
    return total + S(design::kTopTabGap) * (float)(n - 1);
}

// x1 is the strip's right edge; the strip hangs from the header's top edge.
static void draw_top_tabs(ImDrawList* dl, float dt, float alpha, Ui& u,
                          float x1, float top, float bottom, int active) {
    ImFont* f = font_regular();
    const float pad_x = S(design::kTopTabPadX);
    const float gap   = S(design::kTopTabGap);
    const int n = nav_tab_count();
    float widths[8];
    float total = 0.f;
    for (int i = 0; i < n; ++i) {
        widths[i] = text_width(kTops[nav_tab_id(i)].name) + pad_x * 2.f;
        total += widths[i];
    }
    total += gap * (float)(n - 1);

    float xs[8];
    float cx = x1 - total;
    for (int i = 0; i < n; ++i) { xs[i] = cx; cx += widths[i] + gap; }

    int active_slot = -1;
    for (int i = 0; i < n; ++i)
        if (nav_tab_id(i) == active) active_slot = i;

    const float bar_h = S(2.f);
    const float bx0 = xs[0], bx1 = xs[n - 1] + widths[n - 1];
    float hover = 0.f;

    for (int i = 0; i < n; ++i) {
        ImVec2 a(xs[i], top), b(xs[i] + widths[i], bottom);
        Hit hh = hit(ID_TAB + i, a, b);
        WState& s = state(ID_TAB + i);
        float want = hh.hovered ? 1.f : 0.f;
        float d = want - s.v[0];
        if (d > 0.0005f || d < -0.0005f) s.v[0] += d * (1.f - expf(-20.f * dt));
        else s.v[0] = want;
        if (hh.clicked) {
            state_mut().tab = nav_tab_id(i);
            state_mut().sub = 0;
            g_scroll[0] = g_scroll[1] = 0.f;
        }
        if (s.v[0] > hover) hover = s.v[0];
        if (i == active_slot) continue;
        if (s.v[0] > 0.01f)
            fill_rect(dl, ImVec2(a.x, a.y + bar_h), b,
                      with_alpha(col(C_TabBgActive, alpha), s.v[0] * 0.6f), 0.f);
    }
    (void)bx0; (void)bx1;

    // The selected tab is filled from under the indicator down to the header
    // rule, so it merges with the strip below.
    if (active_slot >= 0 && active_slot < n) {
        ImVec2 a(xs[active_slot], top), b(xs[active_slot] + widths[active_slot], bottom);
        dl->AddRectFilled(ImVec2(a.x + S(2.f), a.y + bar_h), ImVec2(b.x - S(2.f), b.y),
                          col(C_TabBgActive, alpha), S(1.f), ImDrawFlags_RoundCornersTop);
        ImU32 edge = col_u32(22.f / 255.f, 22.f / 255.f, 23.f / 255.f, alpha);
        fill_rect(dl, ImVec2(a.x, a.y + bar_h + S(1.f)), ImVec2(a.x + S(2.f), b.y), edge, 0.f);
        fill_rect(dl, ImVec2(b.x - S(2.f), a.y + bar_h + S(1.f)), ImVec2(b.x, b.y), edge, 0.f);
    }

    for (int i = 0; i < n; ++i) {
        bool act = (i == active_slot);
        ImVec2 a(xs[i], top), b(xs[i] + widths[i], bottom);
        ImU32 tc = act ? col(C_TabTextActive, alpha)
                       : colmix(C_TabText, C_TabTextHover, state(ID_TAB + i).v[0], alpha);
        draw_text_aligned(dl, ImVec2(a.x, snapf(top + S(2.f))), widths[i],
                          kTops[nav_tab_id(i)].name, tc, TA_Center);
    }

    // Stored as an offset from the strip's right edge: the window can be
    // dragged around without the indicator animating across the screen.
    static float shown_dx = 0.f, shown_w = 0.f, shown_a = 0.f, init = 0.f;
    float want_dx = xs[0] - x1, want_w = widths[0];
    float want_a = 0.f;
    if (active_slot >= 0 && active_slot < n) {
        want_dx = xs[active_slot] - x1;
        want_w = widths[active_slot];
        want_a = 1.f;
    }
    if (init == 0.f) { init = 1.f; shown_dx = want_dx; shown_w = want_w; }
    shown_dx += (want_dx - shown_dx) * (1.f - expf(-26.f * dt));
    shown_w += (want_w - shown_w) * (1.f - expf(-26.f * dt));
    shown_a += (want_a - shown_a) * (1.f - expf(-26.f * dt));
    if (shown_a > 0.004f) {
        float sx = x1 + shown_dx;
        dl->AddRectFilled(ImVec2(sx, top), ImVec2(sx + shown_w - S(1.f), top + bar_h),
                          col(C_TabIndicator, alpha * shown_a), S(2.f), ImDrawFlags_RoundCornersTop);
    }
    (void)u;
    (void)f;
}

// ---------------------------------------------------------------------------
//  Header: search box
// ---------------------------------------------------------------------------
static void draw_search_box(ImDrawList* dl, float dt, float alpha, Ui& u, ImVec2 a, ImVec2 b) {
    WState& s = state(ID_HDR + 1);
    frame_rect(dl, a, b, colmix(C_SearchBorder, C_Accent, s.v[0] * 0.8f, alpha),
               colmix(C_SearchBg, C_Accent, s.v[0] * 0.08f, alpha), S(2.f));

    ImGui::PushID(ID_HDR + 1);
    ImGui::SetCursorScreenPos(ImVec2(a.x + S(1.f), a.y + S(1.f)));
    ImGui::SetNextItemWidth((b.x - a.x) - S(2.f));
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(S(6.f), S(1.f)));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 0.f);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.f);
    ImGui::PushStyleColor(ImGuiCol_FrameBg, IM_COL32(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, IM_COL32(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_FrameBgActive, IM_COL32(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_Text, col(C_SearchText, alpha));
    ImGui::PushStyleColor(ImGuiCol_TextSelectedBg, col(C_Accent, alpha * 0.32f));
    bool submitted = ImGui::InputText("##search", g_search, sizeof(g_search),
                                      ImGuiInputTextFlags_EnterReturnsTrue);
    bool focused = ImGui::IsItemActive();
    bool hovered = ImGui::IsItemHovered();
    ImGui::PopStyleColor(5);
    ImGui::PopStyleVar(3);
    ImGui::PopID();

    float want = focused ? 1.f : (hovered ? 0.5f : 0.f);
    float d = want - s.v[0];
    if (d > 0.0005f || d < -0.0005f) s.v[0] += d * (1.f - expf(-22.f * dt));
    else s.v[0] = want;

    if (!g_search[0] && !focused) {
        ImFont* f = font_regular();
        dl->AddText(f, f->FontSize, ImVec2(a.x + S(6.f), snapf(a.y + S(2.f))),
                    col(C_SearchPlaceholder, alpha), "search settings");
    }
    if (focused || submitted) {
        State& st = state_mut();
        if (st.tab != TOP_Search) {
            st.tab = TOP_Search;
            st.sub = 0;
        }
    }
    (void)u;
}

// ---------------------------------------------------------------------------
//  Sub tab bar (default style)
// ---------------------------------------------------------------------------
static void draw_sub_tabs(ImDrawList* dl, float dt, float alpha, const MPage* pages, int npages,
                          float strip_top, float strip_bot, float x0, int active) {
    ImFont* f = font_regular();
    const float pad_x = S(8.f);
    const float gap   = S(4.f);
    const float h     = strip_bot - strip_top;
    float xs[48], ws[48];
    float x = x0;
    for (int i = 0; i < npages && i < 48; ++i) {
        ws[i] = text_width(pages[i].name) + pad_x * 2.f;
        xs[i] = x;
        x += ws[i] + gap;
    }

    for (int i = 0; i < npages && i < 48; ++i) {
        ImVec2 a(xs[i], strip_top), b(xs[i] + ws[i], strip_bot);
        Hit hh = hit(ID_SUB + i, a, b);
        WState& s = state(ID_SUB + i);
        float want = hh.hovered ? 1.f : 0.f;
        float d = want - s.v[0];
        if (d > 0.0005f || d < -0.0005f) s.v[0] += d * (1.f - expf(-20.f * dt));
        else s.v[0] = want;
        if (hh.clicked) { state_mut().sub = i; g_scroll[0] = g_scroll[1] = 0.f; }
        if (i != active && s.v[0] > 0.01f)
            fill_rect(dl, ImVec2(a.x, a.y + S(3.f)), b,
                      with_alpha(col(C_SubTabBgActive, alpha), s.v[0] * 0.55f), 0.f);
    }

    static float shown_dx2 = 0.f, shown_w = 0.f, shown_a = 0.f, init2 = 0.f;
    float want_x = x0, want_w = S(30.f), want_a = 0.f;
    if (active >= 0 && active < npages && active < 48) {
        want_x = xs[active]; want_w = ws[active]; want_a = 1.f;
    }
    float want_dx2 = want_x - x0;
    if (init2 == 0.f) { init2 = 1.f; shown_dx2 = want_dx2; shown_w = want_w; }
    shown_dx2 += (want_dx2 - shown_dx2) * (1.f - expf(-28.f * dt));
    shown_w += (want_w - shown_w) * (1.f - expf(-28.f * dt));
    shown_a += (want_a - shown_a) * (1.f - expf(-28.f * dt));
    float shown_x = x0 + shown_dx2;

    // The selected page is a tab that hangs from the strip: an accent rule on
    // its top edge and a dark body running down into the panel area so the two
    // read as one surface.
    if (shown_a > 0.004f) {
        float ax = snapf(shown_x), bx = snapf(shown_x + shown_w);
        float ay = snapf(strip_top + S(3.f)), by = snapf(strip_bot) + S(1.f);
        const float bar_h = S(2.f);
        dl->AddRectFilled(ImVec2(ax, ay + bar_h), ImVec2(bx, by),
                          col(C_SubTabBgActive, alpha * shown_a), S(2.f), ImDrawFlags_RoundCornersTop);
        hairline_v(dl, ax, ay + bar_h + 1.f, by, with_alpha(col(C_BorderLight, alpha), 0.45f * shown_a));
        hairline_v(dl, bx - 1.f, ay + bar_h + 1.f, by, with_alpha(col(C_BorderLight, alpha), 0.45f * shown_a));
        // 2px indicator, the lower row at half strength with a soft left edge
        ImU32 ic = col(C_SubTabIndicator, alpha * shown_a);
        float ibx = bx - S(1.f);
        fill_rect(dl, ImVec2(ax + 1.f, ay), ImVec2(bx, ay + 1.f), ic, 0.f);
        fill_rect(dl, ImVec2(ax, ay), ImVec2(ax + 1.f, ay + 1.f), with_alpha(ic, 0.93f), 0.f);
        fill_rect(dl, ImVec2(bx, ay), ImVec2(bx + 1.f, ay + 1.f), with_alpha(ic, 0.09f), 0.f);
        fill_rect(dl, ImVec2(ax + 1.f, ay + 1.f), ImVec2(ibx, ay + 2.f), with_alpha(ic, 0.487f), 0.f);
        fill_rect(dl, ImVec2(ax, ay + 1.f), ImVec2(ax + 1.f, ay + 2.f), with_alpha(ic, 0.50f), 0.f);
        fill_rect(dl, ImVec2(ax - 1.f, ay + 1.f), ImVec2(ax, ay + 2.f), with_alpha(ic, 0.34f), 0.f);
        fill_rect(dl, ImVec2(ibx, ay + 1.f), ImVec2(ibx + 1.f, ay + 2.f), with_alpha(ic, 0.50f), 0.f);
    }

    for (int i = 0; i < npages && i < 48; ++i) {
        bool act = (i == active);
        ImU32 tc = act ? col(C_SubTabTextActive, alpha * shown_a)
                       : colmix(C_SubTabText, C_TabTextHover, state(ID_SUB + i).v[0], alpha);
        if (act && shown_a < 0.01f) continue;
        draw_text_aligned(dl, ImVec2(xs[i], snapf(strip_top + S(4.f))), ws[i], pages[i].name, tc, TA_Center);
    }
    (void)h;
    (void)f;
}

// ---------------------------------------------------------------------------
//  Sidebar (nested style)
// ---------------------------------------------------------------------------
struct SideEntry { bool header; const char* label; int top; int sub; };

static int sidebar_entries(SideEntry* out) {
    int n = 0;
    if (!g_clean_ui) {
        for (int t = 0; t < 3; ++t) {
            out[n++] = SideEntry{ true, kTops[t].name, t, -1 };
            for (int p = 0; p < kTops[t].npages; ++p)
                out[n++] = SideEntry{ false, kTops[t].pages[p].name, t, p };
        }
        out[n++] = SideEntry{ true,  "players",  TOP_Players, -1 };
        out[n++] = SideEntry{ false, "player list", TOP_Players, 0 };
    }
    // Settings is always present, including the clean UI.
    out[n++] = SideEntry{ true,  "settings", TOP_Settings, -1 };
    out[n++] = SideEntry{ false, "theme / ui settings", TOP_Settings, 0 };
    out[n++] = SideEntry{ false, "settings", TOP_Settings, 1 };
    if (!g_clean_ui) {
        out[n++] = SideEntry{ true,  "search", TOP_Search, -1 };
        out[n++] = SideEntry{ false, "search settings", TOP_Search, 0 };
    }
    return n;
}

static void draw_sidebar(ImDrawList* dl, float dt, float alpha, ImVec2 a, ImVec2 b, int cur_top, int cur_sub) {
    fill_rect(dl, a, b, col(C_SidebarBg, alpha), 0.f);

    SideEntry ent[80];
    int n = sidebar_entries(ent);

    const float row_h = S(design::kSidebarRow);
    float content_h = (float)n * row_h + S(8.f);
    float view_h = b.y - a.y;
    float max_scroll = maxf(0.f, content_h - view_h);

    bool hovering = ImGui::IsMouseHoveringRect(a, b) && !ui_popup_blocking();
    if (hovering && ImGui::GetIO().MouseWheel != 0.f)
        g_scroll[4] = clampf(g_scroll[4] - ImGui::GetIO().MouseWheel * S(26.f), 0.f, max_scroll);
    float scroll = clampf(g_scroll[4], 0.f, max_scroll);

    // Which group (header) owns the selected item, and on which entry the
    // accent branch stops.
    bool grp_act[80] = { false };
    int  grp_sel[80];
    for (int i = 0; i < n; ++i) {
        grp_sel[i] = -1;
        if (!ent[i].header) continue;
        for (int j = i + 1; j < n && !ent[j].header; ++j) {
            if (ent[j].top == cur_top && ent[j].sub == cur_sub) { grp_act[i] = true; grp_sel[i] = j; }
        }
    }

    dl->PushClipRect(a, b, true);
    ImFont* f = font_regular();
    float y = a.y - S(3.f) - scroll;

    int cur_grp = -1;
    for (int i = 0; i < n; ++i) {
        const SideEntry& e = ent[i];
        if (e.header) {
            cur_grp = i;
            if (i > 0) y += S(6.f);   // air between groups
            if (y + row_h > a.y - 1.f && y < b.y + 1.f) {
                ImU32 gc = grp_act[i] ? col(C_TextBright, alpha) : col(C_SidebarGroupText, alpha);
                dl->AddText(f, f->FontSize, ImVec2(a.x + S(15.f), floorf(y + (row_h - f->FontSize) * 0.5f)),
                            gc, e.label);
            }
            y += row_h;
            continue;
        }

        bool act = (e.top == cur_top && e.sub == cur_sub);
        bool on_branch = (cur_grp >= 0) && grp_act[cur_grp] && (grp_sel[cur_grp] < 0 || i <= grp_sel[cur_grp]);
        ImU32 guide = on_branch ? col(C_Accent, alpha) : col(C_SidebarGuide, alpha);

        float gx = a.x + S(17.f);
        float cy = y + row_h * 0.5f;
        bool more = (i + 1 < n) && !ent[i + 1].header;
        if (act) {
            // accent branch stops at the row tick, then the normal guide
            // continues to the next entry
            hairline_v(dl, gx, y, cy + S(2.f), col(C_Accent, alpha));
            if (more && cy + S(3.f) < y + row_h)
                hairline_v(dl, gx, cy + S(3.f), y + row_h, col(C_SidebarGuide, alpha));
        } else {
            hairline_v(dl, gx, y + S(1.f), more ? y + row_h : cy + S(2.f),
                       on_branch ? col(C_Accent, alpha) : col(C_SidebarGuide, alpha));
        }
        hairline_h(dl, gx, gx + S(6.f), cy + S(2.f), guide);

        float tx = a.x + S(27.f);
        float tw = text_width(e.label) + S(8.f);

        Hit hh = hit(ID_SIDE + i, ImVec2(a.x, y), ImVec2(b.x - S(4.f), y + row_h));
        WState& s = state(ID_SIDE + i);
        float want = hh.hovered ? 1.f : 0.f;
        float d = want - s.v[0];
        if (d > 0.0005f || d < -0.0005f) s.v[0] += d * (1.f - expf(-22.f * dt));
        else s.v[0] = want;

        if (hh.clicked) {
            State& st = state_mut();
            st.tab = e.top;
            st.sub = (e.sub >= 0) ? e.sub : 0;
            g_scroll[0] = g_scroll[1] = g_scroll[2] = g_scroll[3] = 0.f;
        }

        if (act) {
            // accent pill (reference: a 40% accent fill, rounded, no border)
            fill_rect(dl, ImVec2(tx - S(4.f), y + S(3.f)), ImVec2(tx - S(4.f) + tw, y + S(23.f)),
                      with_alpha(col(C_Accent, alpha), 0.40f), S(2.f));
        } else if (s.v[0] > 0.01f) {
            fill_rect(dl, ImVec2(tx - S(4.f), y + S(3.f)), ImVec2(tx - S(4.f) + tw, y + S(23.f)),
                      with_alpha(col(C_SidebarItemHover, alpha), s.v[0] * 0.9f), S(2.f));
        }
        ImU32 tc = act ? col(C_TabTextActive, alpha) : colmix(C_SidebarItemText, C_Text, s.v[0], alpha);
        dl->AddText(f, f->FontSize, ImVec2(tx, floorf(cy - f->FontSize * 0.5f)), tc, e.label);
        y += row_h;
    }
    dl->PopClipRect();
}

// ---------------------------------------------------------------------------
//  Configuration list (settings -> configuration)
// ---------------------------------------------------------------------------
static void refresh_configs() {
    g_config_count = config_list(g_config_names, kMaxConfigs);
    g_configs_loaded = true;
    if (g_config_sel >= g_config_count) g_config_sel = g_config_count ? g_config_count - 1 : 0;
}
static void cfg_msg(const char* m) {
    str_copy(g_cfg_msg, sizeof(g_cfg_msg), m);
    g_cfg_msg_t = 2.5f;
}

// Places two buttons side by side across the current content width.
static void button_pair(Ui& u, const char* l0, ImGuiID id0, const char* l1, ImGuiID id1, bool* out0, bool* out1) {
    float half = (u.avail() - S(6.f)) * 0.5f;
    float yy = u.y;
    float ind = u.indent;
    if (out0) *out0 = u.button(l0, id0, ImVec2(half, 0.f));
    else u.button(l0, id0, ImVec2(half, 0.f));
    float after = u.y;
    u.y = yy;
    u.indent = ind + half + S(6.f);
    if (out1) *out1 = u.button(l1, id1, ImVec2(half, 0.f));
    else u.button(l1, id1, ImVec2(half, 0.f));
    u.indent = ind;
    u.y = maxf(after, u.y);
}

static void draw_config_section(Ui& u) {
    if (g_cfg_msg_t > 0.f) {
        ImFont* f = font_regular();
        u.dl->AddText(f, f->FontSize, ImVec2(u.x, u.y), col(C_Accent, u.a * clampf(g_cfg_msg_t, 0.f, 1.f)), g_cfg_msg);
    }
    u.skip(S(design::kLabelH));

    if (!g_configs_loaded) refresh_configs();

    const float row = S(design::kRowH);
    const float list_h = row * 5.f;
    ImVec2 la(u.bg_x0 + S(2.f), u.y), lb(u.bg_x1 - S(2.f), u.y + list_h);
    frame_rect(u.dl, la, lb, col(C_Border, u.a), with_alpha(col(C_Shadow, u.a), 0.55f), S(design::kRadius));

    u.dl->PushClipRect(la, lb, true);
    ImFont* f = font_regular();
    if (g_config_count == 0)
        u.dl->AddText(f, f->FontSize, ImVec2(la.x + S(7.f), la.y + S(4.f)), col(C_TextMuted, u.a), "no configs saved yet");

    for (int i = 0; i < g_config_count; ++i) {
        float ry = la.y + S(1.f) + (float)i * row;
        if (ry > lb.y) break;
        ImGuiID id = ID_CFG + 0x10u + i;
        Hit hh = hit(id, ImVec2(la.x + 1.f, ry), ImVec2(lb.x - 1.f, ry + row));
        if (hh.clicked) g_config_sel = i;
        if (hh.doubleclick) {
            if (config_load(g_config_names[i])) cfg_msg("config loaded");
            else cfg_msg("load failed");
        }
        WState& s = state(id);
        float want = (hh.hovered || i == g_config_sel) ? 1.f : 0.f;
        float d = want - s.v[0];
        if (d > 0.0005f || d < -0.0005f) s.v[0] += d * (1.f - expf(-22.f * u.dt));
        else s.v[0] = want;
        if (s.v[0] > 0.004f)
            fill_rect(u.dl, ImVec2(la.x + 1.f, ry), ImVec2(lb.x - 1.f, ry + row),
                      with_alpha(col(C_ItemBgHover, u.a), s.v[0]), 0.f);
        if (i == g_config_sel)
            fill_rect(u.dl, ImVec2(la.x + 1.f, ry + S(2.f)), ImVec2(la.x + S(3.f), ry + row - S(2.f)), col(C_Accent, u.a), 0.f);
        float ty = floorf(ry + (row - f->FontSize) * 0.5f);
        u.dl->AddText(f, f->FontSize, ImVec2(la.x + S(8.f), ty),
                      i == g_config_sel ? col(C_TextBright, u.a) : col(C_Text, u.a), g_config_names[i]);
        if (str_ieq(settings().autoload_config, g_config_names[i]))
            u.dl->AddText(f, f->FontSize, ImVec2(lb.x - S(30.f), ty), col(C_Accent, u.a), "auto");
    }
    u.dl->PopClipRect();
    u.y = lb.y + S(6.f);

    {
        bool b0 = false, b1 = false;
        button_pair(u, "load", ID_CFG + 0x21u, "overwrite", ID_CFG + 0x22u, &b0, &b1);
        if (b0 && g_config_count && g_config_sel < g_config_count) {
            if (config_load(g_config_names[g_config_sel])) cfg_msg("config loaded");
            else cfg_msg("load failed");
        }
        if (b1) {
            const char* name = (g_config_count && g_config_sel < g_config_count) ? g_config_names[g_config_sel] : g_new_config;
            if (config_save(name)) { cfg_msg("config saved"); refresh_configs(); }
            else cfg_msg("save failed");
        }
    }

    Settings& s = settings();
    bool auto_on = s.config_autoload;
    u.toggle("autoload on inject", ID_CFG + 0x30u, &auto_on, "starts with this config");
    s.config_autoload = auto_on;

    u.text_input("new config", ID_CFG + 0x31u, g_new_config, sizeof(g_new_config), 0.f);

    {
        bool b0 = false, b1 = false;
        button_pair(u, "create", ID_CFG + 0x23u, "delete", ID_CFG + 0x24u, &b0, &b1);
        if (b0) {
            if (config_save(g_new_config)) {
                str_copy(s.autoload_config, kMaxConfigName, g_new_config);
                cfg_msg("config created");
                refresh_configs();
            } else cfg_msg("invalid name");
        }
        if (b1 && g_config_count && g_config_sel < g_config_count) {
            if (config_delete(g_config_names[g_config_sel])) { cfg_msg("config deleted"); refresh_configs(); }
            else cfg_msg("delete failed");
        }
    }
    u.skip(S(4.f));
}

// ---------------------------------------------------------------------------
//  UI preset list (theme / ui settings -> ui presets)
// ---------------------------------------------------------------------------
static bool preset_builtin(int i) { return i == 0 || i == 1; }

static bool preset_apply_entry(int i) {
    if (i == 0) { palette_default_orange(); return true; }
    if (i == 1) { palette_default_crimson(); return true; }
    if (i < 0 || i >= g_preset_count) return false;
    return preset_load(g_preset_names[i]);
}

static void refresh_presets() {
    char saved[kMaxConfigs][kMaxConfigName];
    int n = preset_list(saved, kMaxConfigs);
    str_copy(g_preset_names[0], kMaxConfigName, "orange");
    str_copy(g_preset_names[1], kMaxConfigName, "crimson");
    g_preset_count = 2;
    for (int i = 0; i < n && g_preset_count < kMaxConfigs; ++i) {
        if (str_ieq(saved[i], "orange") || str_ieq(saved[i], "crimson")) continue;
        str_copy(g_preset_names[g_preset_count++], kMaxConfigName, saved[i]);
    }
    g_presets_loaded = true;
    if (g_preset_sel >= g_preset_count) g_preset_sel = g_preset_count ? g_preset_count - 1 : 0;
}

static void preset_msg(const char* m) {
    str_copy(g_preset_msg, sizeof(g_preset_msg), m);
    g_preset_msg_t = 2.5f;
}

static void draw_preset_section(Ui& u) {
    if (g_preset_msg_t > 0.f) {
        ImFont* f = font_regular();
        u.dl->AddText(f, f->FontSize, ImVec2(u.x, u.y),
                      col(C_Accent, u.a * clampf(g_preset_msg_t, 0.f, 1.f)), g_preset_msg);
    }
    u.skip(S(design::kLabelH));

    if (!g_presets_loaded) refresh_presets();

    const float row = S(design::kRowH);
    const float list_h = row * 5.f;
    ImVec2 la(u.bg_x0 + S(2.f), u.y), lb(u.bg_x1 - S(2.f), u.y + list_h);
    frame_rect(u.dl, la, lb, col(C_Border, u.a), with_alpha(col(C_Shadow, u.a), 0.55f), S(design::kRadius));

    u.dl->PushClipRect(la, lb, true);
    ImFont* f = font_regular();
    if (g_preset_count == 0)
        u.dl->AddText(f, f->FontSize, ImVec2(la.x + S(7.f), la.y + S(4.f)),
                      col(C_TextMuted, u.a), "no presets saved yet");

    for (int i = 0; i < g_preset_count; ++i) {
        float ry = la.y + S(1.f) + (float)i * row;
        if (ry > lb.y) break;
        ImGuiID id = ID_PRESET + 0x10u + i;
        Hit hh = hit(id, ImVec2(la.x + 1.f, ry), ImVec2(lb.x - 1.f, ry + row));
        if (hh.clicked) g_preset_sel = i;
        if (hh.doubleclick) {
            if (preset_apply_entry(i)) {
                for (int k = 0; k < 8; ++k) { g_scroll[k] = 0.f; g_content_h[k] = 0.f; }
                preset_msg("preset loaded");
            } else preset_msg("load failed");
        }
        WState& st = state(id);
        float want = (hh.hovered || i == g_preset_sel) ? 1.f : 0.f;
        float d = want - st.v[0];
        if (d > 0.0005f || d < -0.0005f) st.v[0] += d * (1.f - expf(-22.f * u.dt));
        else st.v[0] = want;
        if (st.v[0] > 0.004f)
            fill_rect(u.dl, ImVec2(la.x + 1.f, ry), ImVec2(lb.x - 1.f, ry + row),
                      with_alpha(col(C_ItemBgHover, u.a), st.v[0]), 0.f);
        if (i == g_preset_sel)
            fill_rect(u.dl, ImVec2(la.x + 1.f, ry + S(2.f)), ImVec2(la.x + S(3.f), ry + row - S(2.f)),
                      col(C_Accent, u.a), 0.f);
        float ty = floorf(ry + (row - f->FontSize) * 0.5f);
        u.dl->AddText(f, f->FontSize, ImVec2(la.x + S(8.f), ty),
                      i == g_preset_sel ? col(C_TextBright, u.a) : col(C_Text, u.a),
                      g_preset_names[i]);
    }
    u.dl->PopClipRect();
    u.y = lb.y + S(6.f);

    {
        bool b0 = false, b1 = false;
        button_pair(u, "load", ID_PRESET + 0x21u, "overwrite", ID_PRESET + 0x22u, &b0, &b1);
        if (b0 && g_preset_count && g_preset_sel < g_preset_count) {
            if (preset_apply_entry(g_preset_sel)) {
                for (int k = 0; k < 8; ++k) { g_scroll[k] = 0.f; g_content_h[k] = 0.f; }
                preset_msg("preset loaded");
            } else preset_msg("load failed");
        }
        if (b1) {
            if (preset_builtin(g_preset_sel)) {
                preset_msg("built-in preset");
            } else {
                const char* name = (g_preset_count && g_preset_sel < g_preset_count)
                                       ? g_preset_names[g_preset_sel] : g_new_preset;
                if (preset_save(name)) { preset_msg("preset saved"); refresh_presets(); }
                else preset_msg("save failed");
            }
        }
    }

    u.text_input("new preset", ID_PRESET + 0x31u, g_new_preset, sizeof(g_new_preset), 0.f);

    {
        bool b0 = false, b1 = false;
        button_pair(u, "create", ID_PRESET + 0x23u, "delete", ID_PRESET + 0x24u, &b0, &b1);
        if (b0) {
            if (str_ieq(g_new_preset, "orange") || str_ieq(g_new_preset, "crimson")) {
                preset_msg("built-in name");
            } else if (preset_save(g_new_preset)) {
                preset_msg("preset created");
                refresh_presets();
            } else preset_msg("invalid name");
        }
        if (b1 && g_preset_count && g_preset_sel < g_preset_count) {
            if (preset_builtin(g_preset_sel)) {
                preset_msg("built-in preset");
            } else if (preset_delete(g_preset_names[g_preset_sel])) {
                preset_msg("preset deleted");
                refresh_presets();
            } else preset_msg("delete failed");
        }
    }
    u.skip(S(4.f));
}

// ---------------------------------------------------------------------------
//  Settings column
// ---------------------------------------------------------------------------
// Settings is split into two sub-pages so the appearance controls and the
// behaviour/config controls do not compete for the same column.
static const MPage kSettingsPages[] = {
    { "theme / ui settings", nullptr, 0, nullptr, 0 },
    { "settings",            nullptr, 0, nullptr, 0 },
};

static void draw_theme_page(Ui& u) {
    Settings& s = settings();

    u.section("ui style", ID_SET + 1, false);
    if (!ui::popup_active(ID_SET + 2)) g_slot_style = s.style;
    ui::popup_take_commit(ID_SET + 2, &g_slot_style);
    u.combo("layout", ID_SET + 2, &g_slot_style, "default|nested");
    if (g_slot_style != s.style) {
        s.style = g_slot_style;
        for (int i = 0; i < 8; ++i) { g_scroll[i] = 0.f; g_content_h[i] = 0.f; }
    }
    { float v = (float)s.ui_opacity; u.slider_float("menu opacity", ID_SET + 4, &v, 80.f, 255.f, "%.0f"); s.ui_opacity = (int)floorf(v + 0.5f); }

    u.text_input("ui name",  ID_SET + 7, s.ui_name,   sizeof(s.ui_name),   0.f);
    u.text_input("logo",     ID_SET + 8, s.logo,      sizeof(s.logo),      0.f);
    u.text_input("game name",ID_SET + 9, s.game_name, sizeof(s.game_name), 0.f);

    u.section("ui presets", ID_PRESET + 1, true);
    draw_preset_section(u);
}

static void draw_settings_page(Ui& u) {
    Settings& s = settings();

    u.section("invocation", ID_SET + 20, false);
    keybind_row(u, "ui toggle key", ID_SET + 21, &s.toggle_key);
    { bool b = s.block_input;   u.toggle("block game input", ID_SET + 22, &b); s.block_input = b; }
    { bool b = s.draw_cursor;   u.toggle("draw cursor",      ID_SET + 23, &b); s.draw_cursor = b; }

    u.section("overlays", ID_SET + 30);
    { bool b = s.watermark; u.toggle("watermark", ID_SET + 31, &b); s.watermark = b; }
    {
        if (!ui::popup_active(ID_SET + 32)) g_slot_corner = s.watermark_corner;
        ui::popup_take_commit(ID_SET + 32, &g_slot_corner);
        u.combo("watermark corner", ID_SET + 32, &g_slot_corner,
                "top left|top right|bottom left|bottom right");
        if (g_slot_corner != s.watermark_corner) {
            s.watermark_corner = g_slot_corner;
            s.watermark_x = -1.f;
            s.watermark_y = -1.f;
        }
    }
    { bool b = s.keybind_list; u.toggle("keybind list", ID_SET + 33, &b); s.keybind_list = b; }
    if (u.button("reset overlay positions", ID_SET + 34, ImVec2(0.f, 0.f))) {
        s.watermark_x = s.watermark_y = -1.f;
        s.keybind_x   = s.keybind_y   = -1.f;
    }
}

static void draw_config_page(Ui& u) {
    u.section("configuration", ID_SET + 40, false);
    draw_config_section(u);
}

// ---------------------------------------------------------------------------
//  UI colouring column
// ---------------------------------------------------------------------------
static void draw_colouring(Ui& u) {
    Settings& s = settings();

    // grouped colour list
    const char* last_group = nullptr;
    for (int i = 0; i < C_COUNT; ++i) {
        const ColorInfo& info = color_info(i);
        if (!last_group || !str_ieq(last_group, info.group)) {
            last_group = info.group;
            u.depth = 0;
            u.section(info.group, ID_COLOR + 0x100u + i, true);
        }
        u.depth = 0;
        u.color_slot(info.name, ID_COLOR + 0x200u + i, &s.colors[i]);
    }
}

// ---------------------------------------------------------------------------
//  Search results
// ---------------------------------------------------------------------------
static void draw_search_results(Ui& u, const char* query) {
    int idx = 0;
    bool any = false;
    ImFont* f = font_regular();

    if (!*query) {
        u.section("search settings", ID_SEARCH + 1, false);
        u.label("type in the box above to filter");
        u.label("every option across every tab");
        u.skip(S(6.f));
        u.section("how it works", ID_SEARCH + 2, true);
        u.label("results stay fully editable");
        u.label("tab / page shown on the right");
        return;
    }

    for (int t = 0; t < 3; ++t) {
        for (int p = 0; p < kTops[t].npages; ++p) {
            const MPage& pg = kTops[t].pages[p];
            for (int side = 0; side < 2; ++side) {
                const MGroup* groups = side == 0 ? pg.left : pg.right;
                int ng = side == 0 ? pg.nleft : pg.nright;
                for (int g = 0; g < ng; ++g) {
                    for (int i = 0; i < groups[g].n; ++i) {
                        const MItem& it = groups[g].items[i];
                        if (it.kind == W::Section || it.kind == W::Gap) continue;
                        if (!str_ifind(it.label, query)) continue;
                        if (!any) {
                            u.section("matching settings", ID_SEARCH + 1, false);
                            any = true;
                        }
                        if (it.kind != W::Label) {
                            char caption[96];
                            mb_snprintf(caption, sizeof(caption), "%s / %s", kTops[t].name, pg.name);
                            float cy = u.y + S(design::kLabelH) * 0.5f;
                            u.dl->AddText(f, f->FontSize,
                                          ImVec2(u.bg_x1 - S(design::kPanelPadX) - text_width(caption),
                                                 floorf(cy - f->FontSize * 0.5f)),
                                          col(C_TextMuted, u.a), caption);
                        }
                        draw_item(u, it, ID_SEARCH + 0x1000, idx++, false);
                    }
                }
            }
        }
    }
    if (!any) {
        u.section("matching settings", ID_SEARCH + 3, false);
        u.label("no matches");
    }
}

// ---------------------------------------------------------------------------
//  Player list column
// ---------------------------------------------------------------------------
static void draw_players(Ui& u) {
    u.section("player list", ID_ITEM + 0x7000, false);
    if (kDemoPlayerCount == 0) {
        u.label("no players");
        return;
    }
    ImFont* f = font_regular();
    for (int i = 0; i < kDemoPlayerCount; ++i) {
        const DemoPlayer& p = kDemoPlayers[i];
        const float h = S(design::kRowH);
        ImVec2 a0(u.bg_x0 + S(2.f), u.y), a1(u.bg_x1 - S(2.f), u.y + h);
        ImGuiID pid = ID_ITEM + 0x7100u + i;
        Hit hh = hit(pid, a0, a1);
        if (hh.clicked) g_player_action[i] = (g_player_action[i] + 1) % 3;

        WState& s = state(pid);
        float want = (hh.hovered || g_player_action[i]) ? 1.f : 0.f;
        float d = want - s.v[0];
        if (d > 0.0005f || d < -0.0005f) s.v[0] += d * (1.f - expf(-22.f * u.dt));
        else s.v[0] = want;

        fill_rect(u.dl, a0, a1, with_alpha(col(C_ItemBgHover, u.a), s.v[0] * 0.85f), S(design::kRadius));
        if (g_player_action[i] != 0) {
            int tag = (g_player_action[i] == 2) ? C_TextDisabled : C_Accent;
            fill_rect(u.dl, ImVec2(a0.x + S(1.f), a0.y + S(2.f)),
                      ImVec2(a0.x + S(3.f), a1.y - S(2.f)), col(tag, u.a), 0.f);
        }

        float cy = u.y + h * 0.5f;
        u.dl->AddText(f, f->FontSize, ImVec2(a0.x + S(8.f), floorf(cy - f->FontSize * 0.5f)), col(C_Text, u.a), p.name);
        char right[96];
        mb_snprintf(right, sizeof(right), "%s   %s", p.cls, p.sid);
        float rw = text_width(right);
        u.dl->AddText(f, f->FontSize, ImVec2(a1.x - S(7.f) - rw, floorf(cy - f->FontSize * 0.5f)), col(C_TextMuted, u.a), right);
        u.y += h;
    }
}

// ---------------------------------------------------------------------------
//  Column rendering
//
//  The reference stacks one bordered box per section inside each column, with a
//  small gap between them and the section band as the first row of every box.
// ---------------------------------------------------------------------------
static void panel_chrome(ImDrawList* dl, ImVec2 a, ImVec2 b, float alpha) {
    frame_rect(dl, a, b, col(C_PanelBorder, alpha), col(C_PanelBg, alpha), S(design::kRadius));
}

// A column with more content than fits shows a small centred chevron at the
// edge instead of a scrollbar; dragging it scrolls.
// Built out of explicit per-pixel rows so the AA matches the reference's
// 12/9/7/5/3/1 stepped triangle.
static void scroll_arrow(ImDrawList* dl, float cx, float y, bool down, float t, float alpha) {
    static const unsigned char shape[6][12] = {
        { 15, 50, 50, 50, 50, 50, 50, 50, 50, 50, 70, 33 },
        { 15, 86, 100, 100, 100, 100, 100, 100, 93, 9, 0, 0 },
        { 15, 86, 100, 100, 100, 100, 93, 9, 0, 0, 0, 0 },
        { 15, 86, 100, 100, 93, 9, 0, 0, 0, 0, 0, 0 },
        { 15, 86, 93, 9, 0, 0, 0, 0, 0, 0, 0, 0 },
        { 15, 9, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    };
    static const int w[6] = { 12, 10, 8, 6, 4, 2 };
    ImU32 c = colmix(C_TextDim, C_Text, t, alpha);
    int cc = (int)floorf(cx) - 1;
    for (int i = 0; i < 6; ++i) {
        float yy = down ? (y - (float)(5 - i)) : (y + (float)(5 - i));
        int left = cc - 5 + i;
        for (int k = 0; k < w[i]; ++k) {
            unsigned char f = shape[i][k];
            if (!f) continue;
            fill_rect(dl, ImVec2((float)(left + k), snapf(yy)),
                      ImVec2((float)(left + k) + 1.f, snapf(yy) + 1.f),
                      with_alpha(c, (float)f / 100.f), 0.f);
        }
    }
}

struct ColumnBox { const MItem* items; int n; int id_base; };

static float box_h(const ColumnBox& b) {
    float h = S(1.f) + S(design::kPanelPadB);
    for (int i = 0; i < b.n; ++i) h += item_height(b.items[i]);
    return h;
}

// Content height is recomputed from the layout every frame rather than kept as
// a running maximum: a page that used to be tall must not leave a scrollbar
// behind on a page that fits.
static float column_scroll_content(int slot, float measured) {
    if (measured <= 0.f) return g_content_h[slot];
    if (g_content_h[slot] <= 0.f) g_content_h[slot] = measured;
    else g_content_h[slot] += (measured - g_content_h[slot]) * 0.5f;
    return g_content_h[slot];
}

// Splits the column into bordered boxes: a new box begins at every section.
static int build_boxes(const MGroup* groups, int ngroups, ColumnBox* out, int max_boxes) {
    int nb = 0;
    for (int g = 0; g < ngroups && nb < max_boxes; ++g) {
        const MItem* it = groups[g].items;
        const int n = groups[g].n;
        int start = 0;
        for (int i = 1; i <= n; ++i) {
            if (i == n || it[i].kind == W::Section) {
                if (nb < max_boxes) {
                    out[nb].items = it + start;
                    out[nb].n = i - start;
                    out[nb].id_base = g * 128 + start;
                    ++nb;
                }
                start = i;
            }
        }
    }
    return nb;
}

static void draw_item_range(Ui& u, const ColumnBox& b, ImGuiID idbase) {
    for (int i = 0; i < b.n; ++i)
        draw_item(u, b.items[i], idbase, b.id_base + i, i == 0);
}

// Draws (and lets you drag) the chevron that stands in for a scrollbar.
static void scroll_affordance(ImDrawList* dl, float dt, float alpha, ImVec2 col_a, ImVec2 col_b,
                             int slot, float content, float view_h, float scroll, bool hovered,
                             bool pad_bottom) {
    (void)pad_bottom;
    const float maxs = maxf(0.f, content - view_h);
    if (maxs <= S(1.f)) return;

    const float cx = floorf((col_a.x + col_b.x) * 0.5f);
    const float ay = col_b.y - S(4.f);
    const float ty = col_a.y + S(4.f);
    const bool more = scroll < maxs - S(1.f);
    const bool less = scroll > S(1.f);

    Hit hd = hit(ID_SCROLL + slot, ImVec2(cx - S(8.f), ay - S(8.f)), ImVec2(cx + S(8.f), ay + S(6.f)));
    Hit hu = hit(ID_SCROLL + slot + 64, ImVec2(cx - S(8.f), ty - S(6.f)), ImVec2(cx + S(8.f), ty + S(8.f)));
    if (hd.held)  g_scroll[slot] = clampf(g_scroll[slot] + ImGui::GetIO().MouseDelta.y * S(3.f), 0.f, maxs);
    if (hu.held)  g_scroll[slot] = clampf(g_scroll[slot] + ImGui::GetIO().MouseDelta.y * S(3.f), 0.f, maxs);

    WState& s1 = state(ID_SCROLL + slot);
    WState& s2 = state(ID_SCROLL + slot + 64);
    float w1 = (hd.hovered || hd.held) ? 1.f : (hovered ? 0.5f : 0.f);
    float w2 = (hu.hovered || hu.held) ? 1.f : (hovered ? 0.5f : 0.f);
    s1.v[0] += (w1 - s1.v[0]) * (1.f - expf(-18.f * dt));
    s2.v[0] += (w2 - s2.v[0]) * (1.f - expf(-18.f * dt));

    if (more) scroll_arrow(dl, cx, ay, true, s1.v[0], alpha);
    if (less) scroll_arrow(dl, cx, ty, false, s2.v[0], alpha);
}

// Renders the column as stacked bordered group boxes inside a scrolling clip.
static void draw_group_column(ImDrawList* dl, float dt, float alpha, ImVec2 col_a, ImVec2 col_b,
                             const MGroup* groups, int ngroups, int slot, ImGuiID idbase) {
    ColumnBox boxes[48];
    int nb = build_boxes(groups, ngroups, boxes, 48);
    if (nb == 0) return;

    const float view_h = col_b.y - col_a.y;
    float total = 0.f;
    for (int i = 0; i < nb; ++i) {
        total += box_h(boxes[i]);
        if (i + 1 < nb) total += S(design::kBoxGap);
    }
    float content = column_scroll_content(slot, total);

    bool hovered = ImGui::IsMouseHoveringRect(col_a, col_b) && !ui_popup_blocking();
    if (hovered && ImGui::GetIO().MouseWheel != 0.f)
        g_scroll[slot] = clampf(g_scroll[slot] - ImGui::GetIO().MouseWheel * S(30.f), 0.f,
                                maxf(0.f, content - view_h));
    float scroll = clampf(g_scroll[slot], 0.f, maxf(0.f, content - view_h));

    dl->PushClipRect(col_a, col_b, true);
    float y = col_a.y - scroll;

    for (int i = 0; i < nb; ++i) {
        float bh = box_h(boxes[i]);
        ImVec2 ba(col_a.x, y), bb(col_b.x, y + bh);

        if (bb.y > col_a.y - S(1.f) && ba.y < col_b.y + S(1.f)) {
            dl->PushClipRect(ImVec2(snapf(ba.x), maxf(snapf(ba.y), col_a.y)),
                             ImVec2(snapf(bb.x), minf(snapf(bb.y), col_b.y)), true);
            panel_chrome(dl, ba, bb, alpha);

            Ui u;
            u.reset(dl, ba.x + S(design::kPanelPadX), 0.f,
                    (bb.x - ba.x) - S(design::kPanelPadX * 2.f), dt, alpha);
            u.bg_x0 = snapf(ba.x) + S(1.f);
            u.bg_x1 = snapf(bb.x) - S(1.f);
            u.y = snapf(ba.y) + S(1.f);
            draw_item_range(u, boxes[i], idbase);
            u.guide_close_from(0);
            dl->PopClipRect();
        }
        y += bh + S(design::kBoxGap);
    }

    // The reference fades the bottom of a column that has more content than
    // fits, instead of drawing a hard cut.
    if (content > view_h + S(2.f)) {
        ImU32 sky = with_alpha(col(C_ContainerBg, alpha), 0.f);
        ImU32 sko = col(C_ContainerBg, alpha);
        dl->AddRectFilledMultiColor(ImVec2(col_a.x, col_b.y - S(28.f)), ImVec2(col_b.x, col_b.y),
                                    sky, sky, sko, sko);
    }

    dl->PopClipRect();

    scroll_affordance(dl, dt, alpha, col_a, col_b, slot, content, view_h, scroll, hovered, true);
}

// Renders arbitrary column content inside a single full-height panel box.
static void draw_custom_column(ImDrawList* dl, float dt, float alpha, ImVec2 col_a, ImVec2 col_b,
                               int slot, void (*body)(Ui&, void*), void* ctx) {
    float view_h = col_b.y - col_a.y;
    float content = g_content_h[slot] > 0.f ? g_content_h[slot] : view_h;

    bool hovered = ImGui::IsMouseHoveringRect(col_a, col_b) && !ui_popup_blocking();
    if (hovered && ImGui::GetIO().MouseWheel != 0.f)
        g_scroll[slot] = clampf(g_scroll[slot] - ImGui::GetIO().MouseWheel * S(30.f), 0.f,
                                maxf(0.f, content - view_h));
    float scroll = clampf(g_scroll[slot], 0.f, maxf(0.f, content - view_h));

    panel_chrome(dl, col_a, col_b, alpha);
    dl->PushClipRect(ImVec2(col_a.x + 1.f, col_a.y + 1.f), ImVec2(col_b.x - 1.f, col_b.y - 1.f), true);

    Ui u;
    u.reset(dl, col_a.x + S(design::kPanelPadX), 0.f,
            (col_b.x - col_a.x) - S(design::kPanelPadX * 2.f), dt, alpha);
    u.bg_x0 = col_a.x + S(1.f);
    u.bg_x1 = col_b.x - S(1.f);
    u.y = snapf(col_a.y + S(1.f)) - scroll;
    const float content_top = snapf(col_a.y + S(1.f));

    body(u, ctx);

    float measured = (u.y - content_top) + scroll + S(design::kPanelPadB);
    if (measured > g_content_h[slot]) g_content_h[slot] = measured;
    else g_content_h[slot] += (measured - g_content_h[slot]) * 0.4f;

    if (g_content_h[slot] > view_h + S(2.f)) {
        ImU32 sky = with_alpha(col(C_ContainerBg, alpha), 0.f);
        ImU32 sko = col(C_ContainerBg, alpha);
        dl->AddRectFilledMultiColor(ImVec2(col_a.x, col_b.y - S(28.f)), ImVec2(col_b.x, col_b.y),
                                    sky, sky, sko, sko);
    }

    dl->PopClipRect();

    scroll_affordance(dl, dt, alpha, col_a, col_b, slot, g_content_h[slot], view_h, scroll,
                      hovered, false);
}

static void body_theme(Ui& u, void*) { draw_theme_page(u); }
static void body_settings(Ui& u, void*) { draw_settings_page(u); }
static void body_config(Ui& u, void*) { draw_config_page(u); }
static void body_colouring(Ui& u, void*) { draw_colouring(u); }
static void body_players(Ui& u, void*) { draw_players(u); }
static void body_search(Ui& u, void* ctx) { draw_search_results(u, (const char*)ctx); }

// ---------------------------------------------------------------------------
//  Menu frame
// ---------------------------------------------------------------------------
void menu_draw(ImDrawList* dl, float dt) {
    ImGuiIO& io = ImGui::GetIO();
    Settings& s = settings();
    State& st = state_mut();
    if (g_clean_ui) {
        if (st.tab != TOP_Settings) { st.tab = TOP_Settings; st.sub = 0; }
        if (st.sub < 0 || st.sub > 1) st.sub = 0;
    }
    ImFont* f = font_regular();
    if (!f) return;

    const float rate_open = s.reduce_motion ? 1e9f : 18.f * clampf(s.anim_speed, 0.2f, 3.f);
    if (st.menu_open) {
        float d = 1.f - g_open_anim;
        if (d < 0.0005f) g_open_anim = 1.f;
        else g_open_anim += d * (1.f - expf(-rate_open * dt));
    } else {
        g_open_anim -= dt * (s.reduce_motion ? 100.f : 13.f * clampf(s.anim_speed, 0.2f, 3.f));
        if (g_open_anim < 0.002f) g_open_anim = 0.f;
    }
    float t = g_open_anim;
    st.menu_anim = t;

    if (!st.menu_open) ui::popup_close();
    if (t <= 0.001f) return;

    const float kk = 0.965f + 0.035f * ease_out_cubic(t);
    const float w = S(s.menu_w) * kk;
    const float h = S(s.menu_h) * kk;

    float x = (s.menu_x >= 0.f) ? s.menu_x : floorf((io.DisplaySize.x - w) * 0.5f);
    float y = (s.menu_y >= 0.f) ? s.menu_y : floorf((io.DisplaySize.y - h) * 0.5f);
    x = clampf(x, 0.f, maxf(0.f, io.DisplaySize.x - w));
    y = clampf(y, 0.f, maxf(0.f, io.DisplaySize.y - h));

    ImVec2 w0(x, y), w1(x + w, y + h);
    float alpha = t * (clampf((float)s.ui_opacity, 0.f, 255.f) / 255.f);

    ui_set_menu_rect(w0, w1);

    shadow_rect(dl, w0, w1, S(design::kRadius), alpha * 0.9f);
    frame_rect(dl, w0, w1, col(C_WindowBorder, alpha), col(C_WindowBg, alpha), S(design::kRadius));

    const float pad = S(design::kWindowPad);
    const float hdr_h = S(design::kHeaderH);
    float inner_x0 = w0.x + pad;
    float inner_x1 = w1.x - pad;
    const bool nested = (s.style == Style_Nested);

    Ui u;
    u.reset(dl, inner_x0, 0.f, inner_x1 - inner_x0, dt, alpha);

    // ---------------------------------------------------------------- header
    ImVec2 h0(w0.x + S(design::kHeaderPadX), w0.y);
    ImVec2 h1(w1.x, w0.y + hdr_h);
    {
        const float sw = S(220.f);
        const float sh = S(design::kSearchH);
        const float s1x = w1.x - S(8.f);
        const float s0x = s1x - sw;
        const float s0y = w0.y + floorf((hdr_h - sh) * 0.5f);
        const bool show_search = !g_clean_ui;
        const float tabs_right = show_search ? (s0x - S(9.f)) : (s1x - S(1.f));

        // The drag strip stops short of the tab buttons and the search box, or
        // it would claim the press and they would never see a click.
        const float tabs_x_drag = nested
                                      ? (show_search ? s0x : (s1x - S(1.f)))
                                      : (tabs_right - S(4.f) - top_tabs_width());
        const float drag_right = nested
                                     ? (show_search ? (s0x - S(4.f)) : (s1x - S(1.f)))
                                     : (tabs_x_drag - S(2.f));
        Hit drag = hit(ID_DRAG, ImVec2(w0.x + S(1.f), w0.y + S(1.f)),
                       ImVec2(maxf(drag_right, w0.x + S(60.f)), w0.y + hdr_h));
        if (drag.held) {
            s.menu_x = clampf(x + io.MouseDelta.x, 0.f, maxf(0.f, io.DisplaySize.x - w));
            s.menu_y = clampf(y + io.MouseDelta.y, 0.f, maxf(0.f, io.DisplaySize.y - h));
            x = s.menu_x; y = s.menu_y;
            w0 = ImVec2(x, y); w1 = ImVec2(x + w, y + h);
            h0 = ImVec2(w0.x + S(design::kHeaderPadX), w0.y);
            h1 = ImVec2(w1.x, w0.y + hdr_h);
            ui_set_menu_rect(w0, w1);
        }

        fill_rect(dl, ImVec2(w0.x + S(1.f), w0.y + S(1.f)), ImVec2(w1.x - S(1.f), w0.y + hdr_h),
                  col(C_WindowBg, alpha), 0.f);

        // Brand block. It shares the row with the tab strip, so it is measured
        // and ellipsised instead of being allowed to run underneath the tabs.
        float tx = h0.x;
        float tyc = snapf(w0.y + S(7.f));
        const float brand_right = nested
                                      ? (show_search ? (s0x - S(12.f)) : (s1x - S(1.f)))
                                      : (show_search
                                             ? (s0x - S(13.f) - top_tabs_width() - S(10.f))
                                             : (s1x - S(1.f) - top_tabs_width() - S(10.f)));
        float brand_avail = brand_right - tx;
        if (brand_avail > S(20.f)) {
            char logo[96], name[96], claim[160];
            str_copy(logo, sizeof(logo), s.logo);
            str_copy(name, sizeof(name), s.ui_name);
            str_copy(claim, sizeof(claim), s.game_name);

            float logo_w = logo[0] ? text_width(logo) + S(5.f) : 0.f;
            float claim_w = claim[0] ? text_width(claim) : 0.f;
            if (logo_w + claim_w + S(40.f) > brand_avail) claim_w = 0.f;   // drop it first
            float name_avail = brand_avail - logo_w - (claim_w > 0.f ? claim_w + S(12.f) : 0.f);
            char name2[96];
            ellipsize(name2, sizeof(name2), name, maxf(S(12.f), name_avail));

            if (logo[0] && logo_w <= brand_avail) {
                dl->AddText(f, f->FontSize, ImVec2(snapf(tx), tyc), col(C_TextBright, alpha), logo);
                tx += logo_w;
            }
            dl->AddText(f, f->FontSize, ImVec2(snapf(tx), tyc), col(C_TextBright, alpha), name2);
            tx += text_width(name2) + S(12.f);
            if (claim_w > 0.f && tx + claim_w <= brand_right)
                dl->AddText(f, f->FontSize, ImVec2(snapf(tx), tyc), col(C_TextDim, alpha), claim);
        }

        if (!nested)
            draw_top_tabs(dl, dt, alpha, u, tabs_right, w0.y + S(5.f), w0.y + hdr_h, st.tab);
        if (show_search)
            draw_search_box(dl, dt, alpha, u, ImVec2(s0x, s0y), ImVec2(s1x, s0y + sh));
    }

    // ------------------------------------------------------------ navigation
    const float top = w0.y + hdr_h;
    const float bottom = w1.y - pad;
    float cx0 = inner_x0;
    float cx1 = inner_x1;

    const MPage* pages = nullptr;
    int npages = 0;
    if (st.tab >= 0 && st.tab < 3) {
        pages = kTops[st.tab].pages;
        npages = kTops[st.tab].npages;
    } else if (st.tab == TOP_Settings) {
        pages = kSettingsPages;
        npages = 2;
    }
    if (npages > 0 && st.sub >= npages) st.sub = 0;
    {
        static int last_tab = -1, last_sub = -1, last_style = -1;
        if (st.tab != last_tab || st.sub != last_sub || s.style != last_style) {
            for (int i = 0; i < 8; ++i) { g_scroll[i] = 0.f; g_content_h[i] = 0.f; }
            last_tab = st.tab; last_sub = st.sub; last_style = s.style;
        }
    }

    // The content box: the header rule is its top edge, and everything below
    // lives inside it on a slightly darker ground.
    float cbox_x0 = inner_x0, cbox_x1 = inner_x1;
    const float side_w = S(design::kSidebarW);
    if (nested) cbox_x0 = w0.x + S(1.f) + side_w + S(1.f);

    frame_rect(dl, ImVec2(cbox_x0, top), ImVec2(cbox_x1, bottom),
               col(C_ContainerBorder, alpha), col(C_ContainerBg, alpha),
               S(design::kContainerRadius));
    // shadow line under the header, then a dark inner edge on the right
    fill_rect(dl, ImVec2(cbox_x0, top - S(1.f)), ImVec2(cbox_x1, top),
              col_u32(7.f / 255.f, 7.f / 255.f, 8.f / 255.f, alpha), 0.f);
    hairline_v(dl, snapf(cbox_x1), snapf(top + S(1.f)), snapf(bottom - S(1.f)),
               col_u32(5.f / 255.f, 5.f / 255.f, 5.f / 255.f, alpha));
    // a 1px dark edge sits just outside the content box on the left and bottom
    hairline_v(dl, snapf(cbox_x0 - S(1.f)), snapf(top + S(2.f)), snapf(bottom - S(2.f)),
               col(C_Shadow, alpha));
    hairline_h(dl, snapf(cbox_x0 + S(2.f)), snapf(cbox_x1 - S(2.f)), snapf(bottom),
               col(C_Shadow, alpha));

    float nav_top = top + S(1.f);
    if (!nested) {
        const float bar_top = nav_top;
        const float bar_bot = bar_top + S(design::kSubBarH);
        ImVec2 b0(cbox_x0 + S(1.f), bar_top), b1(cbox_x1 - S(1.f), bar_bot);
        fill_rect(dl, b0, b1, col(C_SubTabBarBg, alpha), 0.f);
        hairline_h(dl, b0.x, b1.x, snapf(bar_bot), col(C_ContainerBorder, alpha));
        if (pages) {
            dl->PushClipRect(ImVec2(b0.x, b0.y), ImVec2(b1.x, b1.y + S(2.f)), true);
            draw_sub_tabs(dl, dt, alpha, pages, npages, bar_top, bar_bot,
                          b0.x + S(12.f), st.sub);
            dl->PopClipRect();
        }
        nav_top = bar_bot + S(1.f);
    }

    const float panel_top = nav_top + S(design::kContainerPad);
    const float panel_bot = bottom - S(1.f) - S(design::kContainerPad);

    float cx_in0 = cbox_x0 + S(1.f);
    float cx_in1 = cbox_x1 - S(1.f);

    if (nested) {
        ImVec2 sa(w0.x + S(1.f), top + S(1.f)), sb(w0.x + S(1.f) + side_w, bottom - S(1.f));
        draw_sidebar(dl, dt, alpha, sa, sb, st.tab, st.sub);
        // A sidebar click can change tab/sub inside draw_sidebar(), after the
        // page pointer above was resolved. Refresh it before drawing content,
        // otherwise the new sub index indexes the previous tab's page array.
        if (st.tab >= 0 && st.tab < 3) {
            pages = kTops[st.tab].pages;
            npages = kTops[st.tab].npages;
        } else if (st.tab == TOP_Settings) {
            pages = kSettingsPages;
            npages = 2;
        } else {
            pages = nullptr;
            npages = 0;
        }
        if (npages > 0 && st.sub >= npages) st.sub = 0;
    }

    cx0 = cx_in0 + S(design::kContainerPad);
    cx1 = cx_in1 - S(design::kContainerPad);
    const float top_ = panel_top;
    const float bottom_ = panel_bot;

    float content_w = cx1 - cx0;
    bool two_cols = (st.tab != TOP_Search);

    if (two_cols && content_w > S(design::kGutter) * 3.f) {
        float colw = (content_w - S(design::kGutter)) * 0.5f;
        ImVec2 la(cx0, top_), lb(cx0 + colw, bottom_);
        ImVec2 ra(cx0 + colw + S(design::kGutter), top_), rb(cx1, bottom_);

        if (st.tab == TOP_Settings) {
            if (st.sub == 0) {
                draw_custom_column(dl, dt, alpha, la, lb, 0, body_theme, nullptr);
                draw_custom_column(dl, dt, alpha, ra, rb, 1, body_colouring, nullptr);
            } else {
                draw_custom_column(dl, dt, alpha, la, lb, 0, body_settings, nullptr);
                draw_custom_column(dl, dt, alpha, ra, rb, 1, body_config, nullptr);
            }
        } else if (st.tab == TOP_Players) {
            const MPage& pp = *menu::players_page();
            draw_group_column(dl, dt, alpha, la, lb, pp.left, pp.nleft, 0, ID_ITEM);
            draw_custom_column(dl, dt, alpha, ra, rb, 1, body_players, nullptr);
        } else if (pages) {
            const MPage& pg = pages[st.sub];
            draw_group_column(dl, dt, alpha, la, lb, pg.left, pg.nleft, 0, ID_ITEM);
            if (pg.nright > 0)
                draw_group_column(dl, dt, alpha, ra, rb, pg.right, pg.nright, 1, ID_ITEM + 0x4000);
            else
                draw_custom_column(dl, dt, alpha, ra, rb, 1, body_players, nullptr);
        }
    } else {
        ImVec2 a(cx0, top_), b(cx1, bottom_);
        if (st.tab == TOP_Search) {
            draw_custom_column(dl, dt, alpha, a, b, 2, body_search, (void*)g_search);
        } else if (pages) {
            draw_group_column(dl, dt, alpha, a, b, pages[st.sub].left, pages[st.sub].nleft, 2, ID_ITEM);
        }
    }

    // ---------------------------------------------------------- resize grip
    // Drawn last so the panels can never sit on top of it.
    {
        const float gs = S(design::kGripSize);
        ImVec2 g0(w1.x - gs - S(2.f), w1.y - gs - S(2.f));
        ImVec2 g1(w1.x - S(2.f), w1.y - S(2.f));
        Hit grip = hit(ID_GRIP, g0, g1);
        if (grip.rclicked) { s.menu_w = 840.f; s.menu_h = 560.f; }
        if (grip.held) {
            const float dpi = maxf(0.1f, ui_dpi_scale());
            s.menu_w = clampf((w + io.MouseDelta.x) / dpi, design::kWindowMinW, 1600.f);
            s.menu_h = clampf((h + io.MouseDelta.y) / dpi, design::kWindowMinH, 1200.f);
        }
        WState& gs2 = state(ID_GRIP);
        float want = (grip.hovered || grip.held) ? 1.f : 0.f;
        float d0 = want - gs2.v[0];
        if (d0 < 0.0005f && d0 > -0.0005f) gs2.v[0] = want;
        else gs2.v[0] += d0 * (1.f - expf(-24.f * dt));
        ImU32 gc = with_alpha(colmix(C_TextMuted, C_Accent, gs2.v[0], alpha), gs2.v[0]);
        float bx = snapf(w1.x - S(5.f)), by = snapf(w1.y - S(5.f));
        for (int i = 1; i <= 3; ++i) {
            float o = (float)i * S(3.f);
            hairline_h(dl, bx - o, bx, by - o, gc);
        }
    }
}

// ---------------------------------------------------------------------------
//  Bound keys resolve every frame, not only while the menu is being drawn.
// ---------------------------------------------------------------------------
namespace {
struct KeyBind { int keyvar; int var; float prev; };
KeyBind g_kb[96];
int     g_kbn = -1;

void kb_collect() {
    g_kbn = 0;
    if (g_clean_ui) return;   // clean UI has no feature pages
    for (int t = 0; t < 3; ++t) {
        const MPage* pages = kTops[t].pages;
        for (int pi = 0; pi < kTops[t].npages; ++pi) {
            const MPage& p = pages[pi];
            for (int side = 0; side < 2; ++side) {
                const MGroup* grp = side ? p.right : p.left;
                const int ng = side ? p.nright : p.nleft;
                for (int gi = 0; gi < ng; ++gi) {
                    const MGroup& g = grp[gi];
                    for (int ii = 0; ii < g.n; ++ii) {
                        const MItem& it = g.items[ii];
                        if (it.kind != W::Check || !it.keyvar || !*it.keyvar) continue;
                        int kv = var_find(it.keyvar);
                        if (kv < 0) continue;
                        if (g_kbn >= 96) return;
                        g_kb[g_kbn].keyvar = kv;
                        g_kb[g_kbn].var = item_var(it);
                        g_kb[g_kbn].prev = 0.f;
                        ++g_kbn;
                    }
                }
            }
        }
    }
}

void keybinds_tick() {
    if (g_kbn < 0) kb_collect();
    for (int i = 0; i < g_kbn; ++i) {
        int vk = var_int(g_kb[i].keyvar);
        int mode = var_mode(g_kb[i].var);
        if (!vk) {
            if (mode == TM_AlwaysOn) var_set_bool(g_kb[i].var, true);
            g_kb[i].prev = 0.f;
            continue;
        }
        bool down = (GetAsyncKeyState(vk) & 0x8000) != 0;
        switch (mode) {
            case TM_Hold:     var_set_bool(g_kb[i].var, down); break;
            case TM_OffHold:  var_set_bool(g_kb[i].var, !down); break;
            case TM_AlwaysOn: var_set_bool(g_kb[i].var, true); break;
            default:
                if (down && g_kb[i].prev < 0.5f)
                    var_set_bool(g_kb[i].var, !var_bool(g_kb[i].var));
                break;
        }
        g_kb[i].prev = down ? 1.f : 0.f;
    }
}
} // namespace

void menu_tick(float dt) {
    if (g_clean_ui) {
        State& st = state_mut();
        if (st.tab != TOP_Settings) { st.tab = TOP_Settings; st.sub = 0; }
        if (st.sub < 0 || st.sub > 1) st.sub = 0;
    }
    if (g_cfg_msg_t > 0.f) g_cfg_msg_t -= dt;
    if (g_preset_msg_t > 0.f) g_preset_msg_t -= dt;
    notify_tick(dt);
    keybinds_tick();
}

void refresh_config_list() { refresh_configs(); g_presets_loaded = false; }

} // namespace menu
} // namespace mb
