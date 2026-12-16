// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
// Pad FX (parity phase 7b), as on the MPC: hold pads to punch, up to four at
// once; a fifth bypasses the one engaged first until a newer one lets go.
// B1 (or Push) latches the punch last pressed at its depth; pressed again on
// it, B1 lets go. Pressure is each punch's depth. The MPC's sixteen carry
// their own K1-K3. Flex Beat (Shift + Pad FX): one time effect over the
// master for a bar, from pad 2-16; pad 1 Empty.
#include "melodee/engine/engine_host.h"
#include "melodee/engine/pad_fx_info.h"
#include "melodee/shell/app_profile.h"
#include "melodee/shell/context.h"
#include <algorithm>
#include <cstring>

namespace melodee {
using Type = Command::Type;

uint8_t Context::punch_target_now() const { return uint8_t(project.punch_target ? ui.track : 255); }

// The newest four engaged punches sound, each keeping its slot while it stays among them.
void Context::sync_live() {
    unsigned first = ui.engaged_count > 4 ? ui.engaged_count - 4 : 0;
    auto active = [&](int kind) { for (unsigned n = first; n < ui.engaged_count; ++n) if (ui.engaged[n].kind == kind) return true; return false; };
    for (unsigned s = 0; s < 4; ++s)
        if (ui.punch_slot[s] >= 0 && !active(ui.punch_slot[s])) {
            Command off {Type::PunchOff, punch_target_now()};
            off.position = s + 1;
            send(off);
            close_span(ui.punch_slot[s]);
            ui.punch_slot[s] = -1;
        }
    for (unsigned n = first; n < ui.engaged_count; ++n) {
        const auto& e = ui.engaged[n];
        if (ui.punch_sounding(e.kind)) continue;
        for (unsigned s = 0; s < 4; ++s) {
            if (ui.punch_slot[s] >= 0) continue;
            uint8_t timing = uint8_t(project.punch_snap | project.punch_tail << 4 | (project.punch_quantize ? 0 : 64));
            Command on {Type::PunchOn, punch_target_now(), timing, uint16_t(e.kind), int16_t(e.depth)};
            on.position = s + 1;
            send(on);
            ui.punch_slot[s] = e.kind;
            open_span(e.kind, e.depth);
            break;
        }
    }
}

// Under stock_pad_fx() a punch's depth is 0..127 (EngineHost::punch_depth_of): the press's velocity, then the pad's
// pressure, as the stock app's amount; elsewhere 0..100, K1's depth.
void Context::punch_pad(unsigned pad, bool down, uint8_t velocity) {
    int kind = punch_on_pad(project.punch_bank, pad);
    if (kind < 0) return;
    int at = ui.engaged_at(kind);
    if (down) {
        ui.punch_selected = int8_t(kind);
        if (at >= 0) { ui.engaged[size_t(at)].pad = int8_t(pad); return; } // latched already: pressed again, it is selected
        if (ui.engaged_count == UiState::engaged_capacity) return;
        uint8_t depth = stock_pad_fx() ? uint8_t(velocity ? std::min<unsigned>(velocity, 127) : 127) : project.punch_depth;
        ui.engaged[ui.engaged_count++] = {int8_t(kind), int8_t(pad), false, depth};
        sync_live();
        begin_punch(unsigned(kind), punch_target_now(), depth); // Seq Record into the song: the newest punch
        return;
    }
    if (at < 0) return;
    auto& e = ui.engaged[size_t(at)];
    e.pad = -1;
    if (e.latched) return;
    for (unsigned n = unsigned(at) + 1; n < ui.engaged_count; ++n) ui.engaged[n - 1] = ui.engaged[n];
    --ui.engaged_count;
    sync_live();
    end_punch();
}

void Context::latch_punch() {
    int at = ui.punch_selected >= 0 ? ui.engaged_at(ui.punch_selected) : -1;
    if (at < 0 && stock_pad_fx() && ui.punch_selected >= 0 && ui.engaged_count < UiState::engaged_capacity) {
        // The stock app's: B1 latches the effect in hand whether it is held or not (at the depth K1 of Melodee's sets).
        uint8_t depth = uint8_t(project.punch_depth * 127 / 100);
        ui.engaged[ui.engaged_count++] = {ui.punch_selected, -1, true, depth};
        sync_live();
        begin_punch(unsigned(ui.punch_selected), punch_target_now(), depth);
        return;
    }
    if (at < 0) { notice(ui::Icon::Pads, "Hold punch first"); return; } // then LATCH
    auto& e = ui.engaged[size_t(at)];
    e.latched = !e.latched;
    if (!stock_pad_fx()) notice(ui::Icon::Pin, e.latched ? notice_name(punch_title(PunchKind(e.kind))) + " latched" : std::string("Latch off"));
    if (!e.latched && e.pad < 0) { // not held either: it lets go
        for (unsigned n = unsigned(at) + 1; n < ui.engaged_count; ++n) ui.engaged[n - 1] = ui.engaged[n];
        --ui.engaged_count;
        sync_live();
        end_punch();
    }
}

void Context::punch_release(bool latched_too) {
    unsigned kept = 0;
    for (unsigned n = 0; n < ui.engaged_count; ++n) {
        auto e = ui.engaged[n];
        e.pad = -1;
        if (e.latched && !latched_too) ui.engaged[kept++] = e; // latched punches play on across pages
    }
    bool changed = kept != ui.engaged_count;
    ui.engaged_count = uint8_t(kept);
    if (changed) { sync_live(); end_punch(); }
}

void Context::set_punch_target(unsigned target) {
    if (project.punch_target == target) return;
    punch_release(true); // a new signal: everything lets go
    project.punch_target = uint8_t(target);
    dirty = true; // kept in the project's file; a punch's own commands no longer mark it
    notice(ui::Icon::Route, target ? "Pad FX \xc2\xb7 track" : "Pad FX \xc2\xb7 master");
}

void Context::step_punch_bank(int way) {
    punch_release();
    project.punch_bank = uint8_t((int(project.punch_bank) + int(punch_banks) + way) % int(punch_banks));
    dirty = true; // as set_punch_target()
    static const char* const names[] {"Melodee 1", "Melodee 2", "MPC"};
    notice(ui::Icon::Pads, std::string("Bank ") + names[project.punch_bank % punch_banks]);
}

// Shift + B3: quantize on (while playing, a punch waits for its snap grid's next line, K2 SNAP's) or off (at once).
// Only when punches start: the grid still sets a repeat's slice and a gate's steps, and letting go is at once either way.
void Context::toggle_punch_quantize() {
    project.punch_quantize = !project.punch_quantize;
    dirty = true;
    notice(ui::Icon::Magnet, project.punch_quantize ? "Quantize on" : "Quantize off");
}

bool Context::punch_pressure(unsigned pad, uint8_t value) {
    if (ui.page != PageId::Punch) return false;
    for (unsigned n = 0; n < ui.engaged_count; ++n) {
        auto& e = ui.engaged[n];
        if (e.pad != int(pad)) continue;
        // Latched, it keeps the depth it had: a finger lifting off sends falling pressure down to 0 before the pad lets
        // go, which left a latched punch silent with LATCH lit (issue 122).
        if (e.latched) return true;
        e.depth =stock_pad_fx() ? std::min<uint8_t>(value, 127) // the stock app's: the pressure itself
                                 : uint8_t(value * project.punch_depth / 127); // pressure up to K1's depth
        for (unsigned n = ui.span_count; n-- > 0;) { // the span heard keeps the deepest (pad-fx C)
            auto& span = ui.spans[n];
            if (span.kind != uint8_t(e.kind) || span.until) continue;
            span.depth = span.felt ? std::max(span.depth, e.depth) : e.depth;
            span.felt = true;
            break;
        }
        for (unsigned s = 0; s < 4; ++s)
            if (ui.punch_slot[s] == e.kind) {
                Command depth {Type::PunchDepth, punch_target_now(), 0, 0, int16_t(e.depth)};
                depth.position = s + 1;
                send(depth);
            }
        return true;
    }
    return false;
}

// The stock app's value n of effect mpc to the engine's stock Pad FX (EngineHost::use_stock_pad_fx).
void Context::send_stock_pad_fx(unsigned mpc, unsigned n) {
    Command c {Type::StockPadFxValue, 0, uint8_t(n), uint16_t(mpc)};
    std::memcpy(&c.position, &project.stock_pad_fx.values[mpc][n], sizeof c.position);
    send(c);
}

void Context::set_pad_fx_param(unsigned mpc, unsigned n, int value) {
    if (mpc >= 16 || n >= punch_params) return;
    if (stock_pad_fx() && n < 3) { // the stock app's: `value` its knob's 0..127, kept as its 0..1, Melodee's value from it
        auto& fx = project.stock_pad_fx;
        fx.on = true;
        fx.values[mpc][n] = stock_pad_fx_from_knob(mpc, n, value);
        send_stock_pad_fx(mpc, n);
        value = stock_pad_fx_value(mpc, n, fx.values[mpc][n]);
    }
    const auto& pi = mpc_pad_fx(mpc).params[n];
    if (!pi.label) return;
    project.pad_fx_params[mpc][n] = int16_t(std::clamp<int>(value, pi.min, pi.max));
    send({Type::PunchParam, 0, uint8_t(n), uint16_t(mpc), project.pad_fx_params[mpc][n]});
    dirty = true;
}

// pad-fx C (round 2): a punch heard from the next line of its snap grid (where the engine starts it), while playing;
// quantize off, from now. The first in a later pass of the selected track's pattern begins a new take: the last
// one's punches go, and one still sounding carries on into it from the loop's start.
void Context::open_span(int kind, uint8_t depth) {
    if (!host.playing() || kind < 0) return;
    unsigned snap = project.punch_snap & 3;
    uint32_t grid = project.punch_quantize ? 16 * sixteenth_ticks / (4u << snap) : 1, now = host.ticks();
    uint64_t from = uint64_t((now + grid - 1) / grid) * grid;
    int position = host.position_of(ui.track % track_count);
    if (position >= 0) {
        Speed sp = speed_of(track().speed);
        uint64_t loop = std::max<uint64_t>(uint64_t(pattern().length) * sp.den / sp.num, 1), at = uint64_t(position) * sp.den / sp.num;
        uint64_t pass = now >= at ? now - at : 0; // where this pass began, in the sequencer's ticks
        while (from >= pass + loop) pass += loop;  // the grid line may fall in the next
        if (!ui.span_count || from >= ui.take_until) {
            unsigned left = 0;
            for (unsigned n = 0; n < ui.span_count; ++n)
                if (!ui.spans[n].until) { auto span = ui.spans[n]; span.from = std::max(span.from, pass); ui.spans[left++] = span; }
            ui.span_count = uint8_t(left);
            ui.take_until = pass + loop;
        }
    }
    if (ui.span_count == UiState::span_capacity) { // full: the oldest goes
        std::move(ui.spans.begin() + 1, ui.spans.end(), ui.spans.begin());
        --ui.span_count;
    }
    ui.spans[ui.span_count++] = {from, 0, uint8_t(kind), punch_target_now(), depth, uint8_t(snap), uint8_t(project.punch_tail % 3), false};
}

void Context::close_span(int kind) {
    for (unsigned n = ui.span_count; n-- > 0;) {
        auto& span = ui.spans[n];
        if (span.kind != uint8_t(kind) || span.until) continue;
        span.until = std::max<uint64_t>(host.ticks(), span.from); // let go before its grid line: nothing heard
        return;
    }
}

// B3 KEEP: the take (the last punches heard, up to a pass of the selected track's pattern) kept in that pattern
// where it fell (as its speed plays it), beside what it kept before; the spans kept go, one still sounding carries
// on from now. A punch held across the loop point is kept in two parts (heard_punches), counted as the one it was.
void Context::keep_punches() {
    unsigned t = ui.track % track_count, n = track().pattern % pattern_count;
    int position = host.position_of(t);
    if (!host.playing()) { notice(ui::Icon::Play, "Play first"); return; } // then punch, then KEEP
    if (position < 0) { notice(ui::Icon::Ban, "Track not playing"); return; } // an empty track, or no clip of it in the song
    auto& pattern = patterns.at[t][n];
    Speed sp = speed_of(track().speed);
    auto written = [&](uint64_t ticks) { return ticks * sp.num / sp.den; }; // the sequencer's ticks as the pattern's
    std::array<PunchSpan, UiState::span_capacity> spans;
    for (unsigned k = 0; k < ui.span_count; ++k) {
        spans[k] = ui.spans[k];
        spans[k].from = written(spans[k].from);
        if (spans[k].until) spans[k].until = written(spans[k].until);
    }
    auto heard = heard_punches(spans.data(), ui.span_count, written(host.ticks()), uint32_t(position), pattern.length);
    unsigned added = 0, parts = 0; // parts: the second parts among them
    for (size_t k = 0; k < heard.size(); ++k) {
        if (std::find(pattern.punches.begin(), pattern.punches.end(), heard[k]) != pattern.punches.end()) continue;
        ++added;
        parts += k && !heard[k].tick && heard[k - 1].tick + heard[k - 1].length == pattern.length && heard[k].kind == heard[k - 1].kind;
    }
    if (!added) {
        if (heard.empty()) notice(ui::Icon::Pads, "Punch first"); // then KEEP
        else notice(ui::Icon::Ban, "Kept already");
        return;
    }
    if (pattern.punches.size() >= max_pattern_punches) { notice(ui::Icon::Pads, std::to_string(max_pattern_punches) + " punches max"); return; }
    edit_pattern(t, n, "Keep punches", [&] {
        for (const auto& k : heard)
            if (pattern.punches.size() < max_pattern_punches && std::find(pattern.punches.begin(), pattern.punches.end(), k) == pattern.punches.end())
                pattern.punches.push_back(k);
        std::stable_sort(pattern.punches.begin(), pattern.punches.end(), [](const PatternPunch& a, const PatternPunch& b) { return a.tick < b.tick; });
        sync_pattern(t, n);
    });
    unsigned left = 0;
    uint64_t now = host.ticks();
    for (unsigned k = 0; k < ui.span_count; ++k)
        if (!ui.spans[k].until) { auto span = ui.spans[k]; span.from = std::max(span.from, now); ui.spans[left++] = span; }
    ui.span_count = uint8_t(left);
    added = std::max(added - parts, 1u);
    notice(ui::Icon::Check, added == 1 ? std::string("Punch kept") : std::to_string(added) + " punches kept");
}

// Erase + pad on Pad FX (pad-fx C): the pad's punch taken out of the selected track's pattern wherever it is kept.
void Context::erase_kept_punch(unsigned pad) {
    int kind = punch_on_pad(project.punch_bank, pad);
    if (kind < 0) return;
    unsigned t = ui.track % track_count, n = track().pattern % pattern_count;
    auto& punches = patterns.at[t][n].punches;
    auto is = [&](const PatternPunch& e) { return e.kind == uint8_t(kind); };
    std::string name = punch_title(PunchKind(kind));
    if (std::none_of(punches.begin(), punches.end(), is)) { notice(ui::Icon::Ban, notice_name(name) + " not kept"); return; }
    edit_pattern(t, n, "Erase punches", [&] {
        punches.erase(std::remove_if(punches.begin(), punches.end(), is), punches.end());
        sync_pattern(t, n);
    });
    notice(ui::Icon::Trash, notice_name(name) + " erased");
}

void Context::erase_punches() {
    unsigned t = ui.track % track_count, n = track().pattern % pattern_count;
    if (patterns.at[t][n].punches.empty()) return;
    edit_pattern(t, n, "Erase punches", [&] { patterns.at[t][n].punches.clear(); sync_pattern(t, n); });
    notice(ui::Icon::Trash, "Punches erased");
}

// Seq Record: the pad on the selected track's FLEX BEAT lane, where it is heard (the next sixteenth while Quantize is on
// and it starts one, in the pattern's own ticks). The lane starts each pass Empty: one still looping as the pattern
// comes round gets a point on the start too (flex_take_tick()).
void Context::record_flex(unsigned pad) {
    const unsigned t = ui.track % track_count, n = track().pattern % pattern_count;
    ui.learn_lane = int16_t(motion_flex); ui.learn_track = uint8_t(t); // a lane Motion's draw mode can begin
    if (!ui.recording || !host.playing() || host.count_in() || frozen(t)) return;
    if (flex_take.on && flex_take.start && flex_take.track == t && flex_take.pattern == n) // picked again before it came round
        patterns.at[t][n].erase_point(0, motion_flex, 0);
    const Speed sp = speed_of(track().speed);
    const uint32_t snap = pad && project.flex.quantize ? std::max<uint32_t>(uint32_t(uint64_t(sixteenth_ticks) * sp.num / sp.den), 1) : 0;
    record_motion(int(motion_flex), int(pad), snap);
    flex_take = {pad != 0, false, uint8_t(t), uint8_t(n)};
}

void Context::flex_take_tick() {
    auto& take = flex_take;
    if (!take.on) return;
    if (!ui.recording || !host.playing() || ui.track % track_count != take.track || track().pattern % pattern_count != take.pattern) { take.on = false; return; }
    if (free_take.track == int(take.track) && free_take.pattern == int(take.pattern)) return; // a Free take grows on: no end yet
    const int at = host.position_of(take.track);
    auto& p = patterns.at[take.track][take.pattern];
    if (at < 0 || !p.length) return;
    // A tenth of a second before the end: written as it comes round, the point would be late (the lane, Empty on the
    // start, has let the effect go by then).
    const Speed sp = speed_of(track().speed);
    const uint32_t ahead = std::max<uint32_t>(uint32_t(uint64_t(tempo_now()) * ticks_per_quarter * sp.num / (6000u * sp.den)), 2);
    if (uint32_t(at) % p.length + ahead < p.length) {
        if (take.start) take.on = false; // round: it plays on from its point
        return;
    }
    if (take.start) return;
    const unsigned playing = host.flex_playing();
    if (!playing || !project.flex.mode || p.point_at(0, motion_flex, 0)) return; // ended, a One Shot playing its bar out, or there already
    MotionPoint m;
    m.param = uint8_t(motion_flex); m.value = int16_t(playing);
    if (!p.write_motion(m)) return;
    take.start = true;
    sync_motion(take.track, take.pattern);
}

// Flex Beat.
void Context::flex_pad(unsigned pad) {
    send({Type::FlexBeat, 0, 0, 0, int16_t(pad % flex_pads)});
    ui.flex_chosen = uint8_t(pad % flex_pads);
    if (!stock_flex_beat()) record_flex(pad % flex_pads);
    if (stock_flex_beat()) { project.flex.pad = uint8_t(pad % flex_pads + 1); return; } // as the stock app: no notice
    if (pad && !host.playing()) notice(ui::Icon::Play, "Play first"); // Flex Beat plays with the sequencer
}

void Context::set_flex(unsigned what, int value) {
    auto& f = project.flex;
    switch (what) {
    case 1: f.mode = uint8_t(value != 0); value = f.mode; break;
    case 2: f.mix = uint8_t(std::clamp(value, 0, 100)); value = f.mix; break;
    case 3: f.quantize = value != 0; value = f.quantize; break;
    default: return;
    }
    send({Type::FlexBeat, 0, 0, uint16_t(what), int16_t(value)});
    if (what == 2 && !stock_flex_beat()) record_motion(int(motion_flex_mix), value);
    dirty = true;
}

} // namespace melodee
