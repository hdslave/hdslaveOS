// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#pragma once

// The sixteen pads as they sit on the panel, four by four, pad 1 bottom left and pads 13-16 along the top: where
// every picture of the pads puts its cells (Pads, Keys and chords, Stage's COLOUR, a MIDI track's PADS, Step Edit's
// sounds, Flex Beat, Pad FX, the colour and name sheets, MENU, the Seq sheet, Patterns, Print, Sequences, Time
// Correct's grooves, the track grid). Each page draws its own cell; the grid says where it goes.
namespace melodee::ui {

struct PadCell { float x, y; }; // a cell's top-left corner
struct PadGrid {
    float x = 0, y = 0;         // the top-left cell's corner (pad 13's)
    float w = 0, h = 0;         // a cell
    float gap_x = 4, gap_y = 4; // between cells
    // Pad 0-15 (a bank's pad, a pattern pad, a track).
    constexpr PadCell at(unsigned pad) const { return {x + float(pad % 4) * (w + gap_x), y + float(3 - pad / 4) * (h + gap_y)}; }
};

} // namespace melodee::ui
