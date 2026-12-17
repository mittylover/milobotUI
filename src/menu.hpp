// milobot :: menu entry points
#pragma once
#include "common.hpp"

namespace mb {
namespace menu {

// Draws the whole menu (header, navigation, panels, overlays hooks).
// `dl` must be the unclipped full-screen draw list.
void menu_draw(ImDrawList* dl, float dt);

// Watermark and keybind list overlays. Safe to call while the menu is closed.
void overlays_draw(ImDrawList* dl, float dt);

// Per-frame housekeeping that must run even when the menu is hidden.
void menu_tick(float dt);

// Pushes a line onto the notification stack (game events, config loads, ...).
void notify(const char* text);
void notifyf(const char* fmt, ...);
void notify_clear();
void notify_tick(float dt);

// Current open animation, 0 = fully closed.
float open_anim();

// Re-reads the config directory listing.
void refresh_config_list();

const char* search_text();

// Clean mode exposes only the settings tab (theme / ui settings and settings)
// and hides the feature tabs, sidebar groups and search box. The settings tab
// is always present in both full and clean modes.
bool clean_ui();
void set_clean_ui(bool enabled);

} // namespace menu
} // namespace mb
