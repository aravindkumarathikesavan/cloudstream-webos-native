// SPDX-License-Identifier: GPL-3.0-or-later
//
// An installed plugin's own settings, behind the Settings button of its row as behind CloudStream's gear,
// and its panel, behind the info button beside it: what it is (version, language,
// types, the sources it adds, whether it loaded) and the plugin's own settings, as CloudStream's plugin
// details sheet has them. The plugin's settings are there only when it has some (it set openSettings).
#pragma once

#include "app/services.hpp"
#include "plugins/plugin_store.hpp"

#include "wnk/async/async.hpp"
#include "wnk/ui/ui.hpp"

#include <string>
#include <vector>

namespace csweb::ui {

// `screen` is where toasts appear; nothing is touched once `alive` is not. `description` and `authors`
// come from the repository's list, where it is known.
void open_plugin_panel(wnk::ui::Ui &ui, app::Services &s, wnk::ui::View &screen, wnk::async::Lifetime::Weak alive,
                       const plugins::InstalledPlugin &p, const std::string &description = {},
                       const std::vector<std::string> &authors = {});

// Whether the plugin offers settings of its own (it set openSettings and loaded).
bool has_own_settings(const app::Services &s, const plugins::InstalledPlugin &p);
void open_plugin_settings(wnk::ui::Ui &ui, app::Services &s, wnk::ui::View &screen, wnk::async::Lifetime::Weak alive,
                          const plugins::InstalledPlugin &p);

// The buttons for both on a plugin's row; the first is named `name`.
void add_plugin_buttons(wnk::ui::View &row, app::Services &s, wnk::ui::View &screen, wnk::async::Lifetime::Weak alive,
                        const plugins::InstalledPlugin &p, const std::string &name, const std::string &description = {},
                        const std::vector<std::string> &authors = {});

}  // namespace csweb::ui
