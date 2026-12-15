// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
// What Roll writes (shell/roll.h). A pad's note is one undo from press to
// release (Context::open_hold); erasing keeps its own (Step Edit's
// erase_event); the sheet's flags are a press on the page (PageEdit).
#include "melodee/shell/roll.h"
#include "melodee/shell/note_jobs.h"
#include "melodee/shell/context.h"
#include "melodee/shell/step_edit.h"
#include "melodee/shell/undo_scope.h"
#include "melodee/shell/zoom_view.h"
#include <algorithm>
#include <string>

namespace melodee {

namespace {
WheelPace pace; // MIDI thread: how fast Roll's wheel turns
} // namespace

unsigned roll_wheel_gain(Context& c, int way) { return way ? wheel_gain(pace, c.now, way) : 1; }

namespace {
// The cursor onto the row of `key` at `pitch`, as `e` has them; false when it has no row.
bool to_row(Context& c, int key, int pitch, Event& e) {
    if (key < 0 || key > int(sampler_last_key)) return false; // a kit's keys run past 127
    e.key = uint8_t(key);
    e.pitch = int8_t(std::clamp(pitch, -48, 48));
    const int row = roll_row(e, roll_lane(c.track()));
    if (row < 0 || row > 255) return false;
    c.ui.roll_key = uint8_t(row);
    return true;
}
} // namespace

void roll_play(Context& c, int key, uint8_t velocity, int pitch, int cutoff) {
    auto& ui = c.ui;
    if (ui.rec_armed) { roll_write(c, key, velocity, pitch, cutoff); return; }
    Event e;
    if (!to_row(c, key, pitch, e)) return;
    const auto& pattern = c.pattern();
    const int lane = roll_lane(c.track());
    roll_follow(pattern, ui, lane);
    roll_select(pattern, ui, lane);
    if (ui.roll_arm_told || roll_focus(pattern, ui, lane) >= 0) return; // on a note: picked
    ui.roll_arm_told = true;
    c.notice(ui::Icon::Rec, "Arm to write");
}

void roll_write(Context& c, int key, uint8_t velocity, int pitch, int cutoff) {
    auto& ui = c.ui;
    auto& pattern = c.pattern();
    const int lane = roll_lane(c.track());
    Event e;
    if (!to_row(c, key, pitch, e)) return;
    if (roll_focus(pattern, ui, lane) < 0) { // not there yet: written on the cursor's tick
        e.tick = roll_tick(pattern, ui, lane);
        roll_put_tick(pattern, ui, e.tick);
        uint32_t length = ui.roll_new ? ui.roll_new : pattern.q();
        e.length = note_ticks(std::min(length, pattern.length - e.tick));
        e.velocity = uint8_t(std::clamp<int>(velocity, 1, 127));
        if (cutoff >= 0 && c.track().engine == EngineKind::Sampler) e.cutoff = uint8_t(std::min(cutoff, 100) + 1); // as Seq Record keeps it
        if (!pattern.add(e)) { c.notice(ui::Icon::Pattern, "Clip full"); return; }
        c.sync_pattern(ui.track, c.track().pattern);
    }
    roll_follow(pattern, ui, lane);
    roll_select(pattern, ui, lane);
}

bool roll_erase(Context& c) {
    const int lane = roll_lane(c.track());
    if (roll_selected(c.ui, c.track().pattern)) { // the marked notes, one undo
        unsigned gone = 0;
        c.edit_pattern(c.ui.track, c.track().pattern, "Erase notes", [&] {
            gone = roll_marks_erase(c.pattern(), c.ui);
            c.sync_pattern(c.ui.track, c.track().pattern);
        });
        roll_select(c.pattern(), c.ui, lane);
        c.notice(ui::Icon::Trash, std::to_string(gone) + (gone == 1 ? " note" : " notes"));
        return true;
    }
    roll_select(c.pattern(), c.ui, lane);
    if (roll_focus(c.pattern(), c.ui, lane) < 0) return false;
    erase_event(c); // one undo, or part of a take; it says what went
    roll_select(c.pattern(), c.ui, lane);
    return true;
}

void roll_flag(Context& c, uint8_t flag) {
    auto& pattern = c.pattern();
    int at = roll_focus(pattern, c.ui, roll_lane(c.track()));
    if (at < 0) return;
    pattern.events[size_t(at)].flags ^= flag;
    c.sync_pattern(c.ui.track, c.track().pattern);
}

namespace {
constexpr uint32_t marks_gesture = 0x5E1EC700u; // the wheel's moves of the marks: one undo until another control

bool selected(Context& c) { return c.ui.page == PageId::Roll && roll_selected(c.ui, c.track().pattern); }
} // namespace

bool roll_selection_wheel(Context& c, int way) {
    auto& ui = c.ui;
    const int lane = roll_lane(c.track());
    if (selected(c) && ui.erase) return roll_marks_quantize(c, way); // Erase + wheel: toward the grid
    // Copied (Shift + Erase): the wheel walks the cursor to where Push pastes, and the marked notes stay (issue 137).
    if (selected(c) && ui.copying == UiState::Copying::Notes && !ui.shift) return false;
    if (selected(c) && !ui.roll_select) { // SELECT: the encoder walks, the marks stay
        if (ui.shift) ui.shift_used = true;
        c.touch_scope(pattern_scope(c.project, ui), marks_gesture | (ui.shift ? 1u : 0u));
        const int max_key = c.track().engine == EngineKind::Sampler ? int(sampler_last_key) : 127;
        bool moved = ui.shift ? roll_marks_pitch(c.pattern(), ui, way, lane, max_key) : roll_marks_move(c.pattern(), ui, way);
        if (!moved) { c.notice(ui::Icon::Ban, ui.shift ? "Out of range" : "At clip edge"); return true; } // no room to move them
        c.sync_pattern(ui.track, c.track().pattern);
        roll_select(c.pattern(), ui, lane);
        if (ui.shift) roll_hear_marks(c, true); // at their new pitch, once the wheel rests
        return true;
    }
    if (!ui.shift) return false;
    ui.shift_used = true;
    roll_mark_walk(c.pattern(), ui, way, c.track().pattern, lane, roll_wheel_gain(c, way));
    return true;
}

void roll_shift_up(Context& c) {
    auto& ui = c.ui;
    if (ui.roll_marking) { // the marking done: the marks act now
        ui.roll_marking = false;
        unsigned n = unsigned(roll_marked_events(c.pattern(), ui).size());
        if (!n) roll_unmark(ui);
        else c.notice(ui::Icon::Note, std::to_string(n) + (n == 1 ? " note selected" : " notes selected"));
        return;
    }
    if (ui.shift_used) return;
    switch (roll_shift_tap(ui, c.track().pattern, c.now)) { // a Shift tap; two: SELECT
    case RollShiftTap::Cleared: c.notice(ui::Icon::Note, "Selection off"); break;
    case RollShiftTap::SelectOn: c.notice(ui::Icon::Note, "Push marks notes"); break;
    case RollShiftTap::SelectOff: {
        unsigned n = selected(c) ? unsigned(roll_marked_events(c.pattern(), ui).size()) : 0;
        c.notice(ui::Icon::Note, n ? std::to_string(n) + (n == 1 ? " note selected" : " notes selected") : std::string("Select off"));
        break;
    }
    case RollShiftTap::None: break;
    }
}

bool roll_pick(Context& c) {
    auto& ui = c.ui;
    if (ui.page != PageId::Roll || !ui.roll_select) return false;
    const int lane = roll_lane(c.track());
    int done = roll_toggle_mark(c.pattern(), ui, c.track().pattern, lane);
    if (!done) { c.notice(ui::Icon::Ban, roll_focus(c.pattern(), ui, lane) < 0 ? "No note here" : "128 notes max"); return true; }
    unsigned n = unsigned(roll_marked_events(c.pattern(), ui).size());
    c.notice(ui::Icon::Note, std::string(done > 0 ? "Marked" : "Unmarked") + ": " + std::to_string(n) + " SEL");
    return true;
}

bool roll_shift_down(Context& c) {
    auto& ui = c.ui;
    if (ui.page != PageId::Roll || !(ui.held_pads & 0xffffu) || !c.track().used()) return false;
    if (ui.sheet_open || ui.erase || ui.pad_bank || ui.mute || ui.seq_held || ui.ask != UiState::Ask::None || ui.copying != UiState::Copying::Off) return false;
    const auto& t = c.track();
    if (roll_lane(t) >= 0) return false; // 16 Levels on a kit: the pads are pitches of one pad
    auto& p = c.pattern();
    if (ui.roll_pad_wrote >= 0 && (ui.held_pads >> ui.roll_pad_wrote & 1)) { // the press was to choose, not to write
        for (size_t n = p.lower(ui.roll_wrote.tick); n < p.events.size() && p.events[n].tick == ui.roll_wrote.tick; ++n)
            if (p.events[n].key == ui.roll_wrote.key && p.events[n].pitch == ui.roll_wrote.pitch) { p.events.erase(p.events.begin() + long(n)); break; }
        c.sync_pattern(ui.track, t.pattern);
    }
    ui.roll_pad_wrote = -1;
    std::vector<int> keys;
    for (unsigned pad = 0; pad < 16; ++pad)
        if (ui.held_pads >> pad & 1) { int key = pad_key(c.project, t, pad); if (key >= 0) keys.push_back(key); }
    if (keys.empty()) return false;
    ui.shift_used = true; // its release keeps the marks
    ui.held_note = -1;    // the cards act on the marks, not a lock
    unsigned slice = 0;
    if (int at = roll_focus(p, ui); keys.size() == 1 && at >= 0 && p.events[size_t(at)].key == keys[0]) slice = p.events[size_t(at)].slice;
    auto r = roll_mark_keys(p, ui, t.pattern, keys, slice);
    if (!r.notes) { c.notice(ui::Icon::Ban, keys.size() == 1 ? key_label(t, keys[0]) + ": no notes" : std::string("No notes")); return true; }
    std::string what = keys.size() == 1 ? key_label(t, keys[0]) : std::to_string(keys.size()) + " pads";
    if (r.slice) what += slice == slice_random ? std::string(" random slice") : " slice " + std::to_string(slice);
    const std::string count = std::to_string(r.notes) + (r.notes == 1 ? " note" : " notes");
    if (r.on) c.notice(ui::Icon::Note, what + ": " + (r.full ? std::string("128 max") : count));
    else c.notice(ui::Icon::Note, what + ": off");
    roll_select(p, ui, -1);
    return true;
}

void roll_hear_marks(Context& c, bool settle) {
    const auto& p = c.pattern();
    const uint32_t q = p.q(), from = roll_cursor(p, c.ui) * q;
    std::vector<Event> here, all;
    for (auto n : roll_marked_events(p, c.ui)) {
        const auto& e = p.events[n];
        all.push_back(e);
        if (e.tick >= from && e.tick < from + q) here.push_back(e);
    }
    c.preview_notes(here.empty() ? all : here, settle);
}

bool roll_selection_mute(Context& c) {
    if (!selected(c)) return false;
    if (c.ui.shift) c.ui.shift_used = true;
    bool muted = false;
    c.edit_pattern(c.ui.track, c.track().pattern, "Mute notes", [&] {
        muted = roll_marks_mute(c.pattern(), c.ui);
        c.sync_pattern(c.ui.track, c.track().pattern);
    });
    if (muted) c.notice(ui::Icon::SpeakerOff, "Notes muted");
    else c.notice(ui::Icon::Speaker, "Notes unmuted");
    return true;
}

bool roll_selection_repeat(Context& c) {
    if (!selected(c)) return false;
    if (c.ui.shift) c.ui.shift_used = true;
    unsigned hits = 0;
    c.edit_pattern(c.ui.track, c.track().pattern, "Ratchet notes", [&] {
        hits = roll_marks_ratchet(c.pattern(), c.ui);
        c.sync_pattern(c.ui.track, c.track().pattern);
    });
    c.notice(ui::Icon::Note, hits > 1 ? "Ratchet x" + std::to_string(hits) : std::string("Ratchet off"));
    return true;
}

} // namespace melodee
