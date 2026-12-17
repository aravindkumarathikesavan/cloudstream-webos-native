// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/screens/section_screen.hpp"

#include "core/guard.hpp"
#include "ui/theme/theme.hpp"
#include "ui/widgets/poster_card.hpp"

#include "wnk/log.hpp"

#include <memory>
#include <utility>

namespace csweb::ui {

using namespace wnk::ui;

namespace {
constexpr const char *kCat = "csweb";
constexpr wnk::Size kPosterCell = PosterCard::cell(theme::kPosterW, theme::kPosterH);
constexpr wnk::Size kStillCell = PosterCard::cell(theme::kStillW, theme::kStillH);
constexpr int kPageLimit = 500;  // titles taken from one page

int columns_for(wnk::Size cell) {
    const float room = 1920 - (theme::kContentX - kRowLead) - PosterCard::kEdge * 2;
    return static_cast<int>((room + PosterCard::kSpacing) / (cell.w + PosterCard::kSpacing));
}
}  // namespace

SectionScreen::SectionScreen(app::Services &s, app::Section section)
    : MenuScreen(section.name), s_(s), section_(std::move(section)), columns_(columns_for(section_.horizontal ? kStillCell : kPosterCell)) {
    name = "section";
    auto &col = add<Column>(16);
    col.set_padding({theme::kContentX - kRowLead, 56, 0, 0});
    col.set_width(Dim::fill()).set_height(Dim::fill());
    auto &title = col.add<Label>(section_.name.empty() ? section_.provider : section_.name, TextRole::Title);
    title.set_font_size(theme::kDisplay).set_bold(true).set_max_lines(1).set_padding({kRowLead, 0, 56, 0});
    title.set_width(Dim::fill());
    status_ = &col.add<Label>("");
    status_->set_color(theme::kTextSecondary).set_font_size(theme::kLabel).set_max_lines(2).set_padding({kRowLead, 0, 56, 0});
    status_->set_width(Dim::fill());
    grid_ = &col.add<CollectionView>(Axis::Vertical, columns_, section_.horizontal ? kStillCell : kPosterCell, PosterCard::kSpacing);
    grid_->set_content_padding({PosterCard::kEdge, PosterCard::kEdge, PosterCard::kEdge, 50});
    grid_->set_width(Dim::fill()).set_height(Dim::fill());
    grid_->name = "section.grid";
    grid_->on_activate = [this](Ui &ui, size_t i) {
        if (i < items_.size()) s_.router->open_details(ui, section_.provider, items_[i]);
    };
    grid_->on_focus = [this](Ui &, size_t i) { near_end(i); };
    add_menu(*s_.router, SideMenu::Item::Home);

    // Home keeps only so many of a page: when it is that full, the first page is asked for again.
    const bool cut = section_.items.size() >= app::Section::kHomeLimit;
    page_ = cut ? 1 : 2;
    more_ = section_.has_next || cut;
    append(std::move(section_.items));
    show();
}

SectionScreen::~SectionScreen() {
    if (request_ != 0) s_.runtime->cancel(request_);
}

void SectionScreen::on_show(Ui &ui) {
    MenuScreen::on_show(ui);
    if (!shown_once_) {
        ui.focus_within(grid_);
        near_end(0);  // a first page that does not fill the screen
    }
    shown_once_ = true;
}

void SectionScreen::near_end(size_t index) {
    if (index + static_cast<size_t>(columns_) * 3 >= items_.size()) load_next();
}

size_t SectionScreen::append(std::vector<runtime::SearchResult> items) {
    size_t added = 0;
    for (auto &it : items) {
        if (!seen_.insert(it.url).second) continue;
        items_.push_back(std::move(it));
        ++added;
    }
    return added;
}

void SectionScreen::show() {
    grid_->set_items(items_.size(), [this](Ui &, size_t i) {
        const auto &it = items_[i];
        return std::make_unique<PosterCard>(it.name, it.poster_url, it.year > 0 ? std::to_string(it.year) : std::string(),
                                            section_.horizontal ? theme::kStillH / theme::kStillW : 1.5f);
    });
    show_status();
}

void SectionScreen::show_status() {
    std::string text = section_.provider + "  ·  " + std::to_string(items_.size()) + (items_.size() == 1 ? " title" : " titles");
    if (request_ != 0) text += "  ·  Loading more…";
    else if (!error_.empty()) text += "  ·  More could not be loaded: " + error_;
    status_->set_text(text);
}

void SectionScreen::load_next() {
    if (!more_ || request_ != 0) return;
    struct Answer {
        std::vector<std::pair<std::string, std::vector<runtime::SearchResult>>> lists;
        bool has_next = false, empty = false;
    };
    auto got = std::make_shared<Answer>();
    error_.clear();
    const runtime::Provider *p = s_.plugins->provider(section_.provider);
    nlohmann::json req = {{"op", "mainpage"}, {"provider", section_.provider}, {"section", section_.index}, {"page", page_}, {"limit", kPageLimit}};
    if (p && p->main_page_timeout_ms > 0) req["timeout"] = (p->main_page_timeout_ms + 999) / 1000;
    request_ = s_.runtime->request(
        req,
        [got](const nlohmann::json &e) {
            const std::string ev = e.value("event", "");
            if (ev == "section") {
                got->lists.emplace_back(e.value("name", ""), std::vector<runtime::SearchResult>());
                got->has_next = got->has_next || (e.contains("hasNext") && e["hasNext"].is_boolean() && e["hasNext"].get<bool>());
            } else if (ev == "result") {
                if (got->lists.empty()) got->lists.emplace_back();
                got->lists.back().second.push_back(runtime::parse_search_result(e));
            } else if (ev == "empty" || ev == "unsupported") {
                got->empty = true;
            }
        },
        core::guarded(life_.weak(), [this, got](bool ok, const std::string &error) {
            request_ = 0;
            size_t added = 0;
            for (auto &[list, items] : got->lists) {
                // One request may answer several rows: this one's, or the only one there is.
                if (list == section_.name || got->lists.size() == 1) added += append(std::move(items));
            }
            if (!ok && added == 0 && !got->empty) {
                // Asked again at the next move near the end.
                error_ = error;
                WNK_LOGW(kCat, "section: page %d failed: %s", page_, error.c_str());
                show_status();
                return;
            }
            WNK_LOGI(kCat, "section: page %d, %zu new titles", page_, added);
            // A page with nothing new is the end too: some sources answer the last one for ever. The first
            // page asked for again brings nothing new when Home had all of it.
            more_ = got->has_next && (added > 0 || page_ == 1);
            ++page_;
            if (added > 0) show();
            else show_status();
            near_end(grid_->focused_index());
        }));
    show_status();
}

}  // namespace csweb::ui
