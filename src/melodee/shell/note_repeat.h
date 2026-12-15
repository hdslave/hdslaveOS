// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#pragma once
#include "melodee/shell/app_profile.h"
#include "melodee/shell/ui_state.h"

// Note Repeat, as on the MPC (MELODEE_PARITY.md, phase 1c): it stays on the
// page. A tap latches it, a hold lasts while held. While it is held (latched: on the note pages, repeat_keys()),
// B1-B3 pick its rate, 1/8, 1/16, 1/32, and with Shift held their triplets; the repeats swing with the project. Every pad held repeats,
// together (engine/note_repeat.h); the arp is apart (Stage's ARP). MIDI thread.
namespace melodee {

class Context;

constexpr uint32_t repeat_hold_ms = 400;   // longer than this, Note Repeat was held, not tapped

void repeat_button(Context& c, bool pressed);
// The pages where a latched Note Repeat keeps B1-B3 for its rate: those whose pads write notes, Roll and Step Edit
// with its pads on PLAY. Elsewhere B1-B3 stay the page's (BACK on a list page, a hub's row, Stage's sections, whose
// ARP has the rate on K2). Keys and Pads show only while SAMPLE is held, which takes B1-B3 first (sample_key).
inline bool repeat_latched_page(const UiState& ui) {
    return ui.page == PageId::Roll || (ui.page == PageId::StepEdit && !ui.step_pads());
}
// Whether B1-B3 pick the rate here: repeat on, not on Song or the Looper, whose own keys stay (the Looper's pads are
// the loop grid, which repeats nothing); while NOTE REPEAT is held, or latched on repeat_latched_page(). The stock
// app: whenever it is on.
inline bool repeat_keys(const Project& project, const UiState& ui) {
    if (stock_sequencer() && (ui.page == PageId::Scenes || ui.page == PageId::StepEdit || ui.page == PageId::TimeCorrect)) return false; // the stock app: those pages' own keys
    if (!project.tracks[ui.track % track_count].repeat || ui.page == PageId::Song || ui.page == PageId::Looper) return false;
    return stock_controls() || ui.repeat_held || repeat_latched_page(ui);
}
// The arp rate (engine/arp.h) B1-B3 pick: 1/8, 1/16, 1/32; with Shift, 1/8T, 1/16T, 1/32T. The lit key again
// steps on (roadmap P1): B1 to 1/4, B3 to 1/64 (and their triplets), and back; B2 stays.
inline unsigned repeat_rate(int key, bool shift) { return 2 + 2 * (unsigned(key) % 3) + (shift ? 1 : 0); }
inline unsigned repeat_other(int key, bool shift) {
    unsigned k = unsigned(key) % 3;
    return k == 0 ? 0u + (shift ? 1 : 0) : k == 2 ? 8u + (shift ? 1 : 0) : repeat_rate(key, shift);
}
// The rate a press of B1-B3 gives while `current` plays, and what that key shows.
inline unsigned repeat_next(unsigned current, int key, bool shift) {
    if (stock_controls()) return repeat_rate(key, shift); // the stock app: 1/8, 1/16, 1/32 (Shift: triplets), no other
    unsigned a = repeat_rate(key, shift), b = repeat_other(key, shift);
    return current == a && b != a ? b : a;
}
inline unsigned repeat_shown(unsigned current, int key, bool shift) {
    return current == repeat_other(key, shift) ? current : repeat_rate(key, shift);
}
// B1-B3 while repeat_keys(): sets the rate; false when the page's own keys should answer.
bool repeat_soft(Context& c, int key);

} // namespace melodee
