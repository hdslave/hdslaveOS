// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#pragma once
#include "melodee/model/pattern.h"
#include "melodee/model/project.h"
#include "melodee/shell/ui_state.h"
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

// Roll (pages/roll_page.cpp), read from the pattern's events. The cursor is
// a tick (UiState::roll_at: a quarter of Q, or where a note starts) inside a
// step of Q (UiState::step_cursor, shared with Steps and Step Edit) and a
// pitch (UiState::roll_key); the event starting on that tick on that key is
// in focus. The view scrolls with the cursor a step at a time, never by the
// page, and its rows reach from the lowest note to the highest (roll_fit).
// The functions here are pure (tests/melodee.cpp); the ones that write the
// pattern take the Context.
namespace melodee {

class Context;

constexpr unsigned roll_columns = 16, roll_rows = 12;
constexpr unsigned roll_rows_max = 31; // the rows' floor: 126 px of rows at 4 px each
constexpr unsigned roll_quarters = 4;  // the wheel's stops in a step of Q

// Roll's zoom (Shift + K3), per track in UiState::roll_span: the ticks across the view. 0 is 16 steps of Q, as
// before the zoom; roll_all the whole pattern.
constexpr uint32_t roll_all = UINT32_MAX;
// The widths Shift + K3 stops at: 1 and 2 beats, 1, 2, 4 and 8 bars, each at least a step of Q and shorter than
// the pattern, then roll_all.
std::vector<uint32_t> roll_zoom_stops(const Pattern& pattern, unsigned bar_ticks, unsigned beat_ticks);
// The stop nearest the view's width now (by ratio; 16 steps of Q until a zoom is set).
unsigned roll_zoom_stop(const Pattern& pattern, const UiState& ui, unsigned bar_ticks, unsigned beat_ticks);
// The steps of Q across the view: 16 until a zoom is set, the whole pattern at roll_all, else the zoom's width
// (a step at least, the pattern at most).
unsigned roll_view_steps(const Pattern& pattern, const UiState& ui);
// A stop as the ZOOM card shows it: "1" "beat", "4" "bars", "ALL" "8 bars" (the pattern's bars, when whole).
struct RollZoomName { std::string value, unit; };
RollZoomName roll_zoom_name(const Pattern& pattern, uint32_t width, unsigned bar_ticks, unsigned beat_ticks);
// The steps kept in view beside the cursor: an eighth of the view (2 at 16 across).
inline unsigned roll_view_margin(unsigned steps) { return steps / 8; }

// 16 Levels on a kit track: one pad plays on all sixteen, each at a pitch of its own (Seq Record keeps them as that
// pad's key with the semitones in Event::pitch). Roll then has a row for each pitch, as a synth's roll, and shows
// only that pad's notes. `lane`: the pad's key, -1 for a roll of keys (a synth) or of pads (a kit).
inline int roll_lane(const Track& t) {
    return t.engine == EngineKind::Sampler && t.levels ? int(sampler_first_note + t.levels_pad % sampler_pads) : -1;
}
// The row a note sits on: its key, or with a lane its pitch over C4 (60, an instrument's root); -1 off the roll.
inline int roll_row(const Event& e, int lane) {
    if (lane < 0) return e.key;
    return int(e.key) == lane ? std::clamp(60 + int(e.pitch), 0, 127) : -1;
}

// The cursor's step, inside the pattern.
unsigned roll_cursor(const Pattern& pattern, const UiState& ui);
// The cursor's tick: UiState::roll_at while it lies in the cursor's step; else (the step set by another page) where
// the step's first note on roll_key starts, or the step's start.
uint32_t roll_tick(const Pattern& pattern, const UiState& ui, int lane = -1);
// The cursor onto `tick` (inside the pattern): its step and roll_at.
void roll_put_tick(const Pattern& pattern, UiState& ui, uint32_t tick);
// The wheel's next stop after `tick` going on (`way` > 0) or before it going back: the nearer of the next quarter of
// Q and the next tick a note starts on; -1 past the pattern's ends.
int64_t roll_stop(const Pattern& pattern, uint32_t tick, int way, int lane = -1);
// The rows in view: from the lowest note (or the cursor's key) to the highest, a row spare above and below;
// roll_rows at least, roll_rows_max at most (then the view scrolls with the cursor, UiState::roll_top).
struct RollFit {
    unsigned rows = roll_rows;
    int low = 0, high = 0; // the lowest and highest row of the notes and the cursor's key
    bool all = true;       // every note in view
};
RollFit roll_fit(const Pattern& pattern, const UiState& ui, int lane = -1);
// The first step in view, inside the pattern.
unsigned roll_first(const Pattern& pattern, const UiState& ui);
// The note in focus: its index in pattern.events, or -1 when none starts on the cursor's tick on roll_key.
int roll_focus(const Pattern& pattern, const UiState& ui, int lane = -1);
// The view onto the cursor: its step roll_view_margin steps from either edge; the rows roll_fit's, centred on the notes
// when they all fit, else the cursor's key a row from the top or bottom.
void roll_follow(const Pattern& pattern, UiState& ui, int lane = -1);
// Step Edit's selection (step_event) onto the note in focus, so its card, fader and erase functions act on it.
void roll_select(const Pattern& pattern, UiState& ui, int lane = -1);
// Roll opening on a pattern whose notes all lie outside the rows in view (a bass line in octave 2 under a cursor left
// on C4): the cursor's pitch goes to the note nearest its step in time, so the page opens on the notes. Left as it
// was when one is in view, or the pattern is empty.
void roll_open(const Pattern& pattern, UiState& ui, int lane = -1);
// The wheel, `way` detents: each to the next note of the chord on the cursor's tick (up going on, down going back),
// past the last to the next stop (roll_stop: a quarter of Q, or a note's start between), onto its lowest note going on
// and its highest going back; a stop without notes keeps the pitch. Stops at the pattern's ends. `gain` (the wheel
// turned fast, wheel_gain): a detent goes on over up to that many stops without notes, halting on the first with one.
void roll_step(const Pattern& pattern, UiState& ui, int way, int lane = -1, unsigned gain = 1);
// The selection (UiState::roll_marks). Marks count while they are of this track's pattern `pattern`.
inline bool roll_selection(const UiState& ui, unsigned pattern) {
    return ui.roll_marked && ui.roll_mark_track == ui.track && ui.roll_mark_pattern == pattern;
}
// Shift let go after marking: the marks act (the wheel moves them, and so on).
inline bool roll_selected(const UiState& ui, unsigned pattern) { return roll_selection(ui, pattern) && !ui.roll_marking; }
inline void roll_unmark(UiState& ui) { ui.roll_marked = 0; ui.roll_marking = false; }
// Event `n` is marked.
bool roll_is_marked(const Pattern& pattern, const UiState& ui, size_t n);
// The marked notes still in the pattern: their indexes in pattern.events, in order.
std::vector<size_t> roll_marked_events(const Pattern& pattern, const UiState& ui);
// Shift + wheel: `way` detents of the wheel's walk, the note in focus marked before the first and at each one, for
// track `track`'s pattern `pattern` (marks of another pattern are dropped first).
void roll_mark_walk(const Pattern& pattern, UiState& ui, int way, unsigned pattern_index, int lane = -1, unsigned gain = 1);
// The marked notes `way` steps of Q later (earlier), hopping over notes of the same row in their way; false when one
// would leave the pattern. The cursor goes with them.
bool roll_marks_move(Pattern& pattern, UiState& ui, int way);
// The marked notes `way` rows up (down), hopping over notes in their way; false when one would leave the rows
// (0..max_key, or with a lane -48..48 semitones). The cursor's pitch goes with them.
bool roll_marks_pitch(Pattern& pattern, UiState& ui, int way, int lane, int max_key, int hop = 1); // hop 12: by octaves
// Shift + K1 NUDGE with notes marked: the marked notes `ticks` later (earlier), all or none; false when one would
// leave the pattern or land on a note of its key and pitch. The cursor goes with them.
bool roll_marks_shift(Pattern& pattern, UiState& ui, int64_t ticks);
// The marked note NUDGE reads: the note in focus when it is marked, else the first marked; -1 with none marked.
int roll_marks_lead(const Pattern& pattern, const UiState& ui, int lane = -1);
// Pads held, then Shift (issue 110): the notes of `keys` (the held pads' keys) in track `ui.track`'s pattern
// `pattern_index` marked, added to the marks there; when they are all marked already, unmarked. `slice` (n + 1, 0
// none) with one key: that chopped slice's notes first, then (all of them marked) every note of the key, then none.
// Marks of another pattern are dropped first; at most roll_marks_max stay.
struct RollPadMarks {
    unsigned notes = 0; // the notes acted on
    bool on = false;    // marked (else unmarked)
    bool slice = false; // a slice's notes only
    bool full = false;  // some not marked: roll_marks_max reached
};
// SELECT's Push: the note in focus marked, or unmarked when it is; 1 marked, -1 unmarked, 0 none there (or
// roll_marks_max reached). Marks of another pattern are dropped first.
int roll_toggle_mark(const Pattern& pattern, UiState& ui, unsigned pattern_index, int lane = -1);
// A Shift tap on Roll at `now` (ms): in SELECT it leaves SELECT (the marks stay); a second tap within
// roll_double_tap_ms turns SELECT on with the marks the first tap cleared; else it clears the marks.
constexpr uint32_t roll_double_tap_ms = 400;
enum class RollShiftTap { None, Cleared, SelectOn, SelectOff };
RollShiftTap roll_shift_tap(UiState& ui, unsigned pattern_index, uint32_t now);
RollPadMarks roll_mark_keys(const Pattern& pattern, UiState& ui, unsigned pattern_index, const std::vector<int>& keys, unsigned slice = 0);
// The marked notes out of the pattern, in order; and the marks onto a list of notes (their new place).
std::vector<Event> roll_take_marked(Pattern& pattern, const UiState& ui);
void roll_remark(UiState& ui, const std::vector<Event>& events);
// The marked notes out of the pattern; how many went. The marks are cleared.
unsigned roll_marks_erase(Pattern& pattern, UiState& ui);
// Mute on the marked notes: all muted when any played, else all played again; true when they are muted now.
bool roll_marks_mute(Pattern& pattern, const UiState& ui);
// Note Repeat on the marked notes: their ratchet the next of 1, 2, 3, 4, 6, 8 after the first's; the hits set.
unsigned roll_marks_ratchet(Pattern& pattern, const UiState& ui);
// K2 on the marked notes: their lowest and highest velocity; false with none marked.
bool roll_marks_span(const Pattern& pattern, const UiState& ui, int& low, int& high);
// K2 on the marked notes: every velocity moved by as much, the lowest to `low` (60, 85, 100 to 70: 70, 95, 110).
// `low` is held to 1 .. 127 - (high - low), so no note stops at 1 or 127 and the spacing stays. True when one changed.
bool roll_marks_velocity(Pattern& pattern, const UiState& ui, int low);

// Minus / Plus: to the next note up (or down) starting on the cursor's tick; past the last, a semitone.
void roll_pitch(const Pattern& pattern, UiState& ui, int way, int lane = -1);
// Where a tick sits as the MPC counts it: bar.beat.step of Q within the beat ("2.2.3"), 1-based.
std::string roll_position(uint32_t tick, unsigned bar_ticks, unsigned beat_ticks, unsigned q);

// A pad or a MIDI key played on Roll, heard already: with Seq Record armed (UiState::rec_armed) it writes (roll_write);
// else, stopped or playing, only the cursor goes to its row, onto the note there if one starts on the cursor's tick.
// The first on an empty place since Roll opened says "Arm to write".
void roll_play(Context& c, int key, uint8_t velocity, int pitch = 0, int cutoff = -1);
// The write itself: `key` at the cursor's tick, NEW NOTE long, or the note there focused if it is already written. With 16 Levels on a
// kit (roll_lane), the levels pad's key at `pitch` semitones, with the level's cutoff (-1 the pad's own).
void roll_write(Context& c, int key, uint8_t velocity, int pitch = 0, int cutoff = -1);
// Erase tapped alone, Delete on the sheet: the marked notes go, else the note in focus (one undo); false when none.
bool roll_erase(Context& c);
// The sheet: accent, slide or tie on the note in focus, on or off.
void roll_flag(Context& c, uint8_t flag);
// The selection's jobs with the Context: the wheel (moves; Shift: pitch, or marks while marking), Shift let go (marking
// ends; a tap clears the marks), Mute and Note Repeat pressed (false when there is no selection: their own job).
bool roll_selection_wheel(Context& c, int way);
// The wheel's pace on Roll (wheel_gain): 1 turned slowly, up to 64 turned fast.
unsigned roll_wheel_gain(Context& c, int way);
void roll_shift_up(Context& c);
// Shift pressed with pads held on Roll (issue 110): their notes marked (or unmarked; a chopped pad: the slice in focus
// first, roll_mark_keys), and a note the held pad's press just wrote taken back out. False when it is not that.
bool roll_shift_down(Context& c);
// SELECT's Push: the note in focus marked or unmarked; false when SELECT is off (Push's own job).
bool roll_pick(Context& c);
bool roll_selection_mute(Context& c);
bool roll_selection_repeat(Context& c);
// Settings > SEQ > Note preview: the marked notes in the cursor's step heard once (none there: the first marked);
// `settle`: once the wheel rests.
void roll_hear_marks(Context& c, bool settle);

} // namespace melodee
