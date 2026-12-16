// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#pragma once
#include "melodee/model/sampler.h"
#include <cmath>
#include <cstdlib>

// The TUNE page's tuner: the note a hit of a kit pad plays, from the found note and cents of its sample
// (SampleRef::root, SampleRef::cents) or of the part of it the pad plays (PadSound::note), with the pad's Pitch and Fine over them, and the Fine that puts it in tune
// (Shift + B1 TUNE).
namespace melodee {

constexpr int pad_fine_most = 90; // K2 FINE, the stock app's range

struct PadTuning {
    bool known = false;  // a note found, and its cents
    int pitch_class = 0; // 0 C .. 11 B
    int cents = 0;       // -50 .. 50 off it
};

// A file read onto its slot: the note found in it and its cents, together (a root without its cents is no note to the
// tuner). One not read yet (a long file's comes after it plays) keeps its cents unread, so both are taken then.
inline void keep_note(SampleRef& ref, int8_t root, int8_t cents) {
    ref.root = root;
    ref.cents = root == root_unread ? cents_unread : cents;
}

// The note and cents of what a pad plays: its part's once found (PadSound::note), else its sample's.
struct HeardNote { int8_t root, cents; };
inline HeardNote pad_note_of(const SampleRef& ref, const PadSound& pad) {
    if (pad.part(ref.frames) && pad.part_noted() && pad.note.root != root_unread) return {pad.note.root, pad.note.cents};
    return {ref.root, ref.cents};
}

inline PadTuning pad_tuning(const SampleRef& sample, const PadSound& pad) {
    PadTuning out;
    const HeardNote ref = pad_note_of(sample, pad);
    if (ref.root < 0 || ref.root > 11 || ref.cents == cents_unread) return out;
    const int total = ref.cents + pad.fine + 100 * pad.pitch; // cents over the found note
    const int near = int(std::lround(total / 100.0));
    out.known = true;
    out.pitch_class = ((ref.root + near) % 12 + 12) % 12;
    out.cents = total - 100 * near;
    return out;
}

// The Fine that puts the note a hit plays on 0 cents: the note nearest the one it plays now that Fine can reach.
inline int tuned_fine(int sample_cents, int fine) {
    const int over = sample_cents + fine; // cents over the found note before Pitch
    int best = fine, best_move = 1 << 20;
    for (int notes = -1; notes <= 1; ++notes) {
        const int want = 100 * notes - sample_cents;
        if (std::abs(want) > pad_fine_most) continue;
        const int move = std::abs(100 * notes - over);
        if (move < best_move) { best_move = move; best = want; }
    }
    return best;
}

} // namespace melodee
