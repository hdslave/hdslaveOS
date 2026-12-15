// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
// A pattern's name on every screen and in every notice (D4-A, 2026-12-09): its bank letter and pad, A1 to H16, as the
// bank LEDs, Song's clips and prints name it (model/print.h print_pattern_name). Display only: files, MIDI and
// exports keep the patterns' numbers 1-128. The stock profile keeps P1 to P128.
#pragma once
#include "melodee/model/print.h"
#include "melodee/shell/app_profile.h"
#include <string>

namespace melodee {

inline std::string pattern_name(unsigned pattern) {
    if (stock_sequencer()) return "P" + std::to_string(pattern % pattern_count + 1);
    return print_pattern_name(pattern);
}

// A pattern pad's cell (Patterns, the SEQ sheet): its name; the stock profile, its number alone.
inline std::string pattern_cell_name(unsigned pattern) {
    if (stock_sequencer()) return std::to_string(pattern % pattern_count + 1);
    return print_pattern_name(pattern);
}

} // namespace melodee
