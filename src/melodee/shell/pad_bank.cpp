// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#include "melodee/shell/app_profile.h"
#include "melodee/shell/pad_bank.h"
#include "melodee/pages/pages.h"
#include "melodee/model/scales.h"
#include "melodee/shell/ask.h"
#include "melodee/shell/context.h"
#include "melodee/shell/new_track.h"
#include "melodee/shell/track_copy.h"
#include "melodee/shell/step_edit.h"
#include "melodee/shell/step_sounds.h"
#include "melodee/model/slice_banks.h"
#include "melodee/shell/slices_to_pads.h"
#include "melodee/shell/pattern_name.h"
#include <algorithm>

namespace melodee {
namespace {
void say_bank(Context& c) {
    const auto& t = c.track();
    if (midi_multi(t)) { c.notice(ui::Icon::Din, "Channels 1\xe2\x80\x93" "16"); return; }
    unsigned bank = prog_pads(t) ? prog_bank(t) : t.bank % sampler_banks;
    c.notice(ui::Icon::Pads, std::string("Bank ") + char('A' + bank));
}

// Seq held: the bank of patterns in view, A-H round, and whether it holds any notes ("Bank C", "Bank C empty"; the
// stock profile's "Patterns C: C1-C16").
void step_pattern_bank(Context& c, int way) {
    auto& ui = c.ui;
    ui.seq_used = true; // letting go of Seq then opens nothing
    int banks = int(pattern_banks);
    ui.pattern_bank = uint8_t((int(ui.pattern_bank % banks) + way % banks + banks) % banks);
    unsigned t = ui.track % track_count, with = 0;
    for (unsigned n = 0; n < pattern_pads; ++n) with += !c.patterns.at[t][ui.pad_pattern(n)].empty();
    unsigned first = ui.pattern_bank * pattern_pads + 1;
    const std::string bank = std::string("Bank ") + char('A' + ui.pattern_bank);
    c.notice(ui::Icon::Pattern, with ? bank : bank + " empty",
             std::string("Clips ") + char('A' + ui.pattern_bank) + ": " + pattern_name(first - 1) + "-" + pattern_name(first + 14) +
                 (with ? "" : ", empty"));
}

// Time Correct with B2 GROOVE held: the bank of patterns the pads show, A-H round, and whether it holds any notes.
void step_groove_bank(Context& c, int way) {
    auto& ui = c.ui;
    int banks = int(pattern_banks);
    ui.tc_groove_bank = uint8_t((int(ui.tc_groove_bank % banks) + way % banks + banks) % banks);
    unsigned t = ui.tc_groove_track % track_count, with = 0;
    for (unsigned n = 0; n < pattern_pads; ++n) with += !c.patterns.at[t][ui.tc_groove_bank * pattern_pads + n].empty();
    const std::string bank = std::string("Bank ") + char('A' + ui.tc_groove_bank);
    c.notice(ui::Icon::Pattern, with ? bank : bank + " empty", std::string("Clips ") + char('A' + ui.tc_groove_bank) + (with ? "" : ", empty"));
}

// Chop: the next sixteen slices on the pads, round (A 1-16, B 17-32 ...), the bank's first slice in hand. The
// track's own bank stays as it was.
void step_slice_bank(Context& c, int way) {
    auto& ui = c.ui;
    const unsigned count = ui.slices.count;
    if (!count) { c.notice(ui::Icon::Ban, "No slices"); return; }
    const int banks = int(slice_banks(count)), was = int(slice_bank(ui.chop_slice));
    const int bank = (was + way % banks + banks) % banks;
    if (bank != was) { ui.chop_slice = uint8_t(bank * 16); ui.chop_fine = false; } // the wheel picks slices again
    const unsigned first = unsigned(bank) * 16 + 1, last = std::min(count, first + 15);
    c.notice(ui::Icon::Scissors, std::string("Bank ") + char('A' + bank) + " \xc2\xb7 " + std::to_string(first) + "-" + std::to_string(last)); // "Bank B · 17-32": its slices
}

// Chop with TO PADS' cards open: the bank the slices start in, A-H round, and the pad they go on first (the filled
// pads skipped; shell/slices_to_pads.h).
void step_to_pads_bank(Context& c, int way) {
    auto& ui = c.ui;
    const int banks = int(sampler_banks);
    ui.to_pads_bank = uint8_t((int(ui.to_pads_bank % banks) + way % banks + banks) % banks);
    const unsigned first = slices_first_pad(c.track().pads, ui.to_pads_bank);
    char label[4];
    if (first < sampler_pads) { pad_label(first, label); c.notice(ui::Icon::Pads, std::string("Slices from ") + label); }
    else { pad_label(ui.to_pads_bank * (sampler_pads / sampler_banks), label); c.notice(ui::Icon::Pads, std::string("Full from ") + label); } // no empty pad
}

// Roll on a synth: the pads an octave up or down, and the notes they now play.
void step_octave(Context& c, int way) {
    auto& t = c.track();
    t.octave = int8_t(std::clamp(t.octave + way, 0, 7));
    c.notice(ui::Icon::Keyboard, std::string("Pads ") + note_name(pad_note(c.project, t, 0).key) + "–" + note_name(pad_note(c.project, t, 15).key));
}
} // namespace

void step_slice_page(Context& c, int way) {
    auto& ui = c.ui;
    const unsigned count = ui.slices.count;
    if (!count) { c.notice(ui::Icon::Ban, "No slices"); return; }
    const int pages = int((count + slice_page_pads - 1) / slice_page_pads), was = int(ui.chop_slice / slice_page_pads);
    const int page = std::clamp(was + way, 0, pages - 1);
    if (page != was) { ui.chop_slice = uint8_t(unsigned(page) * slice_page_pads); ui.chop_fine = false; }
    const unsigned first = unsigned(page) * slice_page_pads + 1, last = std::min(count, first + slice_page_pads - 1);
    c.notice(ui::Icon::Scissors, "Slices " + std::to_string(first) + "-" + std::to_string(last));
}

void step_bank(Context& c, int way) {
    auto& t = c.track();
    if (midi_multi(t)) { t.bank = 0; return; }
    int banks = drum_pads(t) ? int(drum_banks) : prog_pads(t) ? int(prog_banks) : int(sampler_banks); // Drums pads: A-D, MIDI's notes 36-99; Prog: A-C
    t.bank = uint8_t((int(t.bank % banks) + way % banks + banks) % banks);
}

void pad_bank_button(Context& c, bool pressed) {
    auto& ui = c.ui;
    if (pressed) { ui.pad_bank = true; ui.pad_bank_used = false; ui.pad_bank_down = c.now; return; }
    if (!ui.pad_bank) return; // its press went elsewhere (a question took it): no step
    ui.pad_bank = false;
    if (!pad_bank_tap(ui, c.now)) return; // held (for a track, a jump, a copy, or just long): no step; only a tap steps
    if (ui.shift) ui.shift_used = true;
    if (ui.page == PageId::TimeCorrect && ui.tc_groove_held && !ui.seq_held) { step_groove_bank(c, ui.shift ? -1 : 1); return; } // B2 GROOVE held
    if (ui.seq_held || ui.page == PageId::Patterns || ui.page == PageId::Scenes || (ui.page == PageId::Song && stock_song())) { step_pattern_bank(c, ui.shift ? -1 : 1); return; } // the patterns' bank (Seq's layer)
    if (ui.page == PageId::Punch) { c.step_punch_bank(ui.shift ? -1 : 1); return; } // the next bank of punches
    if (ui.page == PageId::Mixer) { ui.mixer_bank = ui.mixer_bank ? 0 : 1; return; } // the tracks, or the submixes, buses, input and master
    if (ui.page == PageId::Song && !ui.song_export && !ui.jam_sheet) { song_view_all(c); return; } // issue 60: every lane, or the track's
    if (ui.page == PageId::Chop && ui.sheet_open) { step_to_pads_bank(c, ui.shift ? -1 : 1); return; } // where TO PADS starts
    if (ui.page == PageId::Chop) { step_slice_bank(c, ui.shift ? -1 : 1); return; } // the next sixteen slices
    if (sounds_open(ui)) { sounds_bank_step(c, ui.shift ? -1 : 1); return; } // Step Edit's sounds on the pads: their bank
    if (c.track().engine == EngineKind::Sampler || drum_pads(c.track()) || prog_pads(c.track())) {
        step_bank(c, ui.shift ? -1 : 1);
        if (!stock_controls()) say_bank(c); // the stock app shows nothing but the bank lights
        return;
    }
    if (ui.page == PageId::Roll) step_octave(c, ui.shift ? -1 : 1); // Roll on a synth: −/+ are its pitch
}

bool pad_bank_move(Context& c, int way) {
    auto& ui = c.ui;
    if (!ui.pad_bank || !way || stock_controls()) return false; // the stock app: they keep the page's jobs
    ui.pad_bank_used = true;
    if (ui.page == PageId::TimeCorrect && ui.tc_groove_held && !ui.seq_held) step_groove_bank(c, way); // B2 GROOVE held
    else if (ui.seq_held || ui.page == PageId::Patterns || ui.page == PageId::Scenes) step_pattern_bank(c, way);
    else if (ui.page == PageId::Punch) c.step_punch_bank(way);
    else if (ui.page == PageId::Mixer) ui.mixer_bank = way > 0 ? 1 : 0;
    else if (ui.page == PageId::Chop && ui.sheet_open) step_to_pads_bank(c, way);
    else if (ui.page == PageId::Chop) step_slice_bank(c, way);
    else if (c.track().engine == EngineKind::Sampler || drum_pads(c.track()) || prog_pads(c.track())) { step_bank(c, way); say_bank(c); }
    else c.notice(ui::Icon::Ban, "No pad banks"); // banks: kit, Drums and Prog tracks
    return true;
}

bool track_pad(Context& c, unsigned pad) {
    auto& ui = c.ui;
    if (!tracks_on_pads(ui)) return false;
    if (stock_controls() && ui.copying != UiState::Copying::Tracks) { // the stock app: pads 1-8 are banks A-H, no tracks
        ui.pad_bank_used = true;
        auto& t = c.track();
        if (pad % 16 < sampler_banks && t.engine == EngineKind::Sampler) t.bank = uint8_t(pad % 16);
        return true;
    }
    pad %= track_count;
    if (ui.pad_bank) ui.pad_bank_used = true;
    if (ui.page == PageId::Mixer) ui.mixer_bank = 0; // the mixer shows the track picked
    if (ui.erase && ui.copying != UiState::Copying::Tracks) { // Erase + pad: that track cleared (the stock profile asks first)
        c.select_track(pad);
        if (ui.recording) c.notice(ui::Icon::Ban, "Not in take");
        else if (!track_clearable(c.project.tracks[pad], c.patterns.at[pad])) c.notice(ui::Icon::Ban, "Track " + std::to_string(pad + 1) + " empty");
        else ask(c, UiState::Ask::ClearTrack, int(pad));
        return true;
    }
    if (ui.copying != UiState::Copying::Tracks) { // an empty one: its new track cards; on the mixer only selected (Push opens them)
        c.select_track(pad);
        if (ui.page != PageId::Mixer) offer_new_track(c);
        return true;
    }
    if (ui.copy_from < 0) { // the track to move or copy
        if (!track_clearable(c.project.tracks[pad], c.patterns.at[pad])) { c.notice(ui::Icon::Ban, "Track " + std::to_string(pad + 1) + " empty"); return true; }
        ui.copy_from = int8_t(pad);
        c.select_track(pad);
        return true;
    }
    if (unsigned(ui.copy_from) == pad) return true; // then where it goes
    if (ui.moving) move_track(c, unsigned(ui.copy_from), pad); // the track in hand goes with it
    else copy_track(c, unsigned(ui.copy_from), pad);
    c.select_track(pad);
    ui.stop_copying();
    return true;
}

bool track_soft(Context& c, int key) {
    if (stock_controls()) return false; // the stock app: no track move or copy; the page's keys answer
    bool moving = c.ui.moving;
    auto did = track_key(c.ui, key);
    if (did == TrackKey::Ended) {
        if (moving) c.notice(ui::Icon::Swap, "Move off");
        else c.notice(ui::Icon::Copy, "Copy off");
    }
    if (did == TrackKey::Tracks && c.ui.page != PageId::Mixer) { c.ui.mixer_bank = 0; c.open(PageId::Mixer); } // B1 TRACKS: the mixer, on the tracks
    return did != TrackKey::Ignored;
}

} // namespace melodee
