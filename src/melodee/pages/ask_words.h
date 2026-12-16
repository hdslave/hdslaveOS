// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#pragma once
#include "melodee/shell/snapshot.h"
#include "melodee/ui/widgets.h"

// The question asked before an erase or a loss (shell/ask.cpp) in words, as every device's drawing of it says them
// (pages/ask_sheet.cpp, the Move's move_screens/overlays.cpp).
namespace melodee {

struct AskWords {
    ui::ConfirmSheet sheet;                     // the question, its two lines, its chip and name, whether undo brings it back
    juce::String verb = "ERASE", cancel = "CANCEL", middle; // B3, B1, and B2 where a second way to do it is offered
    ui::Icon verb_glyph = ui::Icon::Trash;
    juce::Colour accent = ui::colour::rec;      // the verb's: red for a loss
};
// False when no question is asked.
bool ask_words(const Snapshot& s, AskWords& words);

} // namespace melodee
