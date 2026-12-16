// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
// The sequencer on the Move: Session's grid (the Patterns page, shell/session_grid.h), Loop Mode (the pattern's bars,
// shell/bar_jobs.h), a step held on any page (its notes over its locks), and Step Edit (the caret's bar).
#include "melodee/move_screens/common.h"
#include "melodee/move_screens/pages.h"
#include "melodee/pages/common.h"
#include "melodee/shell/session_grid.h"
#include "melodee/shell/spare_bar.h"
#include "melodee/shell/step_edit.h"
#include "melodee/shell/pattern_name.h"
#include <algorithm>

namespace melodee::move_screens {

namespace {

unsigned bars_of(uint32_t length, unsigned span) {
    return std::max(1u, unsigned((length + span - 1) / std::max(1u, span)));
}
unsigned bar_ticks16(const Pattern& p) { return 16 * std::max(1u, p.q()); } // a bar of sixteen steps of its Q, as the steps show it

// The notes of one step (`from` to `to` ticks), by name: "A01 Kick, C3".
std::string step_notes(const Snapshot& snap, uint32_t from, uint32_t to, unsigned& count) {
    std::string out;
    count = 0;
    const auto& events = snap.pattern.events;
    for (size_t n = snap.pattern.lower(from); n < events.size() && events[n].tick < to; ++n) {
        const std::string name = key_label(snap.track(), events[n].key);
        if (out.find(name) == std::string::npos) out += (out.empty() ? "" : " ") + name;
        ++count;
    }
    return out;
}

// A bar's sixteen steps across w: a column a step, filled as high as its loudest note, the playhead's step inverted.
void step_row(Screen& s, const Snapshot& snap, int x, int y, int w, int h, unsigned bar, int marked) {
    const auto& p = snap.pattern;
    const unsigned q = std::max(1u, p.q()), cw = unsigned(w) / 16;
    const int playing = snap.playing && snap.positions[snap.ui.track % track_count] >= 0
                      ? int(unsigned(snap.position) / q) - int(bar * 16) : -1;
    for (unsigned st = 0; st < 16; ++st) {
        const uint32_t from = (bar * 16 + st) * q, to = from + q;
        uint8_t loudest = 0;
        for (size_t n = p.lower(from); n < p.events.size() && p.events[n].tick < to; ++n) loudest = std::max(loudest, p.events[n].velocity);
        const int cx = x + int(st * cw);
        const bool past = from >= p.length;
        if (past) { s.dotted_h(cx, y + h - 1, int(cw) - 1); continue; }
        if (loudest) {
            const int bh = std::max(2, int(loudest) * (h - 1) / 127);
            s.fill(cx, y + h - bh, int(cw) - 1, bh);
        } else {
            s.hline(cx, y + h - 1, int(cw) - 1);
        }
        if (st % 4 == 0) s.set(cx, y, true); // the beats
        if (int(st) == marked) s.frame(cx - 1, y - 1, int(cw) + 1, h + 2);
        if (int(st) == playing) s.invert(cx, y, int(cw) - 1, h);
    }
}

} // namespace

// Session's grid: four tracks a row, the bank's first on top, over eight patterns a column (the pads as they sit).
// A pattern with notes a filled square, an empty one a dot; the one playing inverted with a play mark, the one
// picked (queued while another plays) framed; the selected track's row marked on the left.
void draw_session(Screen& s, const Snapshot& snap) {
    const unsigned first = snap.ui.session_page * session_columns;
    rail(s, "CLIP", number(snap.ui.track % track_count + 1), number(int(first) + 1) + "-" + number(int(first + session_columns)));
    if (knob_view(s, snap, "CLIP")) return;
    constexpr int row_h = 13, cell = 11, label_w = 12;
    for (unsigned row = 0; row < session_rows; ++row) {
        const unsigned t = session_track(snap.ui, row);
        const auto& track = snap.project.tracks[t];
        const int y = int(row) * row_h;
        const bool selected = t == snap.ui.track % track_count;
        if (selected) s.fill(body_x, y, label_w - 1, row_h - 1);
        s.label(body_x, y + 3, label_w - 1, number(int(t) + 1), Align::Centre, !selected);
        for (unsigned col = 0; col < session_columns; ++col) {
            const unsigned pat = session_pattern(snap.ui, col);
            const int x = body_x + label_w + int(col) * (cell + 1), cy = y + 1;
            const auto& sketch = snap.sketches[t][pat];
            const bool plays = snap.playing && !track.off && snap.playing_patterns[t] % pattern_count == pat;
            const bool picked = track.pattern % pattern_count == pat;
            if (plays) {
                s.fill(x, cy, cell, cell);
                sign(s, x + 3, cy + 2, Sign::Play, false);
                continue;
            }
            if (sketch.notes || sketch.audio.frames) s.fill(x + 2, cy + 2, cell - 4, cell - 4);
            else if (track.used()) s.set(x + cell / 2, cy + cell / 2);
            if (picked && track.used()) s.frame(x, cy, cell, cell);
        }
    }
    const auto& t = snap.track();
    const std::string state = t.off ? "OFF" : snap.playing ? pattern_name(unsigned(snap.playing_patterns[snap.ui.track % track_count])) : "";
    detail(s, number(snap.ui.track % track_count + 1) + " " + track_name(snap, snap.ui.track), state.empty() ? pattern_name(unsigned(t.pattern)) : state);
}

// Loop Mode: the pattern's bars of sixteen steps, the one on the step buttons framed, each a strip of its notes.
void draw_loop(Screen& s, const Snapshot& snap) {
    const auto& p = snap.pattern;
    const unsigned span = bar_ticks16(p), bars = bars_of(p.length, span), shown = snap.ui.loop_bar % std::max(1u, bars);
    rail(s, "LOOP", number(int(bars)), "BARS");
    if (knob_view(s, snap, "LOOP")) return;
    title(s, "Clip " + pattern_name(snap.track().pattern), "BAR " + number(int(shown) + 1));
    // Up to sixteen bars, as the steps hold them: two rows of eight.
    const int bw = 12, bh = 10;
    for (unsigned b = 0; b < std::min(bars, 16u); ++b) {
        const int x = body_x + int(b % 8) * (bw + 1), y = 12 + int(b / 8) * (bh + 3);
        const bool on = b == shown;
        if (on) s.fill(x, y, bw, bh);
        else s.frame(x, y, bw, bh);
        unsigned notes = 0;
        for (const auto& e : p.events) notes += e.tick >= b * span && e.tick < (b + 1) * span;
        const int fill = std::min(bh - 4, int(notes));
        if (fill) s.fill(x + 2, y + bh - 2 - fill, bw - 4, fill, !on);
        if (snap.playing && unsigned(snap.position) / span == b) s.hline(x, y + bh + 1, bw);
    }
    step_row(s, snap, body_x + 2, 40, 96, 12, shown, -1);
    detail(s, "Bar " + number(int(shown) + 1) + " of " + number(int(bars)), "");
}

// A step held (a device's step button) on any page: its notes, then its cards: the locks it holds, or its TRIG.
void draw_held_step(Screen& s, const Snapshot& snap) {
    const auto& p = snap.pattern;
    const unsigned q = std::max(1u, p.q()), step = unsigned(snap.ui.held_step);
    rail(s, snap.ui.held_trig ? "TRIG" : "STEP", number(int(step % 16) + 1), "B" + number(int(step / 16) + 1));
    if (knob_view(s, snap, "STEP")) return;
    unsigned count = 0;
    const std::string notes = step_notes(snap, step * q, (step + 1) * q, count);
    title(s, notes.empty() ? "Empty step" : notes, count > 1 ? number(int(count)) + " NOTES" : "");
    step_row(s, snap, body_x + 2, 11, 96, 7, step / 16, int(step % 16));
    cells(s, body_x, 20, body_w, 34, knob_cells(snap));
    detail(s, track_name(snap, snap.ui.track), pattern_name(unsigned(snap.track().pattern)));
}

// Step Edit: the caret's bar as its steps, the caret framed, and the cards (what a pad writes, or the step's).
void draw_step_edit(Screen& s, const Snapshot& snap) {
    const auto& p = snap.pattern;
    const unsigned q = std::max(1u, p.q()), caret = edit_caret(snap.ui, p);
    rail(s, "STEP", number(int(caret % 16) + 1), "B" + number(int(caret / 16) + 1));
    if (knob_view(s, snap, "STEP")) return;
    unsigned count = 0;
    const std::string notes = step_notes(snap, caret * q, (caret + 1) * q, count);
    title(s, notes.empty() ? "Rest" : notes, snap.ui.step_pads() ? "STEPS" : "PLAY");
    step_row(s, snap, body_x + 2, 11, 96, 7, caret / 16, int(caret % 16));
    cells(s, body_x, 20, body_w, 34, knob_cells(snap));
    detail(s, track_name(snap, snap.ui.track), pattern_name(unsigned(snap.track().pattern)));
}

} // namespace melodee::move_screens
