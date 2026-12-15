// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
// The stock MPC Sample's Song for app_profile stock_song (shell/stock_song.h; sample-purist's Purist, its
// reference/session-1/FINDINGS.md, "Song").
#include "melodee/shell/stock_song.h"
#include "melodee/engine/engine_host.h"
#include "melodee/model/scene_links.h"
#include "melodee/model/stock_song.h"
#include "melodee/shell/app_profile.h"
#include "melodee/shell/context.h"
#include <algorithm>

namespace melodee {

using Type = Command::Type;

namespace {
constexpr unsigned rows_shown = 6; // the page's rows

// The first step in view: the remembered one, moved just enough to show the highlighted step and to fill the rows.
void keep_in_view(UiState& ui, unsigned count) {
    if (ui.song_step < ui.song_top) ui.song_top = ui.song_step;
    if (ui.song_step >= ui.song_top + rows_shown) ui.song_top = uint16_t(ui.song_step - rows_shown + 1);
    const unsigned most = count > rows_shown ? count - rows_shown : 0;
    if (ui.song_top > most) ui.song_top = uint16_t(most);
}

void move(Context& c, int delta) {
    auto& ui = c.ui;
    const auto& s = c.project.stock_song;
    if (c.host.playing() || !s.count) return;
    ui.song_step = uint16_t(std::clamp(int(ui.song_step) + delta, 0, int(s.count) - 1));
    keep_in_view(ui, s.count);
}

// B3: the sequence in hand after the highlighted step (the first step when there is none), highlighted.
void insert_step(Context& c) {
    auto& s = c.project.stock_song;
    auto& ui = c.ui;
    if (s.count >= Project::StockSong::most) { c.notice(ui::Icon::Bars, "Song full"); return; }
    const unsigned at = s.count ? std::min<unsigned>(ui.song_step, s.count - 1) + 1u : 0u;
    for (unsigned n = s.count; n > at; --n) s.steps[n] = s.steps[n - 1];
    s.steps[at] = uint8_t(c.project.scene % pattern_count);
    ++s.count;
    s.on = true;
    ui.song_step = uint16_t(at);
    keep_in_view(ui, s.count);
    c.dirty = true;
}

// B2: the highlighted step out; the one after it (or the new last) highlighted.
void remove_step(Context& c) {
    auto& s = c.project.stock_song;
    auto& ui = c.ui;
    if (!s.count) return;
    const unsigned at = std::min<unsigned>(ui.song_step, s.count - 1u);
    for (unsigned n = at; n + 1 < s.count; ++n) s.steps[n] = s.steps[n + 1];
    --s.count;
    ui.song_step = uint16_t(s.count ? std::min<unsigned>(at, s.count - 1u) : 0u);
    keep_in_view(ui, s.count);
    c.dirty = true;
}

// Export > Sequence: the song as the lowest free sequence, one undo step for its patterns.
void song_to_sequence(Context& c) {
    const int column = stock_song_target(c.project, c.patterns);
    if (column < 0) { c.notice(ui::Icon::Ban, "No empty sequence"); return; }
    auto made = std::make_unique<std::array<Pattern, track_count>>();
    bool cut = false;
    if (!stock_song_sequence(c.project, c.patterns, stock_song_fresh_tempo(c), *made, cut)) return;
    Edit edit;
    edit.what = "Song to sequence";
    edit.track = c.ui.track;
    edit.column = int16_t(column);
    for (unsigned t = 0; t < track_count; ++t) {
        if (!c.project.tracks[t].used()) continue;
        edit.column_before.emplace_back(uint8_t(t), c.patterns.at[t][size_t(column)]);
        edit.column_after.emplace_back(uint8_t(t), (*made)[t]);
    }
    if (edit.column_after.empty()) return;
    for (const auto& [t, value] : edit.column_after) c.restore_pattern(t, unsigned(column), value);
    for (unsigned t = 0; t < track_count; ++t) // the sequence keeps its own number on every track, as one read from a file
        if (c.project.tracks[t].used()) c.project.tracks[t].in_scene[size_t(column)] = scene_value(column);
    // Its tempo: the first step's, as the stock app writes the new sequence's bpm.
    const auto& s = c.project.stock_song;
    c.project.pattern_tempo[size_t(column)] = uint16_t(stock_sequence_tempo(c.project, s.steps[0], stock_song_fresh_tempo(c)));
    c.send({Type::PatternTempo, 0, 0, uint16_t(column), int16_t(c.project.pattern_tempo[size_t(column)])});
    c.project.stock_song.from_song[size_t(column) / 32] |= 1u << (unsigned(column) % 32);
    c.edits.push(std::move(edit));
    c.dirty = true;
    if (cut) c.notice(ui::Icon::Bars, std::to_string(max_bars) + " bars max"); // the song cut to it
}
} // namespace

void stock_song_rename(Context& c, const char* name) {
    c.open_name(NameTarget::Mixdown, name, NameEntry::capacity - 1, false);
    c.ui.name.place = true;
    c.ui.name.internal = c.mixdown_internal;
    c.ui.name.cursor = 0;
}

unsigned stock_song_fresh_tempo(const Context& c) { return c.ui.settings.stock_sequence_tempo; }

void stock_song_send(Context& c) {
    stock_song_lay(c.project, c.patterns, stock_song_fresh_tempo(c));
    c.sync_song();
}

bool stock_song_play(Context& c, bool from_step, bool count) {
    const auto& s = c.project.stock_song;
    if (!s.count) return false;
    stock_song_send(c);
    const unsigned step = from_step ? std::min<unsigned>(c.ui.song_step, s.count - 1u) : 0u;
    const unsigned bar = stock_step_bar(c.project, c.patterns, step);
    c.ui.song_step = uint16_t(step);
    keep_in_view(c.ui, s.count);
    c.ui.song_permille = 0;
    c.ui.song_stopped = false;
    c.send({Type::Play, uint8_t(count), 0, uint16_t(bar), 1});
    return true;
}

void stock_song_follow(Context& c) {
    auto& ui = c.ui;
    // Export > Mixdown plays the song out of sight (the stock app's renders it at once): the page keeps its step.
    if (ui.rendering == 2) { ui.song_rendered = true; return; }
    if (ui.song_rendered) { ui.song_rendered = false; ui.song_heard = false; ui.song_ended = true; }
    if (c.host.playing() && c.host.song_playing()) { // (song_playing() stays on after the song ends by itself, until Stop)
        const unsigned bar = c.host.song_bar();
        const int step = stock_step_at(c.project, c.patterns, bar);
        if (step >= 0) {
            const unsigned from = stock_step_bar(c.project, c.patterns, unsigned(step));
            const unsigned bars = stock_sequence_bars(c.project, c.patterns, c.project.stock_song.steps[size_t(step)]);
            const unsigned bar_ticks = std::max(c.project.bar_ticks(), 1u);
            const double at = double(bar - from) + double(c.host.ticks() % bar_ticks) / bar_ticks;
            ui.song_step = uint16_t(step);
            ui.song_permille = uint16_t(std::clamp(at / std::max(bars, 1u) * 1000.0, 0.0, 1000.0));
            keep_in_view(ui, c.project.stock_song.count);
        }
        ui.song_heard = true;
        return;
    }
    if (ui.song_heard) {
        ui.song_heard = false;
        if (!ui.song_stopped) { // it ended by itself: back to the first step, the bar at its start
            ui.song_step = 0;
            ui.song_permille = 0;
            keep_in_view(ui, c.project.stock_song.count);
            ui.song_ended = true;
        } else if (ui.song_step < c.project.stock_song.count) // stopped by hand: the sequence in hand is the step's, as the stock app's
            c.launch_scene(c.project.stock_song.steps[ui.song_step], true);
        ui.song_stopped = false;
    }
    // A song that ended by itself is stopped as STOP stops it (the engine keeps its song on till then, and the project
    // waits for it to be written), once a mixdown's tail is in; its sounds ring on.
    if (ui.song_ended && !ui.rendering) {
        ui.song_ended = false;
        if (!c.host.playing() && c.host.song_playing()) c.send({Type::Stop});
    }
}

void stock_song_pad(Context& c, unsigned pad, uint8_t, bool down) {
    if (!down || c.host.playing()) return;
    c.launch_scene(c.ui.pad_pattern(pad), true); // the sequence in hand, as on Sequence mode
}

void stock_song_wheel(Context& c, int delta) { move(c, delta); }
void stock_song_nudge(Context& c, int delta) { move(c, delta); }
void stock_song_push(Context&) {}

void stock_song_soft(Context& c, int key) {
    auto& ui = c.ui;
    if (ui.shift) { ui.shift_used = true; return; }
    if (c.host.playing()) return; // the keys are grey while it plays
    if (ui.song_export) { // Export to...: B1 Cancel, B2 Mixdown, B3 Sequence
        ui.song_export = false;
        if (key == 1) stock_song_rename(c, "Song");
        if (key == 2) song_to_sequence(c);
        return;
    }
    const bool steps = c.project.stock_song.count > 0;
    if (key == 0 && steps) ui.song_export = true;
    if (key == 1 && steps) remove_step(c);
    if (key == 2) insert_step(c);
}

} // namespace melodee
