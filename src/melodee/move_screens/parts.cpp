// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#include "melodee/move_screens/parts.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>

namespace melodee::move_screens {

void rail(Screen& s, std::string_view top, std::string_view big, std::string_view bottom) {
    s.fill(0, 0, rail_w, height);
    s.label(0, 1, rail_w, top, Align::Centre, false);
    if (!big.empty()) {
        if (text_width(big, Face::Regular, 2) <= rail_w) s.text((rail_w - text_width(big, Face::Regular, 2)) / 2, 25, big, Face::Regular, 2, false);
        else s.label(0, 28, rail_w, big, Align::Centre, false);
    }
    s.label(0, detail_y, rail_w, bottom, Align::Centre, false);
}

void rail_light(Screen& s, std::string_view top, std::string_view bottom, bool lit) {
    rail(s, top, {}, bottom);
    if (lit) s.disc(rail_w / 2, 31, 5, false);
    else { s.disc(rail_w / 2, 31, 5, false); s.disc(rail_w / 2, 31, 3, true); }
}

void title(Screen& s, std::string_view left, std::string_view right) {
    const int rw = right.empty() ? 0 : text_width(right, Face::Narrow);
    if (!right.empty()) s.label(width - rw, 0, rw, right, Align::Right);
    s.name(body_x + 1, 0, body_w - 1 - (rw ? rw + 4 : 0), left);
    s.hline(body_x, 8, body_w);
}

void detail(Screen& s, std::string_view left, std::string_view right) {
    int rw = 0;
    if (!right.empty()) {
        rw = std::min(text_width(right), body_w - 1);
        if (text_width(right) > rw) rw = std::min(text_width(right, Face::Narrow), body_w - 1);
        s.label(width - rw, detail_y, rw, right, Align::Right);
    }
    if (!left.empty()) s.name(body_x + 1, detail_y, body_w - 1 - (rw ? rw + 4 : 0), left);
}

void banner(Screen& s, std::string_view left, std::string_view right) {
    s.fill(0, 0, width, 9);
    const int rw = right.empty() ? 0 : std::min(text_width(right), 60);
    if (!right.empty()) s.label(width - 1 - rw, 1, rw, right, Align::Right, false);
    s.label(2, 1, width - 4 - (rw ? rw + 4 : 0), left, Align::Left, false);
}

void list(Screen& s, int x, int y, int w, int h, const std::vector<Row>& rows, int cursor, int row_h) {
    const int count = int(rows.size()), visible = std::max(1, h / row_h);
    const bool scrolls = count > visible;
    const int inner = w - (scrolls ? 3 : 0);
    const int first = std::clamp(cursor - visible / 2, 0, std::max(0, count - visible));
    Screen::Clip clip(s, x, y, w, h);
    for (int n = 0; n < visible && first + n < count; ++n) {
        const auto& row = rows[size_t(first + n)];
        const int top = y + n * row_h;
        const bool chosen = first + n == cursor;
        if (chosen) s.fill(x, top, inner, row_h);
        const bool ink = !chosen;
        int left = x + 1;
        if (row.mark) { s.fill(left, top + 3, 2, 3, ink); left += 4; }
        // The label on the right takes what the name leaves, at least half (a long value ends in a dot).
        const int spare = std::max(inner / 2, inner - 8 - std::min(text_width(row.text, Face::Narrow), inner));
        const int rw = row.right.empty() ? 0 : std::min(text_width(row.right) <= spare ? text_width(row.right) : text_width(row.right, Face::Narrow), spare);
        if (rw) s.name(x + inner - 1 - rw, top + 1, rw, row.right, Align::Right, ink);
        int room = inner - (left - x) - 1 - (rw ? rw + 3 : 0) - (row.folder ? 5 : 0);
        std::string text = row.text;
        s.name(left, top + 1, room, text, Align::Left, ink);
        if (row.folder) {
            const int end = left + std::min(room, text_width(text)) + 2;
            const int fx = std::min(end, left + room + 1);
            for (int d = 0; d < 3; ++d) { s.set(fx + d, top + 2 + d, ink); s.set(fx + d, top + 6 - d, ink); }
        }
        if (row.dim) s.dotted_h(left, top + 4, std::min(room, text_width(text)), ink);
    }
    if (scrolls) {
        const int thumb = std::max(3, h * visible / count);
        const int at = (h - thumb) * first / std::max(1, count - visible);
        s.vline(x + w - 1, y, h, false);
        s.dotted_v(x + w - 1, y, h);
        s.fill(x + w - 2, y + at, 2, thumb);
    }
}

void gauge(Screen& s, int x, int y, int w, int h, float fraction, bool bipolar) {
    fraction = std::clamp(fraction, 0.0f, 1.0f);
    s.frame(x, y, w, h);
    const int inner = w - 2;
    if (bipolar) {
        const int mid = x + 1 + inner / 2, to = x + 1 + int(std::lround(fraction * float(inner)));
        s.fill(std::min(mid, to), y + 1, std::max(1, std::abs(to - mid)), h - 2);
        s.vline(mid, y, h);
    } else {
        s.fill(x + 1, y + 1, int(std::lround(fraction * float(inner))), h - 2);
    }
}

void cells(Screen& s, int x, int y, int w, int h, const std::array<Cell, 8>& cells) {
    const int cw = w / 4, ch = h / 2;
    for (int knob = 0; knob < 8; ++knob) {
        const auto& c = cells[size_t(knob)];
        const int cx = x + (knob % 4) * cw, cy = y + (knob / 4) * ch, iw = cw - 1;
        if (!c.bound) { s.set(cx + iw / 2, cy + ch / 2 - 1); continue; } // no job: a dot
        Screen::Clip clip(s, cx, cy, iw, ch);
        s.fill(cx, cy, iw, c.turning ? ch - 1 : 9);
        s.label(cx, cy + 1, iw, fit_label(c.label, iw), Align::Centre, false);
        const int vy = cy + 10;
        s.name(cx, vy, iw, c.value, Align::Centre, !c.turning);
        if (ch >= 20) { // a thin gauge under the value
            const int gy = cy + ch - 2, gw = iw - 2;
            const bool ink = !c.turning;
            if (c.bipolar) {
                const int mid = cx + 1 + gw / 2, to = cx + 1 + int(std::lround(std::clamp(c.fill, 0.0f, 1.0f) * float(gw)));
                s.fill(std::min(mid, to), gy, std::max(1, std::abs(to - mid)), 1, ink);
                s.set(mid, gy - 1, ink);
            } else {
                s.dotted_h(cx + 1, gy, gw, ink);
                s.fill(cx + 1, gy, int(std::lround(std::clamp(c.fill, 0.0f, 1.0f) * float(gw))), 1, ink);
            }
        }
    }
}

void big_value(Screen& s, int x, int y, int w, int h, std::string_view name, std::string_view value, std::string_view unit,
               float fraction, bool bipolar) {
    s.label(x, y, w, name, Align::Centre);
    int scale = 3;
    while (scale > 1 && text_width(value, Face::Regular, scale) > w) --scale;
    const int vh = cap_height * scale;
    const int vy = y + 11 + std::max(0, (21 - vh) / 2);
    if (scale > 1) s.text(x + (w - text_width(value, Face::Regular, scale)) / 2, vy, value, Face::Regular, scale);
    else s.name(x, vy, w, value, Align::Centre);
    const int gy = y + h - (unit.empty() ? 5 : 15);
    gauge(s, x + 4, gy, w - 8, 5, fraction, bipolar);
    if (!unit.empty()) s.label(x, y + h - 8, w, unit, Align::Centre);
}

void waveform(Screen& s, int x, int y, int w, int h, const uint8_t* peaks, size_t count, int from_col, int to_col) {
    const int mid = y + h / 2, reach = h / 2;
    for (int col = 0; col < w; ++col) {
        const uint8_t p = count ? peaks[size_t(col) * count / size_t(w)] : 0;
        const int half = int(std::lround(float(p) / 255.0f * float(reach)));
        const bool picked = col >= from_col && col <= to_col;
        if (picked) s.vline(x + col, y, h);
        s.fill(x + col, mid - half, 1, std::max(1, 2 * half), !picked);
    }
}

void meter(Screen& s, int x, int y, int w, int h, float left, float right, float threshold) {
    const int bar = (h - 2) / 2;
    for (int side = 0; side < 2; ++side) {
        const int by = y + side * (bar + 2);
        s.frame(x, by, w, bar);
        s.fill(x + 1, by + 1, int(std::lround(std::clamp(side ? right : left, 0.0f, 1.0f) * float(w - 2))), bar - 2);
    }
    if (threshold < 0) return;
    const int tx = x + int(std::lround(std::clamp(threshold, 0.0f, 1.0f) * float(w - 1)));
    for (int ty = y - 2; ty < y + h + 2; ++ty) s.set(tx, ty, (ty & 1) == 0);
}

void sheet(Screen& s, int x, int y, int w, int h) {
    s.fill(x - 1, y - 1, w + 2, h + 2, false);
    s.frame(x, y, w, h);
}

std::vector<std::string> wrap(std::string_view text, int w, int most, Face* used) {
    for (Face face : {Face::Regular, Face::Narrow}) {
        std::vector<std::string> lines;
        std::string line;
        bool fits = true;
        size_t at = 0;
        while (at < text.size()) {
            size_t end = text.find(' ', at);
            if (end == std::string_view::npos) end = text.size();
            const std::string word(text.substr(at, end - at));
            at = end + 1;
            if (word.empty()) continue;
            const std::string joined = line.empty() ? word : line + " " + word;
            if (text_width(joined, face) <= w) { line = joined; continue; }
            if (!line.empty()) lines.push_back(line);
            line = word;
            if (text_width(line, face) > w) { fits = false; line = std::string(fitting(line, w, face)); }
        }
        if (!line.empty()) lines.push_back(line);
        if (int(lines.size()) > most) { fits = false; lines.resize(size_t(std::max(most, 0))); }
        if (fits || face == Face::Narrow) {
            if (used) *used = face;
            return lines;
        }
    }
    return {};
}

int paragraph(Screen& s, int x, int y, int w, std::string_view text, int most, int line_h, bool ink) {
    Face face = Face::Regular;
    const auto lines = wrap(text, w, most, &face);
    for (size_t n = 0; n < lines.size(); ++n) s.text(x, y + int(n) * line_h, lines[n], face, 1, ink);
    return int(lines.size());
}

void sign(Screen& s, int x, int y, Sign sign, bool ink) {
    static const char* const shapes[][7] {
        {"#....", "##...", "###..", "####.", "###..", "##...", "#...."}, // Play
        {".....", "#####", "#####", "#####", "#####", "#####", "....."}, // Stop
        {".....", ".###.", "#####", "#####", "#####", ".###.", "....."}, // Rec
        {".....", "##...", "#####", "#...#", "#...#", "#####", "....."}, // Folder
        {"..#..", "..#..", "#####", ".###.", ".#.#.", "#...#", "....."}, // Star
        {".###.", "#...#", "#...#", "#####", "##.##", "#####", "....."}, // Lock
        {"..#..", "...#.", "#####", "...#.", "..#..", ".....", "....."}, // Right
        {"..#..", ".#...", "#####", ".#...", "..#..", ".....", "....."}, // Left
        {"..#..", ".###.", "#.#.#", "..#..", "..#..", "..#..", "....."}, // Up
        {"..#..", "..#..", "..#..", "#.#.#", ".###.", "..#..", "....."}, // Down
        {".....", "....#", "...#.", "#.#..", ".#...", ".....", "....."}, // Check
        {"...#.", "..##.", "####.", "####.", "####.", "..##.", "...#."}, // Speaker
        {"..##.", "..#.#", "..#..", "..#..", ".##..", "###..", ".#..."}, // Note
        {".###.", "#...#", "#....", "#...#", ".###.", "....#", "....."}, // Loop
        {".....", "..#..", "..#..", "#####", "..#..", "..#..", "....."}, // Plus
    };
    const auto& shape = shapes[size_t(sign)];
    for (int row = 0; row < 7; ++row)
        for (int col = 0; col < 5; ++col)
            if (shape[row][col] == '#') s.set(x + col, y + row, ink);
}

std::string upper(std::string_view text) {
    std::string out(text);
    for (auto& c : out) c = char(std::toupper(static_cast<unsigned char>(c)));
    return out;
}

std::string shorten(std::string_view label, size_t most) {
    std::string word = upper(label);
    if (word.size() <= most) return word;
    static const std::pair<const char*, const char*> usual[] {
        {"VOLUME", "VOL"}, {"LEVEL", "LVL"}, {"RESONANCE", "RES"}, {"CUTOFF", "CUT"}, {"ATTACK", "ATK"}, {"DECAY", "DEC"},
        {"SUSTAIN", "SUS"}, {"RELEASE", "REL"}, {"FILTER", "FLT"}, {"ENVELOPE", "ENV"}, {"AMOUNT", "AMT"}, {"VELOCITY", "VEL"},
        {"LENGTH", "LEN"}, {"SWING", "SWG"}, {"TEMPO", "TMP"}, {"OCTAVE", "OCT"}, {"OCTAVES", "OCT"},
        {"SEMITONES", "SEMI"}, {"FREQUENCY", "FREQ"}, {"FEEDBACK", "FDBK"}, {"DRY/WET", "MIX"}, {"THRESHOLD", "THR"},
        {"QUANTIZE", "QNT"}, {"POSITION", "POS"}, {"DENSITY", "DENS"}, {"SPREAD", "SPRD"}, {"CHANCE", "CHNC"},
        {"STRENGTH", "STR"}, {"HUMANIZE", "HUM"}, {"DIVISION", "DIV"}, {"VOICING", "VOIC"}, {"INVERSION", "INV"},
        {"TRANSPOSE", "TRNS"}, {"DIRECTION", "DIR"}, {"PRESET", "PRST"}, {"SOUND", "SND"}, {"SOURCE", "SRC"},
        {"CHANNEL", "CH"}, {"PROGRAM", "PRG"}, {"DEPTH", "DPTH"}, {"RATE", "RATE"}, {"SPEED", "SPD"}, {"SHAPE", "SHP"},
        {"START", "STRT"}, {"OFFSET", "OFS"}, {"REVERSE", "REV"}, {"TUNE", "TUNE"}, {"FINE", "FINE"}, {"GAIN", "GAIN"},
        {"RATIO", "RAT"}, {"OUTPUT", "OUT"}, {"INPUT", "IN"}, {"SEND", "SND"}, {"RETURN", "RET"}, {"MODE", "MODE"},
        {"PITCH", "PTCH"}, {"COUNT", "CNT"}, {"NUDGE", "NDG"}, {"RATCHET", "RTC"}, {"RAMP", "RAMP"}, {"CONDITION", "COND"},
        {"STEPS", "STPS"}, {"ZOOM", "ZOOM"}, {"WARP", "WARP"}, {"BEATS", "BTS"}, {"MONO", "MONO"}, {"GROUP", "GRP"},
        {"LOOP", "LOOP"}, {"POINT", "PT"}, {"TYPE", "TYPE"}, {"KEY", "KEY"}, {"ROOT", "ROOT"}, {"SCALE", "SCL"},
        {"LAYOUT", "LAY"}, {"MACRO", "MAC"}, {"KIT", "KIT"}, {"TRACK", "TRK"}, {"GROOVE", "GRV"}, {"PAN", "PAN"},
        {"BOOST", "BST"}, {"MIX", "MIX"}, {"SIZE", "SIZE"}, {"SCAN", "SCAN"}, {"WIDTH", "WID"}, {"TIME", "TIME"},
    };
    // Each word shortened by the dictionary, then the vowels after each word's first letter dropped, then cut.
    std::vector<std::string> words;
    {
        std::string w;
        for (char c : word) {
            if (c == ' ' || c == '-' || c == '_') { if (!w.empty()) words.push_back(w); w.clear(); }
            else w += c;
        }
        if (!w.empty()) words.push_back(w);
    }
    auto join = [&] {
        std::string out;
        for (const auto& w : words) out += (out.empty() || words.size() > 2 ? "" : " ") + w;
        if (out.size() > most) { out.clear(); for (const auto& w : words) out += w; }
        return out;
    };
    for (auto& w : words)
        for (const auto& [from, to] : usual)
            if (w == from) { w = to; break; }
    if (auto j = join(); j.size() <= most) return j;
    for (auto& w : words) {
        std::string kept;
        for (size_t n = 0; n < w.size(); ++n)
            if (n == 0 || !std::strchr("AEIOU", w[n])) kept += w[n];
        w = kept;
    }
    auto j = join();
    if (j.size() <= most) return j;
    // Still long: the first word's first letters, as many as there is room for, then the rest's initials.
    std::string out;
    if (words.size() > 1) {
        const size_t room = most > words.size() - 1 ? most - (words.size() - 1) : 1;
        out = words[0].substr(0, room);
        for (size_t n = 1; n < words.size() && out.size() < most; ++n) out += words[n][0];
        return out;
    }
    return j.substr(0, most);
}

std::string fit_label(std::string_view label, int w) {
    std::string word = upper(label);
    auto fits = [w](const std::string& s) { return text_width(s) <= w || text_width(s, Face::Narrow) <= w; };
    if (fits(word)) return word;
    for (size_t most = word.size(); most > 1; --most) {
        std::string short_form = shorten(word, most);
        if (fits(short_form)) return short_form;
    }
    return word.substr(0, 1);
}

std::string fit_word(std::initializer_list<std::string_view> choices, int w) {
    std::string_view last;
    for (auto c : choices) {
        last = c;
        if (text_width(c) <= w || text_width(c, Face::Narrow) <= w) return std::string(c);
    }
    return std::string(last);
}

} // namespace melodee::move_screens
