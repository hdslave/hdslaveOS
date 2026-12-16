// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#pragma once
#include <string>

// The MPC's controls named in Melodee's notices ("Push loads a kit", "Shift + Minus brings them back") as the
// console's keys name them ("A loads a kit", "Select + left brings them back"), for the frame the console draws
// (melodee/console/frame.h): the shell's words stay the MPC's, the Brick's screen shows its own. A table of
// phrases, longest first, whole words only; what it does not know is left as it is. Pure, for the tests.
namespace melodee::console {

std::string brick_words(const std::string& text);

} // namespace melodee::console
