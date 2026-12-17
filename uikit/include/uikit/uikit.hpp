// uikit - a small, renderer-neutral menu model and automatic layout engine.
//
// Feature code describes tabs, pages, groups and controls once. A backend then
// decides how to draw and interact with the result:
//
//   * milobot's custom ImGui draw-list renderer
//   * bbotui's MenuSpec renderer
//   * anything else that can draw a rectangle and handle a click
//
// No positions are stored in feature definitions. layoutMenu() turns the model
// into rectangles using a Metrics object, so changing the visual style or
// moving to another UI does not require touching a single feature.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace uikit {

struct Vec2 {
    float x = 0.0f;
    float y = 0.0f;
};

struct Rect {
    float x = 0.0f;
    float y = 0.0f;
    float w = 0.0f;
    float h = 0.0f;

    float right() const { return x + w; }
    float bottom() const { return y + h; }
    bool empty() const { return w <= 0.0f || h <= 0.0f; }
    bool contains(float px, float py) const {
        return px >= x && px < x + w && py >= y && py < y + h;
    }
    bool contains(Vec2 p) const { return contains(p.x, p.y); }
};

struct Color {
    float r = 1.0f;
    float g = 1.0f;
    float b = 1.0f;
    float a = 1.0f;
};

// ---------------------------------------------------------------------------
//  Model
// ---------------------------------------------------------------------------
enum class Kind : std::uint8_t {
    Section,
    Label,
    Check,
    Toggle,
    SliderFloat,
    SliderInt,
    Combo,
    MultiCombo,
    Text,
    Button,
    Color,
    Keybind,
    Gap,
};

struct Control {
    Kind kind = Kind::Label;

    // Stable lookup key. For milobot this is the cvar name, for bbotui it is
    // normally the option name. It must be unique inside one menu.
    std::string key;
    std::string label;
    std::string hint;
    std::string tooltip;
    std::string format;          // printf-style for sliders
    std::string bind_key;        // keybind storage key for Check / Toggle
    std::string text_default;    // Text initial value

    std::vector<std::string> items;  // Combo / MultiCombo choices

    double def = 0.0;
    double lo = 0.0;
    double hi = 1.0;
    double step = 1.0;
    int precision = 0;           // decimal places for slider labels
    int selected = 0;            // Combo
    int mask = 0;                // MultiCombo
    int max_len = 64;            // Text
    int depth = 0;               // visual nesting level
    float nudge = 0.0f;          // optional per-row horizontal adjustment
    bool unsafe = false;
    bool visible = true;         // hidden controls keep their value but are not laid out
    Color color{};
};

struct Group {
    std::string title;
    std::vector<Control> controls;
};

struct Page {
    std::string name;
    std::vector<Group> left;
    std::vector<Group> right;
};

struct Tab {
    std::string name;
    std::vector<Page> pages;
};

struct Menu {
    std::string title = "milobot";
    std::vector<Tab> tabs;

    const Tab* tab(int index) const {
        return (index >= 0 && index < static_cast<int>(tabs.size())) ? &tabs[index] : nullptr;
    }
    const Page* page(int tab_index, int page_index) const {
        const Tab* t = tab(tab_index);
        if (!t) return nullptr;
        return (page_index >= 0 && page_index < static_cast<int>(t->pages.size()))
                   ? &t->pages[page_index] : nullptr;
    }
};

// ---------------------------------------------------------------------------
//  Portable value storage
// ---------------------------------------------------------------------------
// The model describes presentation; the host still owns values. A ValueStore
// lets feature code read and write by the same stable key on every backend.
class ValueStore {
public:
    virtual ~ValueStore() = default;

    virtual bool getBool(const std::string& key, bool def = false) const = 0;
    virtual double getNumber(const std::string& key, double def = 0.0) const = 0;
    virtual std::string getText(const std::string& key, const std::string& def = {}) const = 0;
    virtual int getKey(const std::string& key, int def = 0) const = 0;
    virtual Color getColor(const std::string& key, Color def = {}) const = 0;

    virtual void setBool(const std::string& key, bool value) = 0;
    virtual void setNumber(const std::string& key, double value) = 0;
    virtual void setText(const std::string& key, std::string value) = 0;
    virtual void setKey(const std::string& key, int value) = 0;
    virtual void setColor(const std::string& key, Color value) = 0;
};

// Small default implementation for tests, tools and standalone demos.
class MemoryStore final : public ValueStore {
public:
    bool getBool(const std::string& key, bool def = false) const override {
        auto it = bools_.find(key);
        return it == bools_.end() ? def : it->second;
    }
    double getNumber(const std::string& key, double def = 0.0) const override {
        auto it = numbers_.find(key);
        return it == numbers_.end() ? def : it->second;
    }
    std::string getText(const std::string& key, const std::string& def = {}) const override {
        auto it = texts_.find(key);
        return it == texts_.end() ? def : it->second;
    }
    int getKey(const std::string& key, int def = 0) const override {
        auto it = keys_.find(key);
        return it == keys_.end() ? def : it->second;
    }
    Color getColor(const std::string& key, Color def = {}) const override {
        auto it = colors_.find(key);
        return it == colors_.end() ? def : it->second;
    }

    void setBool(const std::string& key, bool value) override { bools_[key] = value; }
    void setNumber(const std::string& key, double value) override { numbers_[key] = value; }
    void setText(const std::string& key, std::string value) override { texts_[key] = std::move(value); }
    void setKey(const std::string& key, int value) override { keys_[key] = value; }
    void setColor(const std::string& key, Color value) override { colors_[key] = value; }

private:
    std::unordered_map<std::string, bool> bools_;
    std::unordered_map<std::string, double> numbers_;
    std::unordered_map<std::string, std::string> texts_;
    std::unordered_map<std::string, int> keys_;
    std::unordered_map<std::string, Color> colors_;
};

// ---------------------------------------------------------------------------
//  Fluent builder
// ---------------------------------------------------------------------------
class GroupBuilder {
public:
    explicit GroupBuilder(Group& group) : group_(group) {}

    GroupBuilder& section(std::string title) {
        Control c;
        c.kind = Kind::Section;
        c.label = std::move(title);
        c.key = c.label;
        group_.controls.push_back(std::move(c));
        return *this;
    }

    GroupBuilder& label(std::string text, int depth = 0) {
        Control c;
        c.kind = Kind::Label;
        c.label = std::move(text);
        c.key = c.label;
        c.depth = depth;
        group_.controls.push_back(std::move(c));
        return *this;
    }

    GroupBuilder& gap() {
        Control c;
        c.kind = Kind::Gap;
        group_.controls.push_back(std::move(c));
        return *this;
    }

    GroupBuilder& check(std::string key, std::string label, bool def = false,
                        std::string bind_key = {}, int depth = 0,
                        std::string hint = {}) {
        Control c;
        c.kind = Kind::Check;
        c.key = std::move(key);
        c.label = std::move(label);
        c.def = def ? 1.0 : 0.0;
        c.bind_key = std::move(bind_key);
        c.depth = depth;
        c.hint = std::move(hint);
        group_.controls.push_back(std::move(c));
        return *this;
    }

    GroupBuilder& toggle(std::string key, std::string label, bool def = false,
                         int depth = 0, std::string hint = {}) {
        Control c;
        c.kind = Kind::Toggle;
        c.key = std::move(key);
        c.label = std::move(label);
        c.def = def ? 1.0 : 0.0;
        c.depth = depth;
        c.hint = std::move(hint);
        group_.controls.push_back(std::move(c));
        return *this;
    }

    GroupBuilder& slider_float(std::string key, std::string label, double def,
                               double lo, double hi, std::string format = "%.0f",
                               int depth = 0, double step = 0.0) {
        Control c;
        c.kind = Kind::SliderFloat;
        c.key = std::move(key);
        c.label = std::move(label);
        c.def = def;
        c.lo = lo;
        c.hi = hi;
        c.step = step;
        c.format = std::move(format);
        c.depth = depth;
        c.precision = precision_from_format(c.format);
        group_.controls.push_back(std::move(c));
        return *this;
    }

    GroupBuilder& slider_int(std::string key, std::string label, int def,
                             int lo, int hi, std::string format = "%d",
                             int depth = 0) {
        Control c;
        c.kind = Kind::SliderInt;
        c.key = std::move(key);
        c.label = std::move(label);
        c.def = static_cast<double>(def);
        c.lo = static_cast<double>(lo);
        c.hi = static_cast<double>(hi);
        c.format = std::move(format);
        c.depth = depth;
        group_.controls.push_back(std::move(c));
        return *this;
    }

    GroupBuilder& combo(std::string key, std::string label,
                        std::vector<std::string> items, int selected = 0,
                        int depth = 0, float nudge = 0.0f) {
        Control c;
        c.kind = Kind::Combo;
        c.key = std::move(key);
        c.label = std::move(label);
        c.items = std::move(items);
        c.selected = selected;
        c.depth = depth;
        c.nudge = nudge;
        group_.controls.push_back(std::move(c));
        return *this;
    }

    GroupBuilder& multi(std::string key, std::string label,
                        std::vector<std::string> items, int mask = 0,
                        int depth = 0, float nudge = 0.0f) {
        Control c;
        c.kind = Kind::MultiCombo;
        c.key = std::move(key);
        c.label = std::move(label);
        c.items = std::move(items);
        c.mask = mask;
        c.depth = depth;
        c.nudge = nudge;
        group_.controls.push_back(std::move(c));
        return *this;
    }

    GroupBuilder& text(std::string key, std::string label, std::string def = {},
                       int max_len = 64, int depth = 0) {
        Control c;
        c.kind = Kind::Text;
        c.key = std::move(key);
        c.label = std::move(label);
        c.text_default = std::move(def);
        c.max_len = max_len;
        c.depth = depth;
        group_.controls.push_back(std::move(c));
        return *this;
    }

    GroupBuilder& button(std::string label, std::string key = {},
                         bool toggle = false, bool unsafe = false) {
        Control c;
        c.kind = toggle ? Kind::Toggle : Kind::Button;
        c.key = key.empty() ? label : std::move(key);
        c.label = std::move(label);
        c.unsafe = unsafe;
        group_.controls.push_back(std::move(c));
        return *this;
    }

    GroupBuilder& color(std::string key, std::string label, Color def = {}) {
        Control c;
        c.kind = Kind::Color;
        c.key = std::move(key);
        c.label = std::move(label);
        c.color = def;
        group_.controls.push_back(std::move(c));
        return *this;
    }

    GroupBuilder& keybind(std::string key, std::string label, int def_key = 0) {
        Control c;
        c.kind = Kind::Keybind;
        c.key = std::move(key);
        c.label = std::move(label);
        c.def = static_cast<double>(def_key);
        group_.controls.push_back(std::move(c));
        return *this;
    }

    Group& group() { return group_; }

private:
    static int precision_from_format(const std::string& format) {
        const std::size_t dot = format.find('.');
        if (dot == std::string::npos) return 0;
        std::size_t end = dot + 1;
        while (end < format.size() && format[end] >= '0' && format[end] <= '9') ++end;
        return end > dot + 1 ? static_cast<int>(end - dot - 1) : 0;
    }

    Group& group_;
};

class PageBuilder {
public:
    explicit PageBuilder(Page& page) : page_(page) {}

    GroupBuilder left(std::string title) {
        page_.left.push_back(Group{std::move(title), {}});
        return GroupBuilder(page_.left.back());
    }
    GroupBuilder right(std::string title) {
        page_.right.push_back(Group{std::move(title), {}});
        return GroupBuilder(page_.right.back());
    }
    Page& page() { return page_; }

private:
    Page& page_;
};

class TabBuilder {
public:
    explicit TabBuilder(Tab& tab) : tab_(tab) {}

    PageBuilder page(std::string name) {
        tab_.pages.push_back(Page{std::move(name), {}, {}});
        return PageBuilder(tab_.pages.back());
    }
    Tab& tab() { return tab_; }

private:
    Tab& tab_;
};

class MenuBuilder {
public:
    explicit MenuBuilder(std::string title = "milobot") {
        menu_.title = std::move(title);
    }

    TabBuilder tab(std::string name) {
        menu_.tabs.push_back(Tab{std::move(name), {}});
        return TabBuilder(menu_.tabs.back());
    }

    Menu take() { return std::move(menu_); }
    const Menu& menu() const { return menu_; }
    Menu& menu() { return menu_; }

private:
    Menu menu_;
};

// ---------------------------------------------------------------------------
//  Layout metrics
// ---------------------------------------------------------------------------
struct Metrics {
    float header_h = 30.0f;
    float window_pad = 8.0f;
    float content_pad = 8.0f;
    float gutter = 8.0f;

    float row_h = 24.0f;
    float section_h = 18.0f;
    float section_gap = 4.0f;
    float label_h = 24.0f;
    float combo_h = 20.0f;
    float combo_gap = 4.0f;
    float text_h = 21.0f;
    float text_gap = 3.0f;
    float button_h = 21.0f;
    float button_gap = 4.0f;
    float gap_h = 6.0f;
    float slider_h = 6.0f;
    float check_size = 12.0f;
    float toggle_w = 20.0f;
    float toggle_h = 10.0f;
    float keybind_w = 52.0f;
    float keybind_h = 18.0f;
    float color_size = 11.0f;

    float group_gap = 8.0f;
    float group_pad_x = 8.0f;
    float group_pad_y = 1.0f;
    float group_pad_b = 7.0f;
    float group_title_h = 18.0f;
    bool show_group_titles = false;

    float indent = 10.0f;
    float box_step = 10.0f;
    float row_inset = 18.0f;
    float box_inset = 2.0f;
    float font_h = 12.0f;

    float top_tab_h = 23.0f;
    float top_tab_pad_x = 8.5f;
    float top_tab_gap = 3.0f;
    float top_tab_right_gap = 13.0f;
    float sub_tab_h = 21.0f;
    float sub_tab_pad_x = 12.0f;

    float sidebar_w = 100.0f;
    float sidebar_row_h = 22.0f;
    float sidebar_group_gap = 6.0f;
    float sidebar_pad_x = 15.0f;

    float search_w = 216.0f;
    float search_h = 20.0f;
    float search_right = 8.0f;

    float scroll_step = 30.0f;

    // Optional text measurement hook. When null, a deterministic estimate is
    // used so layout is still usable in headless tools and tests.
    std::function<float(const std::string&)> measure_text;

    float text_width(const std::string& text) const {
        if (measure_text) return measure_text(text);
        return static_cast<float>(text.size()) * font_h * 0.56f;
    }
};

enum class NavStyle : std::uint8_t {
    TopTabs,   // milobot default style
    Sidebar,   // milobot nested style
};

// ---------------------------------------------------------------------------
//  Layout output
// ---------------------------------------------------------------------------
struct RowLayout {
    const Control* control = nullptr;
    Rect row;
    Rect label;
    Rect input;
    Rect value;
    float height = 0.0f;
    int index = -1;
};

struct GroupLayout {
    const Group* group = nullptr;
    Rect box;
    Rect title;
    Rect content;
    std::vector<RowLayout> rows;
    float content_height = 0.0f;
};

struct ColumnLayout {
    Rect rect;
    std::vector<GroupLayout> groups;
    float content_height = 0.0f;
};

struct PageLayout {
    ColumnLayout left;
    ColumnLayout right;
    Rect rect;
};

struct SidebarRowLayout {
    Rect rect;
    std::string label;
    int tab = -1;
    int page = -1;
    bool header = false;
};

struct MenuLayout {
    Rect window;
    Rect header;
    Rect brand;
    Rect search;
    Rect content;
    Rect sidebar;
    std::vector<Rect> top_tabs;
    std::vector<Rect> sub_tabs;
    std::vector<SidebarRowLayout> sidebar_rows;
    PageLayout page;
    int tab = 0;
    int page_index = 0;
};

// ---------------------------------------------------------------------------
//  Layout engine
// ---------------------------------------------------------------------------
namespace detail {

inline float groupHeight(const Group& group, const Metrics& m) {
    float h = m.group_pad_y + m.group_pad_b;
    if (m.show_group_titles && !group.title.empty()) h += m.group_title_h;
    for (const Control& c : group.controls) {
        if (!c.visible) continue;
        switch (c.kind) {
            case Kind::Section:    h += m.section_h + m.section_gap; break;
            case Kind::Combo:
            case Kind::MultiCombo: h += m.label_h + m.combo_h + m.combo_gap; break;
            case Kind::Text:       h += m.label_h + m.text_h + m.text_gap; break;
            case Kind::Button:     h += m.button_h + m.button_gap; break;
            case Kind::Gap:        h += m.gap_h; break;
            default:               h += m.row_h; break;
        }
    }
    return h;
}

inline float controlHeight(const Control& c, const Metrics& m) {
    switch (c.kind) {
        case Kind::Section:    return m.section_h + m.section_gap;
        case Kind::Combo:
        case Kind::MultiCombo: return m.label_h + m.combo_h + m.combo_gap;
        case Kind::Text:       return m.label_h + m.text_h + m.text_gap;
        case Kind::Button:     return m.button_h + m.button_gap;
        case Kind::Gap:        return m.gap_h;
        default:               return m.row_h;
    }
}

inline RowLayout layoutRow(const Control& c, Rect group_content, float y, int index,
                           const Metrics& m) {
    RowLayout row;
    row.control = &c;
    row.index = index;
    const float h = controlHeight(c, m);
    row.height = h;

    // Section rows bleed to the group edge; normal rows sit on the content
    // grid and are indented by their nesting depth.
    const bool bleed = (c.kind == Kind::Section);
    const float x = bleed ? group_content.x
                          : group_content.x + c.nudge + static_cast<float>(c.depth) * m.box_step;
    const float w = bleed ? group_content.w : std::max(1.0f, group_content.w - (x - group_content.x));
    row.row = Rect{x, y, w, h};

    switch (c.kind) {
        case Kind::Combo:
        case Kind::MultiCombo: {
            row.label = Rect{x + m.row_inset, y, std::max(0.0f, w - m.row_inset), m.label_h};
            row.input = Rect{x + m.row_inset, y + m.label_h,
                             std::max(0.0f, w - m.row_inset), m.combo_h};
            break;
        }
        case Kind::Text: {
            row.label = Rect{x + m.row_inset, y, std::max(0.0f, w - m.row_inset), m.label_h};
            row.input = Rect{x + m.row_inset, y + m.label_h,
                             std::max(0.0f, w - m.row_inset), m.text_h};
            break;
        }
        case Kind::SliderFloat:
        case Kind::SliderInt: {
            row.label = Rect{x + m.row_inset, y, std::max(0.0f, w - m.row_inset), m.row_h};
            row.input = Rect{x + m.row_inset, y + m.row_h * 0.5f,
                             std::max(0.0f, w - m.row_inset - m.keybind_w), m.slider_h};
            row.value = Rect{x + w - m.keybind_w, y, m.keybind_w, m.row_h};
            break;
        }
        case Kind::Check:
        case Kind::Toggle: {
            row.label = Rect{x + m.box_inset + m.check_size + 6.0f, y,
                             std::max(0.0f, w - m.box_inset - m.check_size - 6.0f), m.row_h};
            row.input = Rect{x + w - m.keybind_w - 2.0f, y + (m.row_h - m.keybind_h) * 0.5f,
                             m.keybind_w, m.keybind_h};
            break;
        }
        case Kind::Color: {
            row.label = Rect{x + m.row_inset, y, std::max(0.0f, w - m.row_inset - m.color_size - 4.0f), m.row_h};
            row.input = Rect{x + w - m.color_size - 1.0f, y + (m.row_h - m.color_size) * 0.5f,
                             m.color_size, m.color_size};
            break;
        }
        case Kind::Keybind: {
            row.label = Rect{x + m.row_inset, y, std::max(0.0f, w - m.row_inset - m.keybind_w), m.row_h};
            row.input = Rect{x + w - m.keybind_w, y + (m.row_h - m.keybind_h) * 0.5f,
                             m.keybind_w, m.keybind_h};
            break;
        }
        case Kind::Button:
            row.label = Rect{x + m.row_inset, y, std::max(0.0f, w - m.row_inset * 2.0f), m.button_h};
            row.input = row.label;
            break;
        case Kind::Label:
            row.label = Rect{x + m.row_inset, y, std::max(0.0f, w - m.row_inset), m.row_h};
            break;
        case Kind::Section:
            row.label = Rect{x + m.group_pad_x, y, std::max(0.0f, w - m.group_pad_x * 2.0f), m.section_h};
            break;
        default:
            break;
    }
    return row;
}

inline ColumnLayout layoutColumn(const std::vector<Group>& groups, Rect area,
                                 float scroll, const Metrics& m) {
    ColumnLayout column;
    column.rect = area;
    float y = area.y - scroll;
    for (const Group& group : groups) {
        GroupLayout gl;
        gl.group = &group;
        const float gh = groupHeight(group, m);
        gl.box = Rect{area.x, y, area.w, gh};
        gl.content = Rect{area.x, y + m.group_pad_y, area.w,
                          std::max(0.0f, gh - m.group_pad_y - m.group_pad_b)};
        if (m.show_group_titles && !group.title.empty()) {
            gl.title = Rect{area.x, gl.content.y, area.w, m.group_title_h};
            gl.content.y += m.group_title_h;
            gl.content.h = std::max(0.0f, gl.content.h - m.group_title_h);
        }
        float ry = gl.content.y;
        int index = 0;
        for (const Control& control : group.controls) {
            if (!control.visible) continue;
            RowLayout row = layoutRow(control, gl.content, ry, index++, m);
            ry += row.height;
            gl.rows.push_back(row);
        }
        gl.content_height = ry - gl.content.y;
        column.groups.push_back(std::move(gl));
        y += gh + m.group_gap;
    }
    if (!groups.empty()) y -= m.group_gap;
    column.content_height = y - (area.y - scroll);
    return column;
}

inline void layoutPageColumns(const Page& page, Rect area, float scroll,
                              const Metrics& m, PageLayout& out) {
    out.rect = area;
    const bool has_left = !page.left.empty();
    const bool has_right = !page.right.empty();
    if (has_left && has_right) {
        const float cw = std::max(0.0f, (area.w - m.gutter) * 0.5f);
        out.left = layoutColumn(page.left, Rect{area.x, area.y, cw, area.h}, scroll, m);
        out.right = layoutColumn(page.right,
                                 Rect{area.x + cw + m.gutter, area.y, cw, area.h}, scroll, m);
    } else if (has_right) {
        out.left = layoutColumn(page.left, Rect{area.x, area.y, 0.0f, area.h}, scroll, m);
        out.right = layoutColumn(page.right, area, scroll, m);
    } else {
        out.left = layoutColumn(page.left, area, scroll, m);
        out.right = layoutColumn(page.right, Rect{area.x + area.w, area.y, 0.0f, area.h}, scroll, m);
    }
}

}  // namespace detail

struct LayoutState {
    int tab = 0;
    int page = 0;
    NavStyle nav = NavStyle::TopTabs;
    float page_scroll = 0.0f;
    float sidebar_scroll = 0.0f;
};

inline MenuLayout layoutMenu(const Menu& menu, Rect window, const LayoutState& state,
                             const Metrics& m = Metrics{}) {
    MenuLayout out;
    out.window = window;
    out.tab = state.tab;
    out.page_index = state.page;

    // Header and search.
    out.header = Rect{window.x, window.y, window.w, m.header_h};
    out.search = Rect{window.right() - m.search_right - m.search_w,
                      window.y + (m.header_h - m.search_h) * 0.5f,
                      m.search_w, m.search_h};
    out.brand = Rect{window.x + m.window_pad, window.y,
                     std::max(0.0f, out.search.x - window.x - m.window_pad * 2.0f), m.header_h};

    const float body_top = out.header.bottom();
    if (state.nav == NavStyle::Sidebar) {
        out.sidebar = Rect{window.x + m.window_pad, body_top + m.window_pad,
                           m.sidebar_w, std::max(0.0f, window.h - m.header_h - m.window_pad * 2.0f)};
        out.content = Rect{out.sidebar.right() + m.window_pad, body_top + m.window_pad,
                           std::max(0.0f, window.right() - m.window_pad - out.sidebar.right() - m.window_pad),
                           out.sidebar.h};
    } else {
        out.content = Rect{window.x + m.window_pad, body_top + m.window_pad,
                           std::max(0.0f, window.w - m.window_pad * 2.0f),
                           std::max(0.0f, window.h - m.header_h - m.window_pad * 2.0f)};
    }

    // Top tabs are right-aligned before the search box.
    std::vector<float> widths;
    float total = 0.0f;
    for (const Tab& tab : menu.tabs) {
        const float w = m.text_width(tab.name) + m.top_tab_pad_x * 2.0f;
        widths.push_back(w);
        total += w;
    }
    out.top_tabs.reserve(menu.tabs.size());
    float tx = out.search.x - m.top_tab_right_gap - total;
    tx = std::max(tx, window.x + m.window_pad + 90.0f);
    for (std::size_t i = 0; i < menu.tabs.size(); ++i) {
        out.top_tabs.push_back(Rect{tx, window.y + 5.0f, widths[i], m.top_tab_h});
        tx += widths[i] + m.top_tab_gap;
    }

    const Tab* tab = menu.tab(state.tab);
    const int page_count = tab ? static_cast<int>(tab->pages.size()) : 0;
    const int page_index = (tab && state.page >= 0 && state.page < page_count) ? state.page : 0;
    out.page_index = page_index;

    Rect body = out.content;
    if (state.nav == NavStyle::TopTabs && page_count > 1) {
        const Rect bar{body.x, body.y, body.w, m.sub_tab_h};
        out.sub_tabs.reserve(static_cast<std::size_t>(page_count));
        float sx = bar.x + m.sub_tab_pad_x;
        for (int i = 0; i < page_count; ++i) {
            const float w = m.text_width(tab->pages[i].name) + m.sub_tab_pad_x * 2.0f;
            out.sub_tabs.push_back(Rect{sx, bar.y, w, m.sub_tab_h});
            sx += w;
        }
        body.y = bar.bottom() + 1.0f;
        body.h = std::max(0.0f, body.h - m.sub_tab_h - 1.0f);
    }

    if (state.nav == NavStyle::Sidebar) {
        float sy = out.sidebar.y - state.sidebar_scroll;
        for (int ti = 0; ti < static_cast<int>(menu.tabs.size()); ++ti) {
            const Tab& t = menu.tabs[ti];
            if (ti > 0) sy += m.sidebar_group_gap;
            out.sidebar_rows.push_back(SidebarRowLayout{
                Rect{out.sidebar.x, sy, out.sidebar.w, m.sidebar_row_h}, t.name, ti, -1, true});
            sy += m.sidebar_row_h;
            for (int pi = 0; pi < static_cast<int>(t.pages.size()); ++pi) {
                out.sidebar_rows.push_back(SidebarRowLayout{
                    Rect{out.sidebar.x, sy, out.sidebar.w, m.sidebar_row_h},
                    t.pages[pi].name, ti, pi, false});
                sy += m.sidebar_row_h;
            }
        }
    }

    const Rect page_area{body.x + m.content_pad, body.y + m.content_pad,
                         std::max(0.0f, body.w - m.content_pad * 2.0f),
                         std::max(0.0f, body.h - m.content_pad * 2.0f)};
    if (tab && !tab->pages.empty()) {
        detail::layoutPageColumns(tab->pages[page_index], page_area,
                                  state.page_scroll, m, out.page);
    } else {
        out.page.rect = page_area;
    }
    return out;
}

// ---------------------------------------------------------------------------
//  Hit testing
// ---------------------------------------------------------------------------
enum class HitKind : std::uint8_t {
    None,
    TopTab,
    SubTab,
    SidebarHeader,
    SidebarItem,
    Control,
    Group,
};

struct HitResult {
    HitKind kind = HitKind::None;
    Rect rect;
    int tab = -1;
    int page = -1;
    int index = -1;
    const Control* control = nullptr;
    const Group* group = nullptr;
};

inline HitResult hitTest(const MenuLayout& layout, float x, float y) {
    HitResult hit;
    for (int i = 0; i < static_cast<int>(layout.top_tabs.size()); ++i) {
        if (layout.top_tabs[i].contains(x, y)) {
            hit.kind = HitKind::TopTab;
            hit.rect = layout.top_tabs[i];
            hit.tab = i;
            return hit;
        }
    }
    for (int i = 0; i < static_cast<int>(layout.sub_tabs.size()); ++i) {
        if (layout.sub_tabs[i].contains(x, y)) {
            hit.kind = HitKind::SubTab;
            hit.rect = layout.sub_tabs[i];
            hit.tab = layout.tab;
            hit.page = i;
            return hit;
        }
    }
    for (const SidebarRowLayout& row : layout.sidebar_rows) {
        if (row.rect.contains(x, y)) {
            hit.kind = row.header ? HitKind::SidebarHeader : HitKind::SidebarItem;
            hit.rect = row.rect;
            hit.tab = row.tab;
            hit.page = row.page;
            return hit;
        }
    }
    // Controls are clipped to the menu content rect; rows can extend below it
    // while scrolled out of view.
    if (!layout.content.contains(x, y)) return hit;
    auto test_column = [&](const ColumnLayout& column) -> bool {
        for (const GroupLayout& group : column.groups) {
            for (const RowLayout& row : group.rows) {
                if (row.row.contains(x, y)) {
                    hit.kind = HitKind::Control;
                    hit.rect = row.row;
                    hit.tab = layout.tab;
                    hit.page = layout.page_index;
                    hit.index = row.index;
                    hit.control = row.control;
                    hit.group = group.group;
                    return true;
                }
            }
        }
        return false;
    };
    if (test_column(layout.page.left)) return hit;
    if (test_column(layout.page.right)) return hit;

    if (layout.content.contains(x, y)) {
        hit.kind = HitKind::Group;
        hit.rect = layout.content;
        hit.tab = layout.tab;
        hit.page = layout.page_index;
    }
    return hit;
}

// Convenience helper for a control lookup.
inline const Control* findControl(const Menu& menu, const std::string& key) {
    for (const Tab& tab : menu.tabs) {
        for (const Page& page : tab.pages) {
            for (const std::vector<Group>* side : {&page.left, &page.right}) {
                for (const Group& group : *side) {
                    for (const Control& control : group.controls) {
                        if (control.key == key) return &control;
                    }
                }
            }
        }
    }
    return nullptr;
}

}  // namespace uikit