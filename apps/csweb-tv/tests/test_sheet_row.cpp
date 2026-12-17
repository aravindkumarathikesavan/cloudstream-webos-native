// SPDX-License-Identifier: GPL-3.0-or-later
// SheetRow: a source name of several lines is shown whole, and the row grows with it.
#define WNK_TEST_MAIN
#include "wnk_test.hpp"

#include "ui/widgets/icons.hpp"
#include "ui/widgets/sheet_row.hpp"

#include "wnk/render/font.hpp"
#include "wnk/ui/ui.hpp"

#include <algorithm>
#include <string>
#include <vector>

using namespace wnk;
using namespace wnk::ui;
using csweb::ui::SheetRow;

namespace {
// Deterministic metrics: every code point is half the font size wide.
class FakeRenderer : public render::Renderer {
 public:
    std::vector<std::string> texts;
    int textures = 0, images = 0;
    render::CanvasMapping map;
    void set_logical_size(Size) override {}
    void begin_frame(int, int) override { texts.clear(); }
    const render::CanvasMapping &mapping() const override { return map; }
    void clear(render::Color) override {}
    void push_clip(const Rect &) override {}
    void pop_clip() override {}
    void push_translate(float, float) override {}
    void pop_translate() override {}
    void fill_rect(const Rect &, render::Color, float) override {}
    void stroke_rect(const Rect &, render::Color, float, float) override {}
    void draw_image(render::TextureId, const Rect &, render::Color, const Rect &) override { images++; }
    float draw_text(const render::TextStyle &s, Point, std::string_view t) override {
        texts.emplace_back(t);
        return measure_text(s, t);
    }
    float measure_text(const render::TextStyle &s, std::string_view t) const override {
        return static_cast<float>(render::decode_utf8(t).size()) * s.size * 0.5f;
    }
    float line_height(const render::TextStyle &s) const override { return s.size * 1.25f; }
    float ascent(const render::TextStyle &s) const override { return s.size; }
    void end_frame() override {}
    render::TextureId create_texture(int, int, const uint8_t *) override { return ++textures; }
    bool destroy_texture(render::TextureId) override { return true; }
    render::FontId load_font(std::vector<uint8_t>, std::string *) override { return 1; }
    render::FontId load_font_file(const std::string &, std::string *) override { return 1; }
    render::RenderStats stats() const override { return {}; }
    render::GpuInfo gpu_info() const override { return {}; }
};

struct Env {
    FakeRenderer r;
    Ui ui{r, Theme{}};
    void frame() {
        ui.update(1.0f / 60);
        r.begin_frame(1920, 1080);
        ui.draw();
    }
};
}  // namespace

TEST("a long source name is shown whole over several lines") {
    Env env;
    auto &col = env.ui.root().add<Column>();
    col.set_width(Dim::fixed(700));
    const std::string name = "Some.Film.2024.2160p.WEB-DL.Hindi.DDP5.1.H265-GROUP [Fast server 2] [12.4 GB] direct link";
    auto &row = col.add<SheetRow>(name, "Source", nullptr);
    row.set_max_lines(6);
    row.add_tag("4K");
    auto &plain = col.add<SheetRow>(name, "Source", nullptr);
    env.frame();
    CHECK(row.frame().h > plain.frame().h);
    std::string shown;
    for (const auto &t : env.r.texts) {
        if (t == "4K") continue;
        if (t == "Source") break;
        shown += t;
    }
    auto squeeze = [](std::string v) {
        v.erase(std::remove(v.begin(), v.end(), ' '), v.end());
        return v;
    };
    CHECK_EQ(squeeze(shown), squeeze(name));
}

TEST("a short name keeps the usual height") {
    Env env;
    auto &col = env.ui.root().add<Column>();
    col.set_width(Dim::fixed(700));
    auto &row = col.add<SheetRow>("Server 1", "Source", nullptr);
    row.set_max_lines(6);
    env.frame();
    CHECK_EQ(row.frame().h, 116.0f);
}

TEST("of a long list only the rows in view are drawn") {
    Env env;
    auto &scroll = env.ui.root().add<ScrollView>();
    scroll.set_width(Dim::fixed(700)).set_height(Dim::fixed(600));
    auto &col = scroll.add<Column>(8);
    col.set_width(Dim::fill());
    for (int i = 0; i < 400; i++) col.add<SheetRow>("Server " + std::to_string(i), "", nullptr);
    env.frame();
    const auto drawn = [&](const char *t) { return std::count(env.r.texts.begin(), env.r.texts.end(), t) > 0; };
    CHECK(drawn("Server 0"));
    CHECK(!drawn("Server 300"));
    CHECK(env.r.texts.size() < 12);
    env.ui.focus(col.children()[300].get());
    for (int i = 0; i < 240; i++) env.frame();
    CHECK(drawn("Server 300"));
    CHECK(!drawn("Server 0"));
}
