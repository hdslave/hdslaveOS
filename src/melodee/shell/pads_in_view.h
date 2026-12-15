// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#pragma once
#include "melodee/model/sampler.h"
#include "melodee/model/scales.h"
#include "melodee/shell/ui_state.h"
#include <array>

// The pads in view moved (UiState::pad_shift, UiState::kit_rows; Ableton Move's Shift + Plus / Minus,
// melodee/move/): what a pad plays once they are. Pure, for the shell and the Move layer.
namespace melodee {

// The kit pad (0-127) pad `pad` (0-31) plays: the bank's first pad, `kit_rows` rows of four on, then up; past the
// last bank, round to the first.
inline unsigned view_kit_pad(const Track& track, const UiState& ui, unsigned pad) {
    return (track.bank % sampler_banks * 16 + ui.kit_rows % 4 * 4 + pad) % (sampler_banks * 16);
}

// The key pad `pad` plays on a note track, the pads `shift` notes of the key on: Chromatic by semitones, Scale and
// Chords by the scale's notes (the root lit where it falls); the other layouts as they are.
inline PadNote shifted_pad_note(const Project& project, const Track& track, unsigned pad, int shift) {
    if (!shift) return pad_note(project, track, pad);
    const int base = 12 * (track.octave + 1) + project.root + track.transpose;
    const int at = int(pad) + shift;
    switch (track.layout) {
    case PadLayout::Chromatic: return {base + at, (at % 12 + 12) % 12 == 0};
    case PadLayout::Scale: case PadLayout::Chords: {
        std::array<uint8_t, 12> degrees {};
        const int count = int(scale_degrees(project.scale, degrees));
        if (count <= 0) return pad_note(project, track, pad);
        const int octave = at >= 0 ? at / count : -((-at + count - 1) / count), degree = at - octave * count;
        return {base + 12 * octave + degrees[size_t(degree)], degree == 0};
    }
    default: return pad_note(project, track, pad);
    }
}

} // namespace melodee
