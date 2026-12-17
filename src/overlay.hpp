// milobot :: overlay orchestration shared by every render backend
#pragma once
#include "common.hpp"

struct IDXGISwapChain;
struct IDirect3DDevice9;

namespace mb {
namespace overlay {

// --- lifecycle
void set_hwnd(HWND h);          // learned from the swapchain on first present
bool ensure_context();          // creates the ImGui context + font atlas
bool init_win32(HWND h);        // ImGui Win32 backend, once
void shutdown_ui();             // ImGui context + font atlas teardown

// --- per-frame
void  poll_toggle();            // edge-detects settings().toggle_key
bool  wants_frame();            // true when the menu or an overlay needs drawing
void  build_frame(float dt);    // draws menu + overlays + deferred popups
void  tick_background(float dt);// housekeeping when nothing is drawn

// --- input
bool  wndproc(HWND h, UINT msg, WPARAM wp, LPARAM lp, LRESULT* result);
void  on_open_changed();        // cursor + clip management

// --- device tracking (used by the backends to know when to reset)
void  set_display_size(int w, int h);
HWND  hwnd();

// True when the host has a pending resize request (ResizeBuffers hook).
extern bool g_resize_pending;

// ---------------------------------------------------------------------------
//  Manual host (used by the standalone preview app)
//
//  Same UI, no hooking: the caller owns the window, the device and the
//  present loop and just asks the overlay to build a frame.
// ---------------------------------------------------------------------------
bool host_init(HWND hwnd);      // ImGui context, fonts, Win32 backend
void host_frame(float dt);      // builds the UI into the current ImGui frame
void host_shutdown();

} // namespace overlay
} // namespace mb
