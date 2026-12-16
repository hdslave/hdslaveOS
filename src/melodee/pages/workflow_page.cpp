// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
// Workflow (shell/workflow.h): its rows as a list, each with its value, the row in hand lit; K1 turns a row that is a
// card. B1 BACK.
#include "melodee/pages/common.h"
#include "melodee/pages/pages.h"
#include "melodee/shell/workflow.h"
#include "melodee/ui/widgets.h"

namespace melodee {
namespace {
using namespace ui;

void draw(Paint& p, const Snapshot& s) {
    Header h = header_of(s);
    h.left.push_back(pill("WORKFLOW"));
    frame(p, s, SoftKeys {{"BACK", "", ""}, -1, colour_of(s), {KeyIcon::Back, KeyIcon::None, KeyIcon::None}}, h);
    for (unsigned n = 0; n < workflow_rows; ++n) {
        ListRow r;
        r.current = n == s.ui.workflow_row;
        r.name = workflow_row_name(n);
        const Binding b = workflow_card(s.project, s.ui, s.pattern, n);
        if (b.bound()) {
            KnobCard card;
            describe_card(s, b, card);
            r.fact = card.value + card.unit;
        } else {
            r.fact = juce::String(workflow_switch(s.ui, n));
        }
        list_row(p, zone::pad, zone::picture_y + 0.5f + n * (list_row_h + list_row_gap), zone::width - 2 * zone::pad, r);
    }
}

void soft(Context& c, int key) { if (key == 0) c.back(); }
} // namespace

const PageSpec workflow_page {draw, play_pad, workflow_wheel, workflow_push, soft, workflow_wheel};

} // namespace melodee
