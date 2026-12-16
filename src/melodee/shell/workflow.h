// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#pragma once
#include "melodee/model/project.h"
#include "melodee/shell/bindings.h"
#include "melodee/shell/ui_state.h"
#include <string>

// Workflow (PageId::Workflow; Ableton Move's Shift + Step 3, its Workflow Settings): the settings that shape how
// patterns are played in and stepped, in one list. QUANTIZE (the pattern's feel strength), STEP GRID (its Q),
// COUNT-IN, REC QUANTIZE, TIME SIG, METRONOME (off, always, or only while Seq Record runs) and TEMPO (the sequence in
// hand's own, or none). The wheel walks the rows, Push gives the row its next value, K1 turns a row that is a card.
// Each is the same setting its own page turns. MIDI thread.
namespace melodee {

class Context;

enum WorkflowRow : uint8_t {
    workflow_quantize, workflow_grid, workflow_count_in, workflow_rec_quantize, workflow_signature, workflow_metronome,
    workflow_tempo, workflow_rows
};
const char* workflow_row_name(unsigned row);
// The row's setting as a card, where it is one (K1 turns it); none for the switches.
inline Binding workflow_card(const Project& project, const UiState&, const Pattern& pattern, unsigned row) {
    using K = Binding::Kind;
    switch (row) {
    case workflow_quantize: return {K::FeelStrength, 0, 0, 100, pattern.feel.strength};
    case workflow_grid: return {K::Division, 0, 0, int(Division::Count) - 1, int(pattern.division)};
    case workflow_signature: return {K::TimeSignature, 0, 0, int(time_signature_count) - 1, project.signature};
    case workflow_tempo: { // the sequence in hand's own tempo; below 30, none (as Patterns' SCENE card)
        const unsigned scene = project.scene % pattern_count, tempo = project.scenes[scene].tempo;
        return {K::SceneTempo, int32_t(scene), 29, 300, tempo ? int((tempo + 5) / 10) : 29};
    }
    default: return {};
    }
}
// A switch's value as the list shows it ("On", "Rec only"); "" for a card's (its card names it).
std::string workflow_switch(const UiState& ui, unsigned row);

void workflow_wheel(Context& c, int delta);
void workflow_push(Context& c);

} // namespace melodee
