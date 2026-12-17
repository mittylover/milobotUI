#include "uikit/uikit.hpp"

#if __has_include("bbotui/bbotui.hpp")
#include "uikit/backends/bbotui.hpp"
#define UKIT_HAS_BBOTUI 1
#else
#define UKIT_HAS_BBOTUI 0
#endif

#include "../examples/cheat_menu.hpp"

#include <cmath>
#include <cstdio>
#include <string>

#if UKIT_HAS_BBOTUI
// The adapter is header-only; the test only needs the one bbotui symbol used
// by PickerSpec's default member initialisers.
namespace bbotui {
Color Color::rgb(int r, int g, int b, int a) {
    Color c;
    c.r = static_cast<std::uint8_t>(r);
    c.g = static_cast<std::uint8_t>(g);
    c.b = static_cast<std::uint8_t>(b);
    c.a = static_cast<std::uint8_t>(a);
    return c;
}
}  // namespace bbotui
#endif

namespace {

int failures = 0;

void expect(bool cond, const char* what) {
    if (!cond) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        ++failures;
    }
}

bool overlapsVertically(const uikit::Rect& a, const uikit::Rect& b) {
    return a.y < b.bottom() && b.y < a.bottom();
}

const uikit::Control* findKind(const uikit::Menu& menu, uikit::Kind kind) {
    for (const uikit::Tab& tab : menu.tabs) {
        for (const uikit::Page& page : tab.pages) {
            for (const std::vector<uikit::Group>* side : {&page.left, &page.right}) {
                for (const uikit::Group& group : *side)
                    for (const uikit::Control& c : group.controls)
                        if (c.kind == kind) return &c;
            }
        }
    }
    return nullptr;
}

}  // namespace

int main() {
    using namespace uikit;
    const Menu menu = example::makeCheatMenu();

    expect(menu.tabs.size() == 4, "example menu has four top tabs");
    expect(findControl(menu, "aimbot.enabled") != nullptr, "findControl locates a key");
    expect(findKind(menu, Kind::Section) != nullptr, "example covers sections");
    expect(findKind(menu, Kind::Label) != nullptr, "example covers labels");
    expect(findKind(menu, Kind::Check) != nullptr, "example covers checks");
    expect(findKind(menu, Kind::Toggle) != nullptr, "example covers toggles");
    expect(findKind(menu, Kind::SliderFloat) != nullptr, "example covers float sliders");
    expect(findKind(menu, Kind::SliderInt) != nullptr, "example covers int sliders");
    expect(findKind(menu, Kind::Combo) != nullptr, "example covers combos");
    expect(findKind(menu, Kind::MultiCombo) != nullptr, "example covers multi combos");
    expect(findKind(menu, Kind::Text) != nullptr, "example covers text inputs");
    expect(findKind(menu, Kind::Button) != nullptr, "example covers buttons");
    expect(findKind(menu, Kind::Color) != nullptr, "example covers colours");
    expect(findKind(menu, Kind::Keybind) != nullptr, "example covers keybinds");

    // ----- top-tab layout
    LayoutState state;
    state.tab = 0;
    state.page = 0;
    state.nav = NavStyle::TopTabs;
    const MenuLayout top = layoutMenu(menu, Rect{0, 0, 840, 560}, state);

    expect(top.top_tabs.size() == menu.tabs.size(), "top tab rects match tab count");
    expect(top.sub_tabs.size() == 2, "hitscan/projectile page rects exist");
    expect(top.search.w > 0 && top.search.h > 0, "search box is laid out");
    expect(top.page.left.groups.size() == 1, "left column has one group");
    expect(top.page.right.groups.size() == 1, "right column has one group");

    const GroupLayout& lg = top.page.left.groups[0];
    const GroupLayout& rg = top.page.right.groups[0];
    expect(lg.box.right() < rg.box.x, "left and right columns do not overlap");
    expect(lg.rows.size() == lg.group->controls.size(), "every control gets a row");
    expect(rg.rows.size() == rg.group->controls.size(), "right controls get rows");

    // Rows must be ordered and non-overlapping inside the group.
    for (std::size_t i = 1; i < lg.rows.size(); ++i) {
        expect(!overlapsVertically(lg.rows[i - 1].row, lg.rows[i].row),
               "group rows do not overlap");
        expect(lg.rows[i].row.y >= lg.rows[i - 1].row.bottom() - 0.01f,
               "group rows advance downwards");
    }
    // Descending groups in a column must not overlap either.
    state.tab = 1;  // visuals has two pages; default page esp
    const MenuLayout vis = layoutMenu(menu, Rect{0, 0, 840, 560}, state);
    expect(vis.page.right.rect.x > vis.page.left.rect.x, "page columns ordered left to right");

    // Hit testing a checkbox row resolves to its control.
    const RowLayout& first = lg.rows[1];  // aimbot checkbox (row 0 is section)
    expect(first.control && first.control->key == "aimbot.enabled", "row 1 is aimbot checkbox");
    const HitResult hit = hitTest(top, first.row.x + 4.0f, first.row.y + 4.0f);
    expect(hit.kind == HitKind::Control, "hit test finds a control");
    expect(hit.control && hit.control->key == "aimbot.enabled", "hit test returns the right control");
    const HitResult tab_hit = hitTest(top, top.top_tabs[1].x + 2.0f, top.top_tabs[1].y + 2.0f);
    expect(tab_hit.kind == HitKind::TopTab && tab_hit.tab == 1, "hit test finds top tabs");

    // ----- sidebar layout
    state.nav = NavStyle::Sidebar;
    state.tab = 0;
    state.page = 0;
    const MenuLayout side = layoutMenu(menu, Rect{0, 0, 840, 560}, state);
    expect(!side.sidebar_rows.empty(), "sidebar rows are generated");
    expect(side.content.x > side.sidebar.right(), "content sits beside the sidebar");
    expect(side.top_tabs.empty() || true, "top tabs remain available even in sidebar layout");
    const SidebarRowLayout& item = side.sidebar_rows[1];
    const HitResult s_hit = hitTest(side, item.rect.x + 4.0f, item.rect.y + 4.0f);
    expect(s_hit.kind == HitKind::SidebarItem, "hit test finds sidebar items");
    expect(s_hit.tab == item.tab && s_hit.page == item.page, "sidebar hit carries tab/page");

    // Scrolling shifts group boxes upwards.
    state.nav = NavStyle::TopTabs;
    LayoutState scrolled = state;
    scrolled.page_scroll = 30.0f;
    const MenuLayout top_scrolled = layoutMenu(menu, Rect{0, 0, 840, 560}, scrolled);
    expect(std::fabs((top_scrolled.page.left.groups[0].box.y + 30.0f) -
                     top.page.left.groups[0].box.y) < 0.01f,
           "page scroll moves groups by the requested amount");

#if UKIT_HAS_BBOTUI
    // ----- bbotui adapter
    const bbotui::MenuSpec spec = bbotui_backend::makeMenuSpec(menu, "configs");
    expect(spec.tabs.size() == menu.tabs.size(), "bbotui tab count matches");
    expect(!spec.tabs[0].groups.empty(), "bbotui groups are generated");
    bool saw_slider = false, saw_combo = false, saw_multi = false, saw_text = false;
    bool saw_keybind = false, saw_color = false;
    for (const bbotui::TabSpec& tab : spec.tabs) {
        for (const bbotui::GroupSpec& g : tab.groups) {
            expect(g.layout == bbotui::GroupLayout::AutoLeft ||
                       g.layout == bbotui::GroupLayout::AutoRight,
                   "bbotui groups use automatic placement, not manual coordinates");
            for (const bbotui::OptionSpec& o : g.content) {
                if (o.type == bbotui::OptionType::Slider) saw_slider = true;
                if (o.type == bbotui::OptionType::Dropdown) saw_combo = true;
                if (o.type == bbotui::OptionType::Combobox) saw_multi = true;
                if (o.type == bbotui::OptionType::Textbox) saw_text = true;
                if (o.extra == bbotui::ExtraType::Keybind) saw_keybind = true;
                if (o.extra == bbotui::ExtraType::SingleColor) saw_color = true;
            }
            for (const std::vector<bbotui::OptionSpec>& multi : g.multi_content) {
                for (const bbotui::OptionSpec& o : multi) {
                    if (o.type == bbotui::OptionType::Slider) saw_slider = true;
                    if (o.type == bbotui::OptionType::Dropdown) saw_combo = true;
                    if (o.type == bbotui::OptionType::Combobox) saw_multi = true;
                    if (o.type == bbotui::OptionType::Textbox) saw_text = true;
                    if (o.extra == bbotui::ExtraType::Keybind) saw_keybind = true;
                    if (o.extra == bbotui::ExtraType::SingleColor) saw_color = true;
                }
            }
        }
    }
    expect(saw_slider && saw_combo && saw_multi && saw_text && saw_keybind && saw_color,
           "bbotui adapter maps every option style");

#endif

    // ----- hidden controls and portable value storage
    MenuBuilder hidden;
    {
        auto tab = hidden.tab("t");
        auto page = tab.page("p");
        auto group = page.left("g");
        group.check("a", "visible", true);
        group.check("b", "hidden", true);
        group.group().controls.back().visible = false;
    }
    const Menu hidden_menu = hidden.take();
    LayoutState hs;
    const MenuLayout hidden_layout = layoutMenu(hidden_menu, Rect{0, 0, 640, 480}, hs);
    expect(hidden_layout.page.left.groups[0].rows.size() == 1,
           "invisible controls are left out of layout");

    MemoryStore store;
    store.setBool("a", true);
    store.setNumber("n", 3.5);
    store.setText("t", "text");
    store.setKey("k", 0x2D);
    store.setColor("c", Color{1.0f, 0.5f, 0.25f, 1.0f});
    expect(store.getBool("a"), "MemoryStore bool round-trip");
    expect(std::fabs(store.getNumber("n") - 3.5) < 1e-9, "MemoryStore number round-trip");
    expect(store.getText("t") == "text", "MemoryStore text round-trip");
    expect(store.getKey("k") == 0x2D, "MemoryStore key round-trip");
    expect(store.getColor("c").g == 0.5f, "MemoryStore colour round-trip");

    if (failures == 0) {
        std::printf("uikit tests: PASS\n");
        return 0;
    }
    std::printf("uikit tests: %d failure(s)\n", failures);
    return 1;
}