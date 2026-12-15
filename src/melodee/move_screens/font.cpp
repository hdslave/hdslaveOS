// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#include "melodee/move_screens/font.h"
#include <algorithm>

namespace melodee::move_screens {

const font_data::Glyph* glyph(uint32_t cp, Face face) {
    auto find = [cp](const font_data::Glyph* table, unsigned count) -> const font_data::Glyph* {
        const auto* end = table + count;
        const auto* at = std::lower_bound(table, end, cp, [](const font_data::Glyph& g, uint32_t c) { return g.cp < c; });
        return at != end && at->cp == cp ? at : nullptr;
    };
    if (face == Face::Narrow)
        if (const auto* g = find(font_data::narrow, font_data::narrow_count)) return g;
    return find(font_data::regular, font_data::regular_count);
}

uint32_t next_code(std::string_view text, size_t& at) {
    const auto byte = [&](size_t n) { return static_cast<unsigned char>(text[n]); };
    const unsigned char lead = byte(at);
    unsigned extra = lead < 0x80 ? 0 : (lead & 0xe0) == 0xc0 ? 1 : (lead & 0xf0) == 0xe0 ? 2 : (lead & 0xf8) == 0xf0 ? 3 : 99;
    if (extra == 99 || at + extra >= text.size() + (extra ? 0 : 1)) { ++at; return '?'; }
    uint32_t cp = extra == 0 ? lead : extra == 1 ? lead & 0x1f : extra == 2 ? lead & 0x0f : lead & 0x07;
    for (unsigned n = 1; n <= extra; ++n) {
        const unsigned char b = byte(at + n);
        if ((b & 0xc0) != 0x80) { ++at; return '?'; }
        cp = cp << 6 | (b & 0x3f);
    }
    at += extra + 1;
    return cp;
}

namespace {
int advance(uint32_t cp, Face face) {
    const auto* g = glyph(cp, face);
    if (!g) g = glyph('?', face);
    return g ? g->width : 0;
}
} // namespace

int text_width(std::string_view text, Face face, int scale) {
    int w = 0, count = 0;
    for (size_t at = 0; at < text.size();) {
        w += advance(next_code(text, at), face);
        ++count;
    }
    return count ? (w + count - 1) * std::max(1, scale) : 0;
}

std::string_view fitting(std::string_view text, int w, Face face, int scale) {
    scale = std::max(1, scale);
    int x = 0;
    size_t at = 0, kept = 0;
    while (at < text.size()) {
        const int add = advance(next_code(text, at), face) * scale;
        if ((x ? x + scale : 0) + add > w) break;
        x += (x ? scale : 0) + add;
        kept = at;
    }
    return text.substr(0, kept);
}

} // namespace melodee::move_screens
