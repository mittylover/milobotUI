// milobot :: OpenGL 2/3 swap hook (IAT based)
#include "vmt.hpp"
#include "overlay.hpp"

#include <imgui_impl_opengl3.h>
#include <imgui_impl_win32.h>
#include <wingdi.h>

#pragma comment(lib, "opengl32.lib")
#pragma comment(lib, "gdi32.lib")

namespace mb {
namespace gfx {

typedef BOOL(WINAPI* SwapBuffersFn)(HDC);

static SwapBuffersFn g_original_swap = nullptr;
static bool g_imgui_ready = false;

// Both SwapBuffers (gdi32) and wglSwapBuffers (opengl32) share this signature.
static BOOL WINAPI swap_hook(HDC hdc) {
    if (!g_original_swap) return FALSE;

    if (!g_imgui_ready) {
        HWND hwnd = WindowFromDC(wglGetCurrentDC());
        if (hwnd && overlay::init_win32(hwnd)) {
            if (ImGui_ImplOpenGL3_Init(nullptr)) g_imgui_ready = true;
            if (g_imgui_ready) { font_init(); font_crisp(); }
            overlay::set_hwnd(hwnd);
        }
    }

    overlay::poll_toggle();

    if (g_imgui_ready && font_needs_rebuild()) {
        ImGui_ImplOpenGL3_DestroyDeviceObjects();
        font_rebuild_begin();
        font_crisp();
        ImGui_ImplOpenGL3_CreateDeviceObjects();
    }

    if (g_imgui_ready && overlay::wants_frame()) {
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();
        overlay::build_frame(ImGui::GetIO().DeltaTime);
        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    } else if (g_imgui_ready) {
        overlay::tick_background(0.f);
    }

    return g_original_swap(hdc);
}

bool gl_install() {
    if (g_original_swap) return true;
    HMODULE main = GetModuleHandleA(nullptr);
    if (!main) return false;

    void* orig = nullptr;
    bool a = iat_hook(main, "OPENGL32.dll", "wglSwapBuffers",
                      reinterpret_cast<void*>(&swap_hook), &orig);
    if (!a)
        a = iat_hook(main, "GDI32.dll", "SwapBuffers",
                     reinterpret_cast<void*>(&swap_hook), &orig);
    if (a) g_original_swap = reinterpret_cast<SwapBuffersFn>(orig);
    return a;
}

void gl_remove() {
    if (g_imgui_ready) {
        ImGui_ImplOpenGL3_Shutdown();
        g_imgui_ready = false;
    }
    // The IAT entry is intentionally left pointing at swap_hook: restoring it
    // while the game may be mid-present is riskier than the no-op passthrough.
}

} // namespace gfx
} // namespace mb