// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#pragma once
#include "melodee/shell/ui_state.h"
#include "surface/controls.h"
#include <array>
#include <string>

// A device's options over the page (UiState::options; Ableton Move's Shift held in a browser and Shift + the wheel's
// push, melodee/move/): a short list of jobs the page has on its keys already. The wheel walks it, Push does the row
// (most close it; Pad FX's settings step on and stay), B1 closes it. MIDI thread, under the shell's lock.
//
//   Browser  STAR / UNSTAR (the file under the cursor), SAVE SAMPLE, SAVE BANK (the bank in view), SAVE KIT (the whole kit)
//   Punch    LATCH, the target (MASTER or TRACK), QUANTIZE, SNAP, TAIL
//   Slice    EXTRACT, SPLIT, MERGE, REMOVE ALL CUTS
//   Sample   CHOP, REVERSE, TRIM, NORMALIZE, SAVE
namespace melodee {

class Context;
struct Project;

constexpr unsigned options_most = 6;
struct OptionRows {
    std::array<std::string, options_most> names {};
    unsigned count = 0;
};
// The rows of the sheet open, as the screen names them (a setting's value after its name).
OptionRows option_rows(const Project& project, const UiState& ui);

void options_open(Context& c, UiState::Options which);
void options_wheel(Context& c, int delta);
void options_push(Context& c);
// B1 closes it; Play, Stop, Shift and Push leave it open (Push acts as it is let go); any other button closes it and
// does its own job (false).
bool options_button(Context& c, SurfaceButton b);

} // namespace melodee
