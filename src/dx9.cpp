// milobot :: Direct3D 9 end-scene hook
#include "vmt.hpp"
#include "overlay.hpp"

#include <d3d9.h>
#include <imgui_impl_dx9.h>
#include <imgui_impl_win32.h>

#pragma comment(lib, "d3d9.lib")

namespace mb {
namespace gfx {

typedef HRESULT(__stdcall* EndSceneFn)(IDirect3DDevice9*);
typedef HRESULT(__stdcall* ResetFn)(IDirect3DDevice9*, D3DPRESENT_PARAMETERS*);

static VTableHook g_hook_endscene;
static VTableHook g_hook_reset;

static IDirect3DDevice9* g_dev = nullptr;
static bool g_imgui_ready = false;
static int  g_width = 0, g_height = 0;

// ---------------------------------------------------------------------------
static HRESULT __stdcall endscene_hook(IDirect3DDevice9* dev) {
    EndSceneFn original = reinterpret_cast<EndSceneFn>(g_hook_endscene.original());
    if (!dev || !original) return D3D_OK;
    if (g_dev && dev != g_dev) return original(dev);

    if (!g_imgui_ready) {
        D3DDEVICE_CREATION_PARAMETERS cp;
        if (FAILED(dev->GetCreationParameters(&cp)) || !cp.hFocusWindow) return original(dev);
        if (!overlay::init_win32(cp.hFocusWindow)) return original(dev);
        ImGui_ImplDX9_Init(dev);
        font_init();
        font_crisp();
        overlay::set_hwnd(cp.hFocusWindow);
        g_dev = dev;
        g_imgui_ready = true;
    }

    overlay::poll_toggle();

    if (font_needs_rebuild()) {
        ImGui_ImplDX9_InvalidateDeviceObjects();
        font_rebuild_begin();
        font_crisp();
        ImGui_ImplDX9_CreateDeviceObjects();
    }

    if (overlay::wants_frame()) {
        D3DVIEWPORT9 vp;
        if (SUCCEEDED(dev->GetViewport(&vp))) {
            g_width = (int)vp.Width;
            g_height = (int)vp.Height;
            overlay::set_display_size(g_width, g_height);
        }

        ImGui_ImplDX9_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();
        overlay::build_frame(ImGui::GetIO().DeltaTime);
        ImGui::Render();
        ImGui_ImplDX9_RenderDrawData(ImGui::GetDrawData());
    } else {
        overlay::tick_background(0.f);
    }

    return original(dev);
}

static HRESULT __stdcall reset_hook(IDirect3DDevice9* dev, D3DPRESENT_PARAMETERS* pp) {
    ResetFn original = reinterpret_cast<ResetFn>(g_hook_reset.original());
    if (g_imgui_ready) ImGui_ImplDX9_InvalidateDeviceObjects();
    HRESULT hr = original ? original(dev, pp) : D3DERR_INVALIDCALL;
    if (SUCCEEDED(hr) && g_imgui_ready) ImGui_ImplDX9_CreateDeviceObjects();
    return hr;
}

// ---------------------------------------------------------------------------
bool dx9_install() {
    if (g_hook_endscene.installed()) return true;

    IDirect3D9* d3d = Direct3DCreate9(D3D_SDK_VERSION);
    if (!d3d) return false;

    HWND hwnd = GetDesktopWindow();
    D3DPRESENT_PARAMETERS pp;
    ZeroMemory(&pp, sizeof(pp));
    pp.Windowed = TRUE;
    pp.SwapEffect = D3DSWAPEFFECT_DISCARD;
    pp.BackBufferFormat = D3DFMT_UNKNOWN;
    pp.BackBufferWidth = 2;
    pp.BackBufferHeight = 2;
    pp.hDeviceWindow = hwnd;

    IDirect3DDevice9* dev = nullptr;
    HRESULT hr = d3d->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, hwnd,
                                   D3DCREATE_SOFTWARE_VERTEXPROCESSING, &pp, &dev);
    bool ok = false;
    if (SUCCEEDED(hr) && dev) {
        void** vt = *reinterpret_cast<void***>(dev);
        // IDirect3DDevice9: 16 Reset, 17 Present, 41 BeginScene, 42 EndScene
        ok = g_hook_endscene.apply(vt, 42, reinterpret_cast<void*>(&endscene_hook));
        g_hook_reset.apply(vt, 16, reinterpret_cast<void*>(&reset_hook));
    }
    if (dev) dev->Release();
    d3d->Release();
    return ok;
}

void dx9_remove() {
    g_hook_endscene.remove();
    g_hook_reset.remove();
    if (g_imgui_ready) {
        ImGui_ImplDX9_Shutdown();
        g_imgui_ready = false;
    }
    g_dev = nullptr;
}

} // namespace gfx
} // namespace mb