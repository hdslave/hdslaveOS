// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

// A pad's waveform at the level Normalize gives it: the file is not touched (PadSound::gain), so its peaks are raised
// as they go to the screen. Only raised: a peak over 0 dB is already full scale in them, and a cut would draw it low.
namespace melodee {

// `gain` in hundredths of a dB; `peaks` any range of peaks 0..255.
template <class Peaks> void raise_wave(Peaks& peaks, int gain) {
    if (gain <= 0) return;
    const float by = std::pow(10.0f, float(gain) / 2000.0f);
    for (uint8_t& peak : peaks) peak = uint8_t(std::lround(std::min(255.0f, float(peak) * by)));
}

} // namespace melodee
