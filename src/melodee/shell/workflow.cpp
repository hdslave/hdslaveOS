// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
// Workflow (shell/workflow.h).
#include "melodee/shell/workflow.h"
#include "melodee/shell/context.h"
#include "melodee/shell/project_store.h"
#include <algorithm>

namespace melodee {

const char* workflow_row_name(unsigned row) {
    static const char* const names[] {"QUANTIZE", "STEP GRID", "COUNT-IN", "REC QUANTIZE", "TIME SIG", "METRONOME", "TEMPO"};
    return names[row % workflow_rows];
}

std::string workflow_switch(const UiState& ui, unsigned row) {
    static const char* const clicks[] {"Off", "Always", "Rec only"};
    switch (row) {
    case workflow_count_in: return ui.settings.count_in ? "On" : "Off";
    case workflow_rec_quantize: return ui.settings.rec_quantize ? "On" : "Off";
    case workflow_metronome: return clicks[ui.settings.click % 3];
    default: return {};
    }
}

void workflow_wheel(Context& c, int delta) {
    c.ui.workflow_row = uint8_t(std::clamp(int(c.ui.workflow_row) + delta, 0, int(workflow_rows) - 1));
}

void workflow_push(Context& c) {
    auto& ui = c.ui;
    const unsigned row = ui.workflow_row % workflow_rows;
    auto keep = [&] { if (c.store) c.store->save_settings(ui.settings.text()); };
    switch (row) {
    case workflow_count_in: ui.settings.count_in = !ui.settings.count_in; keep(); return;
    case workflow_rec_quantize: ui.settings.rec_quantize = !ui.settings.rec_quantize; keep(); return;
    case workflow_metronome: c.set_click((ui.settings.click + 1) % 3); return; // off, always, only while recording
    default: break;
    }
    const Binding b = workflow_card(c.project, ui, c.pattern(), row);
    if (!b.bound()) return;
    int next = b.value >= b.max ? b.min : b.value + 1; // the next Q, time signature
    if (row == workflow_quantize) next = b.value >= 100 ? 0 : (b.value / 25 + 1) * 25; // a quarter more, then none
    if (row == workflow_tempo) next = b.value > b.min ? b.min : std::clamp(int((c.project.tempo + 5) / 10), 30, b.max); // on at the tempo, or none
    c.apply(b, next);
}

} // namespace melodee
