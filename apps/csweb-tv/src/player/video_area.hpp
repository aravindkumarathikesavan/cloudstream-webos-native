// SPDX-License-Identifier: GPL-3.0-or-later
//
// CloudStream's player resize button (PlayerResize: Fit to screen, Stretch, Zoom): where a picture of
// some size goes on the screen in each mode. A zoomed picture's area reaches past the screen's edges;
// the kit's Starfish backend shows the part of it that is on the screen (wnk::media::display_window).
#pragma once

#include "wnk/geometry.hpp"

namespace csweb::player {

enum class ResizeMode { Fit = 0, Fill = 1, Zoom = 2 };  // stored by ordinal, as CloudStream does

ResizeMode resize_mode(long long stored);  // Fit for anything unknown
ResizeMode next_resize(ResizeMode m);
const char *resize_label(ResizeMode m);

// The area for a `width` x `height` picture on the 1920x1080 screen. Unknown sizes fill it.
wnk::Rect video_area(ResizeMode m, int width, int height);

}  // namespace csweb::player
