// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#include "melodee/shell/fader.h"
#include "melodee/engine/midi_engine.h"
#include "melodee/shell/ask.h"
#include "melodee/shell/context.h"
#include "melodee/shell/fader_job.h"
#include "melodee/shell/stock_fader.h"
#include "melodee/shell/stock_seq.h"
#include "melodee/shell/takeover.h"
#include <algorithm>
#include <cstdlib>

namespace melodee {
namespace {

// Which value the fader drives, for takeover: the card, and for a pad's
// own value which pad (the last hit), so another pad is picked up afresh.
uint32_t job_key(const Context& c, const FaderJob& job) {
    if (!job.binding.bound()) return 0;
    uint32_t key = job.binding.key(c.ui.track);
    int lane = binding_lane(c.project.tracks[c.ui.track % track_count], job.binding);
    if (lane >= 0) key ^= uint32_t(lane_pad(lane)) << 8; // a pad's own value: which pad (0 for the rest)
    return key;
}

// The takeover the job goes by: Settings' Fader takeover, but a pitch bend always picks up (from its middle).
Takeover takeover_of(const Context& c, const FaderJob& job) { return job.bend ? Takeover::Pickup : c.ui.settings.fader_takeover; }

// A new value to drive, or the value moved by something else (a knob, an
// undo, a bend gone back to the middle) since the fader last drove it: the
// fader takes it over afresh. `before`: where it reaches (fader_reach()).
void check_takeover(Context& c, const FaderJob& job, int before) {
    auto& fader = c.ui.fader;
    uint32_t key = job_key(c, job);
    const auto& b = job.binding;
    if (fader.bound != key) {
        fader.bound = key;
        fader.scaled = -1;
        fader.engaged = takeover_of(c, job) == Takeover::Instant || takeover_meets(before, b);
        return;
    }
    if (fader.engaged && b.bound() && before >= 0) { // where the fader sits still names the value, within a step of the card
        int slack = std::max(2, 127 / std::max(1, b.max - b.min));
        if (std::abs(before - int(b.fraction() * 127 + 0.5f)) > slack) { fader.engaged = false; fader.scaled = -1; }
    }
}

// The Motion lane the fader's value lands in: binding_lane()'s, or the track's mix lanes (its level, pan, sends),
// which Context::apply records too.
int fader_lane(const Track& track, const Binding& b) {
    switch (b.kind) {
    case Binding::Kind::Level: return motion_lane(motion_level);
    case Binding::Kind::Pan: return motion_lane(motion_pan);
    case Binding::Kind::Send: return motion_lane(motion_send(unsigned(b.id) % bus_count));
    default: return binding_lane(track, b);
    }
}

// Erase + fader (as on the MPC): the lane of what it drives (the stock profile asks first, shell/ask.h).
void erase_lane(Context& c, const FaderJob& job) {
    const auto& track = c.track();
    int lane = fader_lane(track, job.binding);
    if (lane < 0) { c.notice(ui::Icon::Ban, "No motion lane"); return; } // for the fader here
    if (c.pattern().has_lane(lane_param(lane), lane_pad(lane) % sampler_pads))
        ask(c, UiState::Ask::EraseLane, lane);
    else c.notice(ui::Icon::Ban, "No motion \xc2\xb7 " + notice_name(lane_name(track, lane, &c.project)));
}
// The stock app's fader (shell/stock_fader.h): a new card, another pad, or the value moved by something else since the
// fader last set it ends the takeover (its last place kept); then the stock app's SoftTakeover.
void stock_move(Context& c, const FaderJob& job, int before, int position) {
    auto& pot = c.ui.fader;
    const auto& b = job.binding;
    if (!b.bound()) return;
    const unsigned target = c.ui.settings.stock_fader_target % stock_fader_targets;
    uint32_t key = b.key(c.ui.track);
    if (job.pad) key ^= uint32_t(c.track().last_pad % sampler_pads + 1) << 18;
    if (pot.bound != key || ((pot.engaged || pot.scaled >= 0) && pot.set != b.value)) {
        pot.bound = key;
        pot.engaged = false;
        pot.scaled = -1;
        pot.set = b.value;
    }
    float place = 0;
    if (!stock_takeover_move(c.ui.settings.fader_takeover, pot, before, position, stock_fader_place(target, b), place)) return;
    const int to = stock_fader_value(target, b, place);
    pot.set = to;
    c.ui.fader_moved_at = c.now; // the page's card for it shows the value, as a pot's turn
    if (to != b.value) c.apply(b, to);
}
} // namespace

void fader_move(Context& c, int value, bool syncing) {
    auto& ui = c.ui;
    int before = ui.fader.position;
    ui.fader.position = int16_t(value);
    auto job = fader_job(c.project, ui);
    bool live = !c.show_drawn(job.binding); // its value as the page shows it, for takeover; drawing on Motion: a bend point set, the track's bend left alone
    before = fader_reach(job, before); // a bend's wide middle: where the fader reaches, not where it sits
    if (stock_fader()) { // the stock app's (shell/stock_fader.h)
        if (syncing || ui.ask != UiState::Ask::None) return;
        if (ui.erase) ui.erase_used = true;
        if (stock_sequencer() && ui.page == PageId::StepEdit) { stock_step_fader(c, value); return; }
        stock_move(c, job, before, value);
        return;
    }
    int reach = fader_reach(job, value);
    check_takeover(c, job, before);
    if (syncing) return; // where it sits at start: nothing moves
    ui.fader_moved_at = c.now;
    if (ui.erase) ui.erase_used = true; // Erase + fader: its release deletes nothing
    if (ui.ask != UiState::Ask::None) return; // a question open: the fader waits, as the pots do
    if (stock_sequencer() && ui.page == PageId::StepEdit && !ui.erase) { stock_step_fader(c, value); return; } // the stock app's: the note in hand's place in its step
    if (!job.binding.bound()) return;
    if (ui.erase) { erase_lane(c, job); return; }
    int to = 0;
    if (takeover_move(takeover_of(c, job), ui.fader, before, reach, job.binding, to)) {
        c.apply(job.binding, to);
        if (job.bend && live) c.fader_bent = uint16_t(c.fader_bent | 1u << (ui.track % track_count));
    }
}

void fader_check(Context& c) {
    if (stock_fader()) return; // the stock app's: its takeover is checked as the fader moves (stock_move())
    auto job = fader_job(c.project, c.ui);
    c.show_drawn(job.binding);
    check_takeover(c, job, fader_reach(job, c.ui.fader.position));
}

void fader_rest(Context& c) {
    if (!c.fader_bent || c.now - c.ui.fader_moved_at < bend_rest_ms) return;
    for (unsigned t = 0; t < track_count; ++t) {
        if (!((c.fader_bent >> t) & 1) || c.holds_notes(t)) continue;
        c.fader_bent = uint16_t(c.fader_bent & ~(1u << t));
        auto& track = c.project.tracks[t];
        bool here = t == c.ui.track % track_count; // Seq Record keeps the return on the selected track's lane
        if ((track.engine == EngineKind::Plugin || track.engine == EngineKind::Keygroup) && track.bend) {
            track.bend = 0;
            c.send({Command::Type::Bend, uint8_t(t), 0, 0, 0});
            if (here) c.record_motion(int(motion_bend), 0);
        } else if (track.engine == EngineKind::Midi && track.params[midi_track::Bend]) {
            c.set_param(t, midi_track::Bend, 0);
            if (here) c.record_motion(midi_track::Bend, 0);
        }
    }
}

void set_fader_target(Context& c, unsigned target) {
    auto& t = c.track();
    if (!t.used() || target >= fader_targets) return;
    if (!fader_takes(t.engine, FaderTarget(target))) {
        c.notice(ui::Icon::Ban, FaderTarget(target) == FaderTarget::PitchBend ? "Plug-in or MIDI" : "Kit tracks only");
        return;
    }
    assign_fader_target(t, FaderTarget(target)); // pinned: a knob on another page leaves it (issue 57)
    c.notice(ui::Icon::Fader, notice_name(fader_target_name(FaderTarget(target))) + " pinned");
}

void learn_fader(Context& c, const Binding& card, unsigned pot) {
    if (stock_fader()) return; // the stock app's fader keeps its one target
    auto& t = c.track();
    if (!t.used() || c.ui.settings.fader_lock) return; // Fader lock: a pot turned leaves the fader where it is
    // Motion's card (Binding::Kind::MotionLane): the lane's own card, the one its turn turns (Context::apply)
    const Binding b = card.kind == Binding::Kind::MotionLane ? lane_binding(t, c.ui.track % track_count, int(card.id), &c.project, true) : card;
    auto learned = fader_follow(t, c.ui.track, b, c.ui.page == PageId::FaderPage);
    if (!learned.learned()) return; // not one of the track's values (a tempo, a pattern's length, a bus's effect): it keeps what it has
    learned.pot = uint8_t(pot % 3);
    t.fader_learned = learned;
}

void step_fader_target(Context& c, int delta) { // over the targets the track can take, in fader_order, from the one it has
    auto& t = c.track();
    if (!t.used() || delta == 0) return;
    if (c.ui.settings.fader_lock) { c.notice(ui::Icon::Lock, "Fader lock on"); return; }
    int at = int(fader_place(fader_target(t))), step = delta > 0 ? 1 : -1;
    for (int left = std::abs(delta); left > 0; --left)
        for (int n = at + step; n >= 0 && n < int(fader_targets); n += step)
            if (fader_takes(t.engine, fader_order[n])) { at = n; break; }
    set_fader_target(c, unsigned(fader_order[at]));
}

void toggle_fader_lock(Context& c) {
    c.change_setting(Settings::FaderLock, 1); // kept on the card with Melodee's settings
    c.notice(ui::Icon::Lock, c.ui.settings.fader_lock ? "Fader lock on" : "Fader lock off");
}

void toggle_fader_pin(Context& c) {
    auto& t = c.track();
    if (!t.used()) return;
    t.fader_pin = !t.fader_pin;
    c.notice(ui::Icon::Fader, t.fader_pin ? "Fader pinned" : "Fader follows pots");
}

void stock_fader_pick(Context& c, unsigned target) {
    auto& s = c.ui.settings;
    if (target >= stock_fader_targets || s.stock_fader_target == target) return;
    s.stock_fader_target = uint8_t(target);
    c.settings_save_at = std::max<uint32_t>(c.now, 1) + 1000; // into the stock app's settings file, in place
}

void stock_fader_toggle(Context& c) {
    c.ui.settings.stock_fader_on = !c.ui.settings.stock_fader_on;
    c.settings_save_at = std::max<uint32_t>(c.now, 1) + 1000;
}

void toggle_fader(Context& c) {
    auto& t = c.track();
    if (!t.used()) return;
    t.fader_on = !t.fader_on;
    c.notice(ui::Icon::Fader, t.fader_on ? "Fader on" : "Fader off");
}

} // namespace melodee
