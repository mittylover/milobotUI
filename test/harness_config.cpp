// Harness stubs: settings, cvars and persistence without any Win32 dependency.
#include "common.hpp"

namespace mb {

static Settings g_settings;
static State    g_state;
static bool     g_defaults_done = false;

static void defaults(Settings& s) {
    memset(&s, 0, sizeof(s));
    str_copy(s.ui_name, kMaxNameLen, "milobot");
    str_copy(s.logo, kMaxTextLen, "\xE2\x82\x8D^. .^\xE2\x82\x8E\xE2\x9F\x86");
    str_copy(s.game_name, kMaxTextLen, "Team Fortress 2");
    s.style = Style_Default;
    s.toggle_key = VK_INSERT;
    s.watermark = true;
    s.keybind_list = true;
    s.watermark_corner = WM_TopLeft;
    s.menu_w = 840.f;
    s.menu_h = 560.f;
    s.font_size = 12.f;
    s.ui_opacity = 255;
    s.anim_speed = 1.0f;
    s.block_input = true;
    s.draw_cursor = true;
    s.watermark_x = -1.f;
    s.watermark_y = -1.f;
    s.keybind_x = -1.f;
    s.keybind_y = -1.f;
    colors_orange(s.colors);
    str_copy(s.palette, kMaxConfigName, "orange");
}

Settings& settings() {
    if (!g_defaults_done) { defaults(g_settings); g_defaults_done = true; }
    return g_settings;
}
const State& state() { return g_state; }
State& state_mut() { return g_state; }

static float g_dpi = 1.f;
void  ui_set_dpi_scale(float s) { g_dpi = s; }
float ui_scale() { return g_dpi; }

const char* str_ifind(const char* hay, const char* needle) {
    if (!hay || !needle) return nullptr;
    if (!*needle) return hay;
    for (; *hay; ++hay) {
        const char* h = hay; const char* n = needle;
        for (;; ++h, ++n) {
            if (!*n) return hay;
            if (!*h) return nullptr;
            char ca = *h, cb = *n;
            if (ca >= 'A' && ca <= 'Z') ca += 32;
            if (cb >= 'A' && cb <= 'Z') cb += 32;
            if (ca != cb) break;
        }
    }
    return nullptr;
}

// ---- cvars ------------------------------------------------------------
struct Var { char name[48]; VarType type; float f; int i; int mode; float lo, hi; char text[kMaxTextLen]; };
static Var  g_vars[1024];
static int  g_n = 0;

int var_count() { return g_n; }
int var_find(const char* n) {
    if (!n) return -1;
    for (int i = 0; i < g_n; ++i) if (str_ieq(g_vars[i].name, n)) return i;
    return -1;
}
int var_declare(const char* n, VarType t, float def, float lo, float hi) {
    int e = var_find(n); if (e >= 0) return e;
    if (g_n >= 1024) return -1;
    Var& v = g_vars[g_n]; memset(&v, 0, sizeof(v));
    str_copy(v.name, sizeof(v.name), n);
    v.type = t; v.f = def; v.i = (int)def; v.lo = lo; v.hi = hi;
    return g_n++;
}
VarType var_type(int id) { return (id >= 0 && id < g_n) ? g_vars[id].type : VarType::Bool; }
const char* var_name(int id) { return (id >= 0 && id < g_n) ? g_vars[id].name : ""; }
bool var_bool(int id) { return (id >= 0 && id < g_n) && g_vars[id].f != 0.f; }
int  var_int(int id) {
    if (id < 0 || id >= g_n) return 0;
    return (g_vars[id].type == VarType::Int || g_vars[id].type == VarType::Key) ? g_vars[id].i : (int)g_vars[id].f;
}
float var_float(int id) { return (id >= 0 && id < g_n) ? g_vars[id].f : 0.f; }
const char* var_text(int id) { return (id >= 0 && id < g_n) ? g_vars[id].text : ""; }
void var_set_bool(int id, bool v) { if (id >= 0 && id < g_n) g_vars[id].f = v ? 1.f : 0.f; }
void var_set_int(int id, int v) {
    if (id < 0 || id >= g_n) return;
    if (g_vars[id].type == VarType::Float || g_vars[id].type == VarType::Bool) g_vars[id].f = (float)v;
    else g_vars[id].i = v;
}
void var_set_float(int id, float v) { if (id >= 0 && id < g_n) g_vars[id].f = clampf(v, g_vars[id].lo, g_vars[id].hi); }
void var_set_text(int id, const char* v) { if (id >= 0 && id < g_n) str_copy(g_vars[id].text, kMaxTextLen, v); }
float var_lo(int id) { return (id >= 0 && id < g_n) ? g_vars[id].lo : 0.f; }
float var_hi(int id) { return (id >= 0 && id < g_n) ? g_vars[id].hi : 1.f; }
int* var_key_slot(int id) {
    if (id < 0 || id >= g_n) return nullptr;
    if (g_vars[id].type != VarType::Key && g_vars[id].type != VarType::Int) return nullptr;
    return &g_vars[id].i;
}
int* var_int_slot(int id) { return var_key_slot(id); }
int  var_mode(int id) { return (id >= 0 && id < g_n) ? g_vars[id].mode : 0; }
void var_mode_set(int id, int m) { if (id >= 0 && id < g_n) g_vars[id].mode = m; }
int* var_mode_slot(int id) { return (id >= 0 && id < g_n) ? &g_vars[id].mode : nullptr; }

// ---- config (no-op) ---------------------------------------------------
void config_init_paths() {}
bool config_exists(const char*) { return false; }
void config_dir(char* out, size_t n) { str_copy(out, n, "/tmp"); }
int  config_list(char names[][kMaxConfigName], int max) {
    static const char* demo[] = { "main", "hvh", "legit", "scout" };
    int c = 4 < max ? 4 : max;
    for (int i = 0; i < c; ++i) str_copy(names[i], kMaxConfigName, demo[i]);
    return c;
}
bool config_save(const char*) { return true; }
bool config_load(const char*) { return true; }
bool config_delete(const char*) { return true; }
void config_autoload() {}
void preset_dir(char* out, size_t n) { str_copy(out, n, "/tmp"); }
int  preset_list(char names[][kMaxConfigName], int max) {
    static const char* demo[] = { "orange", "crimson", "minimal" };
    int c = 3 < max ? 3 : max;
    for (int i = 0; i < c; ++i) str_copy(names[i], kMaxConfigName, demo[i]);
    return c;
}
bool preset_save(const char*) { return true; }
bool preset_load(const char*) { return true; }
bool preset_delete(const char*) { return true; }
void game_name(char* out, size_t n) { str_copy(out, n, "Team Fortress 2"); }

} // namespace mb