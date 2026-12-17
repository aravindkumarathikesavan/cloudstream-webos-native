// SPDX-License-Identifier: GPL-3.0-or-later
// player/video_area: CloudStream's Fit, Stretch and Zoom, and what the TV's video plane is told for them.
#define WNK_TEST_MAIN
#include "wnk_test.hpp"

#include "player/video_area.hpp"

#include "wnk/media/starfish_backend.hpp"

#include <cmath>

using namespace csweb::player;

namespace {
bool is(const wnk::Rect &r, float x, float y, float w, float h) {
    return std::fabs(r.x - x) < 0.6f && std::fabs(r.y - y) < 0.6f && std::fabs(r.w - w) < 0.6f && std::fabs(r.h - h) < 0.6f;
}
}  // namespace

TEST("modes_follow_each_other_and_unknown_ones_fit") {
    CHECK(next_resize(ResizeMode::Fit) == ResizeMode::Fill);
    CHECK(next_resize(ResizeMode::Fill) == ResizeMode::Zoom);
    CHECK(next_resize(ResizeMode::Zoom) == ResizeMode::Fit);
    CHECK(resize_mode(2) == ResizeMode::Zoom);
    CHECK(resize_mode(7) == ResizeMode::Fit);
}

TEST("widescreen_fills_the_screen_in_every_mode") {
    for (ResizeMode m : {ResizeMode::Fit, ResizeMode::Fill, ResizeMode::Zoom}) {
        CHECK(is(video_area(m, 3840, 2160), 0, 0, 1920, 1080));
        CHECK(is(video_area(m, 1920, 1088), 0, 0, 1920, 1080));
        CHECK(is(video_area(m, 0, 0), 0, 0, 1920, 1080));
        CHECK(is(video_area(m, 720, 576), 0, 0, 1920, 1080));
    }
}

TEST("a_cinema_picture") {
    CHECK(is(video_area(ResizeMode::Fit, 1920, 800), 0, 140, 1920, 800));
    CHECK(is(video_area(ResizeMode::Fill, 1920, 800), 0, 0, 1920, 1080));
    const wnk::Rect z = video_area(ResizeMode::Zoom, 1920, 800);
    CHECK(is(z, -336, 0, 2592, 1080));
    wnk::media::DisplayWindow w;  // its middle, over the whole screen
    CHECK(wnk::media::display_window(1920, 800, z, 1920, 1080, &w));
    CHECK_EQ(w.dst_x, 0);
    CHECK_EQ(w.dst_w, 1920);
    CHECK_EQ(w.dst_h, 1080);
    CHECK_EQ(w.src_h, 800);
    CHECK(std::abs(w.src_w - 1422) <= 1);
}

TEST("a_4_3_picture") {
    CHECK(is(video_area(ResizeMode::Fit, 640, 480), 240, 0, 1440, 1080));
    CHECK(is(video_area(ResizeMode::Zoom, 640, 480), 0, -180, 1920, 1440));
}
