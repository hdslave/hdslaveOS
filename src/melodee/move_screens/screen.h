// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#pragma once
#include "melodee/move_screens/font.h"
#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace juce { class Graphics; class Image; }

// Ableton Move's screen as Melodee draws it (melodee-move's docs/UI.md, the Rail): 128 x 64 pixels, one bit, white
// on black, every shape and letter in whole pixels. Every page and overlay draws its own picture here from the same
// Snapshot the MPC's 320 x 240 drawing reads (move_screens/move_screens.h). Screen thread, and the preview tool.
namespace melodee::move_screens {

constexpr int width = 128, height = 64;

enum class Align : uint8_t { Left, Centre, Right };

class Screen {
public:
    void clear() { bits.fill(0); }
    void set(int x, int y, bool ink = true);
    bool get(int x, int y) const;
    void fill(int x, int y, int w, int h, bool ink = true);
    void invert(int x, int y, int w, int h);
    void frame(int x, int y, int w, int h, bool ink = true); // a one-pixel outline
    void hline(int x, int y, int w, bool ink = true) { fill(x, y, w, 1, ink); }
    void vline(int x, int y, int h, bool ink = true) { fill(x, y, 1, h, ink); }
    void dotted_h(int x, int y, int w, bool ink = true); // every other pixel, from x
    void dotted_v(int x, int y, int h, bool ink = true);
    void line(int x0, int y0, int x1, int y1, bool ink = true);
    void half(int x, int y, int w, int h); // a checkerboard: half lit (what is dim, what does not play)
    void disc(int cx, int cy, int r, bool ink = true);

    // Text from its top-left (the capitals' top); returns the x after it. `ink` false draws it dark (on a lit
    // ground). Text is never cut by the screen silently: past the right edge, it is reported (audit()).
    int text(int x, int y, std::string_view s, Face face = Face::Regular, int scale = 1, bool ink = true);
    // A label in a box `w` wide: Regular if it fits, else Narrow; if neither fits it is cut at the box and
    // reported (a label is the app's own words, which must fit). Returns the face used.
    Face label(int x, int y, int w, std::string_view s, Align align = Align::Left, bool ink = true, int scale = 1);
    // A name (a sound's, a file's, a project's: anything the user named): as label(), but a name too long for its
    // box ends in a dot at the box's edge, never reported.
    void name(int x, int y, int w, std::string_view s, Align align = Align::Left, bool ink = true, Face face = Face::Regular);

    // A clip box: drawing outside it is dropped (a list's rows, a cell). Nests.
    struct Clip {
        Clip(Screen& s, int x, int y, int w, int h);
        ~Clip();
        Screen& screen;
        std::array<int, 4> before;
    };

    // The picture as white on black at (x, y), each pixel `scale` square.
    void paint(juce::Graphics& g, int x = 0, int y = 0, int scale = 1) const;
    void to_image(juce::Image& image, int scale = 1) const; // into an ARGB image of width * scale x height * scale

    std::array<uint8_t, width * height / 8> bits {};

private:
    std::array<int, 4> clip {0, 0, width, height}; // x0, y0, x1, y1
};

// The preview tool's check: while a sink is set, each label cut by its box or the screen is reported.
struct TextIssue {
    std::string text;
    int needed = 0, box = 0;
};
void audit(std::vector<TextIssue>* sink);

} // namespace melodee::move_screens
