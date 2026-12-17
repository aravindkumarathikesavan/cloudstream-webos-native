// SPDX-License-Identifier: GPL-3.0-or-later
#include "plugins/settings_support.hpp"

namespace csweb::plugins {

bool settings_need_activity(const std::string &error) {
    // Kotlin's `x as AppCompatActivity` on null, or a ClassCastException from the headless context
    // to an Activity or fragment type.
    for (const char *type : {"androidx.appcompat.app.AppCompatActivity", "androidx.fragment.app.FragmentActivity",
                             "android.app.Activity", "androidx.fragment.app.FragmentManager",
                             "com.lagradost.cloudstream3.MainActivity"}) {
        if (error.find(type) != std::string::npos &&
            (error.find("cannot be cast") != std::string::npos || error.find("null") != std::string::npos)) {
            return true;
        }
    }
    return false;
}

std::string settings_failure_message(const std::string &error) {
    if (settings_need_activity(error)) {
        return "This plugin's settings are an Android screen, which CSWeb TV cannot show yet. "
               "The plugin itself still works.";
    }
    // ART's words for something the Android layer lacks; the whole of it is in the log.
    for (const char *missing : {"No virtual method", "No static method", "No interface method", "No direct method", "No instance field",
                                "No static field", "Failed resolution of", "Didn't find class"}) {
        if (error.find(missing) != std::string::npos) {
            return "This plugin's settings need an Android feature that CSWeb TV does not have yet. The plugin itself still works.";
        }
    }
    return "Settings: " + (error.empty() ? std::string("the plugin's settings failed") : error);
}

}  // namespace csweb::plugins
