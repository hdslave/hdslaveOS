// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#pragma once
#include "melodee/shell/ui_state.h"
#include "melodee/ui/icon.h"
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <string>

// A notice (N9-A): a glyph and one to three words over the header for a moment, never a sentence: what happened
// ("A01 · 2 notes" with the bin), what is refused ("No card" with the card), a limit ("128 max" with the scissors).
// The why and the where are in the guide. A job that runs (a print, a render, Stems) has the header's job pill
// instead (Context::job_tick), on for as long as it runs. The stock profile's notices keep the stock app's words.
namespace melodee {

constexpr unsigned notice_words_max = 3;

// A name in a notice (a sample's, a plug-in's, a project's) counts as one word, however many it has: marked off with
// this byte while the notice is put together, left out when it is kept.
constexpr char notice_mark = '\x1f';
inline std::string notice_name(const std::string& name) { return notice_mark + name + notice_mark; }

// The words of a notice: runs of characters between spaces that hold a letter or a digit (a lone "·", "+" or "/" is
// none), a marked name one.
inline unsigned notice_words(const std::string& text) {
    unsigned words = 0;
    bool counted = false; // the run since the last space has been counted
    for (size_t n = 0; n < text.size(); ++n) {
        const auto c = static_cast<unsigned char>(text[n]);
        if (c == static_cast<unsigned char>(notice_mark)) { // a name: one word, to its closing mark
            if (!counted) { ++words; counted = true; }
            const size_t end = text.find(notice_mark, n + 1);
            if (end == std::string::npos) break;
            n = end;
            continue;
        }
        if (c == ' ') { counted = false; continue; }
        if (counted) continue;
        bool letter = (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
        if (c >= 0x80) { // UTF-8: the middle dot, the dashes, the minus and the arrows are not words; other letters are
            const bool dot = c == 0xc2 && n + 1 < text.size() && static_cast<unsigned char>(text[n + 1]) == 0xb7;
            const bool sign = c == 0xe2 && n + 1 < text.size() && (static_cast<unsigned char>(text[n + 1]) == 0x80
                                                                  || static_cast<unsigned char>(text[n + 1]) == 0x86
                                                                  || static_cast<unsigned char>(text[n + 1]) == 0x88);
            if (dot) { ++n; continue; }
            if (sign) { n += 2; continue; }
            letter = true;
            while (n + 1 < text.size() && (static_cast<unsigned char>(text[n + 1]) & 0xc0) == 0x80) ++n;
        }
        if (letter) { ++words; counted = true; }
    }
    return words;
}

// The notice as kept and drawn: the name marks left out.
inline std::string notice_plain(const std::string& text) {
    std::string out;
    out.reserve(text.size());
    for (char ch : text) if (ch != notice_mark) out += ch;
    return out;
}

// Puts a notice up: its glyph, its words (as notice_plain) and how many words it has, at `now` ms.
inline void put_notice(UiState& ui, ui::Icon glyph, const std::string& text, uint32_t now) {
    std::snprintf(ui.notice, sizeof(ui.notice), "%s", notice_plain(text).c_str());
    ui.notice_icon = glyph;
    ui.notice_words = uint8_t(std::min(notice_words(text), 255u));
    ui.notice_at = now;
    ui.notice_undo = UiState::NoticeUndo::None;
}

} // namespace melodee
