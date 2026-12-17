// milobot :: minimal vtable hooking
#pragma once
#include "common.hpp"

namespace mb {
namespace gfx {

// Patches a single vtable slot. The original entry is stored so the hook can
// forward the call. Patching the vtable of a throw-away D3D device is enough
// because every device of that API version shares the same vtable.
class VTableHook {
public:
    bool apply(void** vtable, int index, void* replacement) {
        if (!vtable || index < 0) return false;
        m_vtable  = vtable;
        m_index   = index;
        m_original = vtable[index];
        DWORD old = 0;
        if (!VirtualProtect(&vtable[index], sizeof(void*), PAGE_EXECUTE_READWRITE, &old)) return false;
        vtable[index] = replacement;
        DWORD tmp = 0;
        VirtualProtect(&vtable[index], sizeof(void*), old, &tmp);
        m_installed = true;
        return true;
    }
    void remove() {
        if (!m_installed || !m_vtable) return;
        DWORD old = 0;
        if (VirtualProtect(&m_vtable[m_index], sizeof(void*), PAGE_EXECUTE_READWRITE, &old)) {
            m_vtable[m_index] = m_original;
            DWORD tmp = 0;
            VirtualProtect(&m_vtable[m_index], sizeof(void*), old, &tmp);
        }
        m_installed = false;
    }
    bool  installed() const { return m_installed; }
    void* original() const { return m_original; }

private:
    void** m_vtable = nullptr;
    int    m_index = -1;
    void*  m_original = nullptr;
    bool   m_installed = false;
};

// IAT patching (used for wglSwapBuffers, which is not a COM method).
bool iat_hook(HMODULE module, const char* imported_dll, const char* func,
              void* replacement, void** out_original);

} // namespace gfx
} // namespace mb
