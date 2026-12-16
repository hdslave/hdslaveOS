// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#pragma once
#include "melodee/model/project.h"
#include "melodee/model/scene_links.h"
#include "melodee/shell/launch_place.h"
#include "melodee/shell/song_range.h"
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <string>

// What Song places whole (issue 129): a sequence as a section (shell/song_range.h), and the part of the song at the
// cursor, from marker to marker. Pure, for the pages and the tests.
namespace melodee {

// Sequence n's name, or SEQ and its number.
inline std::string sequence_name(const Project& project, unsigned n) {
    n %= pattern_count;
    const auto& scene = project.scenes[n];
    return scene.name[0] ? std::string(scene.name) : "SCENE " + std::to_string(n + 1);
}

// Sequence n as a section: a clip on each used track it keeps a pattern with notes for, muted where the sequence mutes
// the track, all as long as the longest of them at its track's speed, in whole bars (a shorter pattern repeats inside
// its clip). Its name is a marker on the first bar, its own tempo a step there; with none, while
// another sequence has one, the project's now (a pad pressed later changes that). Empty when it has no notes.
inline SongSection sequence_section(const Project& project, const PatternBank& bank, unsigned n) {
    n %= pattern_count;
    SongSection out;
    uint32_t longest = 0;
    for (unsigned t = 0; t < track_count; ++t) {
        const auto& track = project.tracks[t];
        const int kept = scene_target(track, n);
        if (!track.used() || kept < 0) continue;
        const Pattern& pattern = bank.at[t][unsigned(kept)];
        if (pattern.empty()) continue;
        longest = std::max(longest, played_length(pattern, track.speed));
        Clip clip;
        clip.track = uint8_t(t);
        clip.pattern = uint8_t(kept);
        clip.muted = scene_muted(track, n);
        out.clips.push_back(clip);
    }
    if (out.clips.empty()) return out;
    const uint32_t bar = std::max(1u, project.bar_ticks());
    out.bars = uint16_t(std::min<uint32_t>((longest + bar - 1) / bar, song_bars + 1)); // longer than Song: refused there
    for (auto& clip : out.clips) clip.bars = out.bars;
    out.lanes = song_all_lanes;
    out.name = sequence_name(project, n);
    Marker mark;
    std::snprintf(mark.name, sizeof(mark.name), "%s", out.name.c_str());
    out.markers.push_back(mark);
    if (const unsigned tempo = project.scenes[n].tempo) out.tempo.push_back({0, uint16_t(tempo), false});
    else if (std::any_of(project.scenes.begin(), project.scenes.end(), [](const Scene& s) { return s.tempo != 0; })) out.tempo_now = uint16_t(project.tempo);
    return out;
}

// A part of the song, bars [from, to), and its marker's name (empty before the first marker).
struct SongPart {
    unsigned from = 0, to = 0;
    std::string name;
};

// The part at `cursor`: from the last marker at or before it (else bar 1) to the next marker, else the song's end. At
// the song's end or past it, the last part. `from` == `to`: nothing there.
inline SongPart song_part_at(const Song& song, unsigned cursor) {
    SongPart part;
    if (const int mark = song_marker_before(song, cursor); mark >= 0) {
        part.from = song.markers[size_t(mark)].bar;
        part.name = song.markers[size_t(mark)].name;
    }
    const unsigned next = song.next_marker(cursor);
    part.to = std::max(part.from, next ? next : song.length());
    return part;
}

} // namespace melodee
