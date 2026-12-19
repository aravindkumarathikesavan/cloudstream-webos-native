// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/dialogs/plugin_dialog_host.hpp"

#include "plugins/dialog_image.hpp"
#include "ui/theme/theme.hpp"
#include "ui/widgets/glass_dialog.hpp"
#include "ui/widgets/pill_button.hpp"
#include "ui/widgets/plugin_scroll.hpp"
#include "ui/widgets/sheet_row.hpp"

#include "wnk/log.hpp"
#include "wnk/ui/forms.hpp"

#include <algorithm>
#include <memory>
#include <utility>

namespace csweb::ui {

using namespace wnk::ui;
using nlohmann::json;

namespace {
std::string text_of(const json &j, const char *key) {
    auto it = j.find(key);
    return it != j.end() && it->is_string() ? it->get<std::string>() : std::string();
}
bool bool_of(const json &j, const char *key, bool def) {
    auto it = j.find(key);
    return it != j.end() && it->is_boolean() ? it->get<bool>() : def;
}
int int_of(const json &j, const char *key) {
    auto it = j.find(key);
    return it != j.end() && it->is_number_integer() ? it->get<int>() : 0;
}
// Android layouts often wrap the header, ScrollView and footer in extra columns.
bool contains_list(const json &v) {
    if (!v.is_object()) return false;
    if (bool_of(v, "scroll", false)) return true;
    const auto c = v.find("children");
    return text_of(v, "type") == "column" && c != v.end() && c->is_array() &&
           std::any_of(c->begin(), c->end(), contains_list);
}

// A plugin can also send a flat form with buttons at its edges and no ScrollView.
bool action_group(const json &v) {
    const auto type = text_of(v, "type");
    if (type == "button") return true;
    if (type != "row" && type != "column") return false;
    const auto c = v.find("children");
    if (c == v.end() || !c->is_array()) return false;
    bool button = false;
    for (const auto &child : *c) {
        if (action_group(child)) button = true;
        else if (text_of(child, "type") != "label" && text_of(child, "type") != "space") return false;
    }
    return button;
}

struct DialogParts {
    std::vector<const json *> parts;
    size_t first = 0, end = 0;  // only [first, end) scrolls

    void collect(const json &v) {
        if (bool_of(v, "scroll", false)) {
            if (!end) first = parts.size();
            end = parts.size() + 1;
        } else if (contains_list(v)) {
            for (const auto &child : v.at("children")) if (child.is_object()) collect(child);
            return;
        }
        parts.push_back(&v);
    }

    void split(const json &view) {
        const json *root = &view;
        while (text_of(*root, "type") == "column") {
            const auto c = root->find("children");
            if (c == root->end() || !c->is_array()) break;
            if (c->size() == 1 && text_of(c->front(), "type") == "column") {
                root = &c->front();
                continue;
            }
            for (const auto &child : *c) if (child.is_object()) collect(child);
            break;
        }
        if (!end) {
            end = parts.size();
            // Include a heading before a top action, but leave item labels with their fields.
            for (size_t i = 0; i < end; ++i) {
                if (action_group(*parts[i])) first = i + 1;
                else if (text_of(*parts[i], "type") != "label" && text_of(*parts[i], "type") != "space") break;
            }
            while (end > first && action_group(*parts[end - 1])) --end;
        }
        if (first == end || (!first && end == parts.size())) {
            // Keep plain dialogs and menus made entirely of buttons intact.
            parts = {&view};
            first = 0;
            end = 1;
        }
    }
};

// The views built from a description are named after their keys, so focus can follow a redraw.
std::string view_name(const std::string &key) { return "plugin.dialog.v." + key; }
View *find_named(View *v, const std::string &name) {
    if (v->name == name) return v;
    for (const auto &c : v->children()) {
        if (View *f = find_named(c.get(), name)) return f;
    }
    return nullptr;
}
}  // namespace

void PluginDialogHost::handle(Ui &ui, const json &e) {
    const std::string ev = e.value("event", "");
    if (ev == "toast") {
        ui.toast(text_of(e, "text"), bool_of(e, "long", false) ? 3500 : 2000);
    } else if (ev == "dialog") {
        if (!bool_of(e, "answerable", true)) return;
        show(ui, e);
    } else if (ev == "dialog_closed") {
        if (current_ != nullptr && e.value("dialog", 0) == current_id_) close_current(ui);
    } else if (ev == "open_url") {
        show_link(ui, text_of(e, "url"));
    }
}

// A plugin asked to open a web page (a login page). The TV cannot hand it to a phone, so the viewer is
// shown the link to open there. The link may carry a login code: it is shown, never logged.
void PluginDialogHost::show_link(Ui &ui, const std::string &url) {
    if (url.rfind("https://", 0) != 0 && url.rfind("http://", 0) != 0) return;
    WNK_LOGI("csweb", "plugin asked to open a web page (shown to the viewer)");
    ui.toast("Open this on your phone or computer: " + url, 8000);
}

void PluginDialogHost::close_current(Ui &ui) {
    if (current_ == nullptr) return;
    answered_ = true;  // closed by the plugin: nothing to answer
    Dialog *d = current_;
    current_ = nullptr;
    d->dismiss(ui);
}

void PluginDialogHost::answer(int dialog, json extra) {
    json a = std::move(extra);
    json fields = json::object();
    for (const auto &f : fields_) {
        if (f.changed && !f.changed()) continue;
        fields[f.key] = f.value();
    }
    // What was done, never what was typed.
    WNK_LOGI("csweb", "plugin dialog %d answered: %s, %zu fields", dialog,
             a.contains("button") ? a["button"].get<std::string>().c_str() : a.contains("click") ? "click" : "item", fields.size());
    if (!fields.empty()) a["fields"] = std::move(fields);
    answered_ = true;
    runtime_.answer_dialog(dialog, std::move(a));
}

void PluginDialogHost::show(Ui &ui, const json &d) {
    const int id = d.value("dialog", 0);
    const bool cancelable = bool_of(d, "cancelable", true);
    const std::string heading = text_of(d, "title") + '\n' + text_of(d, "message");
    if (current_ != nullptr && id == current_id_ && heading == current_heading_) {
        // The same dialog described again, after an answer or because the plugin changed it: redrawn in
        // place, focus kept on the view with the same key (else the dialog's first focusable).
        View *f = ui.focused();
        const std::string focus = f != nullptr && ui.has_focus_within(current_) ? f->name : std::string();
        answered_ = false;
        current_->back_dismisses = cancelable;
        fill(*current_, d, id);
        View *again = focus.empty() ? nullptr : find_named(current_, focus);
        if (again == nullptr || !ui.focus(again)) ui.focus_within(current_);
        return;
    }
    if (current_ != nullptr) close_current(ui);  // a new dialog
    answered_ = false;
    WNK_LOGI("csweb", "plugin dialog %d (%s)", id, text_of(d, "stage").c_str());
    auto dialog = std::make_unique<GlassDialog>(text_of(d, "title"), text_of(d, "message"));
    Dialog *dlg = dialog.get();
    dlg->back_dismisses = cancelable;
    fill(*dlg, d, id);
    dlg->on_dismiss = [this, id, dlg](Ui &) {
        if (current_ == dlg) current_ = nullptr;
        if (!answered_ && dlg->back_dismisses) runtime_.answer_dialog(id, {{"button", "cancel"}});
    };
    current_ = dlg;
    current_id_ = id;
    current_heading_ = heading;
    ui.show_dialog(std::move(dialog));
}

void PluginDialogHost::fill(Dialog &dlg, const json &d, int id) {
    fields_.clear();
    static_cast<GlassDialog &>(dlg).reset_plugin_layout();
    dlg.body().clear_children();
    heading_ = text_of(d, "title").empty();
    DialogParts layout;
    if (auto v = d.find("view"); v != d.end() && v->is_object()) layout.split(*v);
    const auto &parts = layout.parts;
    const size_t first = layout.first, end = layout.end;

    auto fixed = [&](size_t from, size_t to, bool top) -> Column * {
        if (from == to) return nullptr;
        auto &bar = dlg.body().add<Column>(12);
        bar.set_width(Dim::fill()).set_padding({8, top ? 0.f : 16.f, 8, top ? 16.f : 0.f});
        View *line = nullptr;
        size_t letters = 0;
        for (size_t i = from; i < to; ++i) {
            const auto &child = *parts[i];
            if (text_of(child, "type") == "button") {
                const size_t n = text_of(child, "text").size() + 6;
                if (!line || letters + n > 44) {
                    line = &bar.add<wnk::ui::Row>(12);
                    letters = 0;
                }
                letters += n;
            } else {
                line = nullptr;
            }
            build(line ? *line : bar, child, id);
        }
        return &bar;
    };
    Column *above = fixed(0, first, true);
    auto &scroll = dlg.body().add<PluginScroll>();
    scroll.set_width(Dim::fill());
    scroll.margin = 120;
    auto &body = scroll.add<Column>(14);
    body.set_width(Dim::fill()).set_padding(Insets::all(8));
    for (size_t i = first; i < end; ++i) build(body, *parts[i], id);
    Column *below = fixed(end, parts.size(), false);
    heading_ = false;
    // Reach either action bar without walking the list. Right retains the footer shortcut.
    static_cast<GlassDialog &>(dlg).on_key = [list = &scroll, above, below, origin = static_cast<View *>(nullptr)](
            Ui &ui, const wnk::input::ActionEvent &a) mutable {
        using wnk::input::Action;
        if (a.phase == wnk::input::Phase::Release) return false;
        if (origin && ((a.action == Action::Down && ui.has_focus_within(above)) ||
                       (a.action == Action::Up && ui.has_focus_within(below)))) {
            return ui.focus(std::exchange(origin, nullptr));
        }
        if (a.action != Action::Right && a.action != Action::Left) return false;
        if (!ui.has_focus_within(list) || dynamic_cast<TextField *>(ui.focused()) != nullptr) return false;
        const std::function<bool(View &)> last = [&](View &v) {
            if (!v.visible() || !v.enabled()) return false;
            for (auto it = v.children().rbegin(); it != v.children().rend(); ++it) {
                if (last(**it)) return true;
            }
            return v.focusable() && ui.focus(&v);
        };
        View *from = ui.focused();
        if ((a.action == Action::Right && below && last(*below)) || (above && last(*above))) {
            origin = from;
            return true;
        }
        return false;
    };
    if (auto items = d.find("items"); items != d.end() && items->is_array()) {
        const std::string choice = d.value("choice", "items");
        std::vector<int> checked;
        if (choice == "single" && d.contains("checkedItem") && d["checkedItem"].is_number_integer()) {
            checked.push_back(d["checkedItem"].get<int>());
        } else if (choice == "multiple" && d.contains("checkedItems") && d["checkedItems"].is_array()) {
            const auto &ci = d["checkedItems"];
            for (const auto &i : ci) {  // the indexes of the ticked ones
                if (i.is_number_integer()) checked.push_back(i.get<int>());
            }
        }
        for (size_t i = 0; i < items->size(); i++) {
            const bool on = std::find(checked.begin(), checked.end(), static_cast<int>(i)) != checked.end();
            const std::string text = (*items)[i].is_string() ? (*items)[i].get<std::string>() : std::string();
            auto &item = body.add<PillButton>(text, on ? "check" : "", PillButton::Style::Glass, [this, id, i](Ui &) {
                answer(id, {{"item", i}});
            }, 84);
            item.name = "plugin.dialog.item." + std::to_string(i);
        }
    }
    // A scroll area filling the panel only for content: a plain message dialog (PlayFy's "Restart Required")
    // keeps its buttons under its text.
    const bool has_content = !body.children().empty();
    scroll.set_height(has_content ? Dim::fill() : Dim::fixed(0));
    scroll.set_visible(has_content);
    // The plugin's buttons answer, then close. Not Dialog::add_button: it dismisses before its handler
    // runs, and a dismissal not preceded by an answer is a cancel.
    if (auto b = d.find("buttons"); b != d.end() && b->is_object()) {
        auto &row = dlg.body().add<wnk::ui::Row>(16);
        row.set_padding({0, 16, 0, 0});
        Dialog *dp = &dlg;
        for (const char *which : {"negative", "neutral", "positive"}) {
            const std::string text = text_of(*b, which);
            if (text.empty()) continue;
            const std::string button = which;
            auto &pb = row.add<PillButton>(text, "", std::string(which) == "positive" ? PillButton::Style::Primary : PillButton::Style::Glass,
                                           [this, id, button, dp](Ui &u) {
                                               answer(id, {{"button", button}});
                                               dp->dismiss(u);
                                           }, 84);
            pb.name = std::string("plugin.dialog.") + which;
        }
    }
}

void PluginDialogHost::build(View &parent, const json &v, int dialog) {
    const std::string type = v.value("type", "");
    const std::string key = v.value("key", "");
    const bool enabled = bool_of(v, "enabled", true);
    if (type == "column" || type == "row") {
        View *box = type == "row" ? static_cast<View *>(&parent.add<wnk::ui::Row>(12)) : &parent.add<Column>(12);
        if (auto c = v.find("children"); c != v.end() && c->is_array()) {
            for (const auto &child : *c) {
                if (child.is_object()) build(*box, child, dialog);
            }
        }
    } else if (type == "label") {
        auto &l = parent.add<Label>(text_of(v, "text"));
        if (std::exchange(heading_, false)) l.set_max_lines(2).set_bold(true).set_font_size(theme::kHeadline);
        else l.set_max_lines(6).set_color(theme::kTextSecondary);
    } else if (type == "image") {
        // A bitmap the plugin made (Kartoons' login QR code): drawn up to 360 px, so a phone can scan it
        // from across the room.
        std::string error;
        const std::string path = plugins::write_dialog_image(image_dir_, text_of(v, "mime"), text_of(v, "data"), &error);
        const int w = int_of(v, "width"), h = int_of(v, "height");
        if (path.empty() || w <= 0 || h <= 0) {
            WNK_LOGW("csweb", "plugin dialog image not shown: %s", path.empty() ? error.c_str() : "no size");
            if (!text_of(v, "text").empty()) parent.add<Label>(text_of(v, "text")).set_color(theme::kTextSecondary);
            return;
        }
        const float scale = std::min(360.0f / static_cast<float>(w), 360.0f / static_cast<float>(h));
        auto &img = parent.add<ImageView>("file://" + path);
        img.set_fit(ImageFit::Contain).set_animate(false);
        img.set_size(static_cast<float>(w) * scale, static_cast<float>(h) * scale);
        img.name = view_name(key);
    } else if (type == "text-field") {
        auto &f = parent.add<TextField>(text_of(v, "hint"));
        const bool password = v.value("input", "") == "password";
        style_field(f);
        f.set_password(password);
        f.set_width(Dim::fixed(GlassDialog::kContentWidth));
        if (!password) f.set_text(text_of(v, "value"));
        else if (bool_of(v, "hasValue", false)) f.set_placeholder("(unchanged)");
        f.set_enabled(enabled);
        f.name = view_name(key);
        auto touched = std::make_shared<bool>(false);
        f.set_on_change([touched](Ui &, const std::string &) { *touched = true; });
        TextField *fp = &f;
        if (enabled) fields_.push_back({key, [fp] { return json(fp->text()); },
                           password ? std::function<bool()>([touched] { return *touched; }) : std::function<bool()>()});
    } else if (type == "checkbox") {
        auto self = std::make_shared<SheetRow *>(nullptr);
        auto &t = parent.add<SheetRow>(text_of(v, "text"), "", [self](Ui &) { (*self)->set_box(!(*self)->checked()); });
        *self = &t;
        t.set_box(bool_of(v, "checked", false));
        t.set_width(Dim::fill());
        t.set_enabled(enabled);
        t.name = view_name(key);
        SheetRow *tp = &t;
        // Only what can be changed is answered: the runtime refuses a value for a disabled view.
        if (enabled) fields_.push_back({key, [tp] { return json(tp->checked()); }, {}});
    } else if ( type == "switch" || type == "toggle") {
        auto &t = parent.add<Toggle>(text_of(v, "text"), bool_of(v, "checked", false));
        t.set_width(Dim::fixed(GlassDialog::kContentWidth));
        t.set_enabled(enabled);
        t.name = view_name(key);
        Toggle *tp = &t;
        if (enabled) fields_.push_back({key, [tp] { return json(tp->on()); }, {}});
    } else if (type == "button") {
        auto &b = parent.add<PillButton>(text_of(v, "text"), "", PillButton::Style::Glass, [this, dialog, key](Ui &) {
            answer(dialog, {{"click", key}});
        }, 84);
        b.set_enabled(enabled);
        b.name = view_name(key);
    } else if (type == "space") {
        parent.add<View>().set_size(1, 16);
    }
}

}  // namespace csweb::ui
