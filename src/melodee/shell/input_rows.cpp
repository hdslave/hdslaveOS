// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
// Record's input as rows for a device's wheel (shell/input_rows.h).
#include "melodee/shell/input_rows.h"
#include "melodee/shell/bindings.h"
#include "melodee/shell/context.h"
#include <algorithm>

namespace melodee {

namespace {
using Kind = Binding::Kind;

Kind kind_of(unsigned row) {
    switch (row) {
    case input_source: return Kind::RecSource;
    case input_gain: return Kind::RecGain;
    case input_start: return Kind::RecThreshold;
    case input_length: return Kind::RecLength;
    default: return Kind::None;
    }
}

// The row's setting as Record's cards hold it (K1-K3, Shift + K3): none where the page has no card for it.
Binding card_of(Context& c, Kind kind) {
    if (kind == Kind::None) return {};
    for (bool shift : {false, true})
        for (const auto& b : page_bindings(c.project, c.ui, c.pattern(), shift)) if (b.kind == kind) return b;
    return {};
}
} // namespace

const char* input_row_name(unsigned row) {
    static const char* const names[] {"SOURCE", "GAIN", "MONITOR", "START", "LENGTH"};
    return names[row % input_row_count];
}

void input_row_turn(Context& c, int delta) {
    auto& ui = c.ui;
    if (ui.input_turning) {
        const Binding b = card_of(c, kind_of(ui.record_row));
        if (b.bound()) c.apply(b, std::clamp(b.value + delta, b.min, b.max));
        return;
    }
    ui.record_row = uint8_t(std::clamp(int(ui.record_row) + delta, 0, int(input_row_count) - 1));
}

void input_row_push(Context& c) {
    auto& ui = c.ui;
    if (c.host_recording()) { ui.input_turning = false; c.record_press(); return; } // a take armed or running: ended
    switch (ui.record_row % input_row_count) {
    case input_monitor: c.cycle_monitor(); return;
    case input_gain: case input_start: ui.input_turning = !ui.input_turning; return; // then the wheel turns it
    default: {
        const Binding b = card_of(c, kind_of(ui.record_row));
        if (b.bound()) c.apply(b, b.value >= b.max ? b.min : b.value + 1); // the next source, the next length, round
        return;
    }
    }
}

} // namespace melodee
