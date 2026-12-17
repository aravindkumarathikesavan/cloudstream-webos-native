// SPDX-License-Identifier: GPL-3.0-or-later
//
// Whether any of a view is inside the scrolling views around it. The kit draws every child of a ScrollView
// and lets the clip drop what is outside: with 400 sources that was 53,000 shapes on every frame.
#pragma once

#include "wnk/ui/view.hpp"

namespace csweb::ui {

inline bool in_view(const wnk::ui::View &view) {
    constexpr float kMargin = 40;  // a focused row is drawn a little larger than its frame
    const wnk::Rect at = view.screen_rect();
    for (const wnk::ui::View *p = view.parent(); p != nullptr; p = p->parent()) {
        if (!p->clips_children()) continue;
        const wnk::Rect c = p->screen_rect();
        if (at.x > c.x + c.w + kMargin || at.x + at.w < c.x - kMargin || at.y > c.y + c.h + kMargin || at.y + at.h < c.y - kMargin) return false;
    }
    return true;
}

}  // namespace csweb::ui
