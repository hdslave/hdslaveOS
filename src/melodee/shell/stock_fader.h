// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#pragma once
#include "melodee/model/fader.h"
#include "melodee/shell/bindings.h"
#include "melodee/shell/settings.h"
#include "melodee/shell/ui_state.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

// The fader as the stock app's (app_profile stock_fader; sample-purist reference/session-1/FINDINGS.md, "The fader"):
// one target for the app, the settings file's AC50FaderProperties.TargetMapping (Settings::stock_fader_target, 0-6 in
// FaderTarget's first seven: Pad Volume, Pad Pan, Pad Tune, Pad Amp Attack, Pad Amp Decay, Pad Filter Cutoff, Kit
// Volume) and .Enabled (Settings::stock_fader_on), on the selected pad on every page; its takeover the stock app's
// SoftTakeover (stock_takeover_move). Pure, for the test.
namespace melodee {

constexpr unsigned stock_fader_targets = 7;

// The target's name on the Fader page: "Pad Amp Release" for Decay while the pad plays Note On.
inline const char* stock_fader_name(unsigned target, bool note_on) {
    static const char* const names[stock_fader_targets] {"Pad Volume", "Pad Pan", "Pad Tune", "Pad Amp Attack", "Pad Amp Decay",
                                                         "Pad Filter Cutoff", "Kit Volume"};
    if (target == unsigned(FaderTarget::PadDecay) && note_on) return "Pad Amp Release";
    return names[target % stock_fader_targets];
}

// The value's place for the fader (0..1) of card `b` for target `target`: the card's fraction, but Pan's turned over
// (the stock fader's top is 50L).
inline float stock_fader_place(unsigned target, const Binding& b) {
    const float f = b.fraction();
    return target == unsigned(FaderTarget::PadPan) ? 1.0f - f : f;
}

// The card's value the fader's place `x` (0..1) asks for: the nearest step, Tune's semitones cut toward 0
// (trunc((x - 0.5) x 48)), Pan turned over.
inline int stock_fader_value(unsigned target, const Binding& b, float x) {
    x = std::clamp(x, 0.0f, 1.0f);
    if (target == unsigned(FaderTarget::PadTune)) return std::clamp(int((x - 0.5f) * 48.0f), b.min, b.max);
    if (target == unsigned(FaderTarget::PadPan)) x = 1.0f - x;
    return b.min + int(std::lround(x * float(b.max - b.min)));
}

// One fader move from `before` to `position` (0..127; before -1: none seen yet) over a value at place `p` (0..1), by
// the stock app's SoftTakeover (0x1a4b330): returns true and the new place in `out` when the value changes.
// Instant: the fader's place. Pickup: once it crosses the value, or lands within 8 of it moving up at or over it or
// moving down at or under it (any way before a first move), the value follows (`pot.engaged`). Scaled: the value moves
// the fader's way by the move times max(room left for the value / room left for the fader, 0.15), carried unrounded in
// `pot.scaled`. The caller ends a takeover (engaged false, scaled -1) when the value or the card changes otherwise.
inline bool stock_takeover_move(Takeover mode, Pot& pot, int before, int position, float p, float& out) {
    const float x = float(std::clamp(position, 0, 127)) / 127.0f;
    if (mode == Takeover::Instant) { pot.engaged = true; out = x; return true; }
    if (mode == Takeover::Scaled) {
        if (before < 0 || position == before) return false;
        const float last = float(before) / 127.0f;
        float d = x - last;
        const float base = pot.scaled >= 0 ? pot.scaled : p;
        const float room_fader = d > 0 ? 1.0f - last : last, room_value = d > 0 ? 1.0f - base : base;
        if (room_fader > 0) {
            const float ratio = room_value / room_fader;
            d *= ratio > 0.15f ? ratio : 0.15f;
        }
        out = std::clamp(base + d, 0.0f, 1.0f);
        pot.scaled = out;
        return true;
    }
    if (!pot.engaged) { // Pickup
        const int way = before < 0 ? 0 : position > before ? 1 : position < before ? -1 : 0;
        const bool passed = before < 0 || way == 0 || (way > 0 && p <= x) || (way < 0 && p >= x);
        const int at = int(std::floor(p * 127.0f + 0.5f)), low = std::max(0, at - 8), high = std::min(127, at + 8);
        bool met = passed && position >= low && position <= high;
        if (!met && before >= 0) {
            const double was = double(before) / 127.0;
            met = (double(p) - was) * (double(p) - double(x)) <= 0;
        }
        if (!met) return false;
        pot.engaged = true;
    }
    out = x;
    return true;
}

// The fader light's brightness for the target (0..1): the value's place, for Pan and Tune its nearness to the middle
// (Tune over the stock app's ±36 semitones: 24 is a third).
inline float stock_fader_brightness(unsigned target, const Binding& b) {
    if (!b.bound()) return 0;
    if (target == unsigned(FaderTarget::PadTune)) return std::clamp(1.0f - float(std::abs(b.value)) / 36.0f, 0.0f, 1.0f);
    const float f = std::clamp(b.fraction(), 0.0f, 1.0f);
    if (target == unsigned(FaderTarget::PadPan)) return 1.0f - std::fabs(f - 0.5f) * 2.0f;
    return f;
}

// The light's colour for the target, 8 bits a channel (0xRRGGBB).
inline uint32_t stock_fader_colour(unsigned target) {
    switch (FaderTarget(target)) {
    case FaderTarget::PadTune: return 0xa000ff;
    case FaderTarget::PadAttack: return 0x3f1200;
    case FaderTarget::PadDecay: return 0x00ff00;
    case FaderTarget::PadCutoff: return 0x00ff7f;
    default: return 0xffffff;
    }
}

// A channel of the light (0..127): the colour's 8 bits at the brightness, halved.
inline uint8_t stock_fader_channel(uint32_t colour, unsigned shift, float brightness) {
    const float c = float((colour >> shift) & 0xff);
    return uint8_t(int(std::lround(c * std::clamp(brightness, 0.0f, 1.0f))) >> 1);
}

} // namespace melodee
