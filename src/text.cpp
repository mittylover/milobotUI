// milobot :: text measurement / drawing helpers
#include "common.hpp"

namespace mb {

float text_width(const char* s) {
    if (!s || !*s) return 0.f;
    ImFont* f = font_regular();
    if (!f) return 0.f;
    return f->CalcTextSizeA(f->FontSize, FLT_MAX, 0.f, s).x;
}

float text_width_n(const char* s, size_t n) {
    if (!s || !n) return 0.f;
    ImFont* f = font_regular();
    if (!f) return 0.f;
    return f->CalcTextSizeA(f->FontSize, FLT_MAX, 0.f, s, s + n).x;
}

// ImDrawList::AddText with a hard clip so long option labels can never bleed
// out of their panel column.
void text_clipped(ImDrawList* dl, ImVec2 pos, ImU32 c, const char* begin, const char* end, float wrap) {
    if (!begin) return;
    if (!end) end = begin + strlen(begin);
    if (end <= begin) return;
    dl->AddText(font_regular(), font_regular()->FontSize, pos, c, begin, end, wrap, &dl->_ClipRectStack.back());
}

void draw_text_aligned(ImDrawList* dl, ImVec2 pos, float box_w, const char* s, ImU32 c, TextAlign align) {
    if (!s || !*s) return;
    float w = text_width(s);
    float x = pos.x;
    if (align == TA_Center) x = pos.x + (box_w - w) * 0.5f;
    else if (align == TA_Right) x = pos.x + box_w - w;
    dl->AddText(font_regular(), font_regular()->FontSize, ImVec2(floorf(x), pos.y), c, s);
}

void ellipsize(char* out, size_t out_n, const char* s, float max_w) {
    if (!out_n) return;
    if (!s) { out[0] = 0; return; }
    if (text_width(s) <= max_w) { str_copy(out, out_n, s); return; }

    const char* dots = "...";
    float dots_w = text_width(dots);
    // Binary search for the longest prefix that fits alongside the ellipsis.
    size_t len = strlen(s);
    size_t lo = 0, hi = len;
    while (lo < hi) {
        size_t mid = (lo + hi + 1) / 2;
        if (text_width_n(s, mid) + dots_w <= max_w) lo = mid; else hi = mid - 1;
    }
    if (lo >= out_n) lo = out_n - 1;
    memcpy(out, s, lo);
    str_copy(out + lo, out_n - lo, dots);
}

} // namespace mb
