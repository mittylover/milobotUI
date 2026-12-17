// milobot :: public entry points
#include "overlay.hpp"
#include "menu.hpp"
#include "menu_data.hpp"

namespace mb {
namespace gfx {
bool dx11_install();
void dx11_remove();
bool dx9_install();
void dx9_remove();
bool gl_install();
void gl_remove();
} // namespace gfx

static bool g_installed = false;
static bool g_hooks_any = false;

bool Install() {
    if (g_installed) return g_hooks_any;

    config_init_paths();

    // Detect the host process name before a config gets a chance to override it.
    Settings& s = settings();
    if (!s.game_name[0]) game_name(s.game_name, sizeof(s.game_name));

    menu::declare_vars();
    config_autoload();
    if (!s.game_name[0]) game_name(s.game_name, sizeof(s.game_name));
    menu::refresh_config_list();

    bool any = false;
#ifdef MB_WITH_DX11
    any = gfx::dx11_install() || any;
#endif
#ifdef MB_WITH_DX9
    any = gfx::dx9_install() || any;
#endif
#ifdef MB_WITH_GL
    any = gfx::gl_install() || any;
#endif

    g_hooks_any = any;
    g_installed = true;
    state_mut().installed = true;
    return any;
}

bool clean_ui() { return menu::clean_ui(); }
void set_clean_ui(bool enabled) { menu::set_clean_ui(enabled); }

void Uninstall() {
    if (!g_installed) return;

#ifdef MB_WITH_DX11
    gfx::dx11_remove();
#endif
#ifdef MB_WITH_DX9
    gfx::dx9_remove();
#endif
#ifdef MB_WITH_GL
    gfx::gl_remove();
#endif

    overlay::shutdown_ui();
    g_installed = false;
    state_mut().installed = false;
}

} // namespace mb