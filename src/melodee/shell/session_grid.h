// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#pragma once

// Session's grid (Ableton Move's Session Mode, docs/MOVE_CONTROLS.md, Pads; melodee/move/): four tracks a row
// each, the bank's first on top, over eight of their patterns a column each (UiState::track_bank and
// session_page). A cell launches its track's pattern, kept in the sequence in hand (Context::pick); the
// playing pattern's cell again while the sequencer plays takes the track off from the next bar, kept off.
namespace melodee {

class Context;
struct UiState;

constexpr unsigned session_rows = 4, session_columns = 8;
unsigned session_track(const UiState& ui, unsigned row);      // row 0 the top
unsigned session_pattern(const UiState& ui, unsigned column);
void session_launch(Context& c, unsigned row, unsigned column);
void session_page_step(Context& c, int way);                  // eight patterns a page
void track_bank_step(Context& c, int way);                    // four tracks a bank, round

} // namespace melodee
