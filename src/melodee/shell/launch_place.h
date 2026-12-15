// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#pragma once
#include "melodee/model/pattern.h"
#include <algorithm>
#include <cstdint>

// Seq Record while a launch waits for its bar (Launch: Next bar or Pattern end; a new take, shell/seq_layer.cpp): the
// shell already edits the pattern launched, while the old one plays on. The launched pattern starts from its top on
// tick `takeover`, so a hit on tick `heard` before it lands as far before that top as it was played: a position below
// 0, which wrap_tick() and lane_tick() (shell/record_place.h) take round to the pattern's last bars, where its pass
// before would have played it. `num` / `den`: the track's speed (written ticks per played tick, model/pattern.h).
// Plain arithmetic, for host tests.
namespace melodee {

inline int before_launch(uint32_t heard, uint32_t takeover, unsigned num, unsigned den) {
    const uint64_t early = takeover > heard ? takeover - heard : 0;
    return -int(early * num / std::max(den, 1u));
}

// A pattern's length as its track plays it (speed_pattern(), model/pattern.cpp).
inline uint32_t played_length(const Pattern& p, unsigned speed) {
    if (speed >= speed_count || speed == speed_normal) return std::max<uint32_t>(p.length, 1);
    const Speed s = speed_of(speed);
    return uint32_t(std::max<uint64_t>((uint64_t(p.length) * s.den + s.num / 2) / s.num, 1));
}

} // namespace melodee
