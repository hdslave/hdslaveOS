// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
// A device's options over the page (shell/options_sheet.h): its rows as a list, the one in hand lit. B1 BACK, B3 DO.
#include "melodee/pages/common.h"
#include "melodee/pages/page.h"
#include "melodee/shell/options_sheet.h"
#include "melodee/ui/widgets.h"

namespace melodee {
using namespace ui;

void draw_options(Paint& p, const Snapshot& s) {
    const auto rows = option_rows(s.project, s.ui);
    p.fill(0, 0, zone::width, zone::height, colour::bg);
    Header h = header_of(s);
    h.left.clear(); h.right.clear(); h.lead = 0;
    const char* what = s.ui.options == UiState::Options::Browser ? "OPTIONS" : s.ui.options == UiState::Options::Punch ? "PAD FX"
                     : s.ui.options == UiState::Options::Slice ? "SLICE" : "SAMPLE";
    h.left.push_back(chip(what, colour::text));
    h.right.push_back(tag_of(s, s.ui.track));
    SoftKeys keys {{"BACK", "", "DO"}, -1, colour_of(s), {KeyIcon::Back, KeyIcon::None, KeyIcon::None}};
    frame(p, s, keys, h);
    for (unsigned n = 0; n < rows.count; ++n) {
        ListRow r;
        r.current = n == s.ui.options_row;
        r.name = juce::String(rows.names[n]);
        list_row(p, zone::pad, zone::picture_y + 0.5f + n * (list_row_h + list_row_gap), zone::width - 2 * zone::pad, r);
    }
}

} // namespace melodee
