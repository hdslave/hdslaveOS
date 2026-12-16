// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
// Launch (Settings): while playing patterns, a pattern launched by hand takes over as the pattern playing on its
// track ends, and a sequence as the longest pattern playing on any track ends: on the first bar line at or after the
// end of that pass, as the stock app's sequences do (Pattern end, the default). Next bar: on the next bar, whatever
// plays. The audio thread works the bar out as the launch comes (EngineHost::launch_tick()); here the same sum from
// where the tracks are says it in a notice, starts a chain of sequences on it, puts a jam's marker on it, and while
// the song plays gives the bar Seq Record writes the launch's clip on. Chains and an edit's launch (an undo, a new
// take, a capture, a clip opened on Song) stay on the next bar. Until a launch takes over, Seq Record writes into the
// launched pattern before its top (launch_waits(), shell/launch_place.h).
#include "melodee/shell/context.h"
#include "melodee/engine/engine_host.h"
#include "melodee/shell/launch_place.h"
#include <algorithm>
#include <string>

namespace melodee {

LaunchAt Context::hand_launch(bool sequence) const {
    if (!ui.settings.launch_at_end) return LaunchAt::NextBar;
    return sequence ? LaunchAt::SequenceEnd : LaunchAt::PatternEnd;
}

bool Context::launch_waits(uint32_t ticks, int& position) const {
    const unsigned t = ui.track % track_count;
    const Track& tr = project.tracks[t];
    if (!host.playing() || host.song_playing() || host.pattern_of(t) == tr.pattern % pattern_count || launch_from[t] <= ticks) return false;
    const Speed s = speed_of(tr.speed);
    position = before_launch(ticks, launch_from[t], s.num, s.den);
    return true;
}

uint32_t Context::launch_tick(LaunchAt at, unsigned t) const {
    const uint32_t now = host.ticks();
    if (!host.playing()) return now;
    if (host.song_playing()) return song_launch_bar(at, t) * std::max(1u, project.bar_ticks());
    const uint32_t bar = std::max(1u, project.bar_ticks(ui.lead_pattern)); // the bars in play (issue 93)
    uint32_t longest = 0, end = 0;
    for (unsigned k = 0; k < track_count && at != LaunchAt::NextBar; ++k) {
        if (at == LaunchAt::PatternEnd && k != t % track_count) continue;
        if (host.position_of(k) < 0) continue; // it plays none
        const Pattern& pattern = patterns.at[k][host.pattern_of(k) % pattern_count];
        if (pattern.empty()) continue;
        const uint32_t length = played_length(pattern, project.tracks[k].speed);
        const uint32_t pass_end = pass_end_bar(now, host.start_of(k), length, bar);
        if (length > longest || (length == longest && pass_end > end)) { longest = length; end = pass_end; }
    }
    return end ? end : (now / bar + 1) * bar;
}

unsigned Context::song_launch_bar(LaunchAt at, unsigned t) const {
    const unsigned playing = host.song_bar();
    const uint32_t bar = std::max(1u, project.bar_ticks()), now = playing * bar + host.ticks() % bar;
    uint32_t longest = 0, end = 0;
    for (unsigned k = 0; k < track_count && at != LaunchAt::NextBar; ++k) {
        if (at == LaunchAt::PatternEnd && k != t % track_count) continue;
        const int index = project.song.clip_at(k, playing);
        if (index < 0) continue; // no clip there
        const Clip& clip = project.song.clips[size_t(index)];
        const Pattern& pattern = patterns.at[k][clip.pattern % pattern_count];
        if (pattern.empty()) continue;
        const uint32_t length = played_length(pattern, project.tracks[k].speed);
        const uint32_t pass_end = pass_end_bar(now, uint32_t(clip.bar) * bar, length, bar);
        if (length > longest || (length == longest && pass_end > end)) { longest = length; end = pass_end; }
    }
    return std::max(playing + 1, unsigned(end / bar));
}

} // namespace melodee
