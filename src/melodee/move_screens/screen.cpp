// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#include "melodee/move_screens/screen.h"
#include <juce_graphics/juce_graphics.h>
#include <algorithm>
#include <cstdlib>

namespace melodee::move_screens {

namespace {
std::vector<TextIssue>* issues = nullptr;
void report(std::string_view text, int needed, int box) {
    if (issues) issues->push_back({std::string(text), needed, box});
}
} // namespace

void audit(std::vector<TextIssue>* sink) { issues = sink; }

void Screen::set(int x, int y, bool ink) {
    if (x < clip[0] || y < clip[1] || x >= clip[2] || y >= clip[3]) return;
    const int at = y * width + x;
    if (ink) bits[size_t(at >> 3)] = uint8_t(bits[size_t(at >> 3)] | 1u << (at & 7));
    else bits[size_t(at >> 3)] = uint8_t(bits[size_t(at >> 3)] & ~(1u << (at & 7)));
}

bool Screen::get(int x, int y) const {
    if (x < 0 || y < 0 || x >= width || y >= height) return false;
    const int at = y * width + x;
    return (bits[size_t(at >> 3)] >> (at & 7)) & 1;
}

void Screen::fill(int x, int y, int w, int h, bool ink) {
    const int x0 = std::max(x, clip[0]), y0 = std::max(y, clip[1]), x1 = std::min(x + w, clip[2]), y1 = std::min(y + h, clip[3]);
    for (int row = y0; row < y1; ++row)
        for (int col = x0; col < x1; ++col) set(col, row, ink);
}

void Screen::invert(int x, int y, int w, int h) {
    const int x0 = std::max(x, clip[0]), y0 = std::max(y, clip[1]), x1 = std::min(x + w, clip[2]), y1 = std::min(y + h, clip[3]);
    for (int row = y0; row < y1; ++row)
        for (int col = x0; col < x1; ++col) set(col, row, !get(col, row));
}

void Screen::frame(int x, int y, int w, int h, bool ink) {
    if (w <= 0 || h <= 0) return;
    hline(x, y, w, ink);
    hline(x, y + h - 1, w, ink);
    vline(x, y, h, ink);
    vline(x + w - 1, y, h, ink);
}

void Screen::dotted_h(int x, int y, int w, bool ink) {
    for (int n = 0; n < w; n += 2) set(x + n, y, ink);
}

void Screen::dotted_v(int x, int y, int h, bool ink) {
    for (int n = 0; n < h; n += 2) set(x, y + n, ink);
}

void Screen::line(int x0, int y0, int x1, int y1, bool ink) {
    const int dx = std::abs(x1 - x0), dy = -std::abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
    int e = dx + dy;
    for (;;) {
        set(x0, y0, ink);
        if (x0 == x1 && y0 == y1) break;
        const int e2 = 2 * e;
        if (e2 >= dy) { e += dy; x0 += sx; }
        if (e2 <= dx) { e += dx; y0 += sy; }
    }
}

void Screen::half(int x, int y, int w, int h) {
    for (int row = y; row < y + h; ++row)
        for (int col = x; col < x + w; ++col)
            if (((row + col) & 1) == 0) set(col, row, !get(col, row));
}

void Screen::disc(int cx, int cy, int r, bool ink) {
    for (int y = -r; y <= r; ++y)
        for (int x = -r; x <= r; ++x)
            if (x * x + y * y <= r * r + r) set(cx + x, cy + y, ink);
}

int Screen::text(int x, int y, std::string_view s, Face face, int scale, bool ink) {
    scale = std::max(1, scale);
    const int start = x;
    for (size_t at = 0; at < s.size();) {
        const auto* g = glyph(next_code(s, at), face);
        if (!g) g = glyph('?', face);
        if (!g) continue;
        for (int row = 0; row < g->height; ++row) {
            const uint8_t bits_row = font_data::rows[g->at + row];
            for (int col = 0; col < g->width; ++col)
                if (bits_row >> col & 1) fill(x + col * scale, y + (g->top + row) * scale, scale, scale, ink);
        }
        x += (g->width + 1) * scale;
    }
    const int end = x > start ? x - scale : x;
    if (end > width && start < width) report(s, end - start, width - start); // off the screen's right edge
    return end;
}

Face Screen::label(int x, int y, int w, std::string_view s, Align align, bool ink, int scale) {
    Face face = Face::Regular;
    int tw = text_width(s, face, scale);
    if (tw > w) { face = Face::Narrow; tw = text_width(s, face, scale); }
    if (tw > w) {
        report(s, tw, w);
        Clip cut(*this, x, y - 2, w, (line_height + 2) * scale);
        text(x, y, s, face, scale, ink);
        return face;
    }
    const int left = align == Align::Left ? x : align == Align::Centre ? x + (w - tw) / 2 : x + w - tw;
    text(left, y, s, face, scale, ink);
    return face;
}

void Screen::name(int x, int y, int w, std::string_view s, Align align, bool ink, Face face) {
    int tw = text_width(s, face);
    if (tw > w && face == Face::Regular) { face = Face::Narrow; tw = text_width(s, face); }
    if (tw <= w) {
        const int left = align == Align::Left ? x : align == Align::Centre ? x + (w - tw) / 2 : x + w - tw;
        text(left, y, s, face, 1, ink);
        return;
    }
    // Too long: as much as fits before a dot at the box's end (a pixel's gap, the dot, at the bottom).
    const auto kept = fitting(s, w - 2, face);
    text(x, y, kept, face, 1, ink);
    set(x + w - 1, y + cap_height - 1, ink);
}

Screen::Clip::Clip(Screen& s, int x, int y, int w, int h) : screen(s), before(s.clip) {
    s.clip = {std::max(before[0], x), std::max(before[1], y), std::min(before[2], x + w), std::min(before[3], y + h)};
}

Screen::Clip::~Clip() { screen.clip = before; }

void Screen::paint(juce::Graphics& g, int x, int y, int scale) const {
    g.setColour(juce::Colours::black);
    g.fillRect(x, y, width * scale, height * scale);
    g.setColour(juce::Colours::white);
    for (int row = 0; row < height; ++row)
        for (int col = 0; col < width; ++col) {
            if (!get(col, row)) continue;
            int run = 1; // a row's lit pixels side by side as one rectangle
            while (col + run < width && get(col + run, row)) ++run;
            g.fillRect(x + col * scale, y + row * scale, run * scale, scale);
            col += run - 1;
        }
}

void Screen::to_image(juce::Image& image, int scale) const {
    juce::Image::BitmapData data(image, juce::Image::BitmapData::writeOnly);
    for (int y = 0; y < data.height; ++y)
        for (int x = 0; x < data.width; ++x)
            data.setPixelColour(x, y, get(x / scale, y / scale) ? juce::Colours::white : juce::Colours::black);
}

} // namespace melodee::move_screens
