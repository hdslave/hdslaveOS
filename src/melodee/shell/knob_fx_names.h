// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#pragma once
#include "melodee/engine/effect_info.h"
#include "melodee/shell/app_profile.h"
#include <string>

namespace melodee {

// The name Knob FX shows for its list entry `index` (D12-A, 2026-12-09): the chain picker's, as the effect is called
// at every other door ("Room", not the MPC's "Reverb Small"); a filter entry adds its type ("Filter LPF2"), as the
// list holds three. The stock profile keeps the MPC's names (core engine/effect_info.cpp knob_entries).
inline std::string knob_fx_name(unsigned index) {
    const auto& entry = knob_fx_entry(index);
    if (stock_controls() || stock_knob_fx()) return entry.name;
    const auto& info = effect_info(entry.kind);
    std::string name = info.name;
    if (entry.param >= 0) {
        const auto& p = info.params[size_t(entry.param)];
        if (p.choices && entry.value >= p.min && entry.value <= p.max) name += std::string(" ") + p.choices[entry.value];
    }
    return name;
}

} // namespace melodee
