// milobot :: overlay frame orchestration, input routing and toggle key
#include "overlay.hpp"
#include "widgets.hpp"
#include "menu.hpp"

#include <imgui_impl_win32.h>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);

namespace mb {
namespace overlay {

bool g_resize_pending = false;

static HWND    g_hwnd = nullptr;
static WNDPROC g_old_wndproc = nullptr;
static bool    g_ctx_ready = false;
static RECT    g_saved_clip = { 0, 0, 0, 0 };
static bool    g_clip_saved = false;
static bool    g_cursor_shown = false;

HWND hwnd() { return g_hwnd; }
void set_display_size(int w, int h) { (void)w; (void)h; }

// ---------------------------------------------------------------------------
//  ImGui context
// ---------------------------------------------------------------------------
bool ensure_context();
void destroy_context();

static bool g_win32 = false;

static float window_dpi_scale(HWND h) {
    // Per-monitor DPI when available, otherwise the system metric.
    typedef UINT(WINAPI* GetDpiForWindowFn)(HWND);
    static GetDpiForWindowFn get_dpi = nullptr;
    static bool resolved = false;
    if (!resolved) {
        HMODULE user32 = GetModuleHandleA("user32.dll");
        if (user32)
            get_dpi = reinterpret_cast<GetDpiForWindowFn>(
                reinterpret_cast<void*>(GetProcAddress(user32, "GetDpiForWindow")));
        resolved = true;
    }
    if (get_dpi && h) {
        UINT d = get_dpi(h);
        if (d >= 72 && d <= 480) return (float)d / 96.f;
    }
    HDC dc = GetDC(nullptr);
    int dpi = dc ? GetDeviceCaps(dc, LOGPIXELSY) : 96;
    if (dc) ReleaseDC(nullptr, dc);
    if (dpi < 72 || dpi > 480) dpi = 96;
    return (float)dpi / 96.f;
}

bool init_win32(HWND h) {
    if (g_win32) return true;
    if (!h) return false;
    // The atlas must be rasterised at the physical size before it is built.
    float dpi = window_dpi_scale(h);
    font_set_dpi(dpi);
    ui_set_dpi_scale(dpi);
    if (!ensure_context()) return false;
    ImGui_ImplWin32_Init(h);
    g_win32 = true;
    return true;
}

bool ensure_context() {
    if (g_ctx_ready) return true;
    if (ImGui::GetCurrentContext()) {
        g_ctx_ready = true;
        return true;
    }
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
    io.ConfigWindowsMoveFromTitleBarOnly = true;

    ImGui::StyleColorsDark();
    ImGuiStyle& st = ImGui::GetStyle();
    st.WindowPadding = ImVec2(0, 0);
    st.WindowBorderSize = 0.f;
    st.WindowRounding = 0.f;
    st.FramePadding = ImVec2(4, 2);
    st.ItemSpacing = ImVec2(0, 0);
    st.ItemInnerSpacing = ImVec2(0, 0);
    st.ScrollbarSize = 8.f;
    st.GrabMinSize = 6.f;
    st.AntiAliasedLines = true;
    st.AntiAliasedFill = true;
    st.CurveTessellationTol = 1.0f;

    font_set_dpi(1.f);
    if (!font_init()) {
        ImGui::DestroyContext();
        return false;
    }
    g_ctx_ready = true;
    return true;
}

void destroy_context() {
    if (!g_ctx_ready) return;
    font_shutdown();
    if (ImGui::GetCurrentContext()) ImGui::DestroyContext();
    g_ctx_ready = false;
}

void shutdown_ui() {
    // put the host window back the way we found it
    if (g_hwnd && g_old_wndproc) {
        SetWindowLongPtrW(g_hwnd, GWLP_WNDPROC, (LONG_PTR)g_old_wndproc);
        g_old_wndproc = nullptr;
    }
    if (g_clip_saved) { ClipCursor(&g_saved_clip); g_clip_saved = false; }
    if (g_cursor_shown) {
        int guard = 0;
        while (ShowCursor(FALSE) >= 0 && guard++ < 32) {}
        g_cursor_shown = false;
    }
    // backend hooks are removed by the caller; here we only drop ImGui state
    if (g_win32) { ImGui_ImplWin32_Shutdown(); g_win32 = false; }
    destroy_context();
    g_hwnd = nullptr;
}

// ---------------------------------------------------------------------------
//  Window procedure
// ---------------------------------------------------------------------------
static LRESULT CALLBACK mb_wndproc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    LRESULT res = 0;
    if (wndproc(h, msg, wp, lp, &res)) return res;
    if (g_old_wndproc) return CallWindowProcW(g_old_wndproc, h, msg, wp, lp);
    return DefWindowProcW(h, msg, wp, lp);
}

void set_hwnd(HWND h) {
    if (!h || g_hwnd == h) return;
    if (g_hwnd && g_old_wndproc) {
        SetWindowLongPtrW(g_hwnd, GWLP_WNDPROC, (LONG_PTR)g_old_wndproc);
        g_old_wndproc = nullptr;
    }
    g_hwnd = h;
    g_old_wndproc = (WNDPROC)SetWindowLongPtrW(h, GWLP_WNDPROC, (LONG_PTR)mb_wndproc);
    if (!g_old_wndproc) g_old_wndproc = (WNDPROC)DefWindowProcW;
}

// ---------------------------------------------------------------------------
//  Cursor / clip management
// ---------------------------------------------------------------------------
void on_open_changed() {
    Settings& s = settings();
    if (!s.draw_cursor) return;
    if (state().menu_open) {
        if (!g_clip_saved) {
            GetClipCursor(&g_saved_clip);
            g_clip_saved = true;
            ClipCursor(nullptr);
        }
        if (!g_cursor_shown) {
            int guard = 0;
            while (ShowCursor(TRUE) < 0 && guard++ < 32) {}
            g_cursor_shown = true;
        }
    } else {
        if (g_clip_saved) {
            ClipCursor(&g_saved_clip);
            g_clip_saved = false;
        }
        if (g_cursor_shown) {
            int guard = 0;
            while (ShowCursor(FALSE) >= 0 && guard++ < 32) {}
            g_cursor_shown = false;
        }
    }
}

// ---------------------------------------------------------------------------
//  Input
// ---------------------------------------------------------------------------
static bool point_in(ImVec2 a, ImVec2 b, ImVec2 p) {
    return p.x >= a.x && p.x <= b.x && p.y >= a.y && p.y <= b.y;
}

static bool mouse_over_ui() {
    ImVec2 m = ImGui::GetIO().MousePos;
    ImVec2 a, b;
    ui::ui_get_menu_rect(&a, &b);
    if (point_in(a, b, m)) return true;
    ui::ui_get_popup_rect(&a, &b);
    if (point_in(a, b, m)) return true;
    return false;
}

static bool menu_active() {
    return state().menu_open || menu::open_anim() > 0.002f;
}

static bool should_swallow(UINT msg) {
    if (!menu_active()) return false;
    if (!settings().block_input) return false;
    if (msg >= WM_MOUSEFIRST && msg <= WM_MOUSELAST) return true;
    if (msg == WM_INPUT) return true;
    if (msg == WM_MOUSEWHEEL || msg == WM_MOUSEHWHEEL) return true;
    if (msg >= WM_KEYFIRST && msg <= WM_KEYLAST) return true;
    if (msg == WM_SETCURSOR) return true;
    return false;
}

bool wndproc(HWND h, UINT msg, WPARAM wp, LPARAM lp, LRESULT* result) {
    if (result) *result = 0;
    if (!g_ctx_ready) return false;

    // ImGui always sees the message first so typing and dragging keep working
    ImGui_ImplWin32_WndProcHandler(h, msg, wp, lp);

    if (msg == WM_SETCURSOR && menu_active() && settings().draw_cursor) {
        if (LOWORD(lp) == HTCLIENT) {
            SetCursor(LoadCursorA(nullptr, IDC_ARROW));
            if (result) *result = TRUE;
            return true;
        }
    }

    // never let the game see the toggle key press
    if ((msg == WM_KEYDOWN || msg == WM_KEYUP || msg == WM_SYSKEYDOWN || msg == WM_SYSKEYUP) &&
        (int)wp == settings().toggle_key) {
        if (result) *result = 0;
        return true;
    }

    // While the menu is open the UI must keep receiving mouse/keyboard input,
    // which ImGui already consumed above. Screen messages that land outside the
    // menu are still forwarded so the player can keep looking around.
    if (should_swallow(msg)) {
        bool mouse_msg = (msg >= WM_MOUSEFIRST && msg <= WM_MOUSELAST) ||
                         msg == WM_MOUSEWHEEL || msg == WM_MOUSEHWHEEL || msg == WM_INPUT;
        if (mouse_msg && !mouse_over_ui() && !ImGui::GetIO().WantCaptureMouse) return false;
        if (result) *result = 0;
        return true;
    }
    return false;
}

// ---------------------------------------------------------------------------
//  Toggle key (polled every present so exclusive fullscreen still works)
// ---------------------------------------------------------------------------
void poll_toggle() {
    // finish an in-flight keybind capture (writes straight into the cvar)
    if (ui::keybind_capturing()) ui::keybind_capture_result(nullptr);

    static bool prev = false;
    static bool first = true;
    int vk = settings().toggle_key;
    if (vk <= 0 || vk > 0xFF) return;
    bool down = (GetAsyncKeyState(vk) & 0x8000) != 0;
    if (first) { prev = down; first = false; return; }
    if (down && !prev) {
        State& st = state_mut();
        st.menu_open = !st.menu_open;
        if (st.menu_open) {
            ImGuiIO& io = ImGui::GetIO();
            // re-centre the mouse so the first frame doesn't hover something
            POINT p;
            GetCursorPos(&p);
            ScreenToClient(g_hwnd, &p);
            io.AddMousePosEvent((float)p.x, (float)p.y);
        }
        on_open_changed();
    }
    prev = down;
}

// ---------------------------------------------------------------------------
//  Frame
// ---------------------------------------------------------------------------
bool wants_frame() {
    if (menu_active()) return true;
    Settings& s = settings();
    return s.watermark || s.keybind_list;
}

void build_frame(float dt) {
    ImGuiIO& io = ImGui::GetIO();
    io.FontGlobalScale = 1.f;   // the atlas is rasterised at the exact size

    ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration |
                             ImGuiWindowFlags_NoMove |
                             ImGuiWindowFlags_NoSavedSettings |
                             ImGuiWindowFlags_NoBringToFrontOnFocus |
                             ImGuiWindowFlags_NoNavFocus | ImGuiWindowFlags_NoNavInputs |
                             ImGuiWindowFlags_NoBackground |
                             ImGuiWindowFlags_NoScrollbar |
                             ImGuiWindowFlags_NoScrollWithMouse |
                             ImGuiWindowFlags_NoCollapse;

    ImGui::SetNextWindowPos(ImVec2(0.f, 0.f));
    ImGui::SetNextWindowSize(io.DisplaySize);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.f, 0.f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.f);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, IM_COL32(0, 0, 0, 0));

    ImGui::Begin("##milobot_root", nullptr, flags);
    ImDrawList* dl = ImGui::GetWindowDrawList();

    menu::menu_tick(dt);
    menu::menu_draw(dl, dt);
    menu::overlays_draw(dl, dt);

    ui::popup_render(dl, dt, 1.f);

    ImGui::End();
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(3);
}

// ---------------------------------------------------------------------------
//  Manual host
// ---------------------------------------------------------------------------
bool host_init(HWND hwnd) {
    if (!hwnd) return false;
    if (!init_win32(hwnd)) return false;
    state_mut().menu_open = true;
    return true;
}

void host_frame(float dt) {
    if (!g_ctx_ready) return;
    poll_toggle();
    if (ui::keybind_capturing()) ui::keybind_capture_result(nullptr);
    if (ImGui::GetCurrentContext()) {
        if (g_hwnd && !IsWindow(g_hwnd)) return;
    }
    build_frame(dt);
}

void host_shutdown() {
    shutdown_ui();
}

void tick_background(float dt) {
    menu::menu_tick(dt);
    // if the close animation is still running we must keep rendering
    if (!state().menu_open && menu::open_anim() <= 0.002f) {
        // fully idle: release any animation state so the next open starts clean
    }
    (void)dt;
}

} // namespace overlay
} // namespace mb
