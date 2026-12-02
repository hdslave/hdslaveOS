// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#include "melodee/shell/stock_seq.h"
#include "melodee/engine/engine_host.h"
#include "melodee/shell/app_profile.h"
#include "melodee/shell/ask.h"
#include "melodee/shell/context.h"
#include "melodee/shell/erase_copy.h"
#include "melodee/shell/step_edit.h"
#include <algorithm>
#include <cstdio>

namespace melodee {

using Kind = Binding::Kind;






namespace {


// Every used track's pattern `n` `bars` bars long (the stock app's length is the sequence's).
void set_sequence_bars(Context& c, unsigned n, unsigned bars) {
    const uint32_t length = std::min<uint32_t>(std::clamp(bars, 1u, 128u) * c.project.bar_ticks(), c.project.max_length());
    for (unsigned t = 0; t < track_count; ++t) {
        if (!c.project.tracks[t].used() && t != c.ui.track % track_count) continue;
        auto& p = c.patterns.at[t][n % pattern_count];
        if (p.length == length && !p.free) continue;
        c.stop_growing(t, n % pattern_count);
        p.length = length;
        p.free = false;
        c.sync_pattern(t, n % pattern_count);
    }
}

bool armed(const UiState& ui) { return ui.rec_armed || ui.recording; }

// B1 held: the wheel the tempo, a whole BPM or (Push) its fraction.
bool bpm_wheel(Context& c, int delta) {
    auto& ui = c.ui;
    if (!ui.bpm_held) return false;
    ui.bpm_used = true;
    c.set_tempo(int(c.tempo_now()) + delta * (ui.bpm_tenths ? 1 : 10));
    return true;
}

void bpm_press(Context& c) {
    auto& ui = c.ui;
    ui.bpm_held = true;
    ui.bpm_used = false;
    ui.bpm_tenths = false;
    ui.bpm_down = c.now;
}

// The stock app's Erase + pad on Sequence mode: the sequence gone, as an empty one (the settings' length, no tempo of
// its own), each track's pattern of it one undo step.
void erase_sequence(Context& c, unsigned n) {
    n %= pattern_count;
    const unsigned bars = std::max<unsigned>(c.ui.settings.stock_sequence_bars, 1);
    const uint32_t length = std::min<uint32_t>(bars * c.project.bar_ticks(), c.project.max_length());
    for (unsigned t = 0; t < track_count; ++t) {
        if (!c.project.tracks[t].used()) continue;
        auto& p = c.patterns.at[t][n];
        if (p.empty() && p.length == length && p.feel.plain()) continue;
        c.edit_pattern(t, n, "Erase sequence", [&] {
            p.events.clear();
            p.motion.clear();
            p.feel.strength = 0;
            p.length = length;
            p.free = false;
            c.sync_pattern(t, n);
        });
    }
    c.project.pattern_tempo[n] = 0;
    c.dirty = true;
}
} // namespace


void stock_seq_apply(Context& c, const Binding& b, int value) {
    const unsigned n = c.track().pattern % pattern_count;
    switch (b.kind) {
    case Kind::StockLength: set_sequence_bars(c, n, 1u << std::clamp(value, 0, 7)); break;
    case Kind::StockBars: set_sequence_bars(c, n, unsigned(std::clamp(value, 1, 128))); break;
    case Kind::StockDivision: { // the project's Q: every pattern's
        const Division d = stock_divisions[unsigned(std::clamp(value, 0, int(stock_division_count) - 1))];
        for (unsigned t = 0; t < track_count; ++t)
            for (unsigned p = 0; p < pattern_count; ++p) {
                auto& pattern = c.patterns.at[t][p];
                if (pattern.division == d) continue;
                pattern.division = d;
                if (c.project.tracks[t].used() && !pattern.empty()) c.sync_pattern(t, p);
            }
        c.dirty = true;
        break;
    }
    case Kind::StockSignature: c.set_signature(stock_signatures[unsigned(std::clamp(value, 0, int(stock_signature_count) - 1))]); break;
    case Kind::RtSwing:
        c.set_feel(Kind::FeelSwing, 75);
        c.set_feel(Kind::FeelStrength, std::clamp(value, 0, 100));
        break;
    default: break;
    }
}


void stock_seq_opening(Context& c, PageId page) {
    auto& ui = c.ui;
    ui.bpm_held = false;
    if (page == PageId::StepEdit) { // the step at or before the place
        const auto& p = c.pattern();
        const uint32_t place = c.host.playing() ? uint32_t(std::max(c.host.position_of(ui.track), 0)) : ui.locate;
        ui.step_cursor = int16_t(std::min<uint32_t>(place % std::max<uint32_t>(p.length, 1) / std::max(p.q(), 1u), 0x7fff));
        ui.step_event = 0;
    }
    if (page == PageId::TimeCorrect) { ui.tc_all = true; ui.tc_keys = {}; }
}

void stock_seq_send(Context& c) {
    for (unsigned t = 0; t < track_count; ++t) {
        c.send({Command::Type::Repeat, uint8_t(t), 0, 6, int16_t(c.project.stock_seq.swing)});
        c.send({Command::Type::Repeat, uint8_t(t), 0, 7, int16_t(c.ui.tc_shift)});
    }
}

void stock_bpm_release(Context& c) {
    auto& ui = c.ui;
    if (!ui.bpm_held) return;
    ui.bpm_held = false;
    ui.bpm_tenths = false;
    if (ui.page == PageId::StepEdit && !ui.bpm_used && c.now - ui.bpm_down < 400) ui.step_preview = !ui.step_preview;
}

void stock_seq_pad(Context& c, unsigned pad, uint8_t velocity, bool down) {
    auto& ui = c.ui;
    if (armed(ui)) { // armed or recording: the pads play (Erase + pad: that pad's notes, asked)
        if (down && ui.erase) { ui.erase_used = true; key_erase_pad(c, pad); return; }
        c.play_pad(pad, velocity, down);
        return;
    }
    if (!down) return;
    const unsigned n = ui.pad_pattern(pad);
    if (ui.erase) { ui.erase_used = true; erase_sequence(c, n); return; }
    c.launch_scene(n, true);
}

void stock_seq_wheel(Context& c, int delta) {
    if (bpm_wheel(c, delta)) return;
    if (c.ui.shift) c.ui.shift_used = true;
    c.locate(delta);
}

void stock_seq_push(Context& c) {
    auto& ui = c.ui;
    if (!ui.bpm_held) return;
    ui.bpm_used = true;
    ui.bpm_tenths = !ui.bpm_tenths;
}

void stock_seq_soft(Context& c, int key) {
    auto& ui = c.ui;
    if (ui.shift) { ui.shift_used = true; return; }
    if (key == 0) { bpm_press(c); return; }
    if (key == 1) { c.set_seq_tempo(!c.project.seq_tempo); return; }
    ui.settings.rec_quantize = !ui.settings.rec_quantize;
    c.project.stock_seq.on = true;
    c.project.stock_seq.rec_quantize = ui.settings.rec_quantize;
    c.dirty = true;
}

void stock_seq_nudge(Context&, int) {}

void stock_step_pad(Context& c, unsigned pad, uint8_t velocity, bool down) {
    auto& ui = c.ui;
    if (down && ui.erase) { ui.erase_used = true; key_erase_pad(c, pad); return; }
    if (down) select_key(c, pad_key(c.project, c.track(), pad));
    c.play_pad(pad, velocity, down);
}

void stock_step_wheel(Context& c, int delta) {
    if (bpm_wheel(c, delta)) return;
    auto& ui = c.ui;
    step_move(c, delta);
    const auto& p = c.pattern();
    ui.locate = uint32_t(std::max<int>(ui.step_cursor, 0)) * p.q();
    if (!ui.step_preview) return;
    const auto in = step_events(p, unsigned(std::max<int>(ui.step_cursor, 0)), true);
    std::vector<Event> notes(p.events.begin() + long(in.first), p.events.begin() + long(in.first + in.count));
    if (!notes.empty()) c.preview_notes(notes, true);
}

void stock_step_soft(Context& c, int key) {
    auto& ui = c.ui;
    if (ui.shift) { ui.shift_used = true; return; }
    if (key == 0) { bpm_press(c); return; }
    if (key == 2) erase_event(c);
}

void stock_step_nudge(Context& c, int way) { event_move(c, way); }

void stock_step_fader(Context& c, int value) {
    auto& ui = c.ui;
    const auto& p = c.pattern();
    const int at = selected_event(p, ui);
    if (at < 0) return;
    const int64_t step = int64_t(std::max<int>(ui.step_cursor, 0)) * p.q();
    const int64_t to = std::clamp<int64_t>(step + stock_fader_offset(value, p.q()), 0, int64_t(p.length) - 1);
    const int64_t from = p.events[size_t(at)].tick;
    if (to != from) nudge_event(c, int(to - from));
}


void stock_tc_pad(Context& c, unsigned pad, uint8_t velocity, bool down) {
    auto& ui = c.ui;
    c.play_pad(pad, velocity, down);
    if (!down) return;
    const unsigned key = sampler_first_note + c.track().bank % sampler_banks * 16 + pad % 16;
    if (ui.tc_all) { ui.tc_all = false; ui.tc_keys = {}; }
    ui.tc_toggle(key);
}

void stock_tc_soft(Context& c, int key) {
    auto& ui = c.ui;
    if (ui.shift) { ui.shift_used = true; return; }
    if (key == 0) { c.back(); return; }
    if (key == 1) { ui.tc_all = true; ui.tc_keys = {}; return; }
    const unsigned t = ui.track % track_count, n = c.track().pattern % pattern_count;
    auto& p = c.patterns.at[t][n];
    const bool all = ui.tc_all;
    const auto keys = ui.tc_keys;
    auto chosen = [&](unsigned k) { return all || (k < 192 && ((keys[k / 64] >> (k % 64)) & 1)); };
    c.edit_pattern(t, n, "Time Correct", [&] {
        stock_time_correct(p, chosen, p.q(), c.project.stock_seq.swing, ui.tc_shift);
        c.sync_pattern(t, n);
    });
    c.back();
}

} // namespace melodee
