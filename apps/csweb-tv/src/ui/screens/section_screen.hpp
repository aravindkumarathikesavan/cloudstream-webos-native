// SPDX-License-Identifier: GPL-3.0-or-later
//
// One section of a source's home page in full (HomeFragment.loadHomepageList, behind a row's title): a
// grid that starts with what Home had and asks the source for the next page as the end comes near
// (HomeViewModel.expand), leaving out titles it already has.
#pragma once

#include "app/router.hpp"
#include "ui/widgets/side_menu.hpp"

#include "wnk/async/async.hpp"
#include "wnk/ui/collection.hpp"

#include <set>
#include <string>
#include <vector>

namespace csweb::ui {

class SectionScreen : public MenuScreen {
 public:
    SectionScreen(app::Services &s, app::Section section);
    ~SectionScreen() override;
    void on_show(wnk::ui::Ui &ui) override;

 private:
    void near_end(size_t index);
    void load_next();
    size_t append(std::vector<runtime::SearchResult> items);  // how many were new
    void show();
    void show_status();

    app::Services &s_;
    app::Section section_;
    std::vector<runtime::SearchResult> items_;
    std::set<std::string> seen_;  // by address
    int page_ = 1;                // the next to ask for
    bool more_ = false;
    std::string error_;
    runtime::RuntimeClient::RequestId request_ = 0;
    int columns_;
    bool shown_once_ = false;
    wnk::ui::Label *status_ = nullptr;
    wnk::ui::CollectionView *grid_ = nullptr;
    wnk::async::Lifetime life_;
};

}  // namespace csweb::ui
