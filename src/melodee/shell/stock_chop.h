// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#pragma once
#include "melodee/model/chop_slices.h"
#include <algorithm>
#include <cstdint>

// The stock app's Chop (app_profile stock_sample_mode; sample-purist reference/session-1/FINDINGS.md, "Chop, Normalize
// and Flatten"): K3's five types as Melodee's type and amount, Regions cut as the stock app cuts them, and Manual's most
// slices.
namespace melodee {

// K3's types in the stock app's order: Threshold, Regions 4, Regions 8, Regions 16, Manual.
constexpr unsigned stock_chop_types = 5;

// The type Melodee's type and Regions count show as: Beats and Auto (not the stock app's) as Threshold, a count of
// Regions as the nearest of 4, 8 and 16.
inline unsigned stock_chop_type(ChopMode mode, int regions) {
    if (mode == ChopMode::Manual) return 4;
    if (mode == ChopMode::Regions) return regions <= 5 ? 1 : regions <= 11 ? 2 : 3;
    return 0;
}
inline ChopMode stock_chop_mode(unsigned type) {
    return type == 0 ? ChopMode::Threshold : type >= 4 ? ChopMode::Manual : ChopMode::Regions;
}
inline int stock_chop_regions(unsigned type) { return type == 1 ? 4 : type == 2 ? 8 : 16; } // a Regions type's count
inline const char* stock_chop_name(unsigned type) {
    static const char* const names[] {"Threshold", "Regions 4", "Regions 8", "Regions 16", "Manual"};
    return names[std::min(type, stock_chop_types - 1)];
}

// Manual's most slices in the stock app (Akai's guide: "up to 16 slices per sample").
constexpr unsigned stock_manual_slices = manual_slices;

// Regions as the stock app cuts [from, to) (to 0: the sample's end, `frames` long): slice k starts k steps in, a step
// the region's last frame over the count, rounded down (176400 frames in 8: 22049 apart); the last runs to the end.
inline Slices stock_regions(uint32_t from, uint32_t to, uint32_t frames, unsigned count) {
    Slices s;
    if (!frames) return s;
    to = to && to <= frames ? to : frames;
    from = std::min(from, to > min_slice ? to - min_slice : 0);
    s.whole(from, to);
    count = std::clamp(count, 1u, max_slices);
    const uint32_t step = (to - 1 - from) / count;
    for (unsigned k = 1; k < count && step; ++k) s.add(from + k * step, frames);
    return s;
}

} // namespace melodee
