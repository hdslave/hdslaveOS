// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#pragma once
#include "melodee/move_screens/screen.h"
#include "melodee/shell/snapshot.h"

// Ableton Move's drawings (melodee-move's docs/ONE_MELODEE.md, phase 3; Kerem, 2026-11-29): every page and overlay
// drawn for the Move's 128 x 64, one colour, from the same Snapshot the MPC's 320 x 240 drawing reads. A page with a
// drawing of its own has it in page_draw(); every other page gets the generic layout (generic.cpp): the rail, the
// page's name, its knob cells (knobs 1-3 its K1-K3, 4-6 their Shift cards, 7 the fader's job), the track. Shift held
// shows nothing more (Kerem). Screen thread, and the preview tool (--melodee-move-preview).
namespace melodee::move_screens {

using PageDraw = void (*)(Screen&, const Snapshot&);
// A page's own drawing, nullptr where it has none yet (pages.cpp).
PageDraw page_draw(PageId page);
// One frame: the page (its own drawing or the generic layout), then whatever overlays are open.
void draw(Screen& s, const Snapshot& snap);
void draw_generic(Screen& s, const Snapshot& snap);
// The overlays over the page (overlays.cpp), as the MPC's draw_overlays() picks them.
void draw_overlays(Screen& s, const Snapshot& snap);
// Melodee starting (the MPC's boot animation's time): its name.
void draw_boot(Screen& s, uint32_t since_ms);

} // namespace melodee::move_screens
