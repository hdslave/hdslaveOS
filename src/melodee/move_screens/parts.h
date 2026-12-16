// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#pragma once
#include "melodee/move_screens/screen.h"
#include <array>
#include <string>
#include <string_view>
#include <vector>

// The pieces the Move's pages are made of, after melodee-move's Rail (its docs/UI.md, src/ui/widgets.*, the screens
// Kerem approved): the rail on the left says where you are, the subject beside it holds one thing large, and a detail
// line under it.
//
//  0      23 26                                      127
//  +--------+------------------------------------------+  0
//  | TOP    | title                                    |
//  |  BIG   |        the subject: a list, a picture,   |
//  |        |        the knob cells, a value large     |
//  | BOTTOM | detail, left                detail, right| 56
//  +--------+------------------------------------------+ 63
namespace melodee::move_screens {

constexpr int rail_w = 24, body_x = 26, body_w = width - body_x, detail_y = 56;
constexpr int title_h = 9; // the title line and the gap under it

// The rail: a white column, `top` (what you are in, up to four letters), `big` (the one number: two characters
// large, else four small) and `bottom` (context, up to four).
void rail(Screen& s, std::string_view top, std::string_view big, std::string_view bottom);
// The rail with the record light for its big part.
void rail_light(Screen& s, std::string_view top, std::string_view bottom, bool lit);
// The subject's first line: what it is on the left, a label on the right.
void title(Screen& s, std::string_view left, std::string_view right = {});
// The line under the subject: a name on the left (cut with a dot when long), a label flush right.
void detail(Screen& s, std::string_view left, std::string_view right = {});
// A whole-width bar at the top, inverted (a sheet's or a question's), 9 high.
void banner(Screen& s, std::string_view left, std::string_view right = {});

// A list the wheel walks: rows `row_h` high from y, the cursor's row inverted, kept in view, a scroll mark on the
// right when it does not fit.
struct Row {
    std::string text;         // a name: cut with a dot when long
    std::string right;        // a short label flush right (a value, ON, a count)
    bool folder = false;      // a folder: a '>' after its name
    bool mark = false;        // a mark before it (the one in use, a star)
    bool dim = false;         // not there to pick: drawn dotted under
};
void list(Screen& s, int x, int y, int w, int h, const std::vector<Row>& rows, int cursor, int row_h = 9);

// Knob cells, two rows of four in knob order (melodee-move's knob_values): each its name inverted along the top, its
// value under it; the knob turning inverted whole. An unbound knob's cell is left empty.
struct Cell {
    bool bound = false;
    std::string label, value;
    float fill = 0;           // 0..1
    bool bipolar = false;
    bool turning = false;     // turned a moment ago
    bool pickup = false;      // the knob has not met the value yet (a hollow tick where it sits)
};
void cells(Screen& s, int x, int y, int w, int h, const std::array<Cell, 8>& cells);
// A gauge: a frame with the fill inside, from the middle when bipolar.
void gauge(Screen& s, int x, int y, int w, int h, float fraction, bool bipolar = false);
// A value large in a box: its name over it, the value as large as fits (3, 2, 1), a gauge under it, its unit.
void big_value(Screen& s, int x, int y, int w, int h, std::string_view name, std::string_view value, std::string_view unit,
               float fraction, bool bipolar);
// A waveform: one peak (0..255) a column, mirrored about the middle; columns from_col to to_col inverted.
void waveform(Screen& s, int x, int y, int w, int h, const uint8_t* peaks, size_t count, int from_col = -1, int to_col = -1);
// Two level bars, the threshold a dotted line across both (none below 0).
void meter(Screen& s, int x, int y, int w, int h, float left, float right, float threshold = -1);
// A black box with a frame over what is under it.
void sheet(Screen& s, int x, int y, int w, int h);

// Words broken at spaces into lines that each fit `w` (Regular, else Narrow), at most `most`; a word longer than a
// line is cut. `face` says which face they fit in.
std::vector<std::string> wrap(std::string_view text, int w, int most, Face* face = nullptr);
// The same drawn from (x, y), `line_h` apart; returns the lines drawn.
int paragraph(Screen& s, int x, int y, int w, std::string_view text, int most, int line_h = 9, bool ink = true);

// Small signs, 5 x 7 (a triangle for play, a square for stop, the record dot, a folder, a star, a lock, an arrow).
enum class Sign : uint8_t { Play, Stop, Rec, Folder, Star, Lock, Right, Left, Up, Down, Check, Speaker, Note, Loop, Plus };
void sign(Screen& s, int x, int y, Sign sign, bool ink = true);
constexpr int sign_w = 5;

// Words as the Move's screen shows them: capitals, at most `most` characters (a dictionary of the usual shortenings,
// then the vowels after the first letter dropped, then cut).
std::string upper(std::string_view text);
std::string shorten(std::string_view label, size_t most);
// A label (the app's own words, as the cards name things) that fits `w`: in capitals as it is, else shortened letter by
// letter (shorten()) until it does.
std::string fit_label(std::string_view label, int w);
// The longest of `choices` that fits `w` in either face (the last one regardless).
std::string fit_word(std::initializer_list<std::string_view> choices, int w);

} // namespace melodee::move_screens
