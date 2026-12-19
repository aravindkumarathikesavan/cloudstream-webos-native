// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "wnk/ui/ui.hpp"
#include "wnk/ui/widgets.hpp"

namespace csweb::ui {

// Keep up with repeated remote presses without moving the list under a hovering pointer.
class PluginScroll final : public wnk::ui::ScrollView {
    void on_descendant_focused(wnk::ui::Ui &ui, View *, View *focused) override {
        if (ui.focus_source() == wnk::ui::FocusSource::Pointer) return;
        const auto c = content_rect();
        const auto f = focused->frame();
        float offset = scroll_offset().y;
        if (f.bottom() + margin > c.bottom() + offset) offset = f.bottom() + margin - c.bottom();
        if (f.y - margin < c.y + offset) offset = f.y - margin - c.y;
        scroll_to(offset, false);
    }
};

}  // namespace csweb::ui
