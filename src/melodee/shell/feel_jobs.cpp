// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
// A pattern's feel (roadmap P1, model/pattern.h Feel): Time Correct heard
// live. The notes stay as written; the audio thread plays feel_pattern() of
// the pattern, sent again whenever a value changes, so turning one back takes
// it back. A groove is taken from another pattern's notes when picked (a copy:
// that pattern may change after).
#include "melodee/shell/context.h"
#include "melodee/model/step_order.h"
#include "melodee/shell/pattern_name.h"
#include <algorithm>

namespace melodee {

void Context::set_feel(Binding::Kind kind, int value) {
    using Kind = Binding::Kind;
    auto& f = pattern().feel;
    Feel was = f;
    switch (kind) {
    case Kind::FeelStrength: f.strength = uint8_t(std::clamp(value, 0, 100)); break;
    case Kind::FeelSwing: f.swing = uint8_t(std::clamp(value, 50, 75)); break;
    case Kind::FeelHumanize: f.humanize = uint8_t(std::clamp(value, 0, 100)); break;
    case Kind::FeelVelocity: f.humanize_velocity = uint8_t(std::clamp(value, 0, 100)); break;
    case Kind::GrooveAmount: f.groove_amount = uint8_t(std::clamp(value, 0, 100)); break;
    case Kind::GrooveFrom: {
        int from = std::clamp(value, 0, int(track_count * pattern_count));
        f.groove_from = uint16_t(from);
        if (!from) { f.groove_offsets.clear(); f.groove_levels.clear(); break; }
        const auto& source = patterns.at[unsigned(from - 1) / pattern_count][unsigned(from - 1) % pattern_count];
        groove_of(source, f);
        if (f.groove_offsets.empty()) notice(ui::Icon::Ban, "T" + std::to_string((from - 1) / int(pattern_count) + 1) + " " +
                                                               pattern_name(unsigned(from - 1)) + " empty"); // no notes to take a groove from
        break;
    }
    default: return;
    }
    if (f != was) sync_pattern(ui.track, track().pattern);
}

// A track's speed: its notes stay as written; the audio thread gets its sixteen patterns again, scaled.
void Context::set_speed(unsigned t, int speed) {
    t %= track_count;
    auto& tr = project.tracks[t];
    uint8_t s = uint8_t(std::clamp(speed, 0, int(speed_count) - 1));
    if (tr.speed == s) return;
    tr.speed = s;
    send({Command::Type::TrackSpeed, uint8_t(t), 0, 0, int16_t(s)});
    for (unsigned p = 0; p < pattern_count; ++p) sync_pattern(t, p);
    notice(ui::Icon::Clock, "Track " + std::to_string(t + 1) + " " + speed_name(s));
}

// A track's direction: its patterns' steps forward, backward, or each pass shuffled; the notes stay as written. An
// audio track's take plays forward.
void Context::set_direction(unsigned t, unsigned direction) {
    t %= track_count;
    auto& tr = project.tracks[t];
    if (!tr.used() || tr.is_audio()) return;
    const auto d = direction_of(direction);
    if (tr.direction == uint8_t(d)) return;
    tr.direction = uint8_t(d);
    dirty = true;
    send({Command::Type::TrackDirection, uint8_t(t), 0, 0, int16_t(d)});
    const ui::Icon glyph = d == PlayDirection::Reverse ? ui::Icon::PlayBack : d == PlayDirection::Random ? ui::Icon::Dice : ui::Icon::Play;
    notice(glyph, "Track " + std::to_string(t + 1) + " " + direction_name(d));
}

void Context::cycle_direction() {
    const auto& tr = track();
    if (!tr.used()) return;
    if (tr.is_audio()) { notice(ui::Icon::Ban, "Audio plays forward"); return; }
    if (frozen_edit(ui.track)) return; // a frozen track's prints hold how it played: "Unfreeze track N?" first
    set_direction(ui.track, (tr.direction + 1u) % unsigned(PlayDirection::Count));
}

} // namespace melodee
