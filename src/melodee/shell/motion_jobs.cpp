// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#include "melodee/shell/motion_cursor.h"
#include "melodee/shell/context.h"
#include "melodee/shell/motion_points.h"
#include <algorithm>

namespace melodee {

namespace {
int lane_in_hand(Context& c) { return motion_hand_lane(c.project, c.ui, c.pattern()); }
} // namespace

void motion_point_wheel(Context& c, int way) {
    auto& ui = c.ui;
    if (ui.motion_draw) { // drawing: a step of Q at a time; Shift: the point under the cursor moved
        if (!ui.shift) { motion_cursor_wheel(c, way); return; }
        ui.shift_used = true;
        if (!motion_point_move(c, way)) c.notice("No point here");
        return;
    }
    const int lane = lane_in_hand(c);
    if (lane < 0) return;
    const int32_t at = motion_walk(c.pattern(), lane, ui.motion_lane == lane ? ui.motion_tick : -1, way);
    if (at < 0) {
        ui.motion_lane = ui.motion_tick = -1;
        c.notice("No motion on " + lane_name(c.track(), lane, &c.project));
        return;
    }
    ui.motion_lane = lane;
    ui.motion_tick = at;
}

void motion_lane_nudge(Context& c, int way) {
    auto& ui = c.ui;
    const auto lanes = motion_lane_list(c.project, ui, c.pattern());
    if (lanes.empty()) { c.notice("No motion"); return; }
    const int at = std::clamp(int(motion_hand_at(ui, lanes)) + way, 0, int(lanes.size()) - 1);
    motion_take(ui, lanes, unsigned(at));
    const auto knob = int8_t(at % 3);
    ui.last_pot = knob; ui.last_pot_shift = false; // as if its knob had turned: its card lit a moment
    ui.turning = knob; ui.turned_at = c.now;
}


bool motion_point_erase(Context& c) {
    auto& ui = c.ui;
    const int lane = lane_in_hand(c);
    if (lane < 0) return false;
    const auto name = lane_name(c.track(), lane, &c.project);
    if (motion_cursor_point(c.pattern(), ui, lane) < 0) {
        if (ui.motion_draw) c.notice("No point here");
        else c.notice(c.pattern().lane_points(lane_param(lane), lane_pad(lane) % sampler_pads) ? "Turn the encoder to a point" : "No motion on " + name);
        return true;
    }
    const int32_t tick = motion_cursor_tick(ui, c.pattern(), lane);
    const std::string what = "Erase " + name + " point";
    bool erased = false;
    c.edit_pattern(ui.track, c.track().pattern, what.c_str(), [&] { // one undo, or part of a take
        auto& p = c.pattern();
        if (int n = motion_point(p, lane, tick); n >= 0) {
            const MotionPoint was = p.motion[size_t(n)];
            p.motion.erase(p.motion.begin() + n);
            if (motion_too_many_ramps(c, p)) { p.write_motion(was); return; } // the lines either side joined: too many at once
            erased = true;
            c.sync_pattern(ui.track, c.track().pattern);
        }
    });
    if (!erased) return true;
    if (ui.motion_draw) release_pots(ui); // the cards show the lane's own values again: picked up afresh, no jump
    else { // on to the next point; past the last, the one before (drawing: the cursor is a place, it stays)
        ui.motion_tick = motion_walk(c.pattern(), lane, tick, 1);
        if (ui.motion_tick < 0) ui.motion_lane = -1;
    }
    c.notice(what);
    return true;
}

} // namespace melodee
