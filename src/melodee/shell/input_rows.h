// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#pragma once
#include <cstdint>

// Record's input as rows for a device's wheel (UiState::record_row; Ableton Move's Sampling, melodee/move/): source,
// gain, monitor, start (the threshold the take waits for) and length, the same settings K1-K3 and B1 turn there. The
// wheel walks the rows; Push gives a row its next value, or for gain and start lets the wheel turn it until pushed
// again; while a take is armed or runs, Push is Record's own (it ends it). MIDI thread, under the shell's lock.
namespace melodee {

class Context;

enum InputRow : uint8_t { input_source, input_gain, input_monitor, input_start, input_length, input_row_count };
const char* input_row_name(unsigned row); // "SOURCE", "GAIN", "MONITOR", "START", "LENGTH"

void input_row_turn(Context& c, int delta);
void input_row_push(Context& c);

} // namespace melodee
