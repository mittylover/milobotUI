# ---------------------------------------------------------------------------
#  milobot :: in-process overlay UI
#
#  Produces a single self-contained DLL (milobot.dll) that hooks the host
#  process' present chain and draws the menu on top of it.
#
#  Visual Studio 2019/2022:
#      cmake -B build -A x64
#      cmake --build build --config Release
#
#  MinGW-w64 (LLVM or GCC):
#      cmake -B build -G Ninja -DCMAKE_CXX_COMPILER=x86_64-w64-mingw32-clang++
#      cmake --build build
# ---------------------------------------------------------------------------
cmake_minimum_required(VERSION 3.20)

project(milobot VERSION 1.0.0 LANGUAGES C CXX)

if(NOT WIN32)
    message(FATAL_ERROR "milobot targets Windows only (Direct3D 11/9 and OpenGL).")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

# ---------------------------------------------------------------------------
#  Options
# ---------------------------------------------------------------------------
option(MB_WITH_DX11       "Hook Direct3D 11 Present"     ON)
option(MB_WITH_DX9        "Hook Direct3D 9 EndScene"     ON)
option(MB_WITH_GL         "Hook OpenGL swap buffers"     ON)
option(MB_BUILD_HARNESS   "Build the head-less render harness (dev only)" OFF)
option(MB_BUILD_PREVIEW   "Build the standalone preview window (no injection)" ON)

# ---------------------------------------------------------------------------
#  ImGui (vendored)
# ---------------------------------------------------------------------------
set(IMGUI_DIR ${CMAKE_CURRENT_SOURCE_DIR}/third_party/imgui)
set(FREETYPE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/third_party/freetype)

# ---------------------------------------------------------------------------
#  FreeType (vendored, static). The UI rasterises its embedded Segoe UI face
#  through FreeType in monochrome mode; zlib/bzip2/png support is disabled in
#  the vendored ftoption.h so there are no external dependencies.
# ---------------------------------------------------------------------------
add_library(freetype STATIC
    ${FREETYPE_DIR}/src/base/ftsystem.c
    ${FREETYPE_DIR}/src/base/ftinit.c
    ${FREETYPE_DIR}/src/base/ftbase.c
    ${FREETYPE_DIR}/src/base/ftbbox.c
    ${FREETYPE_DIR}/src/base/ftbitmap.c
    ${FREETYPE_DIR}/src/base/ftglyph.c
    ${FREETYPE_DIR}/src/base/ftmm.c
    ${FREETYPE_DIR}/src/base/ftdebug.c
    ${FREETYPE_DIR}/src/base/ftsynth.c
    ${FREETYPE_DIR}/src/raster/raster.c
    ${FREETYPE_DIR}/src/smooth/smooth.c
    ${FREETYPE_DIR}/src/truetype/truetype.c
    ${FREETYPE_DIR}/src/sfnt/sfnt.c
    ${FREETYPE_DIR}/src/autofit/autofit.c
    ${FREETYPE_DIR}/src/psnames/psnames.c
    ${FREETYPE_DIR}/src/psaux/psaux.c
    ${FREETYPE_DIR}/src/cff/cff.c
    ${FREETYPE_DIR}/src/pshinter/pshinter.c
)
target_include_directories(freetype PUBLIC
    ${FREETYPE_DIR}/include
)
set_target_properties(freetype PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON)
target_compile_definitions(freetype PRIVATE FT2_BUILD_LIBRARY)
if(MSVC)
    target_compile_definitions(freetype PRIVATE _CRT_SECURE_NO_WARNINGS)
    target_compile_options(freetype PRIVATE /O2)
else()
    target_compile_options(freetype PRIVATE -O2)
endif()

add_library(imgui STATIC
    ${IMGUI_DIR}/imgui.cpp
    ${IMGUI_DIR}/imgui_draw.cpp
    ${IMGUI_DIR}/imgui_tables.cpp
    ${IMGUI_DIR}/imgui_widgets.cpp
    ${FREETYPE_DIR}/imgui_freetype.cpp
)
target_include_directories(imgui PUBLIC ${IMGUI_DIR} ${FREETYPE_DIR} ${FREETYPE_DIR}/include)
target_link_libraries(imgui PUBLIC freetype)
set_target_properties(imgui PROPERTIES POSITION_INDEPENDENT_CODE ON)

set(IMGUI_BACKENDS ${IMGUI_DIR}/backends/imgui_impl_win32.cpp)
if(MB_WITH_DX11)
    list(APPEND IMGUI_BACKENDS ${IMGUI_DIR}/backends/imgui_impl_dx11.cpp)
endif()
if(MB_WITH_DX9)
    list(APPEND IMGUI_BACKENDS ${IMGUI_DIR}/backends/imgui_impl_dx9.cpp)
endif()
if(MB_WITH_GL)
    list(APPEND IMGUI_BACKENDS ${IMGUI_DIR}/backends/imgui_impl_opengl3.cpp)
endif()

add_library(imgui_backends STATIC ${IMGUI_BACKENDS})
target_link_libraries(imgui_backends PUBLIC imgui)
target_compile_definitions(imgui_backends PRIVATE
    IMGUI_IMPL_OPENGL_LOADER_CUSTOM=0
)

# ---------------------------------------------------------------------------
#  milobot
# ---------------------------------------------------------------------------
add_library(milobot SHARED
    src/config.cpp
    src/dllmain.cpp
    src/fonts.cpp
    src/iat.cpp
    src/install.cpp
    src/menu.cpp
    src/menu_data.cpp
    src/overlay.cpp
    src/overlays.cpp
    src/text.cpp
    src/theme.cpp
    src/widgets.cpp
)

if(MB_WITH_DX11)
    target_sources(milobot PRIVATE src/dx11.cpp)
endif()
if(MB_WITH_DX9)
    target_sources(milobot PRIVATE src/dx9.cpp)
endif()
if(MB_WITH_GL)
    target_sources(milobot PRIVATE src/gl.cpp)
endif()

target_include_directories(milobot PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)
# Public API header only
target_include_directories(milobot PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)

target_link_libraries(milobot PRIVATE
    imgui
    imgui_backends
    d3d11 dxgi d3dcompiler
    d3d9
    opengl32
    dwmapi
    gdi32 user32 shell32 ole32 imm32 imagehlp uuid version
)

if(MB_WITH_DX11)
    target_compile_definitions(milobot PRIVATE MB_WITH_DX11)
endif()
if(MB_WITH_DX9)
    target_compile_definitions(milobot PRIVATE MB_WITH_DX9)
endif()
if(MB_WITH_GL)
    target_compile_definitions(milobot PRIVATE MB_WITH_GL)
endif()

set_target_properties(milobot PROPERTIES
    OUTPUT_NAME "milobot"
    PREFIX ""
)

if(MSVC)
    target_compile_options(milobot PRIVATE /O2 /GS- /Gy /Gw /permissive-)
    target_compile_options(imgui PRIVATE /O2)
    # Fully static CRT so the DLL can be dropped into any process.
    set_property(TARGET milobot imgui imgui_backends PROPERTY
                 MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    target_link_options(milobot PRIVATE /INCREMENTAL:NO)
else()
    target_compile_options(milobot PRIVATE -O2 -fno-exceptions -fno-rtti -fms-extensions)
    target_link_options(milobot PRIVATE -static -Wl,--no-undefined)
endif()

# ---------------------------------------------------------------------------
#  Standalone preview window: same UI, no injection, no hooks
# ---------------------------------------------------------------------------
if(MB_BUILD_PREVIEW)
    add_executable(milobot_preview WIN32
        preview/main.cpp
        src/config.cpp src/fonts.cpp src/menu.cpp src/menu_data.cpp
        src/overlay.cpp src/overlays.cpp src/text.cpp src/theme.cpp src/widgets.cpp
    )
    target_include_directories(milobot_preview PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${CMAKE_CURRENT_SOURCE_DIR}/src
    )
    target_link_libraries(milobot_preview PRIVATE
        imgui imgui_backends
        d3d11 dxgi d3dcompiler dwmapi
        gdi32 user32 shell32 ole32 imm32 uuid version
    )
    target_compile_definitions(milobot_preview PRIVATE MB_PREVIEW_HOST=1)
    set_target_properties(milobot_preview PROPERTIES OUTPUT_NAME "milobot_preview")
    if(MSVC)
        set_property(TARGET milobot_preview PROPERTY
                     MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    else()
        target_compile_options(milobot_preview PRIVATE -O2 -fno-exceptions -fno-rtti -fms-extensions)
        target_link_options(milobot_preview PRIVATE -static -mwindows)
    endif()
endif()

# ---------------------------------------------------------------------------
#  Optional head-less render harness (not part of the shipped DLL)
# ---------------------------------------------------------------------------
if(MB_BUILD_HARNESS)
    add_executable(milobot_harness
        test/harness.cpp
        test/harness_config.cpp
        src/theme.cpp src/text.cpp src/widgets.cpp src/menu.cpp src/menu_data.cpp
        src/overlays.cpp src/fonts.cpp
    )
    target_include_directories(milobot_harness PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${CMAKE_CURRENT_SOURCE_DIR}/test
        ${CMAKE_CURRENT_SOURCE_DIR}/test/shim
    )
    target_link_libraries(milobot_harness PRIVATE imgui)
endif()