// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#pragma once
#include "melodee/model/fader.h"
#include "melodee/shell/bindings.h"
#include "melodee/shell/ui_state.h"

// What the fader does on the page in view (parity phase 8), as a card like
// a knob's, so the shell moves it through the same Context::apply (and Motion
// records it in the same lanes) and the screen and the fader light read it.
// Pages with an obvious job take it over (Kerem, open question 2): Mix the
// selected track's level, Sends its send, Knob FX slides from its setting
// A to B (round 2), the Compressor its amount, Flex Beat its mix, the sample
// browser its preview's level (Step Edit, step entry since round 2, has
// none: Roll's Shift + K1 nudges a note).
// Everywhere else the track's own target (the Fader page, Shift + Pad 9),
// unless it is off. Fader lock (Settings::fader_lock) goes over all of it but the mixer's: the last pad hit's volume
// (a track with no pads, its level), whatever the page, the pots turned and the track's target.
// Plain functions of the project and the interface, for the test.
namespace melodee {

struct FaderJob {
    enum class Source : uint8_t { None, Target, Page };
    Source source = Source::None; // None: the track's target is off (or it has no track)
    Binding binding;              // the value; unbound for a pad target with no sample on the last pad
    bool centred = false;         // a value either side of a middle (pan, tune): the light is brightest there
    bool learned = false;         // Target: the pot it learned (fader C), not one of the eight
    bool pad = false;             // Target: the last pad hit's own value (its name carries the pad)
    bool bend = false;            // a pitch bend (a plug-in's, a MIDI track's BEND): a wide middle, Pickup, springs back
    bool locked = false;          // Target: set by Fader lock, not by the track's target
};

// Pitch bend on the fader (Kerem): the middle `bend_snap` places either side of 64 are no bend, the rest of the
// travel spread over the bend's range so nothing jumps at the edge of that middle; it always picks up (from the
// middle once it sprang back), and goes back to the middle `bend_rest_ms` after the fader last moved, once no
// note is held on its track.
constexpr int bend_snap = 10;
constexpr uint32_t bend_rest_ms = 1000;
// Where the fader at `position` (0..127) reaches for `job`: itself, or for a bend the place its value sits at.
int fader_reach(const FaderJob& job, int position);
bool is_bend(const Track& track, const Binding& b); // a plug-in's PITCH BEND or a MIDI track's BEND

FaderJob fader_job(const Project& project, const UiState& ui);
// The track's own target as a card (whatever the page): pad values of the last pad hit.
Binding fader_target_binding(const Track& track, FaderTarget target);
// The stock app's target 0-6 (shell/stock_fader.h) as a card, on the last pad whether it holds a sample or not; under
// app_profile stock_steps at the stock app's steps (stock_card()).
Binding stock_fader_binding(const Track& track, unsigned target);
// Fader C (round 2): what the fader can learn from a card turned on track `t`
// (one of its values: an engine parameter, an effect's on its chain, a kit
// pad's own value, the mod wheel, its level, pan or a send); None for the
// rest. And the card it is now: unbound where it no longer is one (another
// engine, the effect gone), or a pad's value with no sample on the last pad.
FaderLearned fader_learnable(const Track& track, unsigned t, const Binding& b);
// A target chosen by hand with the Fader page's encoder holds (issue 57: FILTER, ECHO and SPACE took a chosen target
// away): it pins, as B2 PIN does, until B2 lets the knobs take it again.
void assign_fader_target(Track& track, FaderTarget target);
// What a turned pot moves the fader to (fader C): none while PIN holds it, except on the Fader page, whose K1-K3
// (the track's favourites) are there to choose from.
FaderLearned fader_follow(const Track& track, unsigned t, const Binding& b, bool on_fader_page);
Binding fader_learned_binding(const Track& track, unsigned t);
bool fader_learned_pad(const FaderLearned& learned); // a kit pad's own value (it follows the last pad hit)
// How bright the fader light is for the job, 0..1: the value's place, or its
// nearness to the middle for pan and tune; 0 with no job.
float fader_light_level(const FaderJob& job);
// Round 3 (fader readout B): which of the page's K1-K3 shows the value the fader drives, 0-2, or -1 where none
// does. That card says the fader moved; with none the header does (pages/overlays.cpp).
int fader_twin(const FaderJob& job, const std::array<Binding, 3>& cards);

} // namespace melodee
