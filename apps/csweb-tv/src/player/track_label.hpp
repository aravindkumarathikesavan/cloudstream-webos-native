// SPDX-License-Identifier: GPL-3.0-or-later
//
// What the Tracks and Subtitles lists call a track, as CloudStream's track dialog does: its language by
// name first ("Hindi · 5.1 · Dolby Digital Plus"), not the title or codec the file happens to carry.
// The file's own title goes on the line below when it says something more.
#pragma once

#include "wnk/media/media.hpp"

#include <string>

namespace csweb::player {

struct TrackLabel {
    std::string name, detail;
};

// `number`: its place among the audio tracks, from 1, for one whose language nobody says.
TrackLabel audio_label(const wnk::media::TrackInfo &t, size_t number);
TrackLabel subtitle_label(const wnk::media::TrackInfo &t, size_t number);
// A plugin's subtitle file: a bare code ("en", "pob") by its language's name, anything else as it is.
std::string subtitle_file_label(const std::string &lang, size_t number);

}  // namespace csweb::player
