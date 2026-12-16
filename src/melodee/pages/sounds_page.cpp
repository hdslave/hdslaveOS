// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
// SOUNDS (Sample Select): the selected track's engine sounds. The wheel
// scrolls, pads audition the sound under the cursor, Push loads it, Shift +
// Push goes back. As in the sample browser (9a3c247), the list leads with
// STARRED and RECENT, which Push opens; there B1 BACK comes up to the whole
// list (shell/sound_list.h). K1 jumps through the list (the engine is Stage
// PRESET's K3). Shift + Sample Select stars the sound under the cursor
// (elsewhere, the track's loaded sound). The loaded one carries a check at
// its right edge.
#include "melodee/pages/common.h"
#include "melodee/pages/pages.h"
#include "melodee/shell/sound_list.h"
#include "melodee/ui/widgets.h"
#include <cstdio>

namespace melodee {
namespace {
using namespace ui;
constexpr unsigned visible = list_rows;

void draw(Paint& p, const Snapshot& s) {
    const auto& track = s.track();
    const auto& info = engine_info(track.engine);
    auto c = colour_of(s);
    Header h = header_of(s);
    h.left.push_back(pill(juce::String(info.name) + juce::String::fromUTF8(" \xc2\xb7 ") + juce::String(info.sound_count), c));
    if (s.ui.sounds_filter) h.left.push_back(pill(s.ui.sounds_filter == 1 ? Icon::Star : Icon::Clock, s.ui.sounds_filter == 1 ? "STARRED" : "RECENT"));
    h.right.push_back(tag_of(s, s.ui.track));
    frame(p, s, {{s.ui.sounds_filter ? "BACK" : "", "", ""}, -1, c, {s.ui.sounds_filter ? KeyIcon::Back : KeyIcon::None, KeyIcon::None, KeyIcon::None}}, h);

    std::array<uint16_t, max_listed> list {};
    const unsigned lead = sound_lead(s.ui), count = sound_list(track, s.ui, list) + lead;
    if (!count) { // a glyph for the empty list: no star yet, nothing loaded yet
        icon(p, s.ui.sounds_filter == 1 ? Icon::Star : Icon::Clock, zone::width / 2.0f - 14, zone::picture_y + 40, 28, colour::dim, 1.4f);
        p.text("NONE YET", 0, zone::picture_y + 76, zone::width, 14, caps_text(colour::dim), juce::Justification::centred);
        return;
    }
    unsigned cursor = std::min<unsigned>(s.ui.sounds_cursor, count - 1);
    unsigned first = cursor < 2 ? 0 : std::min(cursor - 2, count > visible ? count - visible : 0);
    for (unsigned row = 0; row < visible && first + row < count; ++row) {
        ListRow r;
        r.accent = c;
        r.current = first + row == cursor;
        if (first + row < lead) { // STARRED, RECENT: the glyph, the name and how many, as the browser's
            const int filter = int(first + row) + 1;
            std::array<uint16_t, max_listed> in {};
            r.icon = filter == 1 ? Icon::Star : Icon::Clock;
            r.name = name_case(filter == 1 ? "STARRED" : "RECENT");
            r.fact = juce::String(sound_list(track, s.ui, in, filter));
        } else {
            unsigned sound = list[first + row - lead];
            char number[8];
            std::snprintf(number, sizeof(number), "%02u", sound + 1);
            const char* name = sound_name(info, sound, s.own_sounds); // a sound of one's own is not in the engine's table
            r.number = number; r.name = name ? name_case(name) : "Own sound " + juce::String(sound - info.sound_count + 1);
            if (sound == track.preset) r.fact_icon = Icon::Check; // the one loaded
            r.starred = s.ui.settings.favourite(unsigned(track.engine), sound);
        }
        p.g.saveState();
        list_row(p, zone::pad, zone::picture_y + 0.5f + row * (list_row_h + list_row_gap), zone::width - 2 * zone::pad, r);
        p.g.restoreState();
    }
}

unsigned listed(Context& c) { std::array<uint16_t, max_listed> list {}; return sound_list(c.track(), c.ui, list) + sound_lead(c.ui); }

void wheel(Context& c, int delta) {
    unsigned count = listed(c);
    if (!count) return;
    c.ui.sounds_cursor = uint16_t(std::clamp<int>(int(c.ui.sounds_cursor) + delta, 0, int(count) - 1));
}

void push(Context& c) {
    if (c.ui.sounds_filter == 0 && c.ui.sounds_cursor < sound_lead_rows) { // STARRED or RECENT opens
        c.audition(-1);
        c.ui.sounds_filter = uint8_t(c.ui.sounds_cursor + 1);
        c.ui.sounds_cursor = 0;
        return;
    }
    const int sound = sound_at_cursor(c.track(), c.ui);
    if (sound < 0 || !c.track().used()) return;
    c.load_sound(c.ui.track, c.track().engine, unsigned(sound));
}

void soft(Context& c, int key) {
    if (key != 0 || !c.ui.sounds_filter) return;
    c.audition(-1); // BACK: up to the whole list, on the row this list opens from
    c.ui.sounds_cursor = uint16_t(c.ui.sounds_filter - 1);
    c.ui.sounds_filter = 0;
}

void pad(Context& c, unsigned pad, uint8_t velocity, bool down) {
    if (down) {
        const int sound = sound_at_cursor(c.track(), c.ui);
        if (sound >= 0) c.audition(sound);
    }
    c.play_pad(pad, velocity, down);
}
} // namespace

const PageSpec sounds_page {draw, pad, wheel, push, soft, wheel}; // Minus / Plus move the list

} // namespace melodee
