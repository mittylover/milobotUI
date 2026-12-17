// milobot :: settings, cvars and INI persistence
#include "common.hpp"
#include <shlobj.h>
#include <winver.h>
#include <cwchar>

namespace mb {

// ---------------------------------------------------------------------------
//  Globals
// ---------------------------------------------------------------------------
static Settings g_settings;
static State    g_state;
static bool     g_defaults_done = false;
static char     g_config_dir[MAX_PATH] = { 0 };
static float    g_dpi_scale = 1.0f;

static void settings_defaults(Settings& s) {
    memset(&s, 0, sizeof(s));
    str_copy(s.ui_name, kMaxNameLen, "milobot");
    str_copy(s.logo, kMaxTextLen, "\xE2\x82\x8D^. .^\xE2\x82\x8E\xE2\x9F\x86");
    s.style            = Style_Default;
    s.toggle_key       = VK_INSERT;
    s.watermark        = true;
    s.keybind_list     = true;
    s.config_autoload  = true;
    s.autoload_config[0] = 0;
    s.watermark_corner = WM_TopLeft;
    s.menu_w           = 840.f;
    s.menu_h           = 560.f;
    s.font_size        = 12.f;
    s.ui_opacity       = 255;
    s.anim_speed       = 1.0f;
    s.block_input      = true;
    s.draw_cursor      = true;
    s.reduce_motion    = false;
    s.menu_x           = -1.f;
    s.menu_y           = -1.f;
    s.watermark_x      = -1.f;
    s.watermark_y      = -1.f;
    s.keybind_x        = -1.f;
    s.keybind_y        = -1.f;
    colors_orange(s.colors);
    str_copy(s.palette, kMaxConfigName, "orange");
}

Settings& settings() {
    if (!g_defaults_done) {
        settings_defaults(g_settings);
        g_defaults_done = true;
    }
    return g_settings;
}

const State& state() { return g_state; }
State& state_mut() { return g_state; }

void ui_set_dpi_scale(float s) { g_dpi_scale = (s > 0.1f && s < 8.f) ? s : 1.f; }
float ui_scale() { return g_dpi_scale; }

// ---------------------------------------------------------------------------
//  String helpers
// ---------------------------------------------------------------------------
const char* str_ifind(const char* hay, const char* needle) {
    if (!hay || !needle) return nullptr;
    if (!*needle) return hay;
    for (; *hay; ++hay) {
        const char* h = hay;
        const char* n = needle;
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

// ---------------------------------------------------------------------------
//  cvars
// ---------------------------------------------------------------------------
static const int kMaxVars = 1024;

struct VarSlot {
    char     name[48];
    VarType  type;
    float    f;                    // Bool / Float storage
    int      i;                    // Int / Key storage
    int      mode;                 // ToggleMode for Bool vars
    float    lo, hi;
    char     text[kMaxTextLen];
};

static VarSlot g_vars[kMaxVars];
static int     g_var_count = 0;

int var_count() { return g_var_count; }

int var_find(const char* name) {
    if (!name || !*name) return -1;
    for (int i = 0; i < g_var_count; ++i)
        if (str_ieq(g_vars[i].name, name)) return i;
    return -1;
}

int var_declare(const char* name, VarType t, float def, float lo, float hi) {
    int existing = var_find(name);
    if (existing >= 0) return existing;
    if (g_var_count >= kMaxVars) return -1;
    VarSlot& v = g_vars[g_var_count];
    memset(&v, 0, sizeof(v));
    str_copy(v.name, sizeof(v.name), name);
    v.type = t;
    v.f    = def;
    v.i    = (int)def;
    v.lo   = lo;
    v.hi   = hi;
    return g_var_count++;
}

VarType     var_type(int id) { return (id >= 0 && id < g_var_count) ? g_vars[id].type : VarType::Bool; }
const char* var_name(int id) { return (id >= 0 && id < g_var_count) ? g_vars[id].name : ""; }

bool  var_bool(int id)  { return (id >= 0 && id < g_var_count) && g_vars[id].f != 0.f; }
int   var_int(int id) {
    if (id < 0 || id >= g_var_count) return 0;
    return (g_vars[id].type == VarType::Int || g_vars[id].type == VarType::Key)
               ? g_vars[id].i : (int)g_vars[id].f;
}
float var_float(int id) { return (id >= 0 && id < g_var_count) ? g_vars[id].f : 0.f; }
const char* var_text(int id) { return (id >= 0 && id < g_var_count) ? g_vars[id].text : ""; }

void var_set_bool(int id, bool v)  { if (id >= 0 && id < g_var_count) g_vars[id].f = v ? 1.f : 0.f; }
void var_set_int(int id, int v) {
    if (id < 0 || id >= g_var_count) return;
    if (g_vars[id].type == VarType::Int) v = (int)clampf((float)v, g_vars[id].lo, g_vars[id].hi);
    if (g_vars[id].type == VarType::Float || g_vars[id].type == VarType::Bool) g_vars[id].f = (float)v;
    else g_vars[id].i = v;
}
// Stable address of an integer-backed slot, used by keybind chips and by the
// deferred popups (which outlive the row that opened them).
int* var_key_slot(int id) {
    if (id < 0 || id >= g_var_count) return nullptr;
    if (g_vars[id].type != VarType::Key && g_vars[id].type != VarType::Int) return nullptr;
    return &g_vars[id].i;
}
int* var_int_slot(int id) { return var_key_slot(id); }

int  var_mode(int id) { return (id >= 0 && id < g_var_count) ? g_vars[id].mode : 0; }
void var_mode_set(int id, int m) {
    if (id < 0 || id >= g_var_count) return;
    if (m < 0 || m >= TM_COUNT) m = 0;
    g_vars[id].mode = m;
}
int* var_mode_slot(int id) {
    if (id < 0 || id >= g_var_count) return nullptr;
    return &g_vars[id].mode;
}
void var_set_float(int id, float v) {
    if (id < 0 || id >= g_var_count) return;
    g_vars[id].f = clampf(v, g_vars[id].lo, g_vars[id].hi);
}
void var_set_text(int id, const char* v) {
    if (id < 0 || id >= g_var_count) return;
    str_copy(g_vars[id].text, kMaxTextLen, v ? v : "");
}
float var_lo(int id) { return (id >= 0 && id < g_var_count) ? g_vars[id].lo : 0.f; }
float var_hi(int id) { return (id >= 0 && id < g_var_count) ? g_vars[id].hi : 1.f; }

// ---------------------------------------------------------------------------
//  Paths
// ---------------------------------------------------------------------------
static void ensure_dir(const char* path) {
    DWORD attr = GetFileAttributesA(path);
    if (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY)) return;
    CreateDirectoryA(path, nullptr);
}

void config_init_paths() {
    char base[MAX_PATH] = { 0 };
    // Prefer a writable per-user location; a game directory often is not.
    if (SUCCEEDED(SHGetFolderPathA(nullptr, CSIDL_APPDATA, nullptr, 0, base)) && base[0]) {
        // ok
    } else {
        DWORD n = GetTempPathA(MAX_PATH, base);
        if (n == 0 || n >= MAX_PATH) str_copy(base, MAX_PATH, ".\\");
    }
    size_t len = strlen(base);
    if (len && (base[len - 1] == '\\' || base[len - 1] == '/')) base[len - 1] = 0;

    mb_snprintf(g_config_dir, MAX_PATH, "%s\\milobot", base);
    ensure_dir(g_config_dir);
    char sub[MAX_PATH];
    mb_snprintf(sub, MAX_PATH, "%s\\configs", g_config_dir);
    ensure_dir(sub);
    mb_snprintf(sub, MAX_PATH, "%s\\presets", g_config_dir);
    ensure_dir(sub);
}

static const char* configs_dir() {
    static char dir[MAX_PATH] = { 0 };
    if (!dir[0]) mb_snprintf(dir, MAX_PATH, "%s\\configs", g_config_dir);
    return dir;
}

static const char* presets_dir() {
    static char dir[MAX_PATH] = { 0 };
    if (!dir[0]) mb_snprintf(dir, MAX_PATH, "%s\\presets", g_config_dir);
    return dir;
}

void config_dir(char* out, size_t n) {
    str_copy(out, n, g_config_dir);
}

static void path_for(char* out, size_t n, const char* name) {
    mb_snprintf(out, n, "%s\\%s.ini", configs_dir(), (name && *name) ? name : "default");
}

static void preset_path_for(char* out, size_t n, const char* name) {
    mb_snprintf(out, n, "%s\\%s.ini", presets_dir(), (name && *name) ? name : "default");
}

static bool valid_name(const char* name) {
    if (!name || !*name) return false;
    for (const char* p = name; *p; ++p) {
        if (*p == '\\' || *p == '/' || *p == ':' || *p == '*' || *p == '?' ||
            *p == '"' || *p == '<' || *p == '>' || *p == '|') return false;
    }
    return true;
}

bool config_exists(const char* name) {
    char p[MAX_PATH];
    path_for(p, MAX_PATH, name);
    DWORD a = GetFileAttributesA(p);
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

int config_list(char names[][kMaxConfigName], int max) {
    int count = 0;
    char pattern[MAX_PATH];
    mb_snprintf(pattern, MAX_PATH, "%s\\*.ini", configs_dir());
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pattern, &fd);
    if (h == INVALID_HANDLE_VALUE) return 0;
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        char* dot = strrchr(fd.cFileName, '.');
        if (dot) *dot = 0;
        if (count < max) str_copy(names[count], kMaxConfigName, fd.cFileName);
        ++count;
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    return count < max ? count : max;
}

// ---------------------------------------------------------------------------
//  INI writer
// ---------------------------------------------------------------------------
struct IniWriter {
    FILE* f = nullptr;
    void open(const char* path) { mb_fopen(&f, path, "wb"); }
    void close() { if (f) { fclose(f); f = nullptr; } }
    void raw(const char* s) { if (f) fputs(s, f); }
    void kv_str(const char* k, const char* v) { if (f) fprintf(f, "%s = %s\n", k, v ? v : ""); }
    void kv_int(const char* k, int v) { if (f) fprintf(f, "%s = %d\n", k, v); }
    void kv_flt(const char* k, float v) { if (f) fprintf(f, "%s = %.6g\n", k, v); }
    void kv_col(const char* k, const Color& c) {
        if (f) fprintf(f, "%s = %.6g %.6g %.6g %.6g\n", k, c.r, c.g, c.b, c.a);
    }
};

bool config_save(const char* name) {
    if (!valid_name(name)) return false;
    if (!g_config_dir[0]) config_init_paths();

    char path[MAX_PATH];
    path_for(path, MAX_PATH, name);

    char tmp[MAX_PATH];
    mb_snprintf(tmp, MAX_PATH, "%s.tmp", path);

    IniWriter w;
    w.open(tmp);
    if (!w.f) return false;

    Settings& s = settings();
    w.raw("; milobot overlay configuration\n");
    w.raw("[settings]\n");
    w.kv_str("ui_name", s.ui_name);
    w.kv_str("logo", s.logo);
    w.kv_str("game_name", s.game_name);
    w.kv_int("style", s.style);
    w.kv_int("toggle_key", s.toggle_key);
    w.kv_int("watermark", s.watermark ? 1 : 0);
    w.kv_int("keybind_list", s.keybind_list ? 1 : 0);
    w.kv_int("config_autoload", s.config_autoload ? 1 : 0);
    w.kv_str("autoload_config", s.autoload_config);
    w.kv_int("watermark_corner", s.watermark_corner);
    w.kv_flt("menu_w", s.menu_w);
    w.kv_flt("menu_h", s.menu_h);
    w.kv_flt("font_size", s.font_size);
    w.kv_int("ui_opacity", s.ui_opacity);
    w.kv_flt("anim_speed", s.anim_speed);
    w.kv_int("block_input", s.block_input ? 1 : 0);
    w.kv_int("draw_cursor", s.draw_cursor ? 1 : 0);
    w.kv_int("reduce_motion", s.reduce_motion ? 1 : 0);
    w.kv_flt("menu_x", s.menu_x);
    w.kv_flt("menu_y", s.menu_y);
    w.kv_flt("watermark_x", s.watermark_x);
    w.kv_flt("watermark_y", s.watermark_y);
    w.kv_flt("keybind_x", s.keybind_x);
    w.kv_flt("keybind_y", s.keybind_y);
    w.kv_str("palette", s.palette);

    w.raw("\n[colors]\n");
    for (int i = 0; i < C_COUNT; ++i) w.kv_col(color_key(i), s.colors[i]);

    w.raw("\n[vars]\n");
    for (int i = 0; i < g_var_count; ++i) {
        if (g_vars[i].mode != 0) {
            char key[64];
            mb_snprintf(key, sizeof(key), "%s.mode", g_vars[i].name);
            w.kv_int(key, g_vars[i].mode);
        }
    }
    for (int i = 0; i < g_var_count; ++i) {
        const VarSlot& v = g_vars[i];
        switch (v.type) {
            case VarType::Text: w.kv_str(v.name, v.text); break;
            case VarType::Int:
            case VarType::Key:  w.kv_int(v.name, v.i); break;
            default:            w.kv_flt(v.name, v.f); break;
        }
    }

    w.close();

    // Atomic-ish replace
    DeleteFileA(path);
    if (!MoveFileA(tmp, path)) {
        DeleteFileA(tmp);
        return false;
    }
    g_settings.config_autoload = s.config_autoload;
    return true;
}

// ---------------------------------------------------------------------------
//  INI reader
// ---------------------------------------------------------------------------
static void apply_kv_vars(const char* k, const char* v) {
    size_t klen = strlen(k);
    if (klen > 5 && strcmp(k + klen - 5, ".mode") == 0) {
        char base[48];
        size_t n = klen - 5;
        if (n >= sizeof(base)) n = sizeof(base) - 1;
        memcpy(base, k, n);
        base[n] = 0;
        int id = var_find(base);
        if (id >= 0) var_mode_set(id, atoi(v));
        return;
    }
    int id = var_find(k);
    if (id < 0) return;
    switch (g_vars[id].type) {
        case VarType::Text: var_set_text(id, v); break;
        case VarType::Bool: var_set_bool(id, atoi(v) != 0); break;
        case VarType::Int:
        case VarType::Key:  var_set_int(id, atoi(v)); break;
        default:            var_set_float(id, (float)atof(v)); break;
    }
}

bool config_load(const char* name) {
    if (!valid_name(name)) return false;
    if (!g_config_dir[0]) config_init_paths();

    char path[MAX_PATH];
    path_for(path, MAX_PATH, name);

    FILE* f = nullptr;
    mb_fopen(&f, path, "rb");
    if (!f) return false;

    Settings& s = settings();
    char line[512];
    int section = 0; // 0 = none, 1 = settings, 2 = colors, 3 = vars

    while (fgets(line, sizeof(line), f)) {
        char* p = line;
        while (*p == ' ' || *p == '\t' || *p == '\r') ++p;
        if (*p == 0 || *p == '\n' || *p == ';' || *p == '#') continue;

        if (*p == '[') {
            char* end = strchr(p, ']');
            if (end) *end = 0;
            ++p;
            if (str_ieq(p, "settings")) section = 1;
            else if (str_ieq(p, "colors")) section = 2;
            else if (str_ieq(p, "vars")) section = 3;
            else section = 0;
            continue;
        }

        char* eq = strchr(p, '=');
        if (!eq) continue;
        *eq = 0;
        char* key = p;
        char* val = eq + 1;
        // trim
        char* ke = key + strlen(key);
        while (ke > key && (ke[-1] == ' ' || ke[-1] == '\t')) --ke;
        *ke = 0;
        while (*val == ' ' || *val == '\t') ++val;
        char* ve = val + strlen(val);
        while (ve > val && (ve[-1] == '\r' || ve[-1] == '\n' || ve[-1] == ' ' || ve[-1] == '\t')) --ve;
        *ve = 0;
        if (!*key) continue;

        if (section == 3) { apply_kv_vars(key, val); continue; }

        if (section == 2) {
            int ci = color_from_key(key);
            if (ci < 0) continue;
            float r = 0, g = 0, b = 0, a = 1;
            if (sscanf(val, "%f %f %f %f", &r, &g, &b, &a) >= 3)
                s.colors[ci] = Color{ r, g, b, a };
            continue;
        }

        if (section != 1) continue;

        if      (str_ieq(key, "ui_name"))         str_copy(s.ui_name, kMaxNameLen, val);
        else if (str_ieq(key, "logo"))            str_copy(s.logo, kMaxTextLen, val);
        else if (str_ieq(key, "game_name"))       str_copy(s.game_name, kMaxTextLen, val);
        else if (str_ieq(key, "style"))           s.style = atoi(val);
        else if (str_ieq(key, "toggle_key"))      s.toggle_key = atoi(val);
        else if (str_ieq(key, "watermark"))       s.watermark = atoi(val) != 0;
        else if (str_ieq(key, "keybind_list"))    s.keybind_list = atoi(val) != 0;
        else if (str_ieq(key, "config_autoload")) s.config_autoload = atoi(val) != 0;
        else if (str_ieq(key, "autoload_config")) str_copy(s.autoload_config, kMaxConfigName, val);
        else if (str_ieq(key, "watermark_corner"))s.watermark_corner = atoi(val);
        else if (str_ieq(key, "menu_w"))          s.menu_w = (float)atof(val);
        else if (str_ieq(key, "menu_h"))          s.menu_h = (float)atof(val);
        else if (str_ieq(key, "font_size"))       s.font_size = (float)atof(val);
        else if (str_ieq(key, "ui_opacity"))      s.ui_opacity = atoi(val);
        else if (str_ieq(key, "anim_speed"))      s.anim_speed = (float)atof(val);
        else if (str_ieq(key, "block_input"))     s.block_input = atoi(val) != 0;
        else if (str_ieq(key, "draw_cursor"))     s.draw_cursor = atoi(val) != 0;
        else if (str_ieq(key, "reduce_motion"))   s.reduce_motion = atoi(val) != 0;
        else if (str_ieq(key, "menu_x"))          s.menu_x = (float)atof(val);
        else if (str_ieq(key, "menu_y"))          s.menu_y = (float)atof(val);
        else if (str_ieq(key, "watermark_x"))     s.watermark_x = (float)atof(val);
        else if (str_ieq(key, "watermark_y"))     s.watermark_y = (float)atof(val);
        else if (str_ieq(key, "keybind_x"))       s.keybind_x = (float)atof(val);
        else if (str_ieq(key, "keybind_y"))       s.keybind_y = (float)atof(val);
        else if (str_ieq(key, "palette"))         str_copy(s.palette, kMaxConfigName, val);
    }

    fclose(f);
    if (s.font_size < 6.f || s.font_size > 32.f)   s.font_size = 12.f;
    if (s.menu_w < 380.f || s.menu_w > 4000.f)     s.menu_w = 840.f;
    if (s.menu_h < 220.f || s.menu_h > 3000.f)     s.menu_h = 560.f;
    if (s.ui_opacity < 0)   s.ui_opacity = 255;
    if (s.ui_opacity > 255) s.ui_opacity = 255;
    if (s.anim_speed < 0.1f || s.anim_speed > 5.f) s.anim_speed = 1.f;
    if (s.toggle_key <= 0 || s.toggle_key > 0xFF) s.toggle_key = VK_INSERT;
    return true;
}

bool config_delete(const char* name) {
    if (!valid_name(name)) return false;
    char p[MAX_PATH];
    path_for(p, MAX_PATH, name);
    return DeleteFileA(p) != 0;
}

// ---------------------------------------------------------------------------
//  UI presets: appearance-only snapshots (name, logo, style, opacity, speed,
//  motion, palette and the complete colour table).
// ---------------------------------------------------------------------------
void preset_dir(char* out, size_t n) {
    if (!g_config_dir[0]) config_init_paths();
    str_copy(out, n, presets_dir());
}

int preset_list(char names[][kMaxConfigName], int max) {
    if (!g_config_dir[0]) config_init_paths();
    int count = 0;
    char pattern[MAX_PATH];
    mb_snprintf(pattern, MAX_PATH, "%s\\*.ini", presets_dir());
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pattern, &fd);
    if (h == INVALID_HANDLE_VALUE) return 0;
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        char* dot = strrchr(fd.cFileName, '.');
        if (dot) *dot = 0;
        if (count < max) str_copy(names[count], kMaxConfigName, fd.cFileName);
        ++count;
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    return count < max ? count : max;
}

bool preset_save(const char* name) {
    if (!valid_name(name)) return false;
    if (!g_config_dir[0]) config_init_paths();

    char path[MAX_PATH];
    preset_path_for(path, MAX_PATH, name);
    char tmp[MAX_PATH];
    mb_snprintf(tmp, MAX_PATH, "%s.tmp", path);

    IniWriter w;
    w.open(tmp);
    if (!w.f) return false;

    Settings& s = settings();
    w.raw("; milobot ui preset\n");
    w.raw("[preset]\n");
    w.kv_str("ui_name", s.ui_name);
    w.kv_str("logo", s.logo);
    w.kv_int("style", s.style);
    w.kv_flt("font_size", s.font_size);
    w.kv_int("ui_opacity", s.ui_opacity);
    w.kv_flt("anim_speed", s.anim_speed);
    w.kv_int("reduce_motion", s.reduce_motion ? 1 : 0);
    w.kv_str("palette", s.palette);

    w.raw("\n[colors]\n");
    for (int i = 0; i < C_COUNT; ++i) w.kv_col(color_key(i), s.colors[i]);
    w.close();

    DeleteFileA(path);
    if (!MoveFileA(tmp, path)) {
        DeleteFileA(tmp);
        return false;
    }
    return true;
}

bool preset_load(const char* name) {
    if (!valid_name(name)) return false;
    if (!g_config_dir[0]) config_init_paths();

    char path[MAX_PATH];
    preset_path_for(path, MAX_PATH, name);

    FILE* f = nullptr;
    mb_fopen(&f, path, "rb");
    if (!f) return false;

    Settings& s = settings();
    char line[512];
    int section = 0; // 0 = none, 1 = preset, 2 = colors
    while (fgets(line, sizeof(line), f)) {
        char* p = line;
        while (*p == ' ' || *p == '\t' || *p == '\r') ++p;
        if (*p == 0 || *p == '\n' || *p == ';' || *p == '#') continue;
        if (*p == '[') {
            char* end = strchr(p, ']');
            if (end) *end = 0;
            ++p;
            if (str_ieq(p, "preset")) section = 1;
            else if (str_ieq(p, "colors")) section = 2;
            else section = 0;
            continue;
        }
        char* eq = strchr(p, '=');
        if (!eq) continue;
        *eq = 0;
        char* key = p;
        char* val = eq + 1;
        char* ke = key + strlen(key);
        while (ke > key && (ke[-1] == ' ' || ke[-1] == '\t')) --ke;
        *ke = 0;
        while (*val == ' ' || *val == '\t') ++val;
        char* ve = val + strlen(val);
        while (ve > val && (ve[-1] == '\r' || ve[-1] == '\n' || ve[-1] == ' ' || ve[-1] == '\t')) --ve;
        *ve = 0;
        if (!*key) continue;

        if (section == 2) {
            int ci = color_from_key(key);
            if (ci < 0) continue;
            float r = 0, g = 0, b = 0, a = 1;
            if (sscanf(val, "%f %f %f %f", &r, &g, &b, &a) >= 3)
                s.colors[ci] = Color{ r, g, b, a };
            continue;
        }
        if (section != 1) continue;

        if      (str_ieq(key, "ui_name"))       str_copy(s.ui_name, kMaxNameLen, val);
        else if (str_ieq(key, "logo"))          str_copy(s.logo, kMaxTextLen, val);
        else if (str_ieq(key, "style"))         s.style = atoi(val);
        else if (str_ieq(key, "font_size"))     s.font_size = (float)atof(val);
        else if (str_ieq(key, "ui_opacity"))    s.ui_opacity = atoi(val);
        else if (str_ieq(key, "anim_speed"))    s.anim_speed = (float)atof(val);
        else if (str_ieq(key, "reduce_motion")) s.reduce_motion = atoi(val) != 0;
        else if (str_ieq(key, "palette"))       str_copy(s.palette, kMaxConfigName, val);
    }
    fclose(f);
    if (s.font_size < 6.f || s.font_size > 32.f)   s.font_size = 12.f;
    if (s.ui_opacity < 0)   s.ui_opacity = 255;
    if (s.ui_opacity > 255) s.ui_opacity = 255;
    if (s.anim_speed < 0.1f || s.anim_speed > 5.f) s.anim_speed = 1.f;
    if (s.style != Style_Default && s.style != Style_Nested) s.style = Style_Default;
    return true;
}

bool preset_delete(const char* name) {
    if (!valid_name(name)) return false;
    if (!g_config_dir[0]) config_init_paths();
    char p[MAX_PATH];
    preset_path_for(p, MAX_PATH, name);
    return DeleteFileA(p) != 0;
}

void config_autoload() {
    Settings& s = settings();
    if (!s.config_autoload) return;
    if (!s.autoload_config[0]) return;
    config_load(s.autoload_config);
}

// ---------------------------------------------------------------------------
//  Game name detection
// ---------------------------------------------------------------------------
static bool version_field(const wchar_t* path, const wchar_t* field, char* out, size_t n) {
    if (!n) return false;
    out[0] = 0;
    DWORD dummy = 0;
    DWORD len = GetFileVersionInfoSizeW(path, &dummy);
    if (!len) return false;
    void* buf = malloc(len);
    if (!buf) return false;
    bool ok = false;
    if (GetFileVersionInfoW(path, 0, len, buf)) {
        WORD* trans = nullptr;
        UINT trans_len = 0;
        if (VerQueryValueW(buf, L"\\VarFileInfo\\Translation", (void**)&trans, &trans_len) &&
            trans && trans_len >= 4) {
            for (UINT off = 0; off + 1 < trans_len / 2 && !ok; off += 2) {
                wchar_t query[128];
                swprintf(query, 128, L"\\StringFileInfo\\%04X%04X\\%s",
                         (unsigned)trans[off], (unsigned)trans[off + 1], field);
                wchar_t* val = nullptr;
                UINT vlen = 0;
                if (VerQueryValueW(buf, query, (void**)&val, &vlen) && val && vlen > 0 && val[0]) {
                    int cv = WideCharToMultiByte(CP_UTF8, 0, val, -1, out, (int)n, nullptr, nullptr);
                    if (cv > 0) {
                        out[n - 1] = 0;
                        ok = out[0] != 0;
                    }
                }
            }
        }
        if (!ok) {
            wchar_t query[128];
            swprintf(query, 128, L"\\StringFileInfo\\040904B0\\%s", field);
            wchar_t* val = nullptr;
            UINT vlen = 0;
            if (VerQueryValueW(buf, query, (void**)&val, &vlen) && val && vlen > 0 && val[0]) {
                int cv = WideCharToMultiByte(CP_UTF8, 0, val, -1, out, (int)n, nullptr, nullptr);
                if (cv > 0) { out[n - 1] = 0; ok = out[0] != 0; }
            }
        }
    }
    free(buf);
    return ok;
}

void game_name(char* out, size_t n) {
    if (!n) return;
    out[0] = 0;

    wchar_t wpath[MAX_PATH] = { 0 };
    if (!GetModuleFileNameW(nullptr, wpath, MAX_PATH)) return;

    // Prefer the executable's display name (FileDescription, falling back to
    // ProductName) instead of the raw .exe stem.
    if (version_field(wpath, L"FileDescription", out, n)) return;
    if (version_field(wpath, L"ProductName", out, n)) return;

    const wchar_t* base = wcsrchr(wpath, L'\\');
    base = base ? base + 1 : wpath;
    wchar_t stem[MAX_PATH];
    wcsncpy(stem, base, MAX_PATH - 1);
    stem[MAX_PATH - 1] = 0;
    wchar_t* dot = wcsrchr(stem, L'.');
    if (dot) *dot = 0;
    if (!stem[0]) return;
    WideCharToMultiByte(CP_UTF8, 0, stem, -1, out, (int)n, nullptr, nullptr);
    out[n - 1] = 0;
}

} // namespace mb
