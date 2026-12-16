// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
// The generic layout: any page the Move has no drawing for yet. The rail (the page, the track, its engine), the
// page's name, its knob cells (knobs 1-3 its K1-K3, 4-6 their Shift cards, 7 the fader's job, 8 none), and the track's
// name and pattern under them. A knob turned takes the subject for a moment, as on every page.
#include "melodee/move_screens/common.h"
#include "melodee/move_screens/move_screens.h"
#include "melodee/move_screens/pages.h"
#include "melodee/shell/pattern_name.h"
#include <algorithm>

namespace melodee::move_screens {

void draw_generic(Screen& s, const Snapshot& snap) {
    const auto look = page_look(snap);
    track_rail(s, snap, look.tag);
    if (knob_view(s, snap, look.tag)) return;
    title(s, look.name);
    cells(s, body_x, 11, body_w, 44, knob_cells(snap));
    detail(s, track_name(snap, snap.ui.track), pattern_name(unsigned(snap.track().pattern)));
}

void draw(Screen& s, const Snapshot& snap) {
    s.clear();
    if (!snap.ui.update.phase && !snap.ui.loading) {
        const bool steps_page = snap.ui.page == PageId::StepEdit;
        if (snap.ui.held_step >= 0 && !steps_page) draw_held_step(s, snap); // a step button held: its notes and locks
        else if (snap.ui.loop_mode && snap.ui.page == PageId::Stage) draw_loop(s, snap);
        else if (auto own = page_draw(snap.ui.page)) own(s, snap);
        else draw_generic(s, snap);
    }
    draw_overlays(s, snap);
}

void draw_boot(Screen& s, uint32_t now) {
    static uint32_t first = 0;
    if (!first) first = now ? now : 1;
    const uint32_t at = now - first;
    s.clear();
    const char* word = "MELODEE";
    const int w = text_width(word, Face::Regular, 2), x = (width - w) / 2;
    s.text(x, 20, word, Face::Regular, 2);
    // A wipe from the left over the first second, then the maker under it.
    const int shown = int(std::min<uint32_t>(at, 1000) * uint32_t(w + 8) / 1000);
    s.fill(x - 4 + shown, 18, w + 8 - shown, 18, false);
    if (at > 1000) s.label(0, 42, width, "Ellic Studio", Align::Centre);
}

} // namespace melodee::move_screens
