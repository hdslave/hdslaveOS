// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
// Chop's TO PADS: where the slices go. They fill the empty pads from pad 1 of the bank picked on the sheet (PAD
// BANK steps it while the sheet is open), the filled pads skipped, up to H16; the sheet opens on the bank of the
// kit's first empty pad, as before there was a pick (Context::chop_to_pads, pages/chop_page.cpp).
// B3 TO PADS (D10-C): a tap lays them at once as it is let go, from that same bank, the way picked last on the sheet
// (Settings slice_play and slice_pattern); held to_pads_hold_ms, the sheet opens to change it (Shift + B3 is Merge).
#pragma once
#include "melodee/model/sampler.h"
#include <cstdint>

namespace melodee {

constexpr uint32_t to_pads_hold_ms = 400;

struct ToPadsHold {
    bool down = false, fired = false;
    uint32_t at = 0; // ms: when B3 went down
};
inline void to_pads_press(ToPadsHold& h, uint32_t now) { h = ToPadsHold {true, false, now}; }
// Each pass while B3 is down: true once, when it has been held long enough (the sheet opens).
inline bool to_pads_tick(ToPadsHold& h, uint32_t now) {
    if (!h.down || h.fired || now - h.at < to_pads_hold_ms) return false;
    h.fired = true;
    return true;
}
// B3 let go: true when it was a tap (the slices laid).
inline bool to_pads_release(ToPadsHold& h) {
    const bool tap = h.down && !h.fired;
    h = ToPadsHold {};
    return tap;
}

// The first empty pad at or after `bank`'s pad 1; `sampler_pads` when there is none.
template <class Pads> inline unsigned slices_first_pad(const Pads& pads, unsigned bank) {
    unsigned pad = (bank % sampler_banks) * (sampler_pads / sampler_banks);
    while (pad < sampler_pads && pad < pads.size() && pads[pad].used()) ++pad;
    return pad < sampler_pads && pad < pads.size() ? pad : sampler_pads;
}

// The bank TO PADS' sheet opens on: the kit's first empty pad's (A when every pad is filled).
template <class Pads> inline uint8_t slices_start_bank(const Pads& pads) {
    const unsigned pad = slices_first_pad(pads, 0);
    return uint8_t(pad < sampler_pads ? pad / (sampler_pads / sampler_banks) : 0);
}

} // namespace melodee
