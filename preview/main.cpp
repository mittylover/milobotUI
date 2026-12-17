// -----------------------------------------------------------------------------
//  milobot :: preview host
// -----------------------------------------------------------------------------
//  Runs the exact same UI, in a normal window, with no injection and no
//  hooks. Useful for iterating on the menu, checking colour themes, and
//  grabbing screenshots to diff against the reference mock-ups.
//
//    milobot_preview.exe
//    milobot_preview.exe --nested
//    milobot_preview.exe --tab 4 --sub 0        (4 = settings)
//    milobot_preview.exe --style crimson --scale 1.25
//    milobot_preview.exe --shot out.bmp --frames 180
//
//  Keys
//    Insert      toggle the menu (so the watermark / keybind list show up too)
//    F2          cycle UI style (default -> nested)
//    F5          reload the autoload config
//    F11         borderless
//    Esc         quit
// -----------------------------------------------------------------------------
#include <windows.h>
#include <d3d11.h>
#include <dxgi.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include <imgui.h>
#include <imgui_impl_dx11.h>
#include <imgui_impl_win32.h>

#include "common.hpp"
#include "overlay.hpp"
#include "menu.hpp"
#include "menu_data.hpp"

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);

// ---------------------------------------------------------------------------
static ID3D11Device*           g_dev = nullptr;
static ID3D11DeviceContext*    g_ctx = nullptr;
static IDXGISwapChain*         g_swap = nullptr;
static ID3D11RenderTargetView* g_rtv = nullptr;
static HWND                    g_hwnd = nullptr;
static int                     g_w = 1280, g_h = 800;
static bool                    g_running = true;
static bool                    g_shot = false;
static const char*             g_shot_path = nullptr;
static int                     g_shot_frame = 180;
static int                     g_frame = 0;
static LARGE_INTEGER           g_qpc_freq, g_qpc_last;

// ---------------------------------------------------------------------------
static void create_rtv() {
    if (g_rtv) { g_rtv->Release(); g_rtv = nullptr; }
    ID3D11Texture2D* back = nullptr;
    if (SUCCEEDED(g_swap->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&back)) && back) {
        g_dev->CreateRenderTargetView(back, nullptr, &g_rtv);
        back->Release();
    }
}

static bool init_d3d() {
    DXGI_SWAP_CHAIN_DESC sd = {};
    sd.BufferCount = 2;
    sd.BufferDesc.Width = (UINT)g_w;
    sd.BufferDesc.Height = (UINT)g_h;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferDesc.RefreshRate.Numerator = 60;
    sd.BufferDesc.RefreshRate.Denominator = 1;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = g_hwnd;
    sd.SampleDesc.Count = 1;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    D3D_FEATURE_LEVEL levels[] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0 };
    D3D_FEATURE_LEVEL got = D3D_FEATURE_LEVEL_11_0;
    HRESULT hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0,
                                               levels, 3, D3D11_SDK_VERSION, &sd, &g_swap,
                                               &g_dev, &got, &g_ctx);
    if (FAILED(hr))
        hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0,
                                           levels, 3, D3D11_SDK_VERSION, &sd, &g_swap,
                                           &g_dev, &got, &g_ctx);
    if (FAILED(hr)) return false;
    create_rtv();
    return g_rtv != nullptr;
}

static void resize(int w, int h) {
    if (w <= 0 || h <= 0 || !g_swap) return;
    g_w = w; g_h = h;
    if (g_rtv) { g_rtv->Release(); g_rtv = nullptr; }
    ImGui_ImplDX11_InvalidateDeviceObjects();
    g_swap->ResizeBuffers(0, (UINT)w, (UINT)h, DXGI_FORMAT_UNKNOWN, 0);
    create_rtv();
    ImGui_ImplDX11_CreateDeviceObjects();
}

// ---------------------------------------------------------------------------
static LRESULT CALLBACK wndproc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    // the overlay swallows game input while the menu is open
    LRESULT res = 0;
    if (mb::overlay::wndproc(h, msg, wp, lp, &res)) return res;

    switch (msg) {
        case WM_SIZE:
            if (wp != SIZE_MINIMIZED) resize(LOWORD(lp), HIWORD(lp));
            return 0;
        case WM_SYSCOMMAND:
            if ((wp & 0xFFF0) == SC_KEYMENU) return 0;   // disable alt-menu
            break;
        case WM_KEYDOWN:
            if (wp == VK_ESCAPE) { g_running = false; return 0; }
            if (wp == VK_F2) {
                mb::Settings& s = mb::settings();
                s.style = (s.style == mb::Style_Nested) ? mb::Style_Default : mb::Style_Nested;
                return 0;
            }
            if (wp == VK_F5) { mb::config_autoload(); return 0; }
            break;
        case WM_CLOSE:
            g_running = false;
            return 0;
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
        default:
            break;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

// ---------------------------------------------------------------------------
static bool write_bmp(const char* path, int w, int h, const unsigned char* bgra) {
    FILE* f = fopen(path, "wb");
    if (!f) return false;
    const int row = ((w * 3) + 3) & ~3;
    const unsigned int data_size = (unsigned int)row * (unsigned int)h;
    const unsigned int file_size = 54 + data_size;
    unsigned char hdr[54] = { 0 };
    hdr[0] = 'B'; hdr[1] = 'M';
    memcpy(hdr + 2, &file_size, 4);
    hdr[10] = 54;
    hdr[14] = 40;
    memcpy(hdr + 18, &w, 4);
    memcpy(hdr + 22, &h, 4);
    hdr[26] = 1; hdr[28] = 24;
    memcpy(hdr + 34, &data_size, 4);
    fwrite(hdr, 1, 54, f);

    unsigned char* line = (unsigned char*)malloc(row);
    for (int y = h - 1; y >= 0; --y) {
        memset(line, 0, row);
        for (int x = 0; x < w; ++x) {
            const unsigned char* px = bgra + ((size_t)y * w + x) * 4;
            line[x * 3 + 0] = px[0];
            line[x * 3 + 1] = px[1];
            line[x * 3 + 2] = px[2];
        }
        fwrite(line, 1, row, f);
    }
    free(line);
    fclose(f);
    return true;
}

static bool grab_backbuffer(const char* path) {
    ID3D11Texture2D* back = nullptr;
    if (FAILED(g_swap->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&back)) || !back) return false;
    D3D11_TEXTURE2D_DESC d;
    back->GetDesc(&d);
    d.Usage = D3D11_USAGE_STAGING;
    d.BindFlags = 0;
    d.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    d.MiscFlags = 0;
    ID3D11Texture2D* stage = nullptr;
    bool ok = false;
    if (SUCCEEDED(g_dev->CreateTexture2D(&d, nullptr, &stage)) && stage) {
        g_ctx->CopyResource(stage, back);
        D3D11_MAPPED_SUBRESOURCE m;
        if (SUCCEEDED(g_ctx->Map(stage, 0, D3D11_MAP_READ, 0, &m))) {
            int w = (int)d.Width, h = (int)d.Height;
            unsigned char* buf = (unsigned char*)malloc((size_t)w * h * 4);
            for (int y = 0; y < h; ++y)
                memcpy(buf + (size_t)y * w * 4, (const unsigned char*)m.pData + (size_t)y * m.RowPitch, (size_t)w * 4);
            g_ctx->Unmap(stage, 0);
            ok = write_bmp(path, w, h, buf);
            free(buf);
        }
        stage->Release();
    }
    back->Release();
    return ok;
}

// ---------------------------------------------------------------------------
static void usage() {
    printf("milobot preview\n"
           "  --w N --h N           window size (default 1280x800)\n"
           "  --nested              start in the nested UI style\n"
           "  --clean               settings-only clean UI\n"
           "  --tab N --sub N       start on a specific page\n"
           "  --style orange|crimson  colour preset\n"
           "  --scale F             ui scale\n"
           "  --name TEXT           override the UI name\n"
           "  --shot FILE.bmp       render, save a screenshot and exit\n"
           "  --frames N            frames to settle before the screenshot (default 180)\n"
           "  Insert toggles the menu, F2 switches style, F5 reloads the config, Esc quits\n");
}

static int  g_argc = 0;
static char** g_argv = nullptr;

static void attach_console() {
    if (!AttachConsole(ATTACH_PARENT_PROCESS)) AllocConsole();
    freopen("CONOUT$", "w", stdout);
    freopen("CONOUT$", "w", stderr);
    freopen("CONIN$", "r", stdin);
    SetConsoleTitleA("milobot preview");
}

static void decode_args() {
    int n = 0;
    LPWSTR* w = CommandLineToArgvW(GetCommandLineW(), &n);
    if (!w) return;
    static char* store[64];
    static char  text[64][512];
    if (n > 64) n = 64;
    for (int i = 0; i < n; ++i) {
        WideCharToMultiByte(CP_UTF8, 0, w[i], -1, text[i], sizeof(text[i]), nullptr, nullptr);
        store[i] = text[i];
    }
    LocalFree(w);
    g_argc = n;
    g_argv = store;
}

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
    attach_console();
    decode_args();
    int argc = g_argc;
    char** argv = g_argv;
    int start_tab = -1, start_sub = 0;
    float scale = 1.f;
    float font_size = 0.f;
    float mw = 0.f, mh = 0.f;
    const char* palette = nullptr;
    const char* name = nullptr;
    bool nested = false, borderless = false, clean = false;

    for (int i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--w") && i + 1 < argc) g_w = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--h") && i + 1 < argc) g_h = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--nested")) nested = true;
        else if (!strcmp(argv[i], "--clean")) clean = true;
        else if (!strcmp(argv[i], "--borderless")) borderless = true;
        else if (!strcmp(argv[i], "--tab") && i + 1 < argc) start_tab = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--sub") && i + 1 < argc) start_sub = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--style") && i + 1 < argc) palette = argv[++i];
        else if (!strcmp(argv[i], "--scale") && i + 1 < argc) { scale = (float)atof(argv[++i]); }
        else if (!strcmp(argv[i], "--font") && i + 1 < argc) font_size = (float)atof(argv[++i]);
        else if (!strcmp(argv[i], "--size") && i + 2 < argc) { mw = (float)atof(argv[++i]); mh = (float)atof(argv[++i]); }
        else if (!strcmp(argv[i], "--name") && i + 1 < argc) name = argv[++i];
        else if (!strcmp(argv[i], "--shot") && i + 1 < argc) { g_shot = true; g_shot_path = argv[++i]; }
        else if (!strcmp(argv[i], "--frames") && i + 1 < argc) g_shot_frame = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--help") || !strcmp(argv[i], "-h")) { usage(); return 0; }
    }

    // ---- window
    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = wndproc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.lpszClassName = L"milobot_preview";
    if (!RegisterClassExW(&wc)) { printf("RegisterClassEx failed\n"); return 1; }

    DWORD style = borderless ? WS_POPUP : WS_OVERLAPPEDWINDOW;
    RECT rc = { 0, 0, g_w, g_h };
    if (!borderless) AdjustWindowRect(&rc, style, FALSE);
    g_hwnd = CreateWindowExW(0, wc.lpszClassName, L"milobot preview",
                             style, CW_USEDEFAULT, CW_USEDEFAULT,
                             rc.right - rc.left, rc.bottom - rc.top,
                             nullptr, nullptr, wc.hInstance, nullptr);
    if (!g_hwnd) { printf("CreateWindowEx failed\n"); return 1; }
    ShowWindow(g_hwnd, SW_SHOW);
    UpdateWindow(g_hwnd);

    if (!init_d3d()) { printf("D3D11 init failed\n"); return 1; }

    // ---- overlay (no hooks: this is a normal host)
    mb::config_init_paths();
    mb::menu::declare_vars();
    mb::game_name(mb::settings().game_name, sizeof(mb::settings().game_name));
    if (palette) mb::palette_apply(palette);
    if (clean) mb::set_clean_ui(true);
    if (name) mb::str_copy(mb::settings().ui_name, mb::kMaxNameLen, name);
    if (font_size > 0.f) mb::settings().font_size = font_size;
    if (mw > 0.f) { mb::settings().menu_w = mw; mb::settings().menu_h = mh; }
    (void)scale;
    if (nested) mb::settings().style = mb::Style_Nested;

    if (!mb::overlay::host_init(g_hwnd)) { printf("overlay init failed\n"); return 1; }
    ImGui_ImplDX11_Init(g_dev, g_ctx);

    {
        mb::State& st = *const_cast<mb::State*>(&mb::state());
        if (start_tab >= 0) { st.tab = start_tab; st.sub = start_sub; }
        else                { st.sub = start_sub; }
    }
    mb::menu::refresh_config_list();

    QueryPerformanceFrequency(&g_qpc_freq);
    QueryPerformanceCounter(&g_qpc_last);

    // ---- loop
    while (g_running) {
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
            if (msg.message == WM_QUIT) g_running = false;
        }
        if (!g_running) break;

        LARGE_INTEGER now;
        QueryPerformanceCounter(&now);
        float dt = (float)((double)(now.QuadPart - g_qpc_last.QuadPart) / (double)g_qpc_freq.QuadPart);
        g_qpc_last = now;
        if (dt <= 0.f) dt = 1.f / 60.f;
        if (dt > 0.1f) dt = 0.1f;

        if (mb::font_needs_rebuild()) {
            ImGui_ImplDX11_InvalidateDeviceObjects();
            mb::font_rebuild_begin();
            ImGui_ImplDX11_CreateDeviceObjects();
        }

        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();

        mb::overlay::host_frame(dt);

        ImGui::Render();

        const float clear[4] = { 0.05f, 0.06f, 0.08f, 1.f };
        g_ctx->OMSetRenderTargets(1, &g_rtv, nullptr);
        g_ctx->ClearRenderTargetView(g_rtv, clear);
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());

        ++g_frame;
        const bool want_shot = g_shot && g_frame >= g_shot_frame;
        if (want_shot) {
            if (grab_backbuffer(g_shot_path)) printf("saved %s (%dx%d)\n", g_shot_path, g_w, g_h);
            else printf("screenshot failed\n");
        }
        g_swap->Present(1, 0);
        if (want_shot) g_running = false;
    }

    ImGui_ImplDX11_Shutdown();
    mb::overlay::host_shutdown();
    if (g_rtv) g_rtv->Release();
    if (g_swap) g_swap->Release();
    if (g_ctx) g_ctx->Release();
    if (g_dev) g_dev->Release();
    return 0;
}
