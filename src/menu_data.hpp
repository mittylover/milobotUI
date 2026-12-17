// milobot :: declarative menu content
#pragma once
#include "common.hpp"

namespace mb {
namespace menu {

enum class W : uint8_t {
    Section,
    Check,       // checkbox (+ optional keybind column)
    Label,       // plain text row
    Combo,       // single select
    ComboMulti,  // bitmask select
    SliderF,     // float slider
    SliderI,     // int slider
    Toggle,      // switch
    Gap,         // vertical spacer
};

struct MItem {
    W           kind;
    const char* label;
    const char* var;      // cvar name ("" when none)
    const char* arg;      // combo items ('|' separated) or slider format
    float       lo, hi;
    float       def;
    uint8_t     depth;    // 0..kMaxDepth-1
    int8_t      xoff;     // extra horizontal offset in design px
    const char* keyvar;   // keybind cvar for Check rows
    const char* hint;     // right-aligned grey hint
};

struct MGroup { const char* title; const MItem* items; int n; };

struct MPage {
    const char*   name;
    const MGroup* left;  int nleft;
    const MGroup* right; int nright;
};

struct MTop {
    const char*  name;
    const MPage* pages; int npages;
};

// Top level tabs, in the order they appear in the header.
extern const MTop kTops[];
extern const int  kTopCount;

// settings / players / search are rendered by hand
enum { TOP_Combat = 0, TOP_Visuals, TOP_Misc, TOP_Players, TOP_Settings, TOP_Search };

const MPage* players_page();

void declare_vars();          // registers every cvar in the tables
int  item_var(const MItem& it);   // resolves (and lazily declares) the cvar

} // namespace menu
} // namespace mb
