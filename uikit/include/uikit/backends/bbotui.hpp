// uikit -> bbotui bridge
//
// The same uikit::Menu that milobot renders can be handed to bbotui. Groups
// stay automatic (AutoLeft / AutoRight); no x/y coordinates are required for
// feature rows. A tab with several pages becomes two multi-tab groups (one per
// column), which is the closest bbotui equivalent of a page selector.
#pragma once

#include "uikit/uikit.hpp"

#include "bbotui/bbotui.hpp"

#include <algorithm>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace uikit {
namespace bbotui_backend {

namespace detail {

template <typename T, typename = void>
struct has_visible : std::false_type {};
template <typename T>
struct has_visible<T, std::void_t<decltype(std::declval<T&>().visible)>> : std::true_type {};

template <typename Option>
inline void applyVisible(Option& o, const Control& c) {
    if constexpr (has_visible<Option>::value) {
        o.visible = c.visible;
    } else {
        (void)o;
        (void)c;
    }
}

inline bbotui::Color convertColor(Color c) {
    auto to8 = [](float v) {
        v = std::max(0.0f, std::min(1.0f, v));
        return static_cast<int>(v * 255.0f + 0.5f);
    };
    bbotui::Color out;
    out.r = static_cast<std::uint8_t>(to8(c.r));
    out.g = static_cast<std::uint8_t>(to8(c.g));
    out.b = static_cast<std::uint8_t>(to8(c.b));
    out.a = static_cast<std::uint8_t>(to8(c.a));
    return out;
}

inline std::string sliderSuffix(const std::string& format) {
    const std::size_t percent = format.find('%');
    if (percent == std::string::npos) return format;
    std::size_t i = percent + 1;
    while (i < format.size() && (format[i] == '0' || format[i] == '.' ||
                                 (format[i] >= '0' && format[i] <= '9'))) {
        ++i;
    }
    if (i < format.size()) ++i;  // consume d / f / g
    return format.substr(i);
}

inline bbotui::OptionSpec convertControl(const Control& c) {
    bbotui::OptionSpec o;
    o.name = c.label;
    o.tooltip = c.tooltip;
    o.unsafe = c.unsafe;
    applyVisible(o, c);

    switch (c.kind) {
        case Kind::Check:
        case Kind::Toggle:
            o.type = bbotui::OptionType::Toggle;
            o.value = c.def != 0.0;
            if (!c.bind_key.empty()) {
                o.extra = bbotui::ExtraType::Keybind;
                o.keybind.key = static_cast<int>(c.def);
                o.keybind.mode = bbotui::KeyMode::Toggle;
            }
            break;

        case Kind::SliderFloat:
        case Kind::SliderInt:
            o.type = bbotui::OptionType::Slider;
            o.number = c.def;
            o.min = c.lo;
            o.max = c.hi;
            o.step = c.step > 0.0 ? c.step : 1.0;
            o.decimal = static_cast<double>(c.precision);
            o.suffix = sliderSuffix(c.format);
            break;

        case Kind::Combo:
            o.type = bbotui::OptionType::Dropdown;
            o.number = static_cast<double>(c.selected);
            o.items = c.items;
            break;

        case Kind::MultiCombo:
            o.type = bbotui::OptionType::Combobox;
            for (int i = 0; i < static_cast<int>(c.items.size()); ++i)
                o.choices.emplace_back(c.items[i], (c.mask & (1 << i)) != 0);
            break;

        case Kind::Text:
            o.type = bbotui::OptionType::Textbox;
            o.text = c.text_default;
            o.file = false;
            break;

        case Kind::Button:
            o.type = bbotui::OptionType::Button;
            o.double_click = false;
            break;

        case Kind::Color:
            // bbotui only exposes colours as an extra on a toggle row.
            o.type = bbotui::OptionType::Toggle;
            o.value = true;
            o.extra = bbotui::ExtraType::SingleColor;
            o.picker1.name = c.key;
            o.picker1.color = convertColor(c.color);
            o.picker1.alpha = true;
            break;

        case Kind::Keybind:
            // bbotui has no standalone keybind row; bind it to a toggle.
            o.type = bbotui::OptionType::Toggle;
            o.value = true;
            o.extra = bbotui::ExtraType::Keybind;
            o.keybind.key = static_cast<int>(c.def);
            o.keybind.mode = bbotui::KeyMode::Toggle;
            break;

        case Kind::Section:
        case Kind::Label:
        case Kind::Gap:
            // Layout-only controls are dropped here; section boundaries are
            // turned into separate bbotui group boxes by appendGroup().
            break;
    }
    return o;
}

inline void appendGroup(const Group& group, bbotui::GroupLayout layout,
                        std::vector<bbotui::GroupSpec>& out) {
    bbotui::GroupSpec current;
    current.layout = layout;
    current.names.push_back(group.title);

    auto flush = [&]() {
        if (!current.content.empty()) out.push_back(std::move(current));
        current = bbotui::GroupSpec{};
        current.layout = layout;
    };

    for (const Control& c : group.controls) {
        if (c.kind == Kind::Section) {
            if (current.content.empty()) {
                current.names.clear();
                current.names.push_back(c.label);
            } else {
                flush();
                current.names.push_back(c.label);
            }
            continue;
        }
        if (c.kind == Kind::Label || c.kind == Kind::Gap) continue;
        current.content.push_back(convertControl(c));
    }
    flush();
}

}  // namespace detail

inline bbotui::MenuSpec makeMenuSpec(const Menu& menu,
                                     const std::string& config_directory = {}) {
    bbotui::MenuSpec spec;
    spec.title = menu.title;
    spec.config_directory = config_directory.empty()
                                ? std::nullopt
                                : std::optional<std::string>(config_directory);

    for (const Tab& tab : menu.tabs) {
        bbotui::TabSpec out;
        out.name = tab.name;

        if (tab.pages.size() <= 1) {
            const Page* page = tab.pages.empty() ? nullptr : &tab.pages.front();
            if (page) {
                for (const Group& group : page->left)
                    detail::appendGroup(group, bbotui::GroupLayout::AutoLeft, out.groups);
                for (const Group& group : page->right)
                    detail::appendGroup(group, bbotui::GroupLayout::AutoRight, out.groups);
            }
        } else {
            bbotui::GroupSpec left;
            left.layout = bbotui::GroupLayout::AutoLeft;
            bbotui::GroupSpec right;
            right.layout = bbotui::GroupLayout::AutoRight;
            for (const Page& page : tab.pages) {
                left.names.push_back(page.name);
                right.names.push_back(page.name);
                std::vector<bbotui::OptionSpec> lc, rc;
                for (const Group& group : page.left)
                    for (const Control& c : group.controls)
                        if (c.kind != Kind::Section && c.kind != Kind::Label && c.kind != Kind::Gap)
                            lc.push_back(detail::convertControl(c));
                for (const Group& group : page.right)
                    for (const Control& c : group.controls)
                        if (c.kind != Kind::Section && c.kind != Kind::Label && c.kind != Kind::Gap)
                            rc.push_back(detail::convertControl(c));
                left.multi_content.push_back(std::move(lc));
                right.multi_content.push_back(std::move(rc));
            }
            out.groups.push_back(std::move(left));
            out.groups.push_back(std::move(right));
        }

        if (!out.groups.empty()) spec.tabs.push_back(std::move(out));
    }
    return spec;
}

}  // namespace bbotui_backend
}  // namespace uikit