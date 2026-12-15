// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#pragma once
#include "melodee/shell/ui_state.h"
#include "surface/controls.h"
#include <string>

// Seq (docs/MELODEE.md, Sequencing): tap to open the SEQ hub (Sequences, Patterns, Roll, Motion: the one last
// open; inside it home, Sequences; on Step Edit back to the page under it, shell/page_stack.h), hold to steer,
// Shift + Seq for Step Edit. Held, on any page, the pads are the selected track's patterns, as on the Patterns page:
//   pad              launches that pattern on the selected track only (next bar; stopped, at once); an empty one
//                    starts as long as the one playing; each tap launches, the last tap wins (D7-A)
//   pad held + pads  a chain: the held pattern, then the ones tapped while it is held, in order
//   Shift + pad      launches that sequence: its pattern on every used track (shell/sequences.h); Shift + pads
//                    tapped while the first is held chain the sequences. With Shift held the pads and the
//                    sheet show the sequences. Settings > SEQ > Seq + pad: Sequences turns the two round (issue 50):
//                    pad a sequence, Shift + pad a pattern (shell/sequences.h pad_launches_sequence).
//   Shift + Erase    copies a pattern: the pattern, then where (shell/seq_layer.cpp pattern_copy_pad); on Patterns
//                    without Seq, pad held + pad copies too
//   Erase + pad      clears that pattern of the selected track (one undo)
//   Minus / Plus     the previous / next pattern
//   wheel            the tempo (Push: whole BPM or tenths)
//   K1-K3            length, Q and swing of the selected track's pattern (shell/bindings.cpp; Shift as on
//                    Patterns)
//   B1-B3            Sequences (Patterns with Sequences Off), Roll, Motion
//   Seq Record       a new take: the next empty pattern, armed (recording at once while playing; it starts on the
//                    next bar whatever Launch says)
//   Stop             the selected track off where a launch would start (Sequences on: in the sequence in hand); again,
//                    back on its pattern
// After seq_sheet_ms the screen shows the Sequence sheet (pages/seq_sheet.cpp); a release
// that quick with nothing touched is a tap. Shift + Seq: Step Edit. MIDI thread.
namespace melodee {

class Context;
constexpr uint32_t seq_sheet_ms = 300;

void seq_press(Context& c, bool pressed);
// A pad while Seq is held, or the release of a pad pressed then: the layer's. False when not.
bool seq_pad(Context& c, unsigned pad, bool down);
// A button while Seq is held (B1-B3, Minus / Plus, Seq Record, Push): the layer's. False when not.
bool seq_button(Context& c, SurfaceButton button);
// The wheel while Seq is held: the tempo. False when not held.
bool seq_wheel(Context& c, int delta);
// Minus / Plus with Seq held (and on Time Correct): the selected track's previous / next pattern, launched as a pad
// launches it; at the first or last, a notice.
void seq_step_pattern(Context& c, int way);
// A pad while a pattern copy (Shift + Erase with Seq held) waits: the pattern to copy, then where.
bool pattern_copy_pad(Context& c, unsigned pad);

// Seq + Stop's notice (N9-A): "T1 off", "T1 on", with Sequences on or Off (the sequence in hand is the one on screen).
inline std::string track_off_notice(unsigned track, bool off) {
    return "T" + std::to_string(track + 1) + (off ? " off" : " on");
}

// Whether the screen shows the Sequence sheet now.
inline bool seq_sheet_shown(const UiState& ui, uint32_t now) {
    return ui.seq_held && !ui.seq_left && now - ui.seq_down >= seq_sheet_ms && !ui.name.open() && !ui.exit_open;
}
// Whether the pads are the selected track's patterns now (and light as such).
inline bool patterns_on_pads(const UiState& ui) { return ui.seq_held || ui.copying == UiState::Copying::Patterns; }

} // namespace melodee
