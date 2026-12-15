// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
// The Set Overview (shell/set_overview.h): the folder's projects on 32 pads, four rows of eight as a 32-pad device
// sits, each named, the open one marked, folders grey, the one picked lit (red while Delete asks about it). On the
// MPC's sixteen pads, the page's first sixteen pick. B1 OPEN, B2 OPTIONS, B3 DELETE; the wheel walks, Push the
// options, Minus / Plus the pages.
#include "melodee/pages/common.h"
#include "melodee/pages/pages.h"
#include "melodee/shell/set_overview.h"

namespace melodee {
namespace {
using namespace ui;

void draw(Paint& p, const Snapshot& s) {
    const auto& v = s.projects;
    Header h = header_of(s);
    h.left.push_back(pill(v.folder.empty() ? juce::String("PROJECTS") : juce::String(v.folder).toUpperCase()));
    h.right.push_back(pill("PADS " + juce::String(s.ui.overview_page * overview_pads + 1) + "-" + juce::String((s.ui.overview_page + 1) * overview_pads)));
    frame(p, s, SoftKeys {{"OPEN", "OPTIONS", "DELETE"}, -1, colour_of(s)}, h);
    constexpr float gap = 3;
    const float cell_w = (zone::width - 2 * zone::pad - 7 * gap) / 8, cell_h = (zone::picture_h - 4 - 3 * gap) / 4;
    for (unsigned n = 0; n < overview_pads; ++n) {
        const unsigned row = 3 - n / 8, column = n % 8; // pad 1 bottom left, as the pads sit
        const int pad = int(s.ui.overview_page * overview_pads + n);
        const float x = zone::pad + float(column) * (cell_w + gap), y = zone::picture_y + 2 + float(row) * (cell_h + gap);
        const auto* e = overview_entry(v, pad);
        const bool here = pad == s.ui.overview_pick, asks = pad == s.ui.overview_asks;
        const bool open = e && e->kind == ProjectEntry::Kind::Project && e->path == s.project_path;
        const juce::Colour fill = asks ? colour::rec : here ? colour_of(s) : !e ? colour::quiet : e->kind == ProjectEntry::Kind::Folder ? colour::line : colour::raised;
        p.fill(x, y, cell_w, cell_h, fill, 3);
        if (open) p.ring(x, y, cell_w, cell_h, colour::text, 3, 1.5f);
        if (!e) continue;
        const juce::String name(e->name);
        auto style = caps_text(here || asks ? colour::bg : colour::text);
        p.text(name, x + 3, y + 2, cell_w - 6, cell_h - 4, p.fit(name, style, cell_w - 6, type::floor), juce::Justification::centred);
    }
}

void pad(Context& c, unsigned pad, uint8_t, bool down) { if (down) overview_pick(c, pad % 16); }
void soft(Context& c, int key) {
    if (key == 0) overview_enter(c);
    else if (key == 1) overview_options(c);
    else if (c.ui.overview_pick >= 0) {
        c.ui.overview_page = uint16_t(unsigned(c.ui.overview_pick) / overview_pads);
        overview_delete(c, unsigned(c.ui.overview_pick) % overview_pads);
    }
}
} // namespace

const PageSpec overview_page {draw, pad, overview_wheel, overview_confirm, soft, overview_page_step};

} // namespace melodee
