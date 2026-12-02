// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#pragma once
#include "melodee/model/project.h"
#include "melodee/shell/bindings.h"
#include "melodee/shell/step_edit.h"
#include "melodee/shell/ui_state.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <array>
#include <cstdint>

// The stock MPC Sample's sequencer for an app with app_profile stock_sequencer (sample-purist's Purist; its
// reference/session-1/FINDINGS.md, "The sequencer"): Sequence mode (the Scenes page), Step Edit and Time Correct as
// the stock app works them, over Melodee's patterns, sequences and Time Correct. The sequence in hand is pattern
// Project::scene on every track. Melodee never calls these.
namespace melodee {

class Context;

// Q: the stock app's six, in its order (Sequence mode's K2, Time Correct's K1).
constexpr Division stock_divisions[] {Division::Eighth, Division::EighthTriplet, Division::Sixteenth,
                                      Division::SixteenthTriplet, Division::ThirtySecond, Division::ThirtySecondTriplet};
constexpr unsigned stock_division_count = sizeof(stock_divisions) / sizeof(stock_divisions[0]);
// A division's place in that list, the nearest when it is not in it (1/4 is 1/8's, 1/64 1/32T's).
inline unsigned stock_division_index(Division d) {
    for (unsigned n = 0; n < stock_division_count; ++n) if (stock_divisions[n] == d) return n;
    return d == Division::SixtyFourth ? stock_division_count - 1 : 0;
}

// The project's time signature's place in model/project.h's stock_signatures (4/4's when not one of them).
inline unsigned stock_signature_index(unsigned signature) {
    for (unsigned n = 0; n < stock_signature_count; ++n) if (stock_signatures[n] == signature) return n;
    return 2;
}

// A length in bars as K1 shows it: the power of two at or under it (0: 1 bar .. 7: 128).
inline unsigned stock_length_index(unsigned bars) {
    unsigned n = 0;
    while (n < 7 && (2u << n) <= bars) ++n;
    return n;
}

// The pattern the stock app's pages edit: the sequence in hand's on the selected track.
inline unsigned stock_sequence(const Project& project) { return project.scene % pattern_count; }

// A sequence by its slot as the stock app names it: "A01" .. "H16".
inline std::string stock_sequence_label(unsigned n) {
    char text[8];
    std::snprintf(text, sizeof(text), "%c%02u", char('A' + n / pattern_pads % pattern_banks), n % pattern_pads + 1);
    return text;
}
// A pattern's length in whole bars, 1-128.
inline unsigned bars_of(const Project& project, const Pattern& pattern) {
    const unsigned bar = std::max(project.bar_ticks(), 1u);
    return std::clamp<unsigned>((pattern.length + bar / 2) / bar, 1, 128);
}


// K1-K3 on Sequence mode, Step Edit and Time Correct (page_bindings() asks first); false on other pages.
inline bool stock_seq_bindings(const Project& project, const UiState& ui, const Pattern& pattern, bool shift, std::array<Binding, 3>& out) {
    if (ui.seq_held || ui.name.open()) return false;
    switch (ui.page) {
    case PageId::Scenes: {
        const unsigned bars = bars_of(project, pattern);
        if (shift) out = {Binding {Binding::Kind::StockBars, 0, 1, 128, int(bars)},
                          Binding {Binding::Kind::StockSignature, 0, 0, int(stock_signature_count) - 1, int(stock_signature_index(project.signature))},
                          Binding {Binding::Kind::ClickLevel, 0, 0, 100, ui.settings.click_level}};
        else out = {Binding {Binding::Kind::StockLength, 0, 0, 7, int(stock_length_index(bars))},
                    Binding {Binding::Kind::StockDivision, 0, 0, int(stock_division_count) - 1, int(stock_division_index(pattern.division))},
                    Binding {Binding::Kind::RtSwing, 0, 0, 100, pattern.feel.strength}};
        return true;
    }
    case PageId::StepEdit: {
        const unsigned bars = bars_of(project, pattern);
        const int at = selected_event(pattern, ui);
        const Binding velocity = at >= 0 ? Binding {Binding::Kind::EventVelocity, 0, 0, 127, pattern.events[size_t(at)].velocity} : Binding {};
        if (shift) out = {Binding {Binding::Kind::StockBars, 0, 1, 128, int(bars)},
                          Binding {Binding::Kind::StockSignature, 0, 0, int(stock_signature_count) - 1, int(stock_signature_index(project.signature))},
                          velocity};
        else out = {Binding {Binding::Kind::StockLength, 0, 0, 7, int(stock_length_index(bars))},
                    Binding {Binding::Kind::StockDivision, 0, 0, int(stock_division_count) - 1, int(stock_division_index(pattern.division))},
                    velocity};
        return true;
    }
    case PageId::TimeCorrect:
        out = {Binding {Binding::Kind::StockDivision, 0, 0, int(stock_division_count) - 1, int(stock_division_index(pattern.division))},
               Binding {Binding::Kind::TcShift, 0, -48, 48, ui.tc_shift},
               Binding {Binding::Kind::TcSwing, 0, 50, 75, project.stock_seq.swing}};
        return true;
    default:
        return false;
    }
}

// A Stock kind turned (Context::apply).
void stock_seq_apply(Context& c, const Binding& b, int value);

// Step Edit's fader: the note in hand's place in its step for the fader at `value` (0..127), from half a step early to
// half a step late, the middle (61-66) the step itself, at Q 1/16 two ticks a step of the fader (scaled by Q).
inline int stock_fader_offset(int value, unsigned q) {
    value = std::clamp(value, 0, 127);
    const int at = value <= 60 ? 2 * value - 121 : value >= 67 ? 2 * (value - 67) : 0; // ticks at 1/16 (the stock run's)
    const int half = int(q / 2);
    return std::clamp(int(std::lround(double(at) * q / sixteenth_ticks)), -half, half - 1);
}


// A page opened (Context::open): Step Edit's step from the place, Time Correct with every pad chosen.
void stock_seq_opening(Context& c, PageId page);
// Time Correct's swing and shift to the audio thread's Note Repeat; Rec Quant from the project (after a load).
void stock_seq_send(Context& c);
// B1 let go: the BPM pop-up closes; on Step Edit a tap turns Preview on or off.
void stock_bpm_release(Context& c);

// Sequence mode (PageId::Scenes): a pad picks the sequence (armed or recording: the pads play, Erase + pad asks to erase
// that pad's notes), Erase + pad erases the sequence; the wheel the place by a beat (Shift: 10 ticks; B1 held: the
// tempo); Push with B1 held whole BPM or its fraction; B1 held the BPM pop-up, B2 SEQ / GBL, B3 Rec Quant.
void stock_seq_pad(Context& c, unsigned pad, uint8_t velocity, bool down);
void stock_seq_wheel(Context& c, int delta);
void stock_seq_push(Context& c);
void stock_seq_soft(Context& c, int key);
void stock_seq_nudge(Context& c, int way);
// Step Edit: a pad picks its note in the step (and plays), Erase + pad asks to erase its notes; the wheel the step
// (Preview on: its notes heard); Minus / Plus the step's notes; B1 the tempo held, Preview tapped; B3 erases the note in
// hand. The fader places it (stock_step_fader).
void stock_step_pad(Context& c, unsigned pad, uint8_t velocity, bool down);
void stock_step_wheel(Context& c, int delta);
void stock_step_soft(Context& c, int key);
void stock_step_nudge(Context& c, int way);
void stock_step_fader(Context& c, int value);
// Time Correct: a pad chooses (every pad chosen: only it, then each on or off), B1 Cancel, B2 All, B3 Do It! (the
// chosen pads' notes in the sequence in hand moved, then back to the page before).
void stock_tc_pad(Context& c, unsigned pad, uint8_t velocity, bool down);
void stock_tc_soft(Context& c, int key);
inline bool stock_tc_chosen(const Track& track, const UiState& ui, unsigned pad) {
    return ui.tc_all || ui.tc_key(sampler_first_note + track.bank % sampler_banks * 16 + pad % 16);
}


} // namespace melodee
