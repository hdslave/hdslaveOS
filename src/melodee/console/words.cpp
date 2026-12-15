// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#include "melodee/console/words.h"
#include <cctype>
#include <cstring>

namespace melodee::console {
namespace {

// MPC words to the console's, longest first so "Shift + Push" goes before "Shift + " and "Push". Each in the cases
// the notices write it (title case and capitals).
struct Word { const char* mpc; const char* brick; };
constexpr Word words[] {
    {"Shift + Push", "B"}, {"SHIFT + PUSH", "B"},
    {"Shift + Minus", "Select + left"}, {"SHIFT + MINUS", "SELECT + LEFT"},
    {"Shift + Plus", "Select + right"}, {"SHIFT + PLUS", "SELECT + RIGHT"},
    {"Sample Record", "Select + F2"}, {"SAMPLE RECORD", "SELECT + F2"},
    {"Seq Record", "F2"}, {"SEQ RECORD", "F2"},
    {"Tap Tempo", "Select + Menu"}, {"TAP TEMPO", "SELECT + MENU"},
    {"Pad Bank", "L2"}, {"PAD BANK", "L2"},
    {"Note Repeat", "R1 in LIVE"}, {"NOTE REPEAT", "R1 IN LIVE"},
    {"the wheel", "the D-pad"}, {"The wheel", "The D-pad"},
    {"Shift + ", "Select + "}, {"SHIFT + ", "SELECT + "}, {"Shift", "Select"}, {"SHIFT", "SELECT"},
    {"Push", "A"}, {"PUSH", "A"},
    {"Minus", "Select + down"}, {"Plus", "Select + up"},
    {"K1", "card 1"}, {"K2", "card 2"}, {"K3", "card 3"},
};

bool word_char(char c) { return std::isalnum(static_cast<unsigned char>(c)) != 0; }

} // namespace

std::string brick_words(const std::string& text) {
    std::string out;
    out.reserve(text.size() + 16);
    size_t at = 0;
    while (at < text.size()) {
        bool replaced = false;
        if (at == 0 || !word_char(text[at - 1]))
            for (const auto& w : words) {
                const size_t n = std::strlen(w.mpc);
                if (text.compare(at, n, w.mpc) != 0) continue;
                const char last = w.mpc[n - 1];
                if (word_char(last) && at + n < text.size() && word_char(text[at + n])) continue; // a word's start only
                out += w.brick;
                at += n;
                replaced = true;
                break;
            }
        if (!replaced) out += text[at++];
    }
    return out;
}

} // namespace melodee::console
