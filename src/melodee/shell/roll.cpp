// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
// Roll's cursor and view (shell/roll.h): pure, on the pattern and the UI state.
#include "melodee/shell/roll.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <vector>

namespace melodee {
namespace {
void put_cursor(UiState& ui, unsigned step) {
    ui.step_cursor = int16_t(std::min<unsigned>(step, 0x7fff));
    ui.steps_bar = uint8_t(std::min<unsigned>(step / bar_steps, 255));
}
} // namespace

unsigned roll_cursor(const Pattern& pattern, const UiState& ui) {
    return unsigned(std::max<int>(ui.step_cursor, 0)) % pattern.steps();
}

namespace {
// Each note of the pattern starting on `tick` on a row of the roll, in turn.
template <class Each> void notes_on(const Pattern& pattern, uint32_t tick, int lane, Each&& each) {
    for (size_t n = pattern.lower(tick); n < pattern.events.size() && pattern.events[n].tick == tick; ++n) {
        int row = roll_row(pattern.events[n], lane);
        if (row >= 0) each(n, row);
    }
}
} // namespace

uint32_t roll_tick(const Pattern& pattern, const UiState& ui, int lane) {
    const uint32_t q = pattern.q(), step = roll_cursor(pattern, ui);
    if (ui.roll_at >= 0 && uint32_t(ui.roll_at) / q == step && uint32_t(ui.roll_at) < pattern.length) return uint32_t(ui.roll_at);
    auto in = step_events(pattern, step);
    for (unsigned n = 0; n < in.count; ++n) // the step set by another page: its note on the cursor's key, where it starts
        if (roll_row(pattern.events[in.first + n], lane) == int(ui.roll_key)) return pattern.events[in.first + n].tick;
    return step * q;
}

void roll_put_tick(const Pattern& pattern, UiState& ui, uint32_t tick) {
    tick = std::min<uint32_t>(tick, pattern.length ? pattern.length - 1 : 0);
    put_cursor(ui, std::min<unsigned>(tick / pattern.q(), pattern.steps() - 1));
    ui.roll_at = int32_t(tick);
}

int64_t roll_stop(const Pattern& pattern, uint32_t tick, int way, int lane) {
    const int64_t q = pattern.q(), length = pattern.length, at = tick, step = at / q;
    auto point = [&](int64_t s, int64_t k) { return s * q + k * q / int64_t(roll_quarters); }; // a quarter of step s
    int64_t grid = -1, note = -1;
    if (way > 0) {
        for (int64_t k = 1; k <= int64_t(roll_quarters) && grid < 0; ++k) if (point(step, k) > at) grid = point(step, k);
        if (grid >= length) grid = -1;
        for (size_t n = pattern.lower(tick + 1); n < pattern.events.size() && pattern.events[n].tick < length; ++n)
            if (roll_row(pattern.events[n], lane) >= 0) { note = pattern.events[n].tick; break; }
        if (grid < 0) return note;
        return note < 0 ? grid : std::min(grid, note);
    }
    for (int64_t k = int64_t(roll_quarters) - 1; k >= 0 && grid < 0; --k) if (point(step, k) < at) grid = point(step, k);
    if (grid < 0 && step > 0) grid = point(step - 1, int64_t(roll_quarters) - 1);
    for (size_t n = pattern.lower(tick); n-- > 0;)
        if (roll_row(pattern.events[n], lane) >= 0) { note = pattern.events[n].tick; break; }
    return std::max(grid, note);
}

RollFit roll_fit(const Pattern& pattern, const UiState& ui, int lane) {
    RollFit fit;
    fit.low = fit.high = ui.roll_key;
    for (const auto& e : pattern.events) {
        if (e.tick >= pattern.length) break;
        int row = roll_row(e, lane);
        if (row < 0) continue;
        fit.low = std::min(fit.low, row); fit.high = std::max(fit.high, row);
    }
    unsigned need = unsigned(fit.high - fit.low + 3); // a row spare above and below
    fit.rows = std::clamp(need, roll_rows, roll_rows_max);
    fit.all = need <= fit.rows;
    return fit;
}

std::vector<uint32_t> roll_zoom_stops(const Pattern& pattern, unsigned bar_ticks, unsigned beat_ticks) {
    const uint32_t bar = std::max(1u, bar_ticks), beat = std::max(1u, beat_ticks), q = pattern.q();
    std::vector<uint32_t> stops;
    for (uint32_t width : {beat, 2 * beat, bar, 2 * bar, 4 * bar, 8 * bar})
        if (width >= q && width < pattern.length && (stops.empty() || width > stops.back())) stops.push_back(width);
    stops.push_back(roll_all);
    return stops;
}

unsigned roll_zoom_stop(const Pattern& pattern, const UiState& ui, unsigned bar_ticks, unsigned beat_ticks) {
    const auto stops = roll_zoom_stops(pattern, bar_ticks, beat_ticks);
    const double now = double(roll_view_steps(pattern, ui)) * pattern.q();
    unsigned best = 0;
    double distance = 1e300;
    for (unsigned n = 0; n < stops.size(); ++n) {
        const double width = stops[n] == roll_all ? double(std::max(pattern.length, 1u)) : double(stops[n]);
        const double d = std::abs(std::log(width / now));
        if (d < distance - 1e-9) { distance = d; best = n; }
    }
    return best;
}

RollZoomName roll_zoom_name(const Pattern& pattern, uint32_t width, unsigned bar_ticks, unsigned beat_ticks) {
    const uint32_t bar = std::max(1u, bar_ticks), beat = std::max(1u, beat_ticks);
    auto count = [](uint32_t n, const char* one, const char* many) { return RollZoomName {std::to_string(n), n == 1 ? one : many}; };
    if (width == roll_all) {
        if (!pattern.length || pattern.length % bar) return {"ALL", ""};
        const auto bars = count(pattern.length / bar, "bar", "bars");
        return {"ALL", bars.value + " " + bars.unit};
    }
    if (width % bar == 0) return count(width / bar, "bar", "bars");
    return count(std::max(1u, width / beat), "beat", "beats");
}

unsigned roll_view_steps(const Pattern& pattern, const UiState& ui) {
    const uint32_t span = ui.roll_span[ui.track % track_count], q = pattern.q();
    const unsigned steps = std::max(1u, pattern.steps());
    if (!span) return roll_columns;
    if (span >= pattern.length) return steps; // roll_all, or a zoom wider than the pattern has become
    return std::clamp<unsigned>((span + q / 2) / q, 1, steps);
}

unsigned roll_first(const Pattern& pattern, const UiState& ui) {
    unsigned steps = pattern.steps(), view = roll_view_steps(pattern, ui), last = steps > view ? steps - view : 0;
    return std::min<unsigned>(unsigned(std::max<int>(ui.roll_view, 0)), last);
}

int roll_focus(const Pattern& pattern, const UiState& ui, int lane) {
    int at = -1;
    notes_on(pattern, roll_tick(pattern, ui, lane), lane, [&](size_t n, int row) { if (at < 0 && row == int(ui.roll_key)) at = int(n); });
    return at;
}

void roll_follow(const Pattern& pattern, UiState& ui, int lane) {
    int cursor = int(roll_cursor(pattern, ui)), first = int(roll_first(pattern, ui));
    const unsigned view = roll_view_steps(pattern, ui);
    int columns = int(view), margin = int(roll_view_margin(view));
    if (cursor < first + margin) first = cursor - margin;
    if (cursor > first + columns - 1 - margin) first = cursor - columns + 1 + margin;
    int last = std::max(0, int(pattern.steps()) - columns);
    ui.roll_view = int16_t(std::clamp(first, 0, last));
    const auto fit = roll_fit(pattern, ui, lane);
    int top = ui.roll_top, key = ui.roll_key, rows = int(fit.rows);
    if (fit.all) { // every note in view: the rows centred on them
        top = fit.high + 1 + (rows - (fit.high - fit.low + 3)) / 2;
    } else {
        if (key > top - 1) top = key + 1;              // a row above the cursor's key
        if (key < top - (rows - 2)) top = key + rows - 2; // and one below
    }
    ui.roll_top = uint8_t(std::clamp(top, rows - 1, std::max(127, std::max(key, fit.high) + 1))); // a kit's keys run past 127
}

void roll_select(const Pattern& pattern, UiState& ui, int lane) {
    int at = roll_focus(pattern, ui, lane);
    auto in = step_events(pattern, roll_cursor(pattern, ui));
    ui.step_event = at >= 0 ? uint8_t(std::min<size_t>(size_t(at) - in.first, 255)) : 0;
}

void roll_open(const Pattern& pattern, UiState& ui, int lane) {
    const auto fit = roll_fit(pattern, ui, lane);
    if (fit.all) return; // every note in view already
    int top = ui.roll_top, low = top - int(fit.rows) + 1, best = -1;
    int64_t at = int64_t(roll_cursor(pattern, ui)) * pattern.q(), distance = INT64_MAX;
    for (const auto& e : pattern.events) {
        if (e.tick >= pattern.length) break;
        int row = roll_row(e, lane);
        if (row < 0) continue;
        if (row >= low && row <= top) return; // a note in view: the view stays as it was left
        int64_t d = std::llabs(int64_t(e.tick) - at);
        if (d < distance) { distance = d; best = row; }
    }
    if (best < 0) return;
    ui.roll_key = uint8_t(best);
    roll_follow(pattern, ui, lane);
    roll_select(pattern, ui, lane);
}

void roll_step(const Pattern& pattern, UiState& ui, int way, int lane, unsigned gain) {
    // A detent at a time: the next note of the chord on the tick (up going on, down going back), then the next stop,
    // entered on its lowest note going on and its highest going back; a stop without notes keeps the pitch.
    const int dir = way > 0 ? 1 : -1;
    for (int n = std::abs(way); n > 0; --n) {
        uint32_t tick = roll_tick(pattern, ui, lane);
        roll_put_tick(pattern, ui, tick);
        int key = ui.roll_key, next = -1;
        notes_on(pattern, tick, lane, [&](size_t, int k) {
            if ((k - key) * dir > 0 && (next < 0 || (k - next) * dir < 0)) next = k;
        });
        if (next >= 0) { ui.roll_key = uint8_t(next); continue; }
        int64_t to = roll_stop(pattern, tick, dir, lane);
        if (to < 0) break;
        for (unsigned g = 1; g < gain; ++g) { // turned fast: on over empty stops, never past a note
            bool notes = false;
            notes_on(pattern, uint32_t(to), lane, [&](size_t, int) { notes = true; });
            int64_t further = notes ? -1 : roll_stop(pattern, uint32_t(to), dir, lane);
            if (further < 0) break;
            to = further;
        }
        roll_put_tick(pattern, ui, uint32_t(to));
        int edge = -1;
        notes_on(pattern, uint32_t(to), lane, [&](size_t, int k) { if (edge < 0 || (k - edge) * dir < 0) edge = k; });
        if (edge >= 0) ui.roll_key = uint8_t(edge);
    }
    roll_follow(pattern, ui, lane);
    roll_select(pattern, ui, lane);
}

void roll_pitch(const Pattern& pattern, UiState& ui, int way, int lane) {
    uint32_t tick = roll_tick(pattern, ui, lane);
    roll_put_tick(pattern, ui, tick);
    int key = ui.roll_key, next = -1;
    notes_on(pattern, tick, lane, [&](size_t, int k) { // the chord first
        if (way > 0 && k > key && (next < 0 || k < next)) next = k;
        if (way < 0 && k < key && (next < 0 || k > next)) next = k;
    });
    ui.roll_key = uint8_t(next >= 0 ? next : std::clamp(key + (way > 0 ? 1 : -1), 0, 127));
    roll_follow(pattern, ui, lane);
    roll_select(pattern, ui, lane);
}

namespace {
bool same(const Event& e, const UiState::RollMark& m) { return e.tick == m.tick && e.key == m.key && e.pitch == m.pitch; }
UiState::RollMark mark_of(const Event& e) { return {e.tick, e.key, e.pitch}; }
std::vector<Event> take_marked(Pattern& pattern, const UiState& ui) { return roll_take_marked(pattern, ui); }
void remark(UiState& ui, const std::vector<Event>& events) { roll_remark(ui, events); }
bool taken(const Pattern& pattern, const Event& e) { // a note of the pattern on that tick, key and pitch
    for (size_t n = pattern.lower(e.tick); n < pattern.events.size() && pattern.events[n].tick == e.tick; ++n)
        if (pattern.events[n].key == e.key && pattern.events[n].pitch == e.pitch) return true;
    return false;
}
// `moved` put back `way` on (shift), hopping a further `hop` at a time past notes in the way; `fits` says where a
// note may go. Put back where they were when they would leave the pattern.
template <class Shift, class Fits> bool put_back(Pattern& pattern, std::vector<Event>& moved, int way, Shift&& shift, Fits&& fits, int hop = 1) {
    for (int by = way;; by += way > 0 ? hop : -hop) {
        bool out = false, blocked = false;
        for (const auto& e : moved) {
            Event to = e;
            if (!shift(to, by) || !fits(to)) { out = true; break; }
            if (taken(pattern, to)) blocked = true;
        }
        if (out) { for (const auto& e : moved) pattern.add(e); return false; }
        if (blocked) continue;
        for (auto& e : moved) { shift(e, by); pattern.add(e); }
        return true;
    }
}
} // namespace

std::vector<Event> roll_take_marked(Pattern& pattern, const UiState& ui) {
    std::vector<Event> out;
    auto at = roll_marked_events(pattern, ui);
    for (auto n = at.rbegin(); n != at.rend(); ++n) {
        out.insert(out.begin(), pattern.events[*n]);
        pattern.events.erase(pattern.events.begin() + long(*n));
    }
    return out;
}

void roll_remark(UiState& ui, const std::vector<Event>& events) {
    ui.roll_marked = uint8_t(std::min<size_t>(events.size(), UiState::roll_marks_max));
    for (unsigned n = 0; n < ui.roll_marked; ++n) ui.roll_marks[n] = mark_of(events[n]);
}

bool roll_is_marked(const Pattern& pattern, const UiState& ui, size_t n) {
    if (n >= pattern.events.size()) return false;
    for (unsigned m = 0; m < ui.roll_marked; ++m) if (same(pattern.events[n], ui.roll_marks[m])) return true;
    return false;
}

std::vector<size_t> roll_marked_events(const Pattern& pattern, const UiState& ui) {
    std::vector<size_t> out;
    if (!ui.roll_marked) return out;
    for (size_t n = 0; n < pattern.events.size(); ++n) if (roll_is_marked(pattern, ui, n)) out.push_back(n);
    return out;
}

void roll_mark_walk(const Pattern& pattern, UiState& ui, int way, unsigned pattern_index, int lane, unsigned gain) {
    if (ui.roll_mark_track != ui.track || ui.roll_mark_pattern != pattern_index) ui.roll_marked = 0;
    ui.roll_mark_track = ui.track; ui.roll_mark_pattern = uint16_t(pattern_index);
    auto mark = [&] {
        int at = roll_focus(pattern, ui, lane);
        if (at < 0 || roll_is_marked(pattern, ui, size_t(at)) || ui.roll_marked >= UiState::roll_marks_max) return;
        ui.roll_marks[ui.roll_marked++] = mark_of(pattern.events[size_t(at)]);
    };
    if (!ui.roll_marking) { ui.roll_marking = true; mark(); } // the note the walk starts on
    for (int n = std::abs(way); n > 0; --n) {
        roll_step(pattern, ui, way > 0 ? 1 : -1, lane, gain);
        mark();
    }
}

bool roll_marks_move(Pattern& pattern, UiState& ui, int way) {
    if (!way) return false;
    const int64_t q = pattern.q(), length = pattern.length;
    const int64_t cursor = roll_tick(pattern, ui);
    auto moved = take_marked(pattern, ui);
    if (moved.empty()) return false;
    int step = 0;
    bool done = put_back(pattern, moved, way,
                         [&](Event& e, int by) {
                             int64_t tick = int64_t(e.tick) + by * q;
                             if (tick < 0 || tick >= length) return false;
                             e.tick = uint32_t(tick); step = by;
                             return true;
                         },
                         [](const Event&) { return true; });
    if (!done) return false;
    remark(ui, moved);
    roll_put_tick(pattern, ui, uint32_t(std::clamp<int64_t>(cursor + step * q, 0, length - 1)));
    roll_follow(pattern, ui);
    return true;
}

bool roll_marks_shift(Pattern& pattern, UiState& ui, int64_t ticks) {
    if (!ticks) return false;
    const int64_t length = pattern.length, cursor = roll_tick(pattern, ui);
    auto moved = take_marked(pattern, ui);
    if (moved.empty()) return false;
    for (const auto& e : moved) {
        Event to = e;
        const int64_t tick = int64_t(e.tick) + ticks;
        if (tick >= 0 && tick < length) to.tick = uint32_t(tick);
        if (tick < 0 || tick >= length || taken(pattern, to)) { for (const auto& back : moved) pattern.add(back); return false; }
    }
    for (auto& e : moved) { e.tick = uint32_t(int64_t(e.tick) + ticks); pattern.add(e); }
    remark(ui, moved);
    roll_put_tick(pattern, ui, uint32_t(std::clamp<int64_t>(cursor + ticks, 0, length - 1)));
    return true;
}

int roll_toggle_mark(const Pattern& pattern, UiState& ui, unsigned pattern_index, int lane) {
    if (ui.roll_mark_track != ui.track || ui.roll_mark_pattern != pattern_index) ui.roll_marked = 0;
    ui.roll_mark_track = ui.track; ui.roll_mark_pattern = uint16_t(pattern_index);
    ui.roll_marking = false;
    const int at = roll_focus(pattern, ui, lane);
    if (at < 0) return 0;
    const auto& e = pattern.events[size_t(at)];
    for (unsigned m = 0; m < ui.roll_marked; ++m)
        if (same(e, ui.roll_marks[m])) {
            for (unsigned k = m + 1; k < ui.roll_marked; ++k) ui.roll_marks[k - 1] = ui.roll_marks[k];
            --ui.roll_marked;
            return -1;
        }
    if (ui.roll_marked >= UiState::roll_marks_max) return 0;
    ui.roll_marks[ui.roll_marked++] = mark_of(e);
    return 1;
}

RollShiftTap roll_shift_tap(UiState& ui, unsigned pattern_index, uint32_t now) {
    if (ui.roll_select) { ui.roll_select = false; ui.roll_tap_armed = false; return RollShiftTap::SelectOff; }
    if (ui.roll_tap_armed && now - ui.roll_tap_at <= roll_double_tap_ms) {
        ui.roll_tap_armed = false;
        if (ui.roll_saved_marked) { // the first tap's clear taken back
            ui.roll_marks = ui.roll_saved; ui.roll_marked = ui.roll_saved_marked;
            ui.roll_mark_track = ui.roll_saved_track; ui.roll_mark_pattern = ui.roll_saved_pattern;
        }
        ui.roll_marking = false;
        ui.roll_select = true;
        return RollShiftTap::SelectOn;
    }
    ui.roll_tap_armed = true; ui.roll_tap_at = now;
    ui.roll_saved = ui.roll_marks; ui.roll_saved_marked = ui.roll_marked;
    ui.roll_saved_track = ui.roll_mark_track; ui.roll_saved_pattern = ui.roll_mark_pattern;
    if (roll_selected(ui, pattern_index)) { roll_unmark(ui); return RollShiftTap::Cleared; }
    return RollShiftTap::None;
}

RollPadMarks roll_mark_keys(const Pattern& pattern, UiState& ui, unsigned pattern_index, const std::vector<int>& keys, unsigned slice) {
    if (ui.roll_mark_track != ui.track || ui.roll_mark_pattern != pattern_index) ui.roll_marked = 0;
    ui.roll_mark_track = ui.track; ui.roll_mark_pattern = uint16_t(pattern_index);
    ui.roll_marking = false;
    std::vector<size_t> all, sliced;
    for (size_t n = 0; n < pattern.events.size(); ++n) {
        const auto& e = pattern.events[n];
        if (std::find(keys.begin(), keys.end(), int(e.key)) == keys.end()) continue;
        all.push_back(n);
        if (slice && keys.size() == 1 && e.slice == slice) sliced.push_back(n);
    }
    RollPadMarks out;
    if (all.empty()) return out;
    auto marked = [&](const std::vector<size_t>& set) {
        for (auto n : set) if (!roll_is_marked(pattern, ui, n)) return false;
        return true;
    };
    const std::vector<size_t>* act = &all;
    if (!sliced.empty() && sliced.size() < all.size() && !marked(sliced)) { act = &sliced; out.slice = true; }
    out.notes = unsigned(act->size());
    out.on = !marked(*act);
    if (out.on) {
        for (auto n : *act) {
            if (roll_is_marked(pattern, ui, n)) continue;
            if (ui.roll_marked >= UiState::roll_marks_max) { out.full = true; break; }
            ui.roll_marks[ui.roll_marked++] = mark_of(pattern.events[n]);
        }
    } else {
        unsigned kept = 0;
        for (unsigned m = 0; m < ui.roll_marked; ++m) {
            bool gone = false;
            for (auto n : *act) if (same(pattern.events[n], ui.roll_marks[m])) { gone = true; break; }
            if (!gone) ui.roll_marks[kept++] = ui.roll_marks[m];
        }
        ui.roll_marked = uint8_t(kept);
    }
    return out;
}

int roll_marks_lead(const Pattern& pattern, const UiState& ui, int lane) {
    const int at = roll_focus(pattern, ui, lane);
    if (at >= 0 && roll_is_marked(pattern, ui, size_t(at))) return at;
    auto marked = roll_marked_events(pattern, ui);
    return marked.empty() ? -1 : int(marked.front());
}

bool roll_marks_pitch(Pattern& pattern, UiState& ui, int way, int lane, int max_key, int hop) {
    if (!way) return false;
    auto moved = take_marked(pattern, ui);
    if (moved.empty()) return false;
    int rows = 0;
    bool done = put_back(pattern, moved, way,
                         [&](Event& e, int by) {
                             if (lane >= 0) {
                                 int pitch = int(e.pitch) + by;
                                 if (pitch < -48 || pitch > 48) return false;
                                 e.pitch = int8_t(pitch);
                             } else {
                                 int key = int(e.key) + by;
                                 if (key < 0 || key > max_key) return false;
                                 e.key = uint8_t(key);
                             }
                             rows = by;
                             return true;
                         },
                         [&](const Event& e) { return roll_row(e, lane) >= 0; }, std::max(hop, 1));
    if (!done) return false;
    remark(ui, moved);
    ui.roll_key = uint8_t(std::clamp(int(ui.roll_key) + rows, 0, 255));
    roll_follow(pattern, ui);
    return true;
}

unsigned roll_marks_erase(Pattern& pattern, UiState& ui) {
    unsigned gone = unsigned(take_marked(pattern, ui).size());
    roll_unmark(ui);
    return gone;
}

bool roll_marks_mute(Pattern& pattern, const UiState& ui) {
    auto at = roll_marked_events(pattern, ui);
    bool any_played = false;
    for (auto n : at) any_played |= !(pattern.events[n].flags & step_mute);
    for (auto n : at) {
        auto& f = pattern.events[n].flags;
        f = any_played ? uint8_t(f | step_mute) : uint8_t(f & ~step_mute);
    }
    return any_played;
}

unsigned roll_marks_ratchet(Pattern& pattern, const UiState& ui) {
    auto at = roll_marked_events(pattern, ui);
    if (at.empty()) return 0;
    static const uint8_t cycle[] {1, 2, 3, 4, 6, 8};
    unsigned now = pattern.events[at.front()].hits(), next = 1;
    for (auto h : cycle) if (h > now) { next = h; break; }
    for (auto n : at) pattern.events[n].ratchet = uint8_t(next);
    return next;
}

bool roll_marks_span(const Pattern& pattern, const UiState& ui, int& low, int& high) {
    auto at = roll_marked_events(pattern, ui);
    if (at.empty()) return false;
    low = 127; high = 1;
    for (auto n : at) {
        int v = std::clamp<int>(pattern.events[n].velocity, 1, 127);
        low = std::min(low, v); high = std::max(high, v);
    }
    return true;
}

bool roll_marks_velocity(Pattern& pattern, const UiState& ui, int low) {
    int now = 0, high = 0;
    if (!roll_marks_span(pattern, ui, now, high)) return false;
    const int by = std::clamp(low, 1, 127 - (high - now)) - now;
    if (!by) return false;
    for (auto n : roll_marked_events(pattern, ui)) {
        auto& v = pattern.events[n].velocity;
        v = uint8_t(std::clamp(int(v) + by, 1, 127));
    }
    return true;
}

std::string roll_position(uint32_t tick, unsigned bar_ticks, unsigned beat_ticks, unsigned q) {
    bar_ticks = std::max(1u, bar_ticks); beat_ticks = std::max(1u, beat_ticks); q = std::max(1u, q);
    unsigned bar = tick / bar_ticks + 1, beat = tick % bar_ticks / beat_ticks + 1;
    std::string s = std::to_string(bar) + "." + std::to_string(beat);
    if (q < beat_ticks) s += "." + std::to_string(tick % beat_ticks / q + 1); // the step within the beat, as on the MPC
    return s;
}

} // namespace melodee
