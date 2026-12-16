// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#pragma once
#include <atomic>
#include <cstdint>

// Ableton Move's 32 pads in the layout the user chose (docs/MOVE_CONTROLS.md, "Pads"; Kerem, 2026-11-20), as
// melodee-move's own app had it (src/app/pad_layout.h there):
//
//   Rows   the Move's own: eight a row, the bottom row 1-8, then 9-16 above it, up to 25-32.
//   Banks  two MPC 4x4 banks side by side: the left bank 1-16 from its bottom left (1 2 3 4 / 5 6 7 8 /
//          9 10 11 12 / 13 14 15 16, bottom to top), the right bank 17-32 the same way.
//
// A pad's job (a kit pad, a slice, a note, a key, its light) is chosen by its logical number; MoveInput reports
// the physical one (bottom-left first, eight a row).
namespace melodee::move {

enum class PadLayout : uint8_t { Rows, Banks };

constexpr uint8_t logical_pad(uint8_t physical, PadLayout layout) {
    if (layout == PadLayout::Rows || physical >= 32) return physical;
    const uint8_t row = physical / 8, column = physical % 8;
    return column < 4 ? uint8_t(row * 4 + column) : uint8_t(16 + row * 4 + (column - 4));
}
constexpr uint8_t physical_pad(uint8_t logical, PadLayout layout) { // for lights
    if (layout == PadLayout::Rows || logical >= 32) return logical;
    const uint8_t bank = logical / 16, in_bank = logical % 16;
    return uint8_t((in_bank / 4) * 8 + bank * 4 + in_bank % 4);
}
// A kit's pad, an MPC 4x4 bank and the next side by side, whatever the layout: the left bank is the MPC's 16
// (pad 1 bottom left), the right bank the bank after it (Kerem, 2026-11-23: a Move kit plays as the drum
// track's 4x4 in both layouts).
constexpr uint8_t kit_pad(uint8_t physical) { return logical_pad(physical, PadLayout::Banks); }

// A physical pad's row from the top (0 the top row) and its column (0 the left), as Session and Song lay a bank's four
// tracks over eight patterns or bars.
constexpr unsigned row_from_top(int physical) { return 3u - unsigned(physical) / 8; }
constexpr unsigned column_of(int physical) { return unsigned(physical) % 8; }

// The typing keyboard: the keys in reading order from the top left, across the eight columns in Rows, through
// the left bank and then the right, four a row, in Banks. Delete ('\b') is the bottom-right pad in both.
constexpr const char* typing_keys = "abcdefghijklmnopqrstuvwxyz -.'&\b";
constexpr char typing_key(uint8_t physical, PadLayout layout) {
    if (physical >= 32) return 0;
    if (layout == PadLayout::Rows) return typing_keys[(3 - physical / 8) * 8 + physical % 8];
    const uint8_t number = logical_pad(physical, layout), in_bank = number % 16;
    return typing_keys[(number / 16) * 16 + (3 - in_bank / 4) * 4 + in_bank % 4];
}

// The choice, any thread (Setup > PADS > LAYOUT); Rows until set.
inline std::atomic<PadLayout>& pad_layout_choice() {
    static std::atomic<PadLayout> chosen {PadLayout::Rows};
    return chosen;
}
inline PadLayout pad_layout() { return pad_layout_choice().load(std::memory_order_relaxed); }

} // namespace melodee::move
