// milobot :: Import Address Table patching (used for OpenGL)
#include "vmt.hpp"
#include <imagehlp.h>

#pragma comment(lib, "imagehlp.lib")

namespace mb {
namespace gfx {

bool iat_hook(HMODULE module, const char* imported_dll, const char* func,
              void* replacement, void** out_original) {
    if (!module || !func || !replacement) return false;

    ULONG size = 0;
    auto* base = reinterpret_cast<PIMAGE_DOS_HEADER>(module);
    if (base->e_magic != IMAGE_DOS_SIGNATURE) return false;
    auto* nt = reinterpret_cast<PIMAGE_NT_HEADERS>(reinterpret_cast<BYTE*>(module) + base->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) return false;

    auto& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!dir.VirtualAddress) return false;

    auto* imp = reinterpret_cast<PIMAGE_IMPORT_DESCRIPTOR>(
        reinterpret_cast<BYTE*>(module) + dir.VirtualAddress);

    for (; imp->Name; ++imp) {
        const char* dll = reinterpret_cast<const char*>(reinterpret_cast<BYTE*>(module) + imp->Name);
        if (imported_dll && !str_ieq(dll, imported_dll)) continue;

        auto* thunk = reinterpret_cast<PIMAGE_THUNK_DATA>(
            reinterpret_cast<BYTE*>(module) + imp->FirstThunk);
        auto* orig = reinterpret_cast<PIMAGE_THUNK_DATA>(
            reinterpret_cast<BYTE*>(module) + imp->OriginalFirstThunk);

        for (; thunk->u1.Function; ++thunk) {
            if (!orig) break;
            if (!IMAGE_SNAP_BY_ORDINAL(orig->u1.Ordinal)) {
                auto* by_name = reinterpret_cast<PIMAGE_IMPORT_BY_NAME>(
                    reinterpret_cast<BYTE*>(module) + orig->u1.AddressOfData);
                if (by_name && strcmp(reinterpret_cast<const char*>(by_name->Name), func) == 0) {
                    DWORD old = 0;
                    if (!VirtualProtect(&thunk->u1.Function, sizeof(void*), PAGE_EXECUTE_READWRITE, &old))
                        return false;
                    if (out_original) *out_original = reinterpret_cast<void*>(thunk->u1.Function);
                    thunk->u1.Function = reinterpret_cast<ULONG_PTR>(replacement);
                    DWORD tmp = 0;
                    VirtualProtect(&thunk->u1.Function, sizeof(void*), old, &tmp);
                    size = 1;
                    return true;
                }
            }
            ++orig;
        }
    }
    (void)size;
    return false;
}

} // namespace gfx
} // namespace mb