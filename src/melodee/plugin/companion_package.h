// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
// A companion screen's package (docs/PLUGIN_COMPANIONS.md): screen.json read and matched by the plug-in SDK
// (sdk/sample-plugin-sdk, sample_host/companion_package.h), plus Melodee's own rule: companions for VST2 plug-ins only,
// for now. Pure, no JUCE: the rack reads the folder and the plug-in (plugin/plugin_rack.cpp), the tests the rules.
#pragma once
#include "melodee/plugin/page_file.h"
#include <sample_host/companion_package.h>
#include <string>

namespace melodee {

using sample_host::CompanionFit;
using sample_host::CompanionManifest;
using sample_host::CompanionParamSpec;
using sample_host::CompanionPick;
using sample_host::companion_names;
using sample_host::pick_companion;
using sample_host::read_companion_manifest;
constexpr long companion_abi = sample_host::companion_abi;
constexpr unsigned companion_params_most = sample_host::companion_params_most;
constexpr size_t companion_manifest_most = sample_host::companion_manifest_most;

// The plug-in as opened, to check a manifest against.
struct CompanionTarget : sample_host::CompanionTarget {
    bool vst2 = false; // a VST2 (the only format Melodee takes companions for now)
};

// Whether `m` fits `t`; `why` says what does not, for problems.txt.
inline CompanionFit companion_fit(const CompanionManifest& m, const CompanionTarget& t, std::string& why) {
    why.clear();
    if (!companion_names(m, t.who)) return CompanionFit::Other;
    if (!t.vst2) { why = "only VST2 plug-ins take companion screens in this Melodee"; return CompanionFit::Wrong; }
    return sample_host::companion_fit(m, t, why);
}

} // namespace melodee
