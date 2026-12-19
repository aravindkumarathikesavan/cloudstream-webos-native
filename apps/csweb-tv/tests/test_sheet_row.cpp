// SPDX-License-Identifier: GPL-3.0-or-later
// SheetRow: a source name of several lines is shown whole, and the row grows with it.
#define WNK_TEST_MAIN
#include "wnk_test.hpp"

#include "ui/dialogs/plugin_dialog_host.hpp"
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
    void press(input::Action action) {
        input::ActionEvent e;
        e.action = action;
        e.phase = input::Phase::Press;
        ui.handle(e);
    }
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

TEST("provider checkboxes follow remote presses without repeating layout") {
    for (int count : {12, 49, 71, 150}) {
        Env env;
        csweb::runtime::RuntimeClient client({}, {});
        csweb::ui::PluginDialogHost host(client, "/tmp");
        using json = nlohmann::json;
        json rows = json::array();
        for (int i = 0; i < count; ++i) {
            rows.push_back({{"type", "checkbox"}, {"key", std::to_string(i)}, {"text", "Channel " + std::to_string(i)}, {"checked", false}});
        }
        const json scroll = {{"type", "column"}, {"scroll", true}, {"children", rows}};
        const json save = {{"type", "button"}, {"key", "save"}, {"text", "Save"}};
        const json view = {{"type", "column"}, {"children", json::array({scroll, save})}};
        host.handle(env.ui, {{"event", "dialog"}, {"dialog", 1}, {"title", "Channels"}, {"view", view}});
        for (int frame = 0; frame < 3; ++frame) env.frame();
        const auto layouts = env.ui.stats().layouts;
        for (bool reverse : {false, true}) {
            for (int n = 0; n < count; ++n) {
                const int i = reverse ? count - n - 1 : n;
                if (n) env.press(reverse ? input::Action::Up : input::Action::Down);
                auto *row = dynamic_cast<SheetRow *>(env.ui.focused());
                CHECK(row && row->name == "plugin.dialog.v." + std::to_string(i));
                CHECK(row->screen_rect().y >= 0 && row->screen_rect().bottom() <= 1080);
                env.press(input::Action::Confirm);
                CHECK(row->checked() == !reverse);
                env.frame();
            }
        }
        CHECK_EQ(env.ui.stats().layouts, layouts);
        env.press(input::Action::Right);
        CHECK(env.ui.focused()->name == "plugin.dialog.v.save");
        host.runtime_gone(env.ui);
    }
}

TEST("plugin action bars stay fixed while only the settings list scrolls") {
    using json = nlohmann::json;
    for (bool explicit_list : {true, false}) {
        for (bool footer : {true, false}) {
            Env env;
            csweb::runtime::RuntimeClient client({}, {});
            csweb::ui::PluginDialogHost host(client, "/tmp");
            const json save = {{"type", "button"}, {"key", "save"}, {"text", "Save settings"}};
            const json header = {{"type", "column"}, {"children", json::array({{{"type", "label"}, {"text", "Channels"}}, save})}};
            const json close = {{"type", "button"}, {"key", "close"}, {"text", "Close"}};
            auto rows = json::array();
            for (int i = 0; i < 70; ++i)
                rows.push_back({{"type", "checkbox"}, {"key", std::to_string(i)}, {"text", "Channel " + std::to_string(i)}});
            auto children = json::array({header});
            if (explicit_list) children.push_back({{"type", "column"}, {"scroll", true}, {"children", rows}});
            else for (const auto &row : rows) children.push_back(row);
            if (footer) children.push_back(close);
            const json view = {{"type", "column"}, {"children", children}};
            host.handle(env.ui, {{"event", "dialog"}, {"dialog", 1}, {"view", view}});
            for (int i = 0; i < 3; ++i) env.frame();
            auto *top = env.ui.focused();
            REQUIRE(top && top->name == "plugin.dialog.v.save");
            const auto y = top->screen_rect().y;
            env.press(input::Action::Down);
            env.frame();
            auto *first = env.ui.focused();
            REQUIRE(first && first->name == "plugin.dialog.v.0");
            View *bottom = nullptr;
            if (footer) {
                env.press(input::Action::Right);
                bottom = env.ui.focused();
                REQUIRE(bottom && bottom->name == "plugin.dialog.v.close");
                env.press(input::Action::Up);
                REQUIRE(env.ui.focused() == first);
            }
            const auto limit = bottom ? bottom->screen_rect().y : 1080.f;
            for (int i = 1; i < 70; ++i) {
                env.press(input::Action::Down);
                env.frame();
                auto *focused = env.ui.focused();
                REQUIRE(focused && focused->name == "plugin.dialog.v." + std::to_string(i));
                CHECK_EQ(top->screen_rect().y, y);
                if (bottom) CHECK_EQ(bottom->screen_rect().y, limit);
                CHECK(focused->screen_rect().y >= top->screen_rect().bottom());
                CHECK(focused->screen_rect().bottom() <= limit);
            }
            CHECK(first->screen_rect().y < y);
            env.press(footer ? input::Action::Left : input::Action::Right);
            CHECK(env.ui.focused() == top);
            env.press(input::Action::Down);
            REQUIRE(env.ui.focused() && env.ui.focused()->name == "plugin.dialog.v.69");
            host.runtime_gone(env.ui);
        }
    }
}
