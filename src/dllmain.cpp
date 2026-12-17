// milobot :: injectable DLL entry point
#include "milobot/milobot.hpp"

#include <windows.h>
#include <process.h>

// ---------------------------------------------------------------------------
//  Background installation
//
//  DllMain must stay as close to a no-op as possible: loader lock is held and
//  creating devices or windows there deadlocks most hosts. All real work runs
//  on a short-lived worker thread that waits for the host to finish starting.
// ---------------------------------------------------------------------------
static bool host_ready() {
    // Give the target a moment to create its window and renderer.
    HWND w = GetActiveWindow();
    if (w) return true;
    w = FindWindowA(nullptr, nullptr);
    return w != nullptr;
}

static unsigned __stdcall install_worker(void*) {
    for (int i = 0; i < 40; ++i) {          // up to ~4 s
        if (host_ready()) break;
        Sleep(100);
    }
    Sleep(250);
    mb::Install();
    return 0;
}

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID reserved) {
    switch (reason) {
        case DLL_PROCESS_ATTACH: {
            DisableThreadLibraryCalls(module);
            HANDLE h = (HANDLE)_beginthreadex(nullptr, 0, install_worker, nullptr, 0, nullptr);
            if (h) CloseHandle(h);
            break;
        }
        case DLL_PROCESS_DETACH:
            // Only tear down on an explicit unload; during process exit the
            // renderer may already be gone and touching it would hang.
            if (reserved == nullptr) mb::Uninstall();
            break;
        default:
            break;
    }
    return TRUE;
}

// Optional explicit exports for manual loading / unload ordering.
MB_EXPORT bool milobot_install() { return mb::Install(); }
MB_EXPORT void milobot_uninstall() { mb::Uninstall(); }
MB_EXPORT bool milobot_toggle() {
    mb::State* st = const_cast<mb::State*>(&mb::state());
    st->menu_open = !st->menu_open;
    return st->menu_open;
}