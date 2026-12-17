# assets

`SegoeUI.ttf` is the UI face embedded by `tools/embed_font.py` into
`src/font_data.hpp`. It is Microsoft's Segoe UI (version 5.x, the Windows 10/11
system font); the reference menus render it at 12px with FreeType monochrome
hinting, which reproduces the reference glyph bitmaps exactly.

The overlay can still load the host's `C:\Windows\Fonts\segoeui.ttf` when the
settings pick the system face instead of the embedded copy.
