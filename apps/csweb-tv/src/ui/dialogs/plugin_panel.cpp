// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/dialogs/plugin_panel.hpp"

#include "core/guard.hpp"
#include "plugins/settings_support.hpp"
#include "settings/preferences.hpp"
#include "ui/theme/theme.hpp"
#include "ui/widgets/glass_dialog.hpp"
#include "ui/widgets/pill_button.hpp"
#include "ui/widgets/sheet_row.hpp"

#include "wnk/log.hpp"

#include <memory>

namespace csweb::ui {

using namespace wnk::ui;

namespace {
constexpr const char *kCat = "csweb";

std::string joined(const std::vector<std::string> &parts) {
    std::string out;
    for (const auto &p : parts) out += (out.empty() ? "" : ", ") + p;
    return out;
}

void fact(View &to, const std::string &what, const std::string &value, int lines = 2) {
    if (value.empty()) return;
    // The value beside its name: stacked, six of them push the panel's buttons off the screen.
    auto &row = to.add<Row>(16);
    row.set_width(Dim::fill());
    row.add<Label>(what).set_color(theme::kTextSecondary).set_font_size(theme::kLabel).set_width(Dim::fixed(150));
    row.add<Label>(value).set_font_size(theme::kLabel).set_max_lines(lines).set_width(Dim::fill());
}
}  // namespace

bool has_own_settings(const app::Services &s, const plugins::InstalledPlugin &p) {
    const auto failed = s.plugins->load_errors().find(p.id);
    return p.enabled && (failed == s.plugins->load_errors().end() || failed->second.empty()) && s.plugins->has_settings(p.id);
}

void open_plugin_settings(Ui &ui, app::Services &s, View &screen, wnk::async::Lifetime::Weak alive, const plugins::InstalledPlugin &p) {
    // Plugin.openSettings runs in the runtime; its dialogs reach PluginDialogHost. When it ends the
    // plugin is loaded again so what it saved takes effect.
    auto opened = std::make_shared<bool>(false);
    auto none = std::make_shared<bool>(false);  // the plugin has no settings (openSettings is null)
    const std::string id = p.id;
    s.runtime->request({{"op", "settings"}, {"plugin", s.plugins->plugin_path(p.id)}},
                        [opened, none](const nlohmann::json &e) {
                            const std::string ev = e.value("event", "");
                            if (ev == "dialog") *opened = true;
                            if (ev == "settings" && e.value("available", false)) *opened = true;
                            if (ev == "unsupported" && e.value("stage", "") == "settings" &&
                                e.value("api", "").find("has no settings") != std::string::npos) {
                                *none = true;
                            }
                        },
                        core::guarded(alive, [&s, at = &screen, opened, none, id](bool ok, const std::string &error) {
                            Ui *u = at->ui();
                            WNK_LOGI(kCat, "plugin settings ended: %s%s", ok ? "ok" : "failed: ",
                                     ok ? "" : *none ? "no settings" : error.c_str());
                            if (!ok && plugins::settings_need_activity(error)) {
                                WNK_LOGW(kCat, "plugin settings: unsupported (needs an Android Activity/fragment)");
                            }
                            if (*none) {
                                if (u) u->toast("This plugin has no settings.");
                                return;
                            }
                            if (!ok && u) u->toast(plugins::settings_failure_message(error), 5000);
                            else if (!*opened && u) {
                                // It set openSettings, which then showed nothing: it looks for an Activity first.
                                u->toast("This plugin's settings need an Android screen that the TV does not have.", 5000);
                            }
                            if (*opened) {
                                s.plugins->reload(id);
                                s.plugin_data->save(s.ctx->pool());
                            }
                        }));
    ui.toast("Opening settings…", 1200);
}

void add_plugin_buttons(View &row, app::Services &s, View &screen, wnk::async::Lifetime::Weak alive, const plugins::InstalledPlugin &p,
                        const std::string &name, const std::string &description, const std::vector<std::string> &authors) {
    auto panel = [&s, at = &screen, alive, p, description, authors](Ui &u) { open_plugin_panel(u, s, *at, alive, p, description, authors); };
    if (!has_own_settings(s, p)) {
        row.add<PillButton>("Details", "info", PillButton::Style::Glass, panel, 80).name = name;
        return;
    }
    auto &info = row.add<PillButton>("", "info", PillButton::Style::Glass, panel, 80);
    info.accessible_label = "Plugin details";
    info.name = "plugin.info." + p.internal_name;
    row.add<PillButton>("Settings", "settings", PillButton::Style::Glass, [&s, at = &screen, alive, p](Ui &u) {
        open_plugin_settings(u, s, *at, alive, p);
    }, 80).name = name;
}

void open_plugin_panel(Ui &ui, app::Services &s, View &screen, wnk::async::Lifetime::Weak alive, const plugins::InstalledPlugin &p,
                       const std::string &description, const std::vector<std::string> &authors) {
    auto d = std::make_unique<GlassDialog>(p.name.empty() ? p.internal_name : p.name, description);
    Dialog *dlg = d.get();
    auto &body = d->add_list();  // scrolls when a plugin has many sources or a long error

    const auto failed = s.plugins->load_errors().find(p.id);
    const bool did_not_load = failed != s.plugins->load_errors().end() && !failed->second.empty();
    std::vector<std::string> sources;
    const std::string path = s.plugins->plugin_path(p.id);
    for (const auto &provider : s.plugins->providers()) {
        if (provider.plugin == path) sources.push_back(provider.name);
    }
    const std::string language = settings::language_name(p.language);
    fact(body, "Version", std::to_string(p.version));
    fact(body, "Language", language.empty() ? p.language : language);
    fact(body, "Types", joined(p.tv_types));
    fact(body, "Sources", joined(sources), 4);
    fact(body, "Made by", joined(authors));
    fact(body, "State", !p.enabled ? "Turned off" : did_not_load ? "Did not load: " + failed->second : sources.empty() ? "Installed" : "Loaded", 4);

    View *first = nullptr;
    if (has_own_settings(s, p)) {
        auto &own = body.add<SheetRow>("Plugin settings", "Options this plugin offers", [&s, at = &screen, alive, dlg, p](Ui &u) {
            dlg->dismiss(u);  // the plugin's own dialogs come next
            open_plugin_settings(u, s, *at, alive, p);
        });
        own.set_icon("settings");
        own.name = "plugin.panel.settings";
        first = &own;
    } else if (!did_not_load) {
        body.add<Label>("This plugin has no settings of its own.").set_muted(true).set_font_size(theme::kLabel);
    }
    auto &again = body.add<SheetRow>("Load again", "Starts the plugin afresh", [&s, dlg, id = p.id](Ui &u) {
        dlg->dismiss(u);
        u.toast("Loading the plugin again…", 1500);
        s.plugins->reload(id);
    });
    again.set_icon("refresh");
    again.name = "plugin.panel.reload";
    if (first == nullptr) first = &again;
    d->add_button("Close");
    ui.show_dialog(std::move(d));
    ui.focus(first);
}

}  // namespace csweb::ui
