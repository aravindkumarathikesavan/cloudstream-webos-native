// SPDX-License-Identifier: GPL-3.0-or-later
#include "player/track_label.hpp"

#include "settings/preferences.hpp"

#include <algorithm>
#include <cctype>

namespace csweb::player {

namespace {
std::string lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

std::string capital(std::string s) {
    if (!s.empty()) s[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(s[0])));
    return s;
}

// The language field, or the title where the file leaves the language out; "" when neither says.
std::string language_of(const wnk::media::TrackInfo &t) {
    const std::string code = lower(t.language);
    const bool none = code.empty() || code == "und" || code == "mul" || code == "mis" || code == "zxx" || code == "unknown";
    if (!none) {
        const std::string name = settings::language_name(code);
        return name.empty() ? capital(t.language) : name;
    }
    return settings::language_name(t.title);
}

// FFmpeg's names and the manifests' codec strings.
std::string audio_codec(const std::string &label) {
    const std::string c = lower(label);
    auto is = [&c](const char *prefix) { return c.rfind(prefix, 0) == 0; };
    if (is("eac3") || is("ec-3")) return "Dolby Digital Plus";
    if (is("ac3") || is("ac-3")) return "Dolby Digital";
    if (is("ac4") || is("ac-4")) return "Dolby AC-4";
    if (is("truehd")) return "Dolby TrueHD";
    if (is("dts") || is("dca")) return "DTS";
    if (is("mp4a.40.34") || is("mp3")) return "MP3";
    if (is("aac") || is("mp4a")) return "AAC";
    if (is("pcm")) return "PCM";
    std::string out = label;
    for (char &ch : out) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    return out;
}

std::string channels(int n) {
    switch (n) {
        case 1: return "Mono";
        case 2: return "Stereo";
        case 6: return "5.1";
        case 8: return "7.1";
        default: return n > 0 ? std::to_string(n) + " channels" : std::string();
    }
}

// The title, unless the name above it already says all of it.
std::string title_detail(const std::string &title, const std::string &name) {
    return title.empty() || lower(name).find(lower(title)) != std::string::npos ? std::string() : title;
}
}  // namespace

TrackLabel audio_label(const wnk::media::TrackInfo &t, size_t number) {
    TrackLabel l;
    const std::string language = language_of(t);
    l.name = language.empty() ? "Audio " + std::to_string(number) : language;
    for (const std::string &part : {channels(t.channels), audio_codec(t.codec_label)}) {
        if (!part.empty()) l.name += "  ·  " + part;
    }
    l.detail = title_detail(t.title, l.name);
    return l;
}

TrackLabel subtitle_label(const wnk::media::TrackInfo &t, size_t number) {
    TrackLabel l;
    const std::string language = language_of(t);
    l.name = language.empty() ? "Subtitle " + std::to_string(number) : language;
    const std::string title = title_detail(t.title, l.name);
    l.detail = title.empty() ? "In the video" : title + "  ·  In the video";
    return l;
}

std::string subtitle_file_label(const std::string &lang, size_t number) {
    if (lang.find_first_not_of(' ') == std::string::npos) return "Subtitle " + std::to_string(number);
    const size_t sep = lang.find_first_of("-_");
    const bool code = lang.size() <= 3 || ((sep == 2 || sep == 3) && lang.size() <= 6);
    const std::string name = code ? settings::language_name(lang) : std::string();
    return name.empty() ? lang : name;
}

}  // namespace csweb::player
