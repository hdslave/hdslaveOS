// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#pragma once
#include "melodee/model/pad_params.h"
#include "melodee/model/pattern.h"
#include "melodee/shell/bindings.h"
#include "melodee/shell/ui_state.h"
#include <algorithm>
#include <vector>

// The Motion page's lane in hand and point cursor. Every lane holding points is listed (motion_lane_list()); one is in
// hand (UiState::motion_hand): Minus / Plus step it through the list, a K1-K3 turn takes that card's lane, a kit pad
// hit its pad's first lane. K1-K3 are the row of three it is in. The encoder walks the points of the lane in hand,
// and Erase on its own takes out the point under it (one undo). The cursor is a lane and a tick
// (UiState::motion_lane, motion_tick): a lane holds one point a tick (Pattern::write_motion), so the pair names one
// point, and it names none once that point is gone or another lane is in hand. In draw mode (shell/motion_points.h)
// the cursor is a place on the pattern (motion_tick, the lane aside): the lane in hand's point there, if any.
namespace melodee {

// Which of K1-K3 holds the lane in hand.
inline unsigned motion_hand_card(const Project& project, const UiState& ui, const Pattern& p) {
    return motion_hand_at(ui, motion_lane_list(project, ui, p)) % 3;
}

// A K1-K3 turn on Motion: that card's lane in hand (none there: as it was).
inline void motion_knob_take(const Project& project, UiState& ui, const Pattern& p, unsigned knob) {
    auto lanes = motion_lane_list(project, ui, p);
    const unsigned at = motion_hand_at(ui, lanes) / 3 * 3 + knob % 3;
    if (at < lanes.size()) motion_take(ui, lanes, at);
}

// A kit pad hit on Motion (pick Q3 a, Context::play_pad; the page's pad job stays play_pad so Mute, Erase and Copy
// see the kit's pads): that pad's first lane in hand, when it has one. False: none.
inline bool motion_pad_take(const Project& project, UiState& ui, const Pattern& p, unsigned kit) {
    auto lanes = motion_lane_list(project, ui, p);
    for (unsigned n = 0; n < lanes.size(); ++n)
        if (is_pad_lane(lane_param(lanes[n])) && lane_pad(lanes[n]) == kit) { motion_take(ui, lanes, n); return true; }
    return false;
}

// The index in pattern.motion of `lane`'s point at `tick` (a lock or not), -1 none.
inline int motion_point(const Pattern& p, int lane, int32_t tick) {
    if (lane < 0 || tick < 0) return -1;
    const unsigned param = lane_param(lane), pad = lane_pad(lane) % sampler_pads;
    for (size_t n = p.motion_lower(uint32_t(tick)); n < p.motion.size() && p.motion[n].tick == uint32_t(tick); ++n)
        if (p.motion[n].on(param, pad)) return int(n);
    return -1;
}

// Whether point `m` plays or is drawn: inside the pattern, or a line's end on the pattern's end itself (a recorded
// point or a lock there stays hidden, model/pattern.h MotionPoint::within).
inline bool motion_shown(const MotionPoint& m, uint32_t length) { return m.lock() ? m.tick < length : m.within(length); }

// The cursor's tick on `lane` (in hand): drawing, the place on the pattern (its end too); else the point's, while
// that lane is the cursor's. -1 none.
inline int32_t motion_cursor_tick(const UiState& ui, const Pattern& p, int lane) {
    if (lane < 0) return -1;
    if (ui.motion_draw) return int32_t(std::min<uint32_t>(uint32_t(std::max<int32_t>(ui.motion_tick, 0)), std::max<uint32_t>(p.length, 1)));
    return ui.motion_lane == lane ? ui.motion_tick : -1;
}

// The point under the cursor when `lane` is in hand, -1 none.
inline int motion_cursor_point(const Pattern& p, const UiState& ui, int lane) {
    const int n = motion_point(p, lane, motion_cursor_tick(ui, p, lane));
    return n >= 0 && motion_shown(p.motion[size_t(n)], p.length) ? n : -1;
}

// The tick `way` points on from `at` along `lane` inside the pattern, held at either end. With `at` -1 (no cursor)
// going on starts at the first point, going back at the last. -1 when the lane has no point.
inline int32_t motion_walk(const Pattern& p, int lane, int32_t at, int way) {
    if (lane < 0 || !way) return at;
    const unsigned param = lane_param(lane), pad = lane_pad(lane) % sampler_pads, length = std::max<uint32_t>(p.length, 1);
    std::vector<uint32_t> ticks;
    for (const auto& m : p.motion) if (m.on(param, pad) && motion_shown(m, length)) ticks.push_back(m.tick);
    if (ticks.empty()) return -1;
    long n;
    if (at < 0) n = way > 0 ? way - 1 : long(ticks.size()) + way;
    else { // from the first point at or past `at` (the cursor's own when it is still there)
        n = long(std::lower_bound(ticks.begin(), ticks.end(), uint32_t(at)) - ticks.begin());
        bool on_it = size_t(n) < ticks.size() && ticks[size_t(n)] == uint32_t(at);
        n += way > 0 && !on_it ? way - 1 : way;
    }
    return int32_t(ticks[size_t(std::clamp<long>(n, 0, long(ticks.size()) - 1))]);
}

class Context;
// The encoder on Motion: the cursor `way` points along the lane in hand.
void motion_point_wheel(Context& c, int way);
// Minus / Plus on Motion: the lane in hand one up or down the list (K1-K3 move on by a row past either end).
void motion_lane_nudge(Context& c, int way);
// Erase on its own on Motion: the point under the cursor out (one undo), the cursor on to the next.
bool motion_point_erase(Context& c);

} // namespace melodee
