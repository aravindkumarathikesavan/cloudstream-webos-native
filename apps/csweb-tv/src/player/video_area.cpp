// SPDX-License-Identifier: GPL-3.0-or-later
#include "player/video_area.hpp"

#include <algorithm>
#include <cmath>

namespace csweb::player {

namespace {
constexpr float kScreenW = 1920, kScreenH = 1080;

// The kit reports coded sizes without the pixels' shape. The broadcast sizes (720x576, 704x480, ...)
// are never square-pixelled, and are nearly always widescreen today.
bool broadcast_size(int w, int h) { return (h == 576 || h == 480) && w <= 720 && w != 640; }
}  // namespace

ResizeMode resize_mode(long long stored) {
    return stored == 1 ? ResizeMode::Fill : stored == 2 ? ResizeMode::Zoom : ResizeMode::Fit;
}

ResizeMode next_resize(ResizeMode m) { return static_cast<ResizeMode>((static_cast<int>(m) + 1) % 3); }

const char *resize_label(ResizeMode m) {
    switch (m) {
        case ResizeMode::Fill: return "Stretch";
        case ResizeMode::Zoom: return "Zoom";
        case ResizeMode::Fit: break;
    }
    return "Fit to screen";
}

wnk::Rect video_area(ResizeMode m, int width, int height) {
    const wnk::Rect screen{0, 0, kScreenW, kScreenH};
    if (m == ResizeMode::Fill || width <= 0 || height <= 0 || broadcast_size(width, height)) return screen;
    const float kx = kScreenW / static_cast<float>(width), ky = kScreenH / static_cast<float>(height);
    // 16:9 but for a few lines of coding padding (1920x1088): no hairline bars.
    if (std::fabs(kx / ky - 1) < 0.015f) return screen;
    const float k = m == ResizeMode::Zoom ? std::max(kx, ky) : std::min(kx, ky);
    const float w = static_cast<float>(width) * k, h = static_cast<float>(height) * k;
    return {(kScreenW - w) / 2, (kScreenH - h) / 2, w, h};
}

}  // namespace csweb::player
