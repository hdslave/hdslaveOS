// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
// PADS (Sample held on a kit, docs/HUBS_PLAN.md H-b; round 2, pads B "wave pads"): one sound a
// pad, drawn as the pads sit, each pad its own waveform from start to end,
// so a kit is known by its shapes; a pad that sounds lights and a head runs
// through it. The grid takes the whole picture; the pad in hand and the bank
// are in the header. Eight banks of sixteen; Pad Bank (or Minus / Plus)
// steps through them and bank lights A-H show which. Muted pads (mute mode)
// are drawn dim. The pots follow the last pad hit: pitch, level, pan. Push
// opens the map of the sampler's pages for that pad.
#include "melodee/pages/common.h"
#include "melodee/pages/pages.h"
#include "melodee/pages/sampler_common.h"
#include "melodee/model/scales.h"
#include "melodee/shell/app_profile.h"
#include "melodee/shell/sampler_map.h"
#include "melodee/ui/waveform.h"
#include "melodee/ui/pad_grid.h"
#include <cstdio>

namespace melodee {
namespace {
using namespace ui;

void draw(Paint& p, const Snapshot& s) {
    const auto& track = s.track();
    unsigned bank = track.bank % sampler_banks;
    Header h = header_of(s);
    char hand[4]; pad_label(track.last_pad, hand);
    auto hand_name = track.pads[track.last_pad % sampler_pads].used() ? pad_name(s, track.last_pad % sampler_pads) : juce::String("Empty");
    h.left.push_back(chip(juce::String(hand) + " " + hand_name, colour_of(s)));
    // Shift held: the project's key instead (D3: shown here, set on Keys and 16 Levels SCALE)
    auto bank_pill = s.ui.shift ? key_pill(s) : pill(juce::String("BANK ") + char('A' + bank));
    bank_pill.spare = true; // a long sample name keeps its room: the bank lights say the bank too
    h.left.push_back(bank_pill);
    h.right.push_back(tag_of(s, s.ui.track));
    frame(p, s, sound_keys(s), h);

    constexpr float gap = 4, top = zone::picture_y + 4, grid_w = zone::width - 2 * zone::pad;
    constexpr float w = (grid_w - 3 * gap) / 4, ch = (zone::picture_h - 8 - 3 * gap) / 4;
    auto lines = bank_lines(s.heads, bank); // what sounds: how far through, how strong
    constexpr PadGrid grid {zone::pad, top, w, ch, gap, gap};
    // 16 Levels on: the sixteen levels of the pad in hand (the header's chip), not the kit's names: Velocity and
    // Filter as a ramp and the value, Tune the semitones, Scale the notes. Zones (the zones' names) and Chords keep
    // theirs; the stock app's levels its look.
    auto kind = LevelsKind(track.levels_kind % unsigned(LevelsKind::Count));
    if (drum_pads(track)) kind = LevelsKind::Velocity;
    const bool level_cells = track.levels && !stock_levels() && track.levels_scale == Track::no_stock_scale
                          && (kind == LevelsKind::Velocity || kind == LevelsKind::Filter || kind == LevelsKind::Tune || kind == LevelsKind::Scale);
    if (level_cells) {
        const auto pc = pad_colour(s, track.levels_pad % sampler_pads);
        for (unsigned n = 0; n < 16; ++n) {
            const PadCell at = grid.at(n);
            const bool hit = s.ui.levels_hit == int(n), held = s.ui.held_pads & (1u << n);
            p.fill(at.x, at.y, w, ch, hit ? pc : colour::surf, 3);
            if (!hit && held) p.fill(at.x, at.y, w, ch, pc.withAlpha(0.25f), 3);
            const Level level = levels_of(s.project, track, n);
            juce::String text;
            if (kind == LevelsKind::Velocity || kind == LevelsKind::Filter) {
                const float fill = std::clamp(kind == LevelsKind::Velocity ? level.velocity / 127.0f : level.cutoff / 100.0f, 0.0f, 1.0f);
                const float rh = (ch - 6) * fill;
                if (rh > 0) p.fill(at.x + 3, at.y + ch - 3 - rh, w - 6, rh, (hit ? ink_on(pc) : pc).withAlpha(0.28f), 2);
                text = juce::String(level.shown) + (kind == LevelsKind::Filter ? " %" : "");
            } else if (kind == LevelsKind::Tune) {
                text = (level.semitones > 0 ? juce::String("+") : level.semitones < 0 ? juce::String::fromUTF8("\xe2\x88\x92") : juce::String())
                     + juce::String(std::abs(level.semitones)) + " st";
            } else // the note heard: the sample counts as its own note (a C without one), moved by the level's semitones
                text = juce::String(note_name(std::clamp(60 + levels_root_shift(s.project, track) + level.semitones, 0, 127)));
            p.text(text, at.x + 6, at.y + ch - 24, w - 12, 20, plain(hit ? ink_on(pc) : colour::text, type::body, Weight::SemiBold));
        }
        return;
    }
    for (unsigned n = 0; n < 16; ++n) {
        unsigned kit = bank * 16 + n;
        const PadCell at = grid.at(n);
        const float x = at.x, y = at.y;
        bool last = kit == track.last_pad, held = s.ui.held_pads & (1u << n);
        bool sounding = lines[n].strength > 0 && lines[n].through > 0;
        const auto pc = pad_colour(s, kit); // its own colour (Stage's COLOUR, an MPC kit's), else the track's
        p.fill(x, y, w, ch, last ? pc : colour::surf, 3);
        if (!last && (held || sounding)) p.fill(x, y, w, ch, pc.withAlpha(0.25f), 3); // it sounds: lit
        // Its name (a chop's slice) or label, in full: a name too long for one line takes the waveform's row too.
        char label[4]; pad_label(kit, label);
        bool muted = track.pad_muted(kit) && track.pads[kit].used();
        auto name = track.pads[kit].used() ? pad_name(s, kit) : juce::String(label);
        auto style = plain(last ? ink_on(pc) : track.pads[kit].used() ? colour::text : colour::dim, type::small, Weight::SemiBold);
        const float name_w = w - 10 - (muted ? 14 : 0);
        const bool two = p.width(name, p.fit(name, style, name_w, type::floor)) > name_w && name.containsChar(' ');
        // Its waveform, start to end, bars from the middle.
        float wx = x + 5, wy = y + 4, ww = w - 10, wh = ch - 19;
        if (!two && (s.pad_waves_shown & (1u << n))) {
            const auto& wave = s.pad_waves[n];
            float bw = ww / float(wave.size());
            auto ink = last ? ink_on(pc).withAlpha(0.9f) : pc.withAlpha(0.75f);
            for (unsigned k = 0; k < wave.size(); ++k) {
                float bh = std::max(1.0f, wave[k] / 255.0f * wh);
                p.fill(wx + k * bw, wy + (wh - bh) / 2, std::max(1.0f, bw - 0.6f), bh, ink, 0.5f);
            }
            if (sounding) p.fill(wx + ww * std::clamp(lines[n].through, 0.0f, 1.0f), wy - 1, 1.5f, wh + 2, last ? ink_on(pc) : colour::text); // the head
        }
        cell_name(p, name, x + 5, y + ch - 2, name_w, style);
        if (muted) { // dimmed, its name kept, the speaker off at the foot's end
            p.fill(x, y, w, ch, colour::bg.withAlpha(0.45f), 3);
            icon(p, Icon::SpeakerOff, x + w - 16, y + ch - 14, 11, colour::rec, 1.4f);
        }
    }
}

void bank(Context& c, int way) { c.track().bank = uint8_t((c.track().bank + sampler_banks + way) % sampler_banks); }
// Push: the sampler's eleven pages as a map (shell/sampler_map.h). Stage holds them too: the envelopes' and Cloud's
// second rows on Shift + K, Play's on the printed keys.
void push(Context& c) {
    c.open(PageId::PadMix);
    c.ui.map_open = true;
    c.ui.map_cursor = uint8_t(sampler_index(PageId::PadMix));
}
} // namespace

const PageSpec pads_page {draw, play_pad, no_wheel, push, play_soft, bank};

} // namespace melodee
