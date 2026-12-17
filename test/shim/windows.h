// Minimal Win32 shim so the milobot UI layer can be compiled and rendered
// head-less on a POSIX host for visual regression checks.
#pragma once

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <cstdarg>
#include <cstdlib>

typedef unsigned long  DWORD;
typedef int            BOOL;
typedef unsigned char  BYTE;
typedef short          SHORT;
typedef unsigned int   UINT;
typedef void*          HWND;
typedef void*          HMODULE;
typedef void*          HANDLE;
typedef intptr_t       LONG_PTR;
typedef uintptr_t      ULONG_PTR;
typedef char           TCHAR;

#define TRUE  1
#define FALSE 0
#define MAX_PATH 260

#define _vsnprintf vsnprintf

// Virtual key codes used by the keybind widgets
#define VK_LBUTTON  0x01
#define VK_RBUTTON  0x02
#define VK_MBUTTON  0x04
#define VK_XBUTTON1 0x05
#define VK_XBUTTON2 0x06
#define VK_BACK     0x08
#define VK_TAB      0x09
#define VK_RETURN   0x0D
#define VK_SHIFT    0x10
#define VK_CONTROL  0x11
#define VK_MENU     0x12
#define VK_PAUSE    0x13
#define VK_CAPITAL  0x14
#define VK_ESCAPE   0x1B
#define VK_SPACE    0x20
#define VK_PRIOR    0x21
#define VK_NEXT     0x22
#define VK_END      0x23
#define VK_HOME     0x24
#define VK_LEFT     0x25
#define VK_UP       0x26
#define VK_RIGHT    0x27
#define VK_DOWN     0x28
#define VK_SCROLL   0x91
#define VK_NUMPAD0  0x60
#define VK_NUMPAD9  0x69
#define VK_F1       0x70
#define VK_F24      0x87
#define VK_LSHIFT   0xA0
#define VK_RSHIFT   0xA1
#define VK_LCONTROL 0xA2
#define VK_RCONTROL 0xA3
#define VK_LMENU    0xA4
#define VK_RMENU    0xA5
#define VK_LWIN     0x5B
#define VK_RWIN     0x5C
#define VK_OEM_3    0xC0
#define VK_OEM_MINUS 0xBD
#define VK_OEM_PLUS 0xBB
#define VK_INSERT   0x2D
#define VK_DELETE   0x2E

#define INVALID_FILE_ATTRIBUTES ((DWORD)-1)
#define FILE_ATTRIBUTE_DIRECTORY 0x10

inline unsigned char mb_test_keys[256] = { 0 };
inline void mb_test_set_key(int vk, bool down) {
    if (vk >= 0 && vk < 256) mb_test_keys[vk] = down ? 1 : 0;
}
inline SHORT GetAsyncKeyState(int vk) {
    if (vk >= 0 && vk < 256 && mb_test_keys[vk]) return (SHORT)0x8000;
    return 0;
}
inline DWORD GetFileAttributesA(const char*) { return INVALID_FILE_ATTRIBUTES; }
inline UINT  GetWindowsDirectoryA(char* buf, UINT n) { const char* w = "C:\\Windows"; 
    UINT l = (UINT)strlen(w); if (l + 1 > n) return 0; memcpy(buf, w, l + 1); return l; }