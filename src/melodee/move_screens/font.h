// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#pragma once
#include <cstdint>
#include <string>
#include <string_view>

// The Move screen's face: Melodee Pixel (ui/fonts/melodee_pixel.txt, the MPC's PIXEL font), drawn as its pixels so
// it stays sharp through the screen's one bit. Capitals 7 pixels high, descenders 2 more, one pixel between
// letters, proportional; Narrow is its condensed set (letters and figures 4 wide) for labels in tight places.
// font_data.cpp is the face as a table (tools/gen_move_font.py).
namespace melodee::move_screens {

enum class Face : uint8_t { Regular, Narrow };

namespace font_data {
struct Glyph {
    uint32_t cp;
    int8_t top;           // its first row's place under the capital's top (0, or -1 for an accent)
    uint8_t width, height;
    uint16_t at;          // its first row in rows[]
};
extern const uint8_t rows[];
extern const Glyph regular[], narrow[];
extern const unsigned regular_count, narrow_count;
} // namespace font_data

constexpr int cap_height = 7;   // the capitals' rows
constexpr int line_height = 9;  // with the descenders

// The glyph for a code point in `face` (Narrow falls back to Regular), or nullptr.
const font_data::Glyph* glyph(uint32_t cp, Face face);
// The next code point of UTF-8 `text` from `at` (moved past it); a broken byte reads as '?'.
uint32_t next_code(std::string_view text, size_t& at);
// Drawn width in pixels at `scale` (no gap after the last letter).
int text_width(std::string_view text, Face face = Face::Regular, int scale = 1);
// The longest start of `text` that is at most `w` wide (whole code points).
std::string_view fitting(std::string_view text, int w, Face face = Face::Regular, int scale = 1);

} // namespace melodee::move_screens
