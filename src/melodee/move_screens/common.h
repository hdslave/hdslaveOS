// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#pragma once
#include "melodee/move_screens/parts.h"
#include "melodee/shell/snapshot.h"
#include "melodee/ui/knobs.h"
#include <array>
#include <string>

// What the Move's drawings share, read from the Snapshot as the MPC's pages read it.
namespace melodee::move_screens {

// A page as the Move names it: up to four letters for the rail, and its name for the title.
struct PageLook {
    std::string tag, name;
};
PageLook page_look(const Snapshot& s);
std::string engine_tag(const Project& p, const Track& t); // KIT, KEYS, MIDI, AUD, a plug-in's or synth's first letters; ---- empty
std::string track_name(const Snapshot& s, unsigned track); // its name in Title Case, "Empty"
std::string kit_pad_name(const Snapshot& s, unsigned pad);    // a kit pad: A05, and its sample's name after it where it has one
std::string pad_label(unsigned pad);                      // A05
std::string bpm_text(unsigned tenths);                    // 120, 96.5
std::string number(int n);

// The rail with the track: `top` over the selected track's number, its engine under it.
void track_rail(Screen& s, const Snapshot& snap, std::string_view top);

// The knob cells (Kerem, 2026-11-30): knobs 1-3 the page's K1-K3, 4-6 their Shift cards, 7 the fader's job,
// 8 none; the one turned a moment ago marked.
std::array<Cell, 8> knob_cells(const Snapshot& s);
// A knob turned a moment ago (1-7, the fader 7), and its card; knob 0: none.
struct Touched {
    int knob = 0;
    ui::KnobCard card;
};
Touched touched(const Snapshot& s);
constexpr uint32_t touched_ms = 1200;
// The touched knob takes the subject (docs/UI.md in melodee-move, "A touched knob"): the rail says KNOB and its
// number over `bottom`; its name, its value large, a gauge, its unit. False, drawing nothing, when none is touched.
bool knob_view(Screen& s, const Snapshot& snap, std::string_view bottom);
std::string card_value(const ui::KnobCard& c); // a card's value and its unit, as short as they read
// A plug-in's own page drawn for the Move's screen (a Schwung module's: 128 x 64, plugin/plugin_screen.h), on Stage's
// PANEL or an effect's full page: the whole screen is its, as Schwung shows a module's pages. False, drawing
// nothing, when the page in view shows none (or one drawn for a larger screen: the cards then).
bool own_picture(Screen& s, const Snapshot& snap);

} // namespace melodee::move_screens
