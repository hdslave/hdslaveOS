// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
// FADER (Shift + Pad 9; round 2, fader C "learn from a pot"): what the
// fader moves on the selected track. No list: turn any pot (here the
// track's favourites, or on any page) and the fader takes that value, any
// of the track's, not just eight; without PIN it follows the pot turned
// last. The wheel (or Minus / Plus) walks the stock targets instead: the
// MPC's eight (Pad Volume, Pan, Tune, Attack, Decay / Release, Cutoff, Kit
// Volume, Mod Wheel; worded Pad Level and Kit Level here as Melodee's cards,
// the stock profile's own names in shell/stock_fader.h; a synth has the mod wheel alone), Pitch Bend on a
// plug-in or MIDI track, then the track's Level, Pan and Sends A-D on every
// track (model/fader.h fader_order), and a pot turned after takes over
// again. B1 LOCK (Settings::fader_lock, for every track): the last pad's
// volume on every page but the mixer, a track with no pads its level; PIN and
// FADER go while it holds. B2 PIN, B3 the fader off and on for the track
// (pages with a job of their own keep it). The pads play, so a hit picks the pad.
// Picture: the pot it follows in that pot's shade (a stock target: its
// glyph), its name and value, a dashed arrow (the pin on it while PIN holds,
// the lock while LOCK does) to the fader, hollow where the hand still has to
// reach the value.
#include "melodee/model/fader.h"
#include "melodee/pages/common.h"
#include "melodee/pages/pages.h"
#include "melodee/shell/fader.h"
#include "melodee/shell/fader_job.h"
#include <algorithm>

namespace melodee {
namespace {
using namespace ui;

Icon target_icon(FaderTarget t) { // the stock targets' glyphs
    static const Icon icons[] {Icon::Speaker, Icon::Swap, Icon::Note, Icon::Dynamics, Icon::Dirt, Icon::Tone, Icon::Pads, Icon::Wheel,
                               Icon::Sliders, Icon::Swap, Icon::Route, Icon::Route, Icon::Route, Icon::Route, Icon::Slide};
    static_assert(sizeof(icons) / sizeof(icons[0]) == fader_targets, "a glyph for each target");
    return unsigned(t) < fader_targets ? icons[unsigned(t)] : Icon::Fader;
}

void draw(Paint& p, const Snapshot& s) {
    const auto& t = s.track();
    auto c = colour_of(s);
    bool lock = s.ui.settings.fader_lock;
    bool on = (t.fader_on || lock) && t.used();
    Header h = header_of(s);
    h.left.push_back(pill(Icon::Fader, "FADER"));
    h.right.push_back(tag_of(s, s.ui.track));
    SoftKeys keys {{"LOCK", lock ? "" : "PIN", lock ? "" : "FADER"}, -1, c}; // Shift + Pad 9 again closes (docs/HUBS_PLAN.md T-a)
    keys.toggles = lock ? 1 : 1 | 2 | 4;
    keys.lit = uint8_t(lock ? 1 : ((t.fader_pin ? 2 : 0) | (on ? 4 : 0)));
    frame(p, s, keys, h);

    auto job = fader_job(s.project, s.ui);
    auto shown = fader_shown(s);
    bool learned = job.source == FaderJob::Source::Target && job.learned;
    auto shade = learned ? knob_shade(s.ui.track, t.fader_learned.pot) : c;
    auto ink = on && shown.value ? shade : colour::dim;

    // What it follows: the pot's knob in its shade, or the stock target's glyph; its name and value under it.
    constexpr float gx = 72, gy = 74, gs = 44, cx = gx + gs / 2;
    auto target = job.locked ? (job.pad ? FaderTarget::PadVolume : FaderTarget::TrackLevel) : fader_target(t);
    icon(p, learned ? Icon::Knob : target_icon(target), gx, gy, gs, ink, 1.5f);
    juce::String name = shown.off ? juce::String("Off") : name_case(shown.what);
    auto title = plain(on ? colour::text : colour::mid, type::list, Weight::SemiBold);
    p.text(name, cx - 70, gy + gs + 6, 140, 18, p.fit(name, title, 140, type::floor), juce::Justification::centred);
    if (shown.value) {
        juce::String value = shown.card.value + (shown.card.unit.isNotEmpty() ? " " + shown.card.unit : juce::String());
        p.text(value, cx - 70, gy + gs + 24, 140, 15, plain(shown.waiting ? colour::mid : colour::sec, type::body), juce::Justification::centred);
    }
    if (!learned && on && !lock) { // the targets the wheel walks on this track, in its order, the one it has lit
        unsigned count = 0;
        for (auto target : fader_order) count += fader_takes(t.engine, target);
        constexpr float dot = 4, gap = 5;
        float x = cx - (count * dot + (count - 1) * gap) / 2;
        for (auto target : fader_order) {
            if (!fader_takes(t.engine, target)) continue;
            p.fill(x, gy + gs + 45, dot, dot, target == fader_target(t) ? colour::text : colour::line, 2);
            x += dot + gap;
        }
    }

    // The dashed arrow to the fader; PIN or LOCK sits on it while it holds.
    constexpr float ax0 = 132, ax1 = 222, ay = gy + gs / 2;
    bool held = lock || t.fader_pin;
    if (on) {
        juce::Path line;
        if (held) { line.startNewSubPath(ax0, ay); line.lineTo(166, ay); line.startNewSubPath(188, ay); line.lineTo(ax1, ay); }
        else { line.startNewSubPath(ax0, ay); line.lineTo(ax1, ay); }
        juce::Path dashed;
        const float dashes[] {2, 4};
        juce::PathStrokeType(1.5f).createDashedStroke(dashed, line, dashes, 2);
        p.g.setColour(colour::dim);
        p.g.fillPath(dashed);
        juce::Path head;
        head.startNewSubPath(ax1 - 6, ay - 6); head.lineTo(ax1, ay); head.lineTo(ax1 - 6, ay + 6);
        p.g.strokePath(head, juce::PathStrokeType(1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        if (held) icon(p, lock ? Icon::Lock : Icon::Pin, 170, ay - 7, 14, colour::text, 1.5f);
    }

    // The fader: its slot, the value filled up to a cap in the shade; while it waits to pick the value up
    // (takeover), where the hand has it, hollow, and an arrow the way to move.
    constexpr float sx = 241, top = 52, slot_h = 124;
    p.fill(sx + 9, top, 6, slot_h, colour::line, 3);
    if (on && job.bend) { // a pitch bend's wide middle: no bend anywhere in it
        float zone = slot_h * float(2 * bend_snap + 1) / 127.0f;
        p.fill(sx + 5, top + slot_h / 2 - zone / 2, 14, zone, colour::line, 3);
    }
    if (shown.value && on) {
        float level = std::clamp(shown.card.fill, 0.0f, 1.0f), at = top + slot_h * (1 - level);
        if (shown.card.bipolar) p.fill(sx + 2, top + slot_h / 2 - 0.5f, 20, 1, colour::mid);
        p.fill(sx + 9, at, 6, top + slot_h - at, shade.withAlpha(0.35f), 3);
        p.fill(sx, at - 4.5f, 24, 9, shade, 2);
        if (shown.waiting) {
            float hand = top + slot_h * (1 - std::clamp(shown.card.pot, 0.0f, 1.0f));
            p.g.setColour(colour::mid);
            p.g.drawRoundedRectangle(sx + 0.5f, hand - 4, 23, 8, corner(2), 1.2f);
            float mid = (hand + at) / 2;
            icon(p, hand < at ? Icon::ArrowDown : Icon::ArrowUp, sx + 28, mid - 7, 14, colour::amber, 1.8f);
        }
    }
}

void step(Context& c, int delta) { step_fader_target(c, delta); }
void soft(Context& c, int key) {
    if (key == 0) toggle_fader_lock(c);
    else if (c.ui.settings.fader_lock) return; // PIN and FADER are not shown while LOCK holds
    else if (key == 1) toggle_fader_pin(c);
    else if (key == 2) toggle_fader(c);
}
} // namespace

const PageSpec fader_page {draw, play_pad, step, no_push, soft, step};

} // namespace melodee
