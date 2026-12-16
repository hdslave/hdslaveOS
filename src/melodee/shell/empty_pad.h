// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#pragma once
#include "melodee/model/project.h"

// The kit's next pad without a sample after `after`, going round, -1 none.
// From the last pad: where Shift + pad on the browser and Audio Recall place;
// from the last of all (sampler_pads - 1), the first empty from A01: Record's
// Push. Context::next_empty_pad and the pad lights that show the target
// before it is filled (shell/pad_lights.cpp) both ask here.
namespace melodee {

inline int next_empty_pad(const Track& t, unsigned after) {
    for (unsigned k = 1; k <= sampler_pads; ++k) {
        const unsigned n = (after + k) % sampler_pads;
        if (!t.pads[n].used()) return int(n);
    }
    return -1;
}

// The track's next empty pattern after `from`, going round, -1 none: where VARY puts its variation (Context::vary)
// and what the VARY sheet's title names. `empty(n)`: pattern n holds nothing.
template <class Empty> int next_empty_pattern(unsigned from, Empty empty) {
    for (unsigned k = 1; k <= pattern_count; ++k) {
        const unsigned n = (from + k) % pattern_count;
        if (empty(n)) return int(n);
    }
    return -1;
}

} // namespace melodee
