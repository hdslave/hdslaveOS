// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
// A track's pattern chain (round 2, seq-sheet2 B): with Seq held, a pad held
// and the pads tapped meanwhile, in order, each played once through and the
// next at its end, round again; a song for one track without opening Song. The
// held pad launches as a tap would (on its bar while playing, Launch) and
// starts the chain at the first pad tapped; each one after adds a pattern.
// Taps alone in one hold each launch (D7-A). The chain is queued a
// pattern at a time: in the last bar of the one playing the next is launched
// for the bar line, where it begins as this one ends. A pattern launched by
// hand, a single tap, ends it; the song playing leaves it be. Shift + pads
// tapped are sequences (shell/sequences.h): the chain is still the selected
// track's (chain_lead), and each sequence plays as long as it is
// (sequence_length), counted from the bar it began on; in its last bar the
// next is launched on every track.
#include "melodee/shell/context.h"
#include "melodee/engine/engine_host.h"
#include "melodee/shell/sequences.h"
#include "melodee/shell/pattern_name.h"
#include <algorithm>
#include <string>

namespace melodee {

void Context::chain_start(unsigned pattern) {
    auto& tr = track();
    tr.chain = {};
    tr.chain[0] = uint8_t(pattern % pattern_count);
    tr.chain_count = 1;
    tr.chain_at = 0;
    chain_queued[ui.track % track_count] = false;
}

void Context::chain_add(unsigned pattern) {
    auto& tr = track();
    if (tr.chain_count >= max_chain) { notice(ui::Icon::Pattern, "Chain full"); return; }
    if (!tr.chain_count) { chain_start(pattern); return; }
    tr.chain[tr.chain_count++] = uint8_t(pattern % pattern_count);
    // The chain in three words at most, as far as they go, then how many more: "A1 > A2 > A3", "A1 > A2 +3", "Scene 1 > 2",
    // "Scene 1 +4".
    const bool sequences = chain_lead == int(ui.track % track_count);
    const unsigned count = tr.chain_count, room = sequences ? 2 : 3, named = count <= room ? count : room - 1;
    std::string shown = sequences ? "Scene " : "";
    for (unsigned n = 0; n < named; ++n) shown += (n ? " > " : "") + (sequences ? std::to_string(tr.chain[n] + 1) : pattern_name(tr.chain[n]));
    if (count > named) shown += " +" + std::to_string(count - named);
    notice(ui::Icon::Pattern, shown);
    dirty = true;
}

void Context::chain_sequence(unsigned pattern, bool first) {
    if (!first && chain_lead == int(ui.track % track_count)) { chain_add(pattern); return; }
    chain_start(pattern); // after launch_scene(), which ended every chain
    chain_lead = int8_t(ui.track % track_count);
    chain_from[ui.track % track_count] = host.playing() ? launch_tick(hand_launch(true), ui.track) : UINT32_MAX; // it begins on its bar (Launch)
    chain_seen[ui.track % track_count] = host.ticks();
}

// A chain of sequences, its lead track `t`: in the last bar of the sequence playing, the next is launched for the
// bar line.
void Context::sequence_chain_tick(unsigned t, uint32_t bar) {
    auto& tr = project.tracks[t];
    const uint32_t ticks = host.ticks();
    if (chain_from[t] == UINT32_MAX) chain_from[t] = ticks / bar * bar; // after Play: from this bar
    const bool back = ticks < chain_seen[t]; // the playhead moved back
    chain_seen[t] = ticks;
    if (ticks < chain_from[t]) {
        if (back) chain_from[t] = ticks / bar * bar; // from this bar
        else return; // the sequence waits for its bar
    }
    const unsigned scene = tr.chain[tr.chain_at % max_chain];
    uint32_t length = sequence_length(project, patterns, t, scene, bar);
    length = std::max(bar, (length + bar - 1) / bar * bar);
    const uint32_t end = chain_from[t] + length;
    if (!sequence_chain_due(ticks, end, bar)) return; // not in its last bar yet
    chaining = true;
    launch_scene(tr.chain_ahead(1), true); // every track, its tempo with it
    chaining = false;
    tr.chain_at = uint8_t((tr.chain_at + 1) % std::max<unsigned>(tr.chain_count, 1));
    chain_from[t] = end;
}

void Context::chain_tick() {
    bool running = host.playing() && !host.song_playing();
    uint32_t bar = std::max(1u, project.bar_ticks());
    for (unsigned t = 0; t < track_count; ++t) {
        auto& tr = project.tracks[t];
        if (!running || !tr.chained()) { chain_queued[t] = false; chain_from[t] = UINT32_MAX; continue; }
        if (chain_lead == int(t)) { sequence_chain_tick(t, bar); continue; }
        unsigned playing = host.pattern_of(t) % pattern_count;
        // The queued one began: a new pass's start, with the chain's next pattern playing. The same pattern twice in a
        // row (1-1-4) is known only by its start, as its number stays (issue 107).
        if (chain_queued[t] && host.start_of(t) != chain_queued_start[t] && playing == tr.chain[(tr.chain_at + 1) % tr.chain_count]) {
            tr.chain_at = uint8_t((tr.chain_at + 1) % tr.chain_count);
            chain_queued[t] = false;
        }
        if (playing != tr.chain[tr.chain_at]) { // the queued one began (or the chain is still to start): find it in the chain
            for (unsigned k = 1; k < tr.chain_count; ++k)
                if (tr.chain[(tr.chain_at + k) % tr.chain_count] == playing) { tr.chain_at = uint8_t((tr.chain_at + k) % tr.chain_count); break; }
            if (playing != tr.chain[tr.chain_at]) continue; // not one of the chain's yet: the first waits for its bar
            chain_queued[t] = false;
        }
        if (chain_queued[t] || !chain_due(host.position_of(t), patterns.at[t][playing].length, bar)) continue;
        chaining = true;
        launch(t, tr.chain_ahead(1), LaunchAt::NextBar); // for the bar line: it begins as this one ends
        chaining = false;
        chain_queued[t] = true;
        chain_queued_start[t] = host.start_of(t);
    }
}

} // namespace melodee
