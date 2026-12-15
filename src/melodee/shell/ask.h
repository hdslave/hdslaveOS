// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#pragma once
#include "melodee/model/project.h"
#include "melodee/shell/ui_state.h"
#include "surface/controls.h"
#include <string>

// Questions asked before an erase, as the MPC asks them: B1 Cancel, B3 Do
// it. While one is open the other controls wait, except Play and Stop.
namespace melodee {

class Context;

// Questions about what undo restores (D1-A): asked by the stock profile only (`stock`, asks_before_undoable()).
// Elsewhere ask() does it at once and says what went, with the undo keys (Context::undo_notice).
inline bool undo_restores(UiState::Ask kind) {
    using A = UiState::Ask;
    return kind == A::EraseKeyEvents || kind == A::EraseLane || kind == A::ClearPattern || kind == A::ErasePunches
        || kind == A::ClearTrack || kind == A::ReplacePlugin || kind == A::Rechop;
}
inline bool acts_at_once(UiState::Ask kind, bool stock) { return !stock && undo_restores(kind); }

void ask(Context& c, UiState::Ask kind, int target);
// A press while a question is open: true when it was taken (answered or
// ignored), false for the ones that still do their job (Play, Stop).
bool ask_button(Context& c, SurfaceButton button);
// What the open question asks ("Erase A03 events?"), and how much Do it
// erases ("12 events in P1"; `pattern` is the selected track's playing one).
std::string ask_title(const Project& project, const UiState& ui);
std::string ask_detail(const Project& project, const UiState& ui, const Pattern& pattern);

} // namespace melodee
