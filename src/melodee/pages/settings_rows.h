// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#pragma once
#include "melodee/shell/ui_state.h"
#include <cstdint>
#include <vector>

// Settings' doors and the rows behind each (pages/settings_page.cpp), for every device's drawing of it.
namespace melodee {

unsigned settings_doors();
const char* settings_door_name(const UiState& ui, unsigned door);
std::vector<uint8_t> settings_door_rows(const UiState& ui, unsigned door); // Settings::Row; none for MIDI and ABOUT (their own pages)

} // namespace melodee
