// SPDX-License-Identifier: GPL-3.0-or-later
// player/track_label: tracks are named by their language, as in CloudStream's track dialog.
#define WNK_TEST_MAIN
#include "wnk_test.hpp"

#include "player/track_label.hpp"

using namespace csweb::player;
using wnk::media::TrackInfo;

namespace {
TrackInfo audio(const std::string &language, const std::string &title, const std::string &codec, int channels) {
    TrackInfo t;
    t.type = wnk::media::TrackType::Audio;
    t.language = language;
    t.title = title;
    t.codec_label = codec;
    t.channels = channels;
    return t;
}
}  // namespace

TEST("audio_is_named_by_its_language") {
    CHECK_EQ(audio_label(audio("hin", "", "aac", 2), 1).name, std::string("Hindi  ·  Stereo  ·  AAC"));
    CHECK_EQ(audio_label(audio("tam", "", "ac3", 6), 2).name, std::string("Tamil  ·  5.1  ·  Dolby Digital"));
    CHECK_EQ(audio_label(audio("ml", "", "eac3", 6), 3).name, std::string("Malayalam  ·  5.1  ·  Dolby Digital Plus"));
    CHECK_EQ(audio_label(audio("en-US", "", "mp4a.40.2", 2), 1).name, std::string("English  ·  Stereo  ·  AAC"));
}

TEST("a_codec_as_title_does_not_hide_the_language") {
    const TrackLabel l = audio_label(audio("tel", "AC3 5.1 @ 640 Kbps", "ac3", 6), 1);
    CHECK_EQ(l.name, std::string("Telugu  ·  5.1  ·  Dolby Digital"));
    CHECK_EQ(l.detail, std::string("AC3 5.1 @ 640 Kbps"));
    CHECK_EQ(audio_label(audio("hin", "Hindi", "aac", 2), 1).detail, std::string());
}

TEST("without_a_language_the_title_or_the_number_tells") {
    CHECK_EQ(audio_label(audio("und", "Hindi DDP 5.1", "eac3", 6), 1).name, std::string("Hindi  ·  5.1  ·  Dolby Digital Plus"));
    CHECK_EQ(audio_label(audio("", "AAC", "aac", 2), 2).name, std::string("Audio 2  ·  Stereo  ·  AAC"));
    CHECK_EQ(audio_label(audio("und", "", "ac3", 0), 3).name, std::string("Audio 3  ·  Dolby Digital"));
    CHECK_EQ(audio_label(audio("xyz", "", "opus", 2), 1).name, std::string("Xyz  ·  Stereo  ·  OPUS"));
}

TEST("subtitles") {
    TrackInfo t;
    t.language = "eng";
    t.title = "SDH";
    CHECK_EQ(subtitle_label(t, 1).name, std::string("English"));
    CHECK_EQ(subtitle_label(t, 1).detail, std::string("SDH  ·  In the video"));
    CHECK_EQ(subtitle_file_label("en", 1), std::string("English"));
    CHECK_EQ(subtitle_file_label("pt-BR", 1), std::string("Portuguese (Brazil)"));
    CHECK_EQ(subtitle_file_label("English [CC]", 1), std::string("English [CC]"));
    CHECK_EQ(subtitle_file_label("", 4), std::string("Subtitle 4"));
}
