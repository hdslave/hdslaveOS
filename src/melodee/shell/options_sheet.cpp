// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
// A device's options over the page (shell/options_sheet.h).
#include "melodee/shell/options_sheet.h"
#include "melodee/engine/punch.h"
#include "melodee/pages/pages.h"
#include "melodee/shell/context.h"
#include "melodee/shell/sample_library.h"
#include "melodee/shell/sample_lists.h"
#include "melodee/shell/sample_mode.h"
#include <algorithm>

namespace melodee {

OptionRows option_rows(const Project& project, const UiState& ui) {
    OptionRows out;
    auto add = [&](std::string name) { if (out.count < options_most) out.names[out.count++] = std::move(name); };
    switch (ui.options) {
    case UiState::Options::Browser: // a slow Shift + push stars; STAR / UNSTAR on Samples only (its files the cursor's)
        if (ui.page == PageId::Samples) add("STAR / UNSTAR");
        add("SAVE SAMPLE"); add("SAVE BANK"); add("SAVE KIT");
        break;
    case UiState::Options::Punch:
        add("LATCH");
        add(project.punch_target ? "TO TRACK" : "TO MASTER");
        add(project.punch_quantize ? "QUANTIZE ON" : "QUANTIZE OFF");
        add(std::string("SNAP ") + punch_snaps[project.punch_snap % punch_snap_count]);
        add(std::string("TAIL ") + punch_tails[project.punch_tail % 3]);
        break;
    case UiState::Options::Slice: add("EXTRACT"); add("SPLIT"); add("MERGE"); add("REMOVE ALL CUTS"); break;
    case UiState::Options::Sample: add("CHOP"); add("REVERSE"); add("TRIM"); add("NORMALIZE"); add("SAVE"); break;
    case UiState::Options::None: break;
    }
    return out;
}

void options_open(Context& c, UiState::Options which) {
    c.ui.options = which;
    c.ui.options_row = 0;
}

void options_wheel(Context& c, int delta) {
    const unsigned count = option_rows(c.project, c.ui).count;
    if (!count) return;
    c.ui.options_row = uint8_t(std::clamp(int(c.ui.options_row) + delta, 0, int(count) - 1));
}

void options_push(Context& c) {
    auto& ui = c.ui;
    const auto which = ui.options;
    const unsigned row = ui.options_row;
    auto done = [&] { ui.options = UiState::Options::None; ui.options_row = 0; };
    switch (which) {
    case UiState::Options::Browser: {
        const unsigned pick = row + (ui.page == PageId::Samples ? 0 : 1); // no STAR / UNSTAR row off Samples
        done();
        if (pick == 0) { // the file under the cursor starred, or no longer (the Samples page's Shift + B3)
            if (!c.library) return;
            const auto files = c.library->files();
            const bool file = ui.files_cursor < files.size() && !files[ui.files_cursor].folder && !files[ui.files_cursor].list
                              && !files[ui.files_cursor].expansion && !part_of_file(files[ui.files_cursor].path);
            if (file) c.library->star(files[ui.files_cursor].path);
            else c.notice(ui::Icon::Ban, "Files only");
        }
        else if (pick == 1) c.save_sample();
        else if (pick == 2) c.save_bank();
        else c.save_kit();
        return;
    }
    case UiState::Options::Punch: { // settings: each push the next value, the sheet stays
        using K = Binding::Kind;
        if (row == 0) { c.latch_punch(); done(); }
        else if (row == 1) c.set_punch_target(c.project.punch_target ? 0 : 1);
        else if (row == 2) c.toggle_punch_quantize();
        else if (row == 3) c.apply(Binding {K::PunchSnap, 0, 0, int(punch_snap_count) - 1, c.project.punch_snap}, (c.project.punch_snap + 1) % int(punch_snap_count));
        else c.apply(Binding {K::PunchTail, 0, 0, 2, c.project.punch_tail}, (c.project.punch_tail + 1) % 3);
        return;
    }
    case UiState::Options::Slice:
        done();
        if (row == 0) c.extract_slice();
        else if (row == 1) chop_split(c);
        else if (row == 2) chop_merge(c);
        else c.chop_clear();
        return;
    case UiState::Options::Sample:
        done();
        if (row == 0 && ui.page != PageId::Chop) { const bool shift = ui.shift; ui.shift = false; chop_button(c); ui.shift = shift; } // Chop, as its key opens it
        else if (row == 1) c.toggle_reverse();
        else if (row == 2) c.trim_sample();
        else if (row == 3) c.normalize();
        else c.save_sample();
        return;
    case UiState::Options::None: return;
    }
}

bool options_button(Context& c, SurfaceButton b) {
    using B = SurfaceButton;
    auto& ui = c.ui;
    if (ui.options == UiState::Options::None) return false;
    switch (b) {
    case B::TopLeft: ui.options = UiState::Options::None; return true; // BACK
    case B::TopMiddle: return true;
    case B::TopRight: options_push(c); return true;
    case B::Minus: options_wheel(c, -1); return true;
    case B::Plus: options_wheel(c, 1); return true;
    case B::Play: case B::Stop: case B::Shift: case B::WheelPush: return false; // Push acts as it is let go
    default: ui.options = UiState::Options::None; return false;
    }
}

} // namespace melodee
