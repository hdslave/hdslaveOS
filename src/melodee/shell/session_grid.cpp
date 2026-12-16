// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#include "melodee/shell/session_grid.h"
#include "melodee/engine/engine_host.h"
#include "melodee/shell/context.h"

namespace melodee {

unsigned session_track(const UiState& ui, unsigned row) { return (ui.track_bank % (track_count / session_rows) * session_rows + row % session_rows) % track_count; }
unsigned session_pattern(const UiState& ui, unsigned column) { return (ui.session_page * session_columns + column % session_columns) % pattern_count; }

void session_launch(Context& c, unsigned row, unsigned column) {
    const unsigned t = session_track(c.ui, row), p = session_pattern(c.ui, column);
    c.select_track(t);
    if (c.host.playing() && !c.project.tracks[t].off && c.host.pattern_of(t) == p) { c.pick_off(t); return; }
    c.pick(t, p);
}

void session_page_step(Context& c, int way) {
    const int pages = int(pattern_count / session_columns);
    c.ui.session_page = uint8_t(((int(c.ui.session_page) + way) % pages + pages) % pages);
}

void track_bank_step(Context& c, int way) {
    const int banks = int(track_count / session_rows);
    c.ui.track_bank = uint8_t(((int(c.ui.track_bank) + way) % banks + banks) % banks);
}

} // namespace melodee
