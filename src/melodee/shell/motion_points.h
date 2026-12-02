// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#pragma once
#include "melodee/model/pattern.h"
#include "melodee/shell/bindings.h"
#include "melodee/shell/ui_state.h"
#include <algorithm>
#include <cstdint>

// Motion's points set by hand (pages/motion_page.cpp), in its draw mode
// (Shift + B3, UiState::motion_draw): a cursor on the pattern
// (UiState::motion_tick, the wheel: a step of Q, stopping on each point of
// the lane in hand on the way), and the lane in hand's point under it. The
// lane in hand is layout B's (shell/motion_cursor.h); while drawing the list
// also holds the lane a first point can begin on (bindings.h
// motion_draw_lane(): the parameter turned last on the track, on any page).
// Push adds a point there at the value the lane has there, one that goes in a
// straight line to the lane's next point (a ramp, model/pattern.h; a pad's
// MUTE lane holds); Push on a point makes it go in a line or hold; Erase
// (shell/motion_cursor.h) takes it out; Shift + wheel moves it a step of Q
// (past the lane's other points); with Seq Record off, a control turning the
// lane (its knob, the fader) sets its value, through Context::apply.
namespace melodee {

class Context;

// The cursor's tick, inside the pattern or on its end (a point there is where the line before it ends).
inline uint32_t motion_cursor(const UiState& ui, const Pattern& pattern) {
    return std::min<uint32_t>(uint32_t(std::max<int32_t>(ui.motion_tick, 0)), std::max<uint32_t>(pattern.length, 1));
}
// The point (not a lock) on `lane` under the cursor, if the pattern has one there that it plays or draws to: a
// recorded point on the pattern's end stays hidden (model/pattern.h MotionPoint::within), so none.
inline const MotionPoint* motion_point_at_cursor(const UiState& ui, const Pattern& pattern, int lane) {
    if (lane < 0) return nullptr;
    const auto* m = pattern.point_at(motion_cursor(ui, pattern), lane_param(lane), lane_pad(lane) % sampler_pads);
    return m && m->within(pattern.length) ? m : nullptr;
}
// Drawing, the point (not a lock) under the cursor on the lane in hand, if there is one: what Push and Shift + wheel
// edit.
const MotionPoint* motion_point_here(Context& c);
// Drawing with Seq Record off, the point (not a lock) under the cursor on `lane`, if there is one: the one rule for
// a card's value on Motion, the value its card shows (shell/bindings.cpp) and what turning it sets (motion_point_for).
inline const MotionPoint* motion_point_on(const UiState& ui, const Pattern& pattern, int lane) {
    if (!ui.motion_draw || ui.recording) return nullptr;
    return motion_point_at_cursor(ui, pattern, lane);
}
// On Motion, motion_point_on() for the lane a card turns, when it is one of K1-K3's: what any control turning that
// card sets (Context::apply: a knob, the fader, Shift + wheel's fine edit) and the value it shows (Context::show_drawn).
// motion_point_take() sets it and is true then, as one undo per control's turns.
const MotionPoint* motion_point_for(Context& c, const Binding& b);
bool motion_point_take(Context& c, const Binding& b, int value);
// More lanes in a line at once than a track plays (model/limits.h motion_ramps_at_once): says so, true.
bool motion_too_many_ramps(Context& c, const Pattern& p);
// The wheel on Motion, drawing: the cursor a step of Q at a time.
void motion_cursor_wheel(Context& c, int delta);
// Shift + wheel on Motion, drawing: the point under the cursor moved a step of Q at a time; false when there is none.
bool motion_point_move(Context& c, int delta);
// Push on Motion, drawing.
void motion_point_push(Context& c);
// Shift + B3 on Motion: draw mode on or off.
void motion_draw_toggle(Context& c);

} // namespace melodee
