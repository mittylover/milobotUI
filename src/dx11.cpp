// milobot :: Direct3D 11 present hook
#include "vmt.hpp"
#include "overlay.hpp"

#include <d3d11.h>
#include <dxgi.h>
#include <imgui_impl_dx11.h>
#include <imgui_impl_win32.h>

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")

namespace mb {
namespace gfx {

typedef HRESULT(__stdcall* PresentFn)(IDXGISwapChain*, UINT, UINT);
typedef HRESULT(__stdcall* ResizeFn)(IDXGISwapChain*, UINT, UINT, UINT, DXGI_FORMAT, UINT);

static VTableHook g_hook_present;
static VTableHook g_hook_resize;

static ID3D11Device*           g_dev = nullptr;
static ID3D11DeviceContext*    g_ctx = nullptr;
static ID3D11RenderTargetView* g_rtv = nullptr;
static int  g_rtv_w = 0, g_rtv_h = 0;
static bool g_imgui_ready = false;

// ---------------------------------------------------------------------------
static bool ensure_rtv(IDXGISwapChain* sc) {
    DXGI_SWAP_CHAIN_DESC d;
    if (FAILED(sc->GetDesc(&d))) return false;
    if (g_rtv && d.BufferDesc.Width == (UINT)g_rtv_w && d.BufferDesc.Height == (UINT)g_rtv_h)
        return true;

    if (g_rtv) { g_rtv->Release(); g_rtv = nullptr; }
    ID3D11Texture2D* back = nullptr;
    if (FAILED(sc->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&back))) || !back)
        return false;
    HRESULT hr = g_dev->CreateRenderTargetView(back, nullptr, &g_rtv);
    back->Release();
    if (FAILED(hr)) { g_rtv = nullptr; return false; }
    g_rtv_w = (int)d.BufferDesc.Width;
    g_rtv_h = (int)d.BufferDesc.Height;
    return true;
}

// ---------------------------------------------------------------------------
static HRESULT __stdcall present_hook(IDXGISwapChain* sc, UINT sync, UINT flags) {
    PresentFn original = reinterpret_cast<PresentFn>(g_hook_present.original());
    if (!sc || !original) return S_OK;
    if (flags & DXGI_PRESENT_TEST) return original(sc, sync, flags);

    if (!g_dev) {
        if (FAILED(sc->GetDevice(__uuidof(ID3D11Device), reinterpret_cast<void**>(&g_dev))) || !g_dev) {
            g_dev = nullptr;
            return original(sc, sync, flags);
        }
        g_dev->GetImmediateContext(&g_ctx);
    }

    if (!g_imgui_ready) {
        DXGI_SWAP_CHAIN_DESC d;
        if (FAILED(sc->GetDesc(&d)) || !d.OutputWindow) return original(sc, sync, flags);
        if (!overlay::init_win32(d.OutputWindow)) return original(sc, sync, flags);
        ImGui_ImplDX11_Init(g_dev, g_ctx);
        font_init();
        font_crisp();
        overlay::set_hwnd(d.OutputWindow);
        overlay::set_display_size((int)d.BufferDesc.Width, (int)d.BufferDesc.Height);
        g_imgui_ready = true;
    }

    overlay::poll_toggle();

    // A font size change (or a face switch) rebuilds the atlas; the device
    // objects have to be recreated around it.
    if (font_needs_rebuild()) {
        ImGui_ImplDX11_InvalidateDeviceObjects();
        font_rebuild_begin();
        font_crisp();
        ImGui_ImplDX11_CreateDeviceObjects();
    }

    if (overlay::wants_frame()) {
        if (!ensure_rtv(sc)) return original(sc, sync, flags);

        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();

        overlay::build_frame(ImGui::GetIO().DeltaTime);

        ImGui::Render();

        ID3D11RenderTargetView* old_rtv = nullptr;
        ID3D11DepthStencilView* old_dsv = nullptr;
        g_ctx->OMGetRenderTargets(1, &old_rtv, &old_dsv);
        g_ctx->OMSetRenderTargets(1, &g_rtv, nullptr);

        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());

        g_ctx->OMSetRenderTargets(1, &old_rtv, old_dsv);
        if (old_rtv) old_rtv->Release();
        if (old_dsv) old_dsv->Release();
    } else {
        overlay::tick_background(0.f);
    }

    return original(sc, sync, flags);
}

static HRESULT __stdcall resize_hook(IDXGISwapChain* sc, UINT bw, UINT bh, UINT nf,
                                     DXGI_FORMAT fmt, UINT flags) {
    ResizeFn original = reinterpret_cast<ResizeFn>(g_hook_resize.original());
    if (g_rtv) { g_rtv->Release(); g_rtv = nullptr; }
    g_rtv_w = g_rtv_h = 0;
    if (g_imgui_ready) ImGui_ImplDX11_InvalidateDeviceObjects();
    HRESULT hr = original ? original(sc, bw, bh, nf, fmt, flags) : E_FAIL;
    if (g_imgui_ready) ImGui_ImplDX11_CreateDeviceObjects();
    return hr;
}

// ---------------------------------------------------------------------------
//  Installation: build a throw-away device so the shared vtable can be patched
// ---------------------------------------------------------------------------
static HWND  g_dummy_hwnd = nullptr;
static bool  g_dummy_class = false;

static void destroy_dummy_window() {
    if (g_dummy_hwnd) { DestroyWindow(g_dummy_hwnd); g_dummy_hwnd = nullptr; }
    if (g_dummy_class) { UnregisterClassA("milobot_dummy", GetModuleHandleA(nullptr)); g_dummy_class = false; }
}

bool dx11_install() {
    if (g_hook_present.installed()) return true;

    WNDCLASSEXA wc = {};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = DefWindowProcA;
    wc.hInstance = GetModuleHandleA(nullptr);
    wc.lpszClassName = "milobot_dummy";
    if (RegisterClassExA(&wc)) g_dummy_class = true;
    g_dummy_hwnd = CreateWindowExA(0, "milobot_dummy", "", WS_OVERLAPPEDWINDOW,
                                   0, 0, 64, 64, nullptr, nullptr, wc.hInstance, nullptr);
    if (!g_dummy_hwnd) { destroy_dummy_window(); return false; }

    DXGI_SWAP_CHAIN_DESC sd = {};
    sd.BufferCount = 1;
    sd.BufferDesc.Width = 2;
    sd.BufferDesc.Height = 2;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = g_dummy_hwnd;
    sd.SampleDesc.Count = 1;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    D3D_FEATURE_LEVEL levels[] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0 };
    D3D_FEATURE_LEVEL got = D3D_FEATURE_LEVEL_11_0;

    IDXGISwapChain* sc = nullptr;
    ID3D11Device* dev = nullptr;
    ID3D11DeviceContext* ctx = nullptr;
    HRESULT hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0,
                                               levels, 3, D3D11_SDK_VERSION, &sd, &sc, &dev, &got, &ctx);
    if (FAILED(hr)) {
        hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0,
                                           levels, 3, D3D11_SDK_VERSION, &sd, &sc, &dev, &got, &ctx);
    }

    bool ok = false;
    if (SUCCEEDED(hr) && sc) {
        void** vt = *reinterpret_cast<void***>(sc);
        // IDXGISwapChain: 0 QueryInterface ... 8 Present, 9 GetBuffer,
        //                 10 SetFullscreenState, 11 GetFullscreenState,
        //                 12 GetDesc, 13 ResizeBuffers
        ok = g_hook_present.apply(vt, 8, reinterpret_cast<void*>(&present_hook));
        g_hook_resize.apply(vt, 13, reinterpret_cast<void*>(&resize_hook));
    }
    if (sc) sc->Release();
    if (ctx) ctx->Release();
    if (dev) dev->Release();
    destroy_dummy_window();
    return ok;
}

void dx11_remove() {
    g_hook_present.remove();
    g_hook_resize.remove();
    if (g_imgui_ready) {
        ImGui_ImplDX11_Shutdown();
        g_imgui_ready = false;
    }
    if (g_rtv) { g_rtv->Release(); g_rtv = nullptr; }
    if (g_ctx) { g_ctx->Release(); g_ctx = nullptr; }
    if (g_dev) { g_dev->Release(); g_dev = nullptr; }
    g_rtv_w = g_rtv_h = 0;
}

} // namespace gfx
} // namespace mb
