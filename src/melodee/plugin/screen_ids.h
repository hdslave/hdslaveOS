// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
// Plug-in screens and companion screens come from the Sample Plugin SDK (sdk/sample-plugin-sdk, MIT): its formats
// (sample_screen.h, sample_companion.h) and its host library (sample_host/). Melodee also answers the IDs of its own
// first version of the same formats (sdk/melodee-screen), so plug-ins and screens built against that keep working: the
// tables and structs are the same layout under both names.
#pragma once
#include <sample_companion.h>
#include <sample_host/screen.h>
#include <sample_screen.h>

namespace melodee::legacy_screen {
constexpr const char* clap = "melodee.screen/1";
constexpr const char* clap_host = "melodee.screen-host/1";
constexpr const char* clap_host_2 = "melodee.screen-host/2";
constexpr int32_t vst2 = 0x4D4C5343;      // 'MLSC'
constexpr const char* vst2_can_do = "melodeeScreen";
constexpr int32_t vst2_keys = 0x4D4C534B; // 'MLSK'
constexpr const char* vst2_keys_can_do = "melodeeScreenKeys";
constexpr const char* companion_entry = "melodee_companion_entry";
} // namespace melodee::legacy_screen
